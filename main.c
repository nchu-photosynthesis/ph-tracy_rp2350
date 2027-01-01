// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026-2027 Kazuhiko Sugimoto, Ichiro Terashima

/**
 * @file main.c
 * @brief ph_logger: recording firmware of the 9618S-10D pH electrode direct logger (Raspberry Pi Pico 2).
 *
 * Circuit: LMP7721 (buffer) + MCP6002 (VMID) + two ADS1115 ADCs + Pico 2 (see README.md).
 *
 * - ADC1 (0x48), pH electrode voltage: AIN0-AIN1 differential, ±1.024 V, 860 conversions/s, RDY to GP6.
 * - ADC2 (0x49), temperature: AIN0 = V_TH (thermistor voltage), AIN1 = V_EXC (excitation voltage),
 *   ±4.096 V, 860 conversions/s, RDY to GP7.
 * - I2C0: SDA = GP4, SCL = GP5, 400 kHz.
 *
 * Operation: the electrode voltage and the temperature are averaged over the same 100 ms windows, which are
 * timed by the Pico 2 clock, and one line is sent over USB serial every 0.1 s:
 * `t_s,E_mV,T_C,n_E,n_T,flag,Rth_ohm`.
 *
 * The firmware does not compute pH. It sends the electrode voltage and the temperature, and the PC program
 * (pH-Tracy) converts them to pH; the pH calibration is also done on the PC.
 *
 * The temperature is computed in the Pico 2, and the thermistor calibration (commands `th` and `set`) is
 * done there too. The settings are saved in the last 4 kB of flash.
 *
 * V_EXC is measured every 10 s, for 16.7 ms only. In that window, bit 0 of `flag` is set.
 */

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

#define FW_VERSION "1.00" ///< Firmware version, printed by the `show` command and when the PC connects.

// ---- Pins ----
#define PIN_SDA 4  ///< I2C0 SDA (GP4), to both ADS1115s.
#define PIN_SCL 5  ///< I2C0 SCL (GP5), to both ADS1115s.
#define PIN_RDY1 6 ///< ALRT/RDY of ADC1 (electrode), GP6.
#define PIN_RDY2 7 ///< ALRT/RDY of ADC2 (temperature), GP7.
#ifdef PICO_SMPS_MODE_PIN
/** Regulator mode pin, as defined for the board. High keeps the regulator always in PWM mode. */
#define PIN_PS PICO_SMPS_MODE_PIN
#else
/** Regulator mode pin (GP23). High keeps the on-board regulator always in PWM mode: less noise on 3V3. */
#define PIN_PS 23
#endif

// ---- ADS1115 ----
#define ADDR_PH 0x48  ///< I2C address of ADC1 (electrode voltage).
#define ADDR_T 0x49   ///< I2C address of ADC2 (thermistor voltage and excitation voltage).
#define REG_CONV 0x00 ///< Conversion register: the result of the last conversion.
#define REG_CFG 0x01  ///< Config register.
#define REG_LO 0x02   ///< Lo_thresh register.
#define REG_HI 0x03   ///< Hi_thresh register.
#define CFG_PH 0x06E0  ///< Config word of ADC1: AIN0-AIN1, ±1.024 V, continuous, 860 conversions/s.
#define CFG_TH 0x42E0  ///< Config word of ADC2 for V_TH: AIN0, ±4.096 V, continuous, 860 conversions/s.
#define CFG_EXC 0x52E0 ///< Config word of ADC2 for V_EXC: AIN1, ±4.096 V, continuous, 860 conversions/s.
#define LSB_PH_MV (1024.0 / 32768.0) ///< One count of ADC1 in mV (31.25 µV).
#define LSB_T_V (4.096 / 32768.0)    ///< One count of ADC2 in V (125 µV).
#define I2C_TIMEOUT_US 5000          ///< Time limit of one I2C transfer [µs].

// ---- Timing ----
#define WINDOW_US 100000u      ///< Averaging window [µs] (6 cycles of 60 Hz, 5 cycles of 50 Hz).
#define EXC_EVERY_WINDOWS 100u ///< Interval between V_EXC measurements, in windows (= 10 s).
#define EXC_AVG_US 16667u      ///< Time over which V_EXC is averaged [µs] (1 cycle of 60 Hz).
#define EXC_SKIP 3             ///< Number of conversions dropped right after the input is switched.
#define EXC_TIMEOUT_US 80000u  ///< Time limit of a V_EXC measurement [µs]; then ADC2 is set back to V_TH.

// ---- Output flag (sum of the bits) ----
#define FLAG_EXC 1    ///< V_EXC was measured in this window (the temperature mean has fewer conversions).
#define FLAG_T_BAD 2  ///< The temperature could not be computed.
#define FLAG_PH_BAD 4 ///< No data from the electrode ADC (no voltage).
#define FLAG_BUSY 8   ///< A command was processed (the means may have fewer conversions).

// ---- Settings (saved in the last 4 kB of flash) ----
#define SETTINGS_MAGIC 0x39363138u ///< Marks a valid settings block: "9618" in ASCII.
/** Offset of the settings block from the start of flash: the last sector (4 kB). */
#define SETTINGS_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)

/**
 * @brief Settings block, as saved in flash.
 *
 * A block read from flash is used only if `magic`, `size` and `sum` are all correct (see settings_load()).
 */
typedef struct {
    uint32_t magic; ///< SETTINGS_MAGIC.
    uint32_t size;  ///< sizeof(settings_t).
    double r6;      ///< Divider resistor R6 [Ω].
    double r25;     ///< Thermistor resistance at 25 °C [Ω].
    double b;       ///< Thermistor B constant [K].
    double ph_ref;  ///< Not used. It held a pH calibration value in pre-release firmware, and is kept so
                    ///< that settings saved by pre-release firmware can still be read as they are.
    double e_ref;   ///< Not used (kept for the same reason as ph_ref).
    double k25;     ///< Not used (kept for the same reason as ph_ref).
    uint32_t sum;   ///< Checksum of all the members above (see settings_sum()).
} settings_t;

// settings_save() programs one flash page, so the settings block must fit in one page.
_Static_assert(sizeof(settings_t) <= FLASH_PAGE_SIZE, "settings too large");

static settings_t cfg; ///< Current settings: loaded from flash at start, or the defaults.

/**
 * @brief Set the current settings (cfg) to their defaults. Nothing is written to flash.
 *
 * The defaults of R25 and B are placeholders, to be replaced by the thermistor calibration.
 */
static void settings_default(void) {
    cfg.magic = SETTINGS_MAGIC;
    cfg.size = sizeof(settings_t);
    cfg.r6 = 100000.0;
    cfg.r25 = 44000.0; // placeholder (44 kΩ was measured; the temperature at that time is not known)
    cfg.b = 3950.0;    // placeholder
    cfg.ph_ref = 7.0;
    cfg.e_ref = 0.0;
    cfg.k25 = 59.16; // theoretical value
}

/**
 * @brief Compute the checksum of a settings block.
 *
 * The checksum covers every byte before the member `sum`. Starting from 0x1234567, each byte is added
 * as `a = a * 31 + byte`.
 *
 * @param s Settings block.
 * @return The checksum.
 */
static uint32_t settings_sum(const settings_t *s) {
    const uint8_t *p = (const uint8_t *)s;
    uint32_t a = 0x1234567u;
    for (size_t i = 0; i < offsetof(settings_t, sum); i++) a = a * 31u + p[i];
    return a;
}

/**
 * @brief Load the settings from flash into cfg.
 *
 * If the block in flash is not valid (wrong magic number, size or checksum), the defaults are set instead.
 *
 * @return true if the settings were read from flash; false if the defaults were set.
 */
static bool settings_load(void) {
    const settings_t *s = (const settings_t *)(XIP_BASE + SETTINGS_OFFSET);
    if (s->magic != SETTINGS_MAGIC || s->size != sizeof(settings_t) || s->sum != settings_sum(s)) {
        settings_default();
        return false;
    }
    memcpy(&cfg, s, sizeof cfg);
    return true;
}

/**
 * @brief Save the current settings (cfg) to flash.
 *
 * The checksum is updated, the last flash sector is erased and one page is programmed.
 * Interrupts are disabled during the write (about 50 ms), so about one line of output is lost.
 */
static void settings_save(void) {
    static uint8_t page[FLASH_PAGE_SIZE];
    cfg.sum = settings_sum(&cfg);
    memset(page, 0xFF, sizeof page);
    memcpy(page, &cfg, sizeof cfg);
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(SETTINGS_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(SETTINGS_OFFSET, page, FLASH_PAGE_SIZE);
    restore_interrupts(irq);
}

// ---- I2C ----
/**
 * @brief Write a 16-bit value to an ADS1115 register (high byte first).
 *
 * @param addr I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param reg  Register (REG_CONV, REG_CFG, REG_LO or REG_HI).
 * @param val  Value to write.
 * @return true if the write succeeded within I2C_TIMEOUT_US; false on an I2C error or a timeout.
 */
static bool wr16(uint8_t addr, uint8_t reg, uint16_t val) {
    uint8_t b[3] = {reg, (uint8_t)(val >> 8), (uint8_t)val};
    return i2c_write_timeout_us(i2c0, addr, b, 3, false, I2C_TIMEOUT_US) == 3;
}

/**
 * @brief Read a 16-bit signed value from an ADS1115 register (high byte first).
 *
 * @param addr I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param reg  Register (REG_CONV, REG_CFG, REG_LO or REG_HI).
 * @param[out] out Value read. It is not changed when the read fails.
 * @return true if the read succeeded; false on an I2C error or a timeout (I2C_TIMEOUT_US per transfer).
 */
static bool rd16(uint8_t addr, uint8_t reg, int16_t *out) {
    uint8_t b[2];
    if (i2c_write_timeout_us(i2c0, addr, &reg, 1, true, I2C_TIMEOUT_US) != 1) return false;
    if (i2c_read_timeout_us(i2c0, addr, b, 2, false, I2C_TIMEOUT_US) != 2) return false;
    *out = (int16_t)((b[0] << 8) | b[1]);
    return true;
}

/**
 * @brief Make ALRT the "conversion ready" (RDY) signal of an ADS1115 and start continuous conversion.
 *
 * Lo_thresh = 0x0000 and Hi_thresh = 0x8000 turn the ALRT pin into RDY: the ADC then pulls it low at the
 * end of each conversion. Then the config word is written and read back. Bit 15 (OS) is left out of the
 * comparison, because it reads back as the device status.
 *
 * @param addr   I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param config Config word (CFG_PH, CFG_TH or CFG_EXC).
 * @return true if every I2C transfer succeeded and the config register read back as written.
 */
static bool adc_setup(uint8_t addr, uint16_t config) {
    int16_t back;
    if (!wr16(addr, REG_LO, 0x0000)) return false;
    if (!wr16(addr, REG_HI, 0x8000)) return false;
    if (!wr16(addr, REG_CFG, config)) return false;
    if (!rd16(addr, REG_CFG, &back)) return false;
    return ((uint16_t)back & 0x7FFF) == (config & 0x7FFF);
}

// ---- Conversion-ready interrupt (it only sets a flag; the result is read in main) ----
/** Set by gpio_cb() when ADC1 (rdy1) or ADC2 (rdy2) has finished a conversion; cleared in main(). */
static volatile bool rdy1, rdy2;

/**
 * @brief GPIO interrupt handler for the falling edge of ALRT/RDY (a conversion has finished).
 *
 * It only sets rdy1 or rdy2. The result is read over I2C in the loop of main().
 *
 * @param gpio   Pin that caused the interrupt (PIN_RDY1 or PIN_RDY2).
 * @param events Kind of event (not used).
 */
static void gpio_cb(uint gpio, uint32_t events) {
    (void)events;
    if (gpio == PIN_RDY1) rdy1 = true;
    else if (gpio == PIN_RDY2) rdy2 = true;
}

// ---- Sums of the current window ----
/** Sums of the raw conversions in this window: ADC1, electrode (sum_ph), and ADC2, V_TH (sum_th). */
static int32_t sum_ph, sum_th;
/** Number of conversions in sum_ph (n_ph) and in sum_th (n_th). */
static uint32_t n_ph, n_th;
static bool win_exc;  ///< V_EXC was measured in this window.
static bool win_busy; ///< A command was processed in this window.

// ---- Switching the input of ADC2 (V_TH <-> V_EXC) ----
/**
 * State of the ADC2 input switching (tstate).
 *
 * - T_RUN: the input is V_TH; each conversion is added to the temperature sum of the window.
 * - T_EXC_SKIP: the input was just switched to V_EXC; the first EXC_SKIP conversions are dropped.
 * - T_EXC_ACC: V_EXC is being averaged, for EXC_AVG_US.
 * - T_BACK_SKIP: the input was just switched back to V_TH; the first EXC_SKIP conversions are dropped.
 */
static enum tstate_e { T_RUN, T_EXC_SKIP, T_EXC_ACC, T_BACK_SKIP } tstate = T_RUN;
static int t_skip;      ///< Number of conversions still to drop after the input was switched.
static int32_t exc_sum; ///< Sum of the raw V_EXC conversions.
static uint32_t exc_n;  ///< Number of conversions in exc_sum.
/** Start of the V_EXC averaging (exc_t0) and time limit of the V_EXC measurement (exc_deadline) [µs]. */
static uint64_t exc_t0, exc_deadline;
static double v_exc;  ///< Excitation voltage measured last [V].
static bool v_exc_ok; ///< true once V_EXC has been measured (v_exc is valid).

/**
 * @brief Start a V_EXC measurement: switch the input of ADC2 to AIN1 (V_EXC).
 *
 * On success the window is marked (win_exc, which gives FLAG_EXC) and exc_deadline is set to
 * EXC_TIMEOUT_US from now. If the I2C write fails, nothing changes and tstate stays T_RUN, so the caller
 * can try again later.
 *
 * @param now Current time [µs], from time_us_64().
 */
static void exc_start(uint64_t now) {
    if (!wr16(ADDR_T, REG_CFG, CFG_EXC)) return;
    t_skip = EXC_SKIP;
    tstate = T_EXC_SKIP;
    exc_deadline = now + EXC_TIMEOUT_US;
    win_exc = true;
}

/**
 * @brief Handle one conversion result of ADC2, according to tstate.
 *
 * - T_RUN: add the value to the V_TH sum of the window.
 * - T_EXC_SKIP: drop EXC_SKIP conversions after the switch to V_EXC, then start averaging.
 * - T_EXC_ACC: average V_EXC for EXC_AVG_US, store the mean in v_exc and switch the input back to V_TH.
 *   If that I2C write fails, it is tried again at the next conversion.
 * - T_BACK_SKIP: drop EXC_SKIP conversions after the switch back to V_TH, then return to T_RUN.
 *
 * @param v   Raw conversion result.
 * @param now Current time [µs], from time_us_64().
 */
static void adc2_sample(int16_t v, uint64_t now) {
    switch (tstate) {
    case T_RUN:
        sum_th += v;
        n_th++;
        break;
    case T_EXC_SKIP:
        if (--t_skip <= 0) {
            exc_sum = 0;
            exc_n = 0;
            exc_t0 = now;
            tstate = T_EXC_ACC;
        }
        break;
    case T_EXC_ACC:
        exc_sum += v;
        exc_n++;
        if (now - exc_t0 >= EXC_AVG_US) {
            v_exc = (double)exc_sum / exc_n * LSB_T_V;
            v_exc_ok = true;
            // Switch back to the temperature input. If the write fails, try again at the next conversion
            // (if that does not work either, main() switches back at exc_deadline).
            if (wr16(ADDR_T, REG_CFG, CFG_TH)) {
                t_skip = EXC_SKIP;
                tstate = T_BACK_SKIP;
            }
        }
        break;
    case T_BACK_SKIP:
        if (--t_skip <= 0) tstate = T_RUN;
        break;
    }
}

// ---- Record of the last 3 s (averaged for the thermistor calibration) ----
#define HIST_N 30 ///< Number of windows kept in the record (30 windows = 3 s).
/** Record of the last HIST_N windows (hist), used as a ring buffer. */
static struct hist_entry {
    /** Temperature [°C] (t) and thermistor resistance [Ω] (r) of the window; NAN when not available. */
    double t, r;
    bool t_ok; ///< The temperature of the window is valid.
} hist[HIST_N];
/** Position of the next entry to write in hist (hist_pos) and number of entries filled so far (hist_cnt). */
static unsigned hist_pos, hist_cnt;

/** Means over the record, returned by hist_average(). */
typedef struct {
    /** Mean temperature [°C] (t) and mean thermistor resistance [Ω] (r). */
    double t, r;
    unsigned n_t; ///< Number of windows averaged (the windows with a valid temperature).
} hist_avg_t;

/**
 * @brief Average the temperature and the thermistor resistance over the record of the last 3 s.
 *
 * Only the windows with a valid temperature are used.
 *
 * @return The two means and the number of windows used. The means are 0 when no window was valid.
 */
static hist_avg_t hist_average(void) {
    hist_avg_t a = {0};
    for (unsigned i = 0; i < hist_cnt; i++) {
        if (hist[i].t_ok) {
            a.t += hist[i].t;
            a.r += hist[i].r;
            a.n_t++;
        }
    }
    if (a.n_t) {
        a.t /= a.n_t;
        a.r /= a.n_t;
    }
    return a;
}

// ---- Calculation ----
/**
 * @brief Convert the thermistor resistance to a temperature (B-constant equation).
 *
 * 1/T = 1/298.15 + ln(r / R25) / B, with T in kelvin. R25 and B are taken from cfg.
 *
 * @param r Thermistor resistance [Ω].
 * @return Temperature [°C].
 */
static double temp_from_r(double r) {
    return 1.0 / (1.0 / 298.15 + log(r / cfg.r25) / cfg.b) - 273.15;
}

// ---- End of one window (one line is printed) ----
/** Number of windows in a row without data from ADC1 (miss_ph) and from ADC2 (miss_th). */
static uint32_t miss_ph, miss_th;

/** @brief Print the column names of the data lines, as a line that starts with "#". */
static void print_header(void) {
    printf("# t_s,E_mV,T_C,n_E,n_T,flag,Rth_ohm\n");
}

/**
 * @brief Close one 100 ms window: compute the means, print one data line and clear the sums.
 *
 * - Electrode voltage [mV]: the mean of the ADC1 conversions. Without any conversion it is NAN and
 *   FLAG_PH_BAD is set.
 * - Thermistor resistance: R6 * V_TH / (V_EXC - V_TH), with V_TH the mean of the ADC2 conversions. The
 *   temperature comes from temp_from_r(). It is NAN, and FLAG_T_BAD is set, when there is no V_TH
 *   conversion, when V_EXC has not been measured yet, when V_TH is within 0.02 V of 0 V or of V_EXC
 *   (shorted or not connected), or when the result is outside -20 to 120 °C.
 * - The line printed is `t_s,E_mV,T_C,n_E,n_T,flag,Rth_ohm`, and the window is added to the record of the
 *   last 3 s.
 * - When an ADC has given no data for 1 s (10 windows), an "# ERR" line is printed and the settings of
 *   that ADC are written again. This is repeated every 5 s.
 * - LED: steady on when normal; it blinks when either ADC gives no data.
 *
 * @param index Number of the window that ends, which is its end time in units of 0.1 s.
 */
static void window_finish(uint32_t index) {
    unsigned flag = (win_exc ? FLAG_EXC : 0) | (win_busy ? FLAG_BUSY : 0);
    double e = NAN, t = NAN, r = NAN;

    if (n_ph) e = (double)sum_ph / n_ph * LSB_PH_MV;
    else flag |= FLAG_PH_BAD;

    bool t_ok = false;
    if (n_th && v_exc_ok) {
        double vth = (double)sum_th / n_th * LSB_T_V;
        if (vth > 0.02 && vth < v_exc - 0.02) { // not shorted and not disconnected
            r = cfg.r6 * vth / (v_exc - vth);
            t = temp_from_r(r);
            t_ok = t > -20.0 && t < 120.0;
            if (!t_ok) t = NAN;
        }
    }
    if (!t_ok) flag |= FLAG_T_BAD;

    printf("%lu.%lu,%.4f,%.3f,%lu,%lu,%u,%.1f\n", (unsigned long)(index / 10), (unsigned long)(index % 10), e, t,
           (unsigned long)n_ph, (unsigned long)n_th, flag, r);

    hist[hist_pos].t = t;
    hist[hist_pos].r = r;
    hist[hist_pos].t_ok = t_ok;
    hist_pos = (hist_pos + 1) % HIST_N;
    if (hist_cnt < HIST_N) hist_cnt++;

    // When an ADC has been silent for 1 s, write its settings again (repeated every 5 s)
    miss_ph = n_ph ? 0 : miss_ph + 1;
    miss_th = (n_th || win_exc) ? 0 : miss_th + 1;
    if (miss_ph % 50 == 10) {
        printf("# ERR ADC1 (0x48, electrode) no data. Check I2C and ALRT -> GP6.\n");
        adc_setup(ADDR_PH, CFG_PH);
    }
    if (miss_th % 50 == 10) {
        printf("# ERR ADC2 (0x49, temperature) no data. Check I2C and ALRT -> GP7.\n");
        adc_setup(ADDR_T, CFG_TH);
        tstate = T_RUN;
    }
#ifdef PICO_DEFAULT_LED_PIN
    // Stays on when normal. Blinks when either ADC gives no data.
    gpio_put(PICO_DEFAULT_LED_PIN, (n_ph && (n_th || win_exc)) ? 1 : (index & 1));
#endif

    sum_ph = sum_th = 0;
    n_ph = n_th = 0;
    win_exc = false;
    win_busy = false;
}

// ---- Commands ----
/** First point of the thermistor calibration (th_1), stored by the command `th 1`. */
static struct th_point {
    bool ok; ///< A first point has been stored.
    /** Reference temperature [°C] (tc) and thermistor resistance [Ω] (r) of the first point. */
    double tc, r;
} th_1;

/**
 * @brief Command `show`: print the settings.
 *
 * Prints the firmware version, the thermistor settings (R6, R25, B), V_EXC once it has been measured, and
 * the column names. The same lines are sent when the PC connects.
 */
static void cmd_show(void) {
    printf("# 9618S direct logger  firmware %s (electrode voltage and temperature; pH is computed on the PC)\n",
           FW_VERSION);
    printf("# thermistor: R6 = %.1f ohm, R25 = %.1f ohm, B = %.1f K\n", cfg.r6, cfg.r25, cfg.b);
    if (v_exc_ok) printf("# V_EXC = %.4f V\n", v_exc);
    print_header();
}

/** @brief Command `help` (or `?`): list the commands. */
static void cmd_help(void) {
    printf("# commands (end each line with Enter):\n");
    printf("#   show            settings\n");
    printf("#   th 1 <degC>     thermistor calibration, 1st temperature (reference thermometer)\n");
    printf("#   th 2 <degC>     thermistor calibration, 2nd temperature -> R25 and B saved\n");
    printf("#   set r25 <ohm> | set b <K> | set r6 <ohm>\n");
    printf("#   default         thermistor settings back to default\n");
    printf("# th uses the mean of the last 3 s. Wait until the reading is stable.\n");
    printf("# pH calibration is done on the PC (pH-Tracy).\n");
}

/**
 * @brief Commands `th 1 <degC>` and `th 2 <degC>`: two-point calibration of the thermistor.
 *
 * Both use the mean thermistor resistance of the last 3 s; every window of those 3 s must have a valid
 * temperature. `th 1` stores the first point. `th 2` computes B and R25 from the two points and saves them
 * to flash, with T1 and T2 in kelvin:
 *
 * - B = ln(R1 / R2) / (1/T1 - 1/T2)
 * - R25 = R1 * exp(B * (1/298.15 - 1/T1))
 *
 * Nothing is changed when the two temperatures are less than 5 °C apart, or when B is outside
 * 2000 to 6000 K.
 *
 * @param which 1 for the first temperature, 2 for the second.
 * @param tc    Temperature read on the reference thermometer [°C].
 */
static void cmd_th(int which, double tc) {
    hist_avg_t a = hist_average();
    if (a.n_t < HIST_N) {
        printf("# ERR not enough temperature data (thermistor connected? wait 3 s)\n");
        return;
    }
    printf("# th %d: %.2f C, Rth = %.1f ohm\n", which, tc, a.r);
    if (which == 1) {
        th_1.ok = true;
        th_1.tc = tc;
        th_1.r = a.r;
        printf("# next: change the temperature by 10 C or more, then: th 2 <degC>\n");
        return;
    }
    if (!th_1.ok) {
        printf("# ERR do 'th 1 <degC>' first\n");
        return;
    }
    if (fabs(tc - th_1.tc) < 5.0) {
        printf("# ERR the two temperatures are too close (need 5 C or more)\n");
        return;
    }
    double k1 = th_1.tc + 273.15, k2 = tc + 273.15;
    double b = log(th_1.r / a.r) / (1.0 / k1 - 1.0 / k2);
    if (b < 2000.0 || b > 6000.0) {
        printf("# ERR B = %.0f K is impossible. Not applied.\n", b);
        return;
    }
    cfg.b = b;
    cfg.r25 = th_1.r * exp(b * (1.0 / 298.15 - 1.0 / k1));
    th_1.ok = false;
    settings_save();
    printf("# saved: R25 = %.1f ohm, B = %.1f K\n", cfg.r25, cfg.b);
}

/**
 * @brief Check that a value to be set is within its range; print an error line if it is not.
 *
 * Saving an impossible value would make every temperature wrong.
 *
 * @param name Name and unit of the item, for the error line.
 * @param v    Value to check.
 * @param lo   Lowest value allowed.
 * @param hi   Highest value allowed.
 * @return true if v is within lo to hi.
 */
static bool set_in_range(const char *name, double v, double lo, double hi) {
    if (v >= lo && v <= hi) return true;
    printf("# ERR %s must be %.0f to %.0f. Not changed.\n", name, lo, hi);
    return false;
}

/**
 * @brief Run one command line.
 *
 * The line is split into at most 4 words at spaces, tabs, commas and "=", and the words are changed to
 * lower case. An empty line does nothing.
 *
 * - `help` or `?`: list the commands.
 * - `show`: print the settings.
 * - `default`: set the thermistor settings back to their defaults and save them.
 * - `th 1 <degC>`, `th 2 <degC>`: thermistor calibration (see cmd_th()). The temperature must be above
 *   -10 °C and below 110 °C.
 * - `set r25 <ohm>`, `set b <K>`, `set r6 <ohm>`: enter a value directly and save it. Ranges: r25 1 kΩ to
 *   1 MΩ, b 2000 to 6000 K, r6 1 kΩ to 10 MΩ. A value outside the range is refused and nothing is saved.
 * - `cal`: answers with an error line, because pH is calibrated on the PC.
 *
 * Anything else answers "# ERR unknown command".
 *
 * @param line Command line without its line end. It is changed in place.
 */
static void command(char *line) {
    char *tok[4] = {0};
    int n = 0;
    for (char *p = strtok(line, " \t,="); p && n < 4; p = strtok(NULL, " \t,=")) tok[n++] = p;
    if (n == 0) return;
    for (int i = 0; i < n; i++)
        for (char *p = tok[i]; *p; p++) *p = (char)tolower((unsigned char)*p);

    char *end = NULL;
    double val = (n >= 3) ? strtod(tok[2], &end) : NAN;
    bool val_ok = n >= 3 && end != tok[2] && *end == '\0' && isfinite(val);

    if (!strcmp(tok[0], "help") || !strcmp(tok[0], "?")) {
        cmd_help();
    } else if (!strcmp(tok[0], "show")) {
        cmd_show();
    } else if (!strcmp(tok[0], "default")) {
        settings_default();
        settings_save();
        printf("# thermistor settings back to default\n");
        cmd_show();
    } else if (!strcmp(tok[0], "cal")) {
        printf("# ERR firmware %s has no pH calibration. Calibrate pH on the PC (pH-Tracy).\n", FW_VERSION);
    } else if (!strcmp(tok[0], "th") && val_ok && (tok[1][0] == '1' || tok[1][0] == '2') &&
               !tok[1][1] && val > -10.0 && val < 110.0) {
        cmd_th(tok[1][0] - '0', val);
    } else if (!strcmp(tok[0], "set") && val_ok) {
        if (!strcmp(tok[1], "r25")) {
            if (!set_in_range("r25 [ohm]", val, 1e3, 1e6)) return;
            cfg.r25 = val;
        } else if (!strcmp(tok[1], "b")) {
            if (!set_in_range("b [K]", val, 2000.0, 6000.0)) return;
            cfg.b = val;
        } else if (!strcmp(tok[1], "r6")) {
            if (!set_in_range("r6 [ohm]", val, 1e3, 1e7)) return;
            cfg.r6 = val;
        } else {
            printf("# ERR unknown item (r25, b, r6)\n");
            return;
        }
        settings_save();
        printf("# saved: R6 = %.1f ohm, R25 = %.1f ohm, B = %.1f K\n", cfg.r6, cfg.r25, cfg.b);
    } else {
        printf("# ERR unknown command. Type: help\n");
    }
}

/**
 * @brief Take the characters received over USB serial and run a command at each line end.
 *
 * It does not wait, and takes at most 16 characters per call. CR or LF ends a line. Backspace and Delete
 * remove the last character. A line holds up to 63 characters; further characters are dropped.
 * A line that is not empty sets win_busy, so the data line of this window carries FLAG_BUSY.
 */
static void serial_poll(void) {
    static char line[64];
    static size_t len;
    for (int i = 0; i < 16; i++) {
        int c = getchar_timeout_us(0);
        if (c < 0) return;
        if (c == '\r' || c == '\n') {
            line[len] = '\0';
            if (len) win_busy = true;
            len = 0;
            command(line);
        } else if (c == 0x08 || c == 0x7F) {
            // Backspace, Delete: remove one character (so that a line can be corrected in a terminal)
            if (len) len--;
        } else if (len < sizeof line - 1) {
            line[len++] = (char)c;
        }
    }
}

/**
 * @brief Program entry: set up the hardware, then measure and send lines for ever.
 *
 * Setup: the regulator in PWM mode, the LED, USB serial, the settings from flash, I2C0 at 400 kHz on
 * GP4 and GP5, the RDY inputs GP6 and GP7 with pull-ups and falling-edge interrupts, and both ADS1115s in
 * continuous conversion. The first V_EXC measurement starts at once.
 *
 * The loop does the following, without waiting:
 *
 * - It reads each finished conversion (rdy1 and rdy2, set by gpio_cb()) and adds it to the sums.
 * - If a V_EXC measurement has not ended by exc_deadline, it switches ADC2 back to the temperature
 *   input; a failed I2C write is tried again after 10 ms.
 * - At the end of each 100 ms window it prints one line (window_finish()). Windows follow the Pico 2
 *   clock; if the loop is late by a whole window or more, the missed lines are skipped. Every 10 s
 *   (EXC_EVERY_WINDOWS), and in every window until V_EXC has been measured once, it starts a V_EXC
 *   measurement.
 * - Every 2 ms it checks the USB connection and takes the received characters (serial_poll()). When the
 *   PC connects, it sends the settings and the column names.
 *
 * @return Never returns.
 */
int main(void) {
    gpio_init(PIN_PS);
    gpio_set_dir(PIN_PS, GPIO_OUT);
    gpio_put(PIN_PS, 1);
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif

    stdio_init_all();
    settings_load();

    i2c_init(i2c0, 400 * 1000);
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);

    gpio_init(PIN_RDY1);
    gpio_init(PIN_RDY2);
    gpio_pull_up(PIN_RDY1);
    gpio_pull_up(PIN_RDY2);

    sleep_ms(50); // wait for 3V3A and the ADS1115s to come up
    bool ok1 = adc_setup(ADDR_PH, CFG_PH);
    bool ok2 = adc_setup(ADDR_T, CFG_TH);

    gpio_set_irq_enabled_with_callback(PIN_RDY1, GPIO_IRQ_EDGE_FALL, true, gpio_cb);
    gpio_set_irq_enabled(PIN_RDY2, GPIO_IRQ_EDGE_FALL, true);

    bool connected = false;
    uint64_t t0 = time_us_64();
    uint64_t next_window = t0 + WINDOW_US;
    uint64_t next_poll = t0;
    uint32_t index = 0; // number of windows closed (the time in units of 0.1 s)
    exc_start(t0);

    for (;;) {
        int16_t v;
        if (rdy1) {
            rdy1 = false;
            if (rd16(ADDR_PH, REG_CONV, &v)) {
                sum_ph += v;
                n_ph++;
            }
        }
        if (rdy2) {
            rdy2 = false;
            if (rd16(ADDR_T, REG_CONV, &v)) adc2_sample(v, time_us_64());
        }

        uint64_t now = time_us_64();

        // RDY does not come, or the input could not be switched back: switch back to the temperature input
        if (tstate != T_RUN && now >= exc_deadline) {
            if (wr16(ADDR_T, REG_CFG, CFG_TH)) {
                t_skip = EXC_SKIP; // drop the conversions right after the switch
                tstate = T_BACK_SKIP;
                exc_deadline = now + EXC_TIMEOUT_US;
            } else {
                exc_deadline = now + 10000; // the write failed: try again after 10 ms
            }
        }

        if (now >= next_window) {
            index = (uint32_t)((next_window - t0) / WINDOW_US);
            window_finish(index);
            next_window += WINDOW_US;
            while (next_window <= now) next_window += WINDOW_US; // when late, skip lines
            // V_EXC every 10 s. If it has not been measured even once, try in every window until it is
            if ((index % EXC_EVERY_WINDOWS == 0 || !v_exc_ok) && tstate == T_RUN) exc_start(now);
        }

        if (now >= next_poll) {
            next_poll = now + 2000;
            bool c = stdio_usb_connected();
            if (c && !connected) { // when the PC connects, send the settings and the column names
                cmd_show();
                if (!ok1) printf("# ERR ADC1 (0x48, electrode) did not answer at start\n");
                if (!ok2) printf("# ERR ADC2 (0x49, temperature) did not answer at start\n");
                printf("# type 'help' for commands\n");
            }
            connected = c;
            serial_poll();
        }
    }
}
