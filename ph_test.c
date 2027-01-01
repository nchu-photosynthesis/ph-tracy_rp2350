// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026-2027 Kazuhiko Sugimoto, Ichiro Terashima

/**
 * @file ph_test.c
 * @brief ph_test: hardware check firmware of the 9618S-10D pH electrode direct logger (Raspberry Pi Pico 2).
 *
 * Flash it, open the USB serial port and press Enter. The program then checks the wiring and the assembly
 * of the board, one step after another:
 *
 * - Steps [1] to [5], automatic: I2C lines, ADS1115s, ALRT (RDY), voltages, thermistor.
 * - Steps [6] to [8], interactive: BNC (J1) shorted (zero and noise), BNC open (leakage current),
 *   electrode (signal path).
 *
 * Each item is reported as PASS / INFO / WARN / FAIL / SKIP, and a summary is printed at the end.
 * Nothing is written to flash, so the calibration values of ph_logger stay as they are.
 *
 * Circuit: LMP7721 (buffer, U1) + MCP6002 (VMID, U2) + two ADS1115 ADCs + Pico 2 (see README.md).
 *
 * - ADC1 (0x48), pH: AIN0 = output of U1, AIN1 = VMID, AIN2 and AIN3 = GND; ALRT to GP6.
 * - ADC2 (0x49), temperature: AIN0 = V_TH (thermistor voltage), AIN1 = 3V3A (excitation voltage);
 *   ALRT to GP7.
 * - I2C0: SDA = GP4, SCL = GP5, 400 kHz.
 */

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define TEST_VERSION "1.00" ///< Version of this program, printed in the title line.

// ---- Pins (same as ph_logger) ----
#define PIN_SDA 4  ///< I2C0 SDA (GP4), to both ADS1115s.
#define PIN_SCL 5  ///< I2C0 SCL (GP5), to both ADS1115s.
#define PIN_RDY1 6 ///< ALRT of ADC1 (pH), GP6.
#define PIN_RDY2 7 ///< ALRT of ADC2 (temperature), GP7.
#ifdef PICO_SMPS_MODE_PIN
/** Regulator mode pin, as defined for the board. High keeps the regulator always in PWM mode. */
#define PIN_PS PICO_SMPS_MODE_PIN
#else
/** Regulator mode pin (GP23). High keeps the on-board regulator always in PWM mode: less noise on 3V3. */
#define PIN_PS 23
#endif

// ---- ADS1115 ----
#define ADDR_PH 0x48        ///< I2C address of ADC1 (pH).
#define ADDR_T 0x49         ///< I2C address of ADC2 (temperature).
#define REG_CONV 0x00       ///< Conversion register: the result of the last conversion.
#define REG_CFG 0x01        ///< Config register.
#define REG_LO 0x02         ///< Lo_thresh register.
#define REG_HI 0x03         ///< Hi_thresh register.
#define I2C_TIMEOUT_US 5000 ///< Time limit of one I2C transfer [µs].

/** Config bit 15 (OS). Written as 1, it starts a single conversion. It reads 1 when no conversion runs. */
#define CFG_OS 0x8000
#define CFG_SINGLE 0x0100   ///< Config bit 8 (MODE): single-shot mode.
#define CFG_DR860 0x00E0    ///< Config bits 7 to 5 (DR): 860 conversions/s.
#define CFG_COMP_OFF 0x0003 ///< Config bits 1 and 0 (COMP_QUE): comparator off, so ALRT is not driven.
/** Config word: single-shot, stopped, ALRT disabled (same as after power-on; it starts no conversion). */
#define CFG_IDLE 0x0583
/** Config word, same as ph_logger: AIN0-AIN1, ±1.024 V, continuous, 860 conversions/s, RDY. */
#define CFG_RUN_PH 0x06E0
/** Config word, same as ph_logger: AIN0, ±4.096 V, continuous, 860 conversions/s, RDY. */
#define CFG_RUN_TH 0x42E0

#define MUX_01 0 ///< Input selection (MUX field of the config word): AIN0-AIN1, differential.
/**
 * Input selection (MUX field of the config word): AINn alone, against GND.
 * @param n Number of the input, 0 to 3.
 */
#define MUX_SE(n) (4 + (n))
#define PGA_4V 1   ///< Range (PGA field of the config word): ±4.096 V.
#define PGA_2V 2   ///< Range (PGA field of the config word): ±2.048 V.
#define PGA_1V 3   ///< Range (PGA field of the config word): ±1.024 V.
#define PGA_256M 5 ///< Range (PGA field of the config word): ±0.256 V.
/** Full-scale range [V] of each PGA setting. The index is the PGA field of the config word. */
static const double FSR[8] = {6.144, 4.096, 2.048, 1.024, 0.512, 0.256, 0.256, 0.256};

// ---- Circuit constants (from the wiring table of the hardware design) ----
#define R6_OHM 100000.0                   ///< Divider resistor R6 [Ω].
#define R25_OHM 44000.0                   ///< Thermistor resistance at 25 °C [Ω]: uncalibrated placeholder.
#define B_K 3950.0                        ///< Thermistor B constant [K]: uncalibrated placeholder.
#define VDIV_RATIO (10.0 / (22.0 + 10.0)) ///< VMID / 3V3A = R4 / (R3 + R4).
#define C_IN_PF 15.0                      ///< Input capacitance [pF], to convert drift into leakage current.

// ---- Results ----
/**
 * Result of one check item.
 *
 * - PASS: the check passed.
 * - INFO: for information, without a verdict.
 * - WARN: look at it.
 * - FAIL: must be fixed.
 * - SKIP: not run (skipped by the user, or a part that the check needs is not available).
 * - N_RESULT: number of kinds of result.
 */
enum result_e { PASS, INFO, WARN, FAIL, SKIP, N_RESULT };
/** Name of each result, as printed. */
static const char *const TAG[N_RESULT] = {"PASS", "INFO", "WARN", "FAIL", "SKIP"};
static int counts[N_RESULT]; ///< Number of items with each result in this run.
#define MAX_ISSUES 24 ///< Largest number of WARN and FAIL items kept for the summary.
static char issues[MAX_ISSUES][64]; ///< WARN and FAIL items of this run, listed again in the summary.
static int n_issues;                ///< Number of entries in issues.

/**
 * @brief Print the result of one check item and count it.
 *
 * The line holds the name of the result in brackets, the name of the item and the text. WARN and FAIL
 * items are also kept for the summary (MAX_ISSUES at most).
 *
 * @param r    Result: PASS, INFO, WARN, FAIL or SKIP.
 * @param item Name of the item.
 * @param fmt  printf format of the text that follows the name.
 * @param ...  Values for the format.
 */
static void report(int r, const char *item, const char *fmt, ...) {
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    printf("  [%s] %-20s %s\n", TAG[r], item, buf);
    counts[r]++;
    if ((r == WARN || r == FAIL) && n_issues < MAX_ISSUES)
        snprintf(issues[n_issues++], sizeof issues[0], "[%s] %s", TAG[r], item);
}

/**
 * @brief Print a line that starts with "->" under a WARN or FAIL item. It says where to look.
 *
 * @param fmt printf format of the line.
 * @param ... Values for the format.
 */
static void hint(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    printf("         -> ");
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}

// ---- LED: slow blink while waiting, on during the test, fast blink when there is a FAIL ----
/**
 * LED modes.
 *
 * - LED_OFF: off.
 * - LED_ON: on.
 * - LED_SLOW: slow blink (it changes every 0.5 s).
 * - LED_FAST: fast blink (it changes every 0.1 s).
 */
enum led_mode_e { LED_OFF, LED_ON, LED_SLOW, LED_FAST };
static int led_mode = LED_SLOW; ///< Current LED mode: LED_OFF, LED_ON, LED_SLOW or LED_FAST.

/**
 * @brief Turn the LED on or off according to led_mode and the time.
 *
 * It does not wait, so it has to be called often while the program waits for a key or measures.
 * On a board without an LED pin it does nothing.
 */
static void led_tick(void) {
#ifdef PICO_DEFAULT_LED_PIN
    uint32_t ms = (uint32_t)(time_us_64() / 1000);
    bool on = led_mode == LED_ON || (led_mode == LED_SLOW && (ms / 500) % 2) ||
              (led_mode == LED_FAST && (ms / 100) % 2);
    gpio_put(PICO_DEFAULT_LED_PIN, on);
#endif
}

// ---- Keyboard input (the typed characters are sent back, so that they can be seen) ----
/**
 * @brief Read one line from USB serial, with echo. It waits until CR or LF arrives.
 *
 * What is left of the previous line is dropped first. Backspace and Delete remove the last character.
 * Only printable characters are taken, and characters that do not fit in the buffer are dropped.
 * The LED is updated while waiting (a key is looked for every 20 ms).
 *
 * @param[out] buf Buffer for the line, which ends with NUL and does not include the line end.
 * @param size Size of the buffer [bytes].
 * @return Number of characters in the line.
 */
static size_t read_line(char *buf, size_t size) {
    size_t len = 0;
    while (getchar_timeout_us(0) >= 0) { // drop what is left of the previous line (such as the LF of CR LF)
    }
    for (;;) {
        int c = getchar_timeout_us(20000);
        led_tick();
        if (c < 0) continue;
        if (c == '\r' || c == '\n') break;
        if ((c == 8 || c == 127) && len) {
            len--;
            printf("\b \b");
        } else if (isprint(c) && len < size - 1) {
            buf[len++] = (char)c;
            putchar(c);
        }
    }
    buf[len] = '\0';
    printf("\n");
    return len;
}

/**
 * @brief Print the title and the instructions of an interactive step, and wait for Enter.
 *
 * If the user types "s" and Enter, the step is reported as SKIP.
 *
 * @param title Title of the step. It starts with the step number as "[n] " (4 characters); the rest is
 *              used as the item name of the SKIP report.
 * @param what  Instructions for the user.
 * @return true to run the step; false to skip it.
 */
static bool ask(const char *title, const char *what) {
    char buf[8];
    printf("\n%s\n%s\n  Press Enter to start (s + Enter = skip): ", title, what);
    read_line(buf, sizeof buf);
    if (tolower((unsigned char)buf[0]) == 's') {
        report(SKIP, title + 4, "skipped");
        return false;
    }
    return true;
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
 * @brief Read a 16-bit value from an ADS1115 register (high byte first).
 *
 * @param addr I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param reg  Register (REG_CONV, REG_CFG, REG_LO or REG_HI).
 * @param[out] out Value read. It is not changed when the read fails.
 * @return true if the read succeeded; false on an I2C error or a timeout (I2C_TIMEOUT_US per transfer).
 */
static bool rd16(uint8_t addr, uint8_t reg, uint16_t *out) {
    uint8_t b[2];
    if (i2c_write_timeout_us(i2c0, addr, &reg, 1, true, I2C_TIMEOUT_US) != 1) return false;
    if (i2c_read_timeout_us(i2c0, addr, b, 2, false, I2C_TIMEOUT_US) != 2) return false;
    *out = (uint16_t)((b[0] << 8) | b[1]);
    return true;
}

/**
 * @brief Put an ADS1115 back into its power-on state: single-shot, not converting, ALRT disabled.
 *
 * It writes the config word CFG_IDLE and the power-on thresholds (Lo_thresh = 0x8000, Hi_thresh = 0x7FFF).
 * I2C errors are ignored.
 *
 * @param addr I2C address of the ADC (ADDR_PH or ADDR_T).
 */
static void adc_idle(uint8_t addr) {
    wr16(addr, REG_CFG, CFG_IDLE);
    wr16(addr, REG_LO, 0x8000);
    wr16(addr, REG_HI, 0x7FFF);
}

/**
 * @brief Make one single-shot conversion.
 *
 * ALRT is not used. The end of the conversion is found with the OS bit of the config register: after a
 * first wait of 1 ms the bit is read every 50 µs or so, for 5 ms at most.
 *
 * @param addr I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param cfg  Config word, with CFG_OS set so that the conversion starts.
 * @param[out] out Raw result of the conversion.
 * @return true on success; false on an I2C error, or if the conversion did not end in time.
 */
static bool adc_single(uint8_t addr, uint16_t cfg, int16_t *out) {
    if (!wr16(addr, REG_CFG, cfg)) return false;
    sleep_us(1000); // a conversion at 860 conversions/s takes about 1.16 ms
    uint64_t t0 = time_us_64();
    for (;;) {
        uint16_t s;
        if (!rd16(addr, REG_CFG, &s)) return false;
        if (s & CFG_OS) break;
        if (time_us_64() - t0 > 5000) return false;
        sleep_us(50);
    }
    uint16_t c;
    if (!rd16(addr, REG_CONV, &c)) return false;
    *out = (int16_t)c;
    return true;
}

/** Result of measure(). */
typedef struct {
    double v; ///< Mean [V].
    /** Smallest and largest raw conversion (used to see whether the reading is over range). */
    int16_t min, max;
    uint32_t n; ///< Number of conversions averaged.
    bool ok;    ///< false after an I2C error; then v is not valid.
} meas_t;

/**
 * @brief Repeat single-shot conversions for a given time and average them.
 *
 * When the time is a multiple of 100 ms, 50 Hz and 60 Hz noise cancels.
 *
 * @param addr      I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param mux       Input selection: MUX_01 or MUX_SE(n).
 * @param pga       Range: PGA_4V, PGA_2V, PGA_1V or PGA_256M.
 * @param window_us Time to average over [µs].
 * @return The mean [V], the smallest and largest raw values and the number of conversions.
 *         If a conversion fails, the measurement stops and `ok` is false.
 */
static meas_t measure(uint8_t addr, int mux, int pga, uint32_t window_us) {
    meas_t m = {0, INT16_MAX, INT16_MIN, 0, false};
    uint16_t cfg = CFG_OS | (uint16_t)(mux << 12) | (uint16_t)(pga << 9) | CFG_SINGLE | CFG_DR860 |
                   CFG_COMP_OFF;
    int64_t sum = 0;
    uint64_t t0 = time_us_64();
    while (time_us_64() - t0 < window_us) {
        int16_t c;
        if (!adc_single(addr, cfg, &c)) return m;
        sum += c;
        m.n++;
        if (c < m.min) m.min = c;
        if (c > m.max) m.max = c;
    }
    m.ok = m.n > 0;
    if (m.ok) m.v = (double)sum / m.n * FSR[pga] / 32768.0;
    return m;
}

/**
 * @brief Tell whether a measurement reached an end of the ADC range.
 *
 * @param m Measurement from measure().
 * @return true if any conversion was at +32767 or -32768.
 */
static bool saturated(const meas_t *m) { return m->max >= 32767 || m->min <= -32768; }

// ---- Statistics ----
/** Statistics of a series of values, returned by stats(). */
typedef struct {
    /** Mean, standard deviation, peak-to-peak range and slope. The slope is per second. */
    double mean, sd, pp, slope;
} stats_t;

/**
 * @brief Compute the statistics of a series of values taken at equal time steps.
 *
 * The standard deviation is the sample standard deviation (n - 1), and the slope is that of the
 * least-squares line.
 *
 * @param x  Values.
 * @param n  Number of values (1 or more).
 * @param dt Time between two values [s].
 * @return Mean, standard deviation and peak-to-peak range in the unit of x, and the slope in that unit
 *         per second.
 */
static stats_t stats(const double *x, int n, double dt) {
    stats_t s = {0};
    double lo = x[0], hi = x[0], st = 0, stt = 0, sxt = 0;
    for (int i = 0; i < n; i++) {
        s.mean += x[i];
        if (x[i] < lo) lo = x[i];
        if (x[i] > hi) hi = x[i];
    }
    s.mean /= n;
    for (int i = 0; i < n; i++) {
        double t = i * dt;
        s.sd += (x[i] - s.mean) * (x[i] - s.mean);
        st += t;
        stt += t * t;
        sxt += t * x[i];
    }
    s.sd = n > 1 ? sqrt(s.sd / (n - 1)) : 0;
    s.pp = hi - lo;
    double den = n * stt - st * st;
    s.slope = den > 0 ? (n * sxt - st * s.mean * n) / den : 0;
    return s;
}

// ---- Thermistor ----
/**
 * @brief Compute the thermistor resistance from the divider voltages: R6 * V_TH / (V_EXC - V_TH).
 *
 * @param vth  Thermistor voltage V_TH [V].
 * @param vexc Excitation voltage V_EXC (3V3A) [V].
 * @return Thermistor resistance [Ω].
 */
static double th_resistance(double vth, double vexc) { return R6_OHM * vth / (vexc - vth); }

/**
 * @brief Convert the thermistor resistance to a temperature (B-constant equation).
 *
 * 1/T = 1/298.15 + ln(r / R25) / B, with T in kelvin. R25 and B are the placeholders R25_OHM and B_K, so
 * the temperature is not calibrated.
 *
 * @param r Thermistor resistance [Ω].
 * @return Temperature [°C].
 */
static double th_temp(double r) {
    return 1.0 / (1.0 / 298.15 + log(r / R25_OHM) / B_K) - 273.15;
}

// ---- State of the test ----
/** ADC1 (have_ph) and ADC2 (have_t) can be used: found, with registers that read back, in step [2]. */
static bool have_ph, have_t;
static double v_exc; ///< 3V3A [V], measured in step [4] (NAN when not known).

// ---- [1] I2C lines ----

/**
 * @brief Find out whether a line has an external pull-up.
 *
 * The pin is driven low for a moment (20 µs) and released. With an external pull-up the line is high again
 * 20 µs later. If it is not, the internal pull-up is turned on and the line is read again after 500 µs.
 * The internal pull-down is not used, because on early revisions of the RP2350 the pull-down sometimes
 * does not work. The pin is left as an input with the internal pull-up on.
 *
 * @param pin GPIO number.
 * @return 0 = stays low (shorted to GND, for example), 1 = no external pull-up, 2 = pulled up.
 */
static int pin_pullup_state(uint pin) {
    gpio_init(pin);
    gpio_disable_pulls(pin);
    gpio_put(pin, 0);
    gpio_set_dir(pin, GPIO_OUT); // drive low for a moment, release, and see whether it goes high at once
    sleep_us(20);
    gpio_set_dir(pin, GPIO_IN);
    sleep_us(20);
    int fast = gpio_get(pin);
    gpio_pull_up(pin);
    sleep_us(500);
    int up = gpio_get(pin);
    return fast ? 2 : (up ? 1 : 0);
}

/**
 * @brief Check that a line is pulled up, and report PASS or FAIL.
 *
 * @param pin       GPIO number.
 * @param item      Name of the item for the report.
 * @param no_pullup Hint printed when the line has no pull-up.
 * @return true if the line is pulled up.
 */
static bool check_pin(uint pin, const char *item, const char *no_pullup) {
    int s = pin_pullup_state(pin);
    if (s == 2) {
        report(PASS, item, "pulled up");
        return true;
    }
    if (s == 1) {
        report(FAIL, item, "no pull-up");
        hint("%s", no_pullup);
    } else {
        report(FAIL, item, "stays low");
        hint("the line is shorted to GND (solder bridge?), or a board holds it low");
    }
    return false;
}

/**
 * @brief Free the I2C bus when an ADS1115 holds SDA low.
 *
 * An ADS1115 that stopped in the middle of a read keeps SDA low. Up to 9 clock pulses on SCL make it
 * let go of the line (the pulses stop as soon as SDA is high). Then a STOP condition is sent.
 * The two pins are driven as plain GPIOs here: low as an output, high by releasing the line to the pull-up.
 */
static void i2c_bus_recover(void) {
    gpio_init(PIN_SDA);
    gpio_init(PIN_SCL);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
    gpio_put(PIN_SCL, 0);
    for (int i = 0; i < 9 && !gpio_get(PIN_SDA); i++) {
        gpio_set_dir(PIN_SCL, GPIO_OUT); // low
        sleep_us(5);
        gpio_set_dir(PIN_SCL, GPIO_IN); // release (high through the pull-up)
        sleep_us(5);
    }
    gpio_put(PIN_SDA, 0); // STOP (SDA goes from low to high while SCL is high)
    gpio_set_dir(PIN_SDA, GPIO_OUT);
    sleep_us(5);
    gpio_set_dir(PIN_SDA, GPIO_IN);
    sleep_us(5);
}

/**
 * @brief Step [1]: check that SDA and SCL are pulled up and not held low.
 *
 * The bus is freed first (i2c_bus_recover()). A missing pull-up means that the ADS1115 boards have no
 * power or that the wire is open. At the end the two pins are given to the I2C block.
 */
static void test_i2c_lines(void) {
    printf("\n[1] I2C lines\n");
    i2c_bus_recover();
    const char *msg = "the ADS1115 boards are not powered (VIN, GND) or this wire is open";
    check_pin(PIN_SDA, "SDA (GP4)", msg);
    check_pin(PIN_SCL, "SCL (GP5)", msg);
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
}

// ---- [2] ADS1115 ----
/**
 * @brief Write and read back the registers of one ADS1115, and report PASS or FAIL.
 *
 * Five patterns are written to Lo_thresh and read back. Then the ADC is put back into its power-on
 * state (adc_idle()) and the config register is compared with CFG_IDLE; bit 15 (OS) is not compared.
 *
 * @param addr I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param item Name of the item for the report.
 * @return true if every value read back as written.
 */
static bool reg_test(uint8_t addr, const char *item) {
    static const uint16_t pat[] = {0x5AA5, 0xA55A, 0x0000, 0xFFFF, 0x8000};
    for (unsigned i = 0; i < sizeof pat / sizeof pat[0]; i++) {
        uint16_t back = 0;
        if (!wr16(addr, REG_LO, pat[i]) || !rd16(addr, REG_LO, &back) || back != pat[i]) {
            report(FAIL, item, "register read-back error (wrote 0x%04X, read 0x%04X)", pat[i], back);
            hint("two boards on the same address, or a bad SDA/SCL contact");
            adc_idle(addr);
            return false;
        }
    }
    adc_idle(addr);
    uint16_t cfg = 0;
    if (!rd16(addr, REG_CFG, &cfg) || (cfg & 0x7FFF) != CFG_IDLE) {
        report(FAIL, item, "config register read 0x%04X (expected 0x%04X)", cfg, CFG_IDLE | CFG_OS);
        return false;
    }
    report(PASS, item, "found, registers OK");
    return true;
}

/**
 * @brief Step [2]: look for the devices on the I2C bus and test the two ADS1115s.
 *
 * Addresses 0x08 to 0x77 are tried with a 1-byte read, and the addresses that answer are listed.
 * ADC1 must answer at 0x48 and ADC2 at 0x49; each is then tested with reg_test(). The results are kept
 * in have_ph and have_t. A board found at 0x4A or 0x4B has its ADDR pin wired to SDA or SCL.
 */
static void test_adcs(void) {
    printf("\n[2] ADS1115 (I2C0, 400 kHz)\n");
    char list[160] = "";
    bool found[0x80] = {false};
    int n = 0;
    for (int a = 0x08; a < 0x78; a++) {
        uint8_t b;
        if (i2c_read_timeout_us(i2c0, (uint8_t)a, &b, 1, false, 2000) < 0) continue;
        found[a] = true;
        n++;
        size_t l = strlen(list);
        snprintf(list + l, sizeof list - l, " 0x%02X", a);
    }
    if (n) report(INFO, "I2C scan", "answers from%s", list);
    else {
        report(FAIL, "I2C scan", "no device answers");
        hint("check VIN and GND of both boards, and that SDA and SCL are not swapped");
    }
    if (found[0x4A]) hint("0x4A = a board with ADDR wired to SDA");
    if (found[0x4B]) hint("0x4B = a board with ADDR wired to SCL");

    have_ph = found[ADDR_PH] && reg_test(ADDR_PH, "ADC1 (0x48, pH)");
    if (!found[ADDR_PH]) {
        report(FAIL, "ADC1 (0x48, pH)", "not found");
        hint("ADC1 ADDR must be open or GND");
    }
    have_t = found[ADDR_T] && reg_test(ADDR_T, "ADC2 (0x49, temp)");
    if (!found[ADDR_T]) {
        report(FAIL, "ADC2 (0x49, temp)", "not found");
        hint("ADC2 ADDR must be wired to 3V3A (if it is open, both boards answer at 0x48)");
    }
}

// ---- [3] ALRT (RDY) ----
/** Number of falling edges seen on GP6 (edges6) and on GP7 (edges7), counted by gpio_cb(). */
static volatile uint32_t edges6, edges7;

/**
 * @brief GPIO interrupt handler: count the falling edges of the two ALRT lines.
 *
 * @param gpio   Pin that caused the interrupt (PIN_RDY1 or PIN_RDY2).
 * @param events Kind of event (not used).
 */
static void gpio_cb(uint gpio, uint32_t events) {
    (void)events;
    if (gpio == PIN_RDY1) edges6++;
    else if (gpio == PIN_RDY2) edges7++;
}

/**
 * @brief Run one ADC in continuous conversion and check that its RDY pulses arrive on its own pin.
 *
 * The ADC is set up as in ph_logger, the falling edges on GP6 and GP7 are counted for 500 ms, and the ADC
 * is put back into its power-on state. PASS needs 774 to 946 conversions/s (860 ±10 %) on the ADC's own
 * pin and fewer than 10 per second on the other pin. The other cases are told apart: the two ALRT wires
 * swapped, the two lines shorted together, or no RDY at all (open wire).
 *
 * @param addr    I2C address of the ADC (ADDR_PH or ADDR_T).
 * @param run_cfg Config word for continuous conversion (CFG_RUN_PH or CFG_RUN_TH).
 * @param item    Name of the item for the report.
 * @param own_pin Pin on which the RDY of this ADC must arrive (PIN_RDY1 or PIN_RDY2).
 */
static void rdy_rate(uint8_t addr, uint16_t run_cfg, const char *item, uint own_pin) {
    wr16(addr, REG_LO, 0x0000); // make ALRT the "conversion ready" signal (same as ph_logger)
    wr16(addr, REG_HI, 0x8000);
    wr16(addr, REG_CFG, run_cfg);
    sleep_ms(20);
    edges6 = edges7 = 0;
    sleep_ms(500);
    uint32_t r6 = edges6 * 2, r7 = edges7 * 2; // per second
    adc_idle(addr);
    sleep_ms(5);

    uint32_t own = own_pin == PIN_RDY1 ? r6 : r7, other = own_pin == PIN_RDY1 ? r7 : r6;
    uint other_pin = own_pin == PIN_RDY1 ? PIN_RDY2 : PIN_RDY1;
    if (own >= 774 && own <= 946 && other < 10) {
        report(PASS, item, "%lu conversions/s on GP%u (860 +/-10 %%)", (unsigned long)own, own_pin);
    } else if (own < 10 && other >= 700) {
        report(FAIL, item, "RDY arrives on GP%u instead of GP%u", other_pin, own_pin);
        hint("the two ALRT wires are swapped");
    } else if (own >= 700 && other >= 700) {
        report(FAIL, item, "RDY seen on both GP6 and GP7");
        hint("the two ALRT lines are shorted together");
    } else if (own < 10) {
        report(FAIL, item, "no RDY on GP%u", own_pin);
        hint("check the wire ALRT -> GP%u", own_pin);
    } else {
        report(WARN, item, "%lu/s on GP%u, %lu/s on GP%u (expected 774-946 and 0)",
               (unsigned long)own, own_pin, (unsigned long)other, other_pin);
    }
}

/**
 * @brief Step [3]: check the pull-ups of the two ALRT lines and the RDY rate of each ADC.
 *
 * The RDY check of an ADC that cannot be used (not found, or failed, in step [2]) is reported as SKIP.
 */
static void test_alrt(void) {
    printf("\n[3] ALRT (conversion ready)\n");
    const char *msg = "this ALRT wire is open (the pull-up is on the Adafruit board)";
    check_pin(PIN_RDY1, "ALRT1 line (GP6)", msg);
    check_pin(PIN_RDY2, "ALRT2 line (GP7)", msg);
    if (have_ph) rdy_rate(ADDR_PH, CFG_RUN_PH, "ADC1 RDY -> GP6", PIN_RDY1);
    else report(SKIP, "ADC1 RDY -> GP6", "ADC1 not available");
    if (have_t) rdy_rate(ADDR_T, CFG_RUN_TH, "ADC2 RDY -> GP7", PIN_RDY2);
    else report(SKIP, "ADC2 RDY -> GP7", "ADC2 not available");
}

// ---- [4] Voltages ----
/**
 * @brief Step [4]: measure the voltages of the board.
 *
 * - 3V3A (ADC2 AIN1): PASS for 3.15 to 3.35 V, WARN for 3.0 to 3.45 V, otherwise FAIL. The value is kept
 *   in v_exc.
 * - VMID (ADC1 AIN1): PASS within ±2.5 % of 3V3A x 10/32, WARN within ±5 %, otherwise FAIL. When 3V3A is
 *   not known: PASS for 0.98 to 1.07 V, otherwise FAIL.
 * - Output of U1 (ADC1 AIN0): for information only.
 * - ADC1 AIN2 and AIN3, which are wired to GND: PASS within ±2 mV, otherwise WARN.
 *
 * Each voltage is the mean of 200 ms (100 ms for AIN2 and AIN3).
 */
static void test_voltages(void) {
    printf("\n[4] Voltages (mean of 200 ms)\n");
    v_exc = NAN;
    if (have_t) {
        meas_t m = measure(ADDR_T, MUX_SE(1), PGA_4V, 200000);
        if (!m.ok) report(FAIL, "3V3A (ADC2 AIN1)", "I2C error");
        else {
            v_exc = m.v;
            if (m.v >= 3.15 && m.v <= 3.35) report(PASS, "3V3A (ADC2 AIN1)", "%.4f V", m.v);
            else if (m.v >= 3.0 && m.v <= 3.45) report(WARN, "3V3A (ADC2 AIN1)", "%.4f V (expected 3.15-3.35)", m.v);
            else {
                report(FAIL, "3V3A (ADC2 AIN1)", "%.4f V (expected 3.15-3.35)", m.v);
                hint("check R7 (10 ohm, Pico pin 36 -> 3V3A) and the wire 3V3A -> ADC2 AIN1");
            }
        }
    } else {
        report(SKIP, "3V3A (ADC2 AIN1)", "ADC2 not available");
    }

    if (!have_ph) {
        report(SKIP, "VMID, U1 OUT", "ADC1 not available");
        return;
    }
    meas_t vm = measure(ADDR_PH, MUX_SE(1), PGA_4V, 200000);
    if (!vm.ok) report(FAIL, "VMID (ADC1 AIN1)", "I2C error");
    else if (!isnan(v_exc)) {
        double expect = v_exc * VDIV_RATIO, dev = (vm.v / expect - 1.0) * 100.0;
        int r = fabs(dev) <= 2.5 ? PASS : fabs(dev) <= 5.0 ? WARN : FAIL;
        report(r, "VMID (ADC1 AIN1)", "%.4f V (expected %.4f V = 3V3A x 10/32, %+.1f %%)", vm.v,
               expect, dev);
        if (r == FAIL) hint("check R3 22k, R4 10k, U2 (MCP6002) power and pins 1-2-3, R5, R2");
    } else {
        int r = (vm.v >= 0.98 && vm.v <= 1.07) ? PASS : FAIL;
        report(r, "VMID (ADC1 AIN1)", "%.4f V (expected 0.98-1.07)", vm.v);
    }

    meas_t uo = measure(ADDR_PH, MUX_SE(0), PGA_4V, 200000);
    if (uo.ok) report(INFO, "U1 OUT (ADC1 AIN0)", "%.4f V (with J1 open this can be anything)", uo.v);
    else report(FAIL, "U1 OUT (ADC1 AIN0)", "I2C error");

    for (int ch = 2; ch <= 3; ch++) {
        char item[24];
        snprintf(item, sizeof item, "ADC1 AIN%d = GND", ch);
        meas_t g = measure(ADDR_PH, MUX_SE(ch), PGA_256M, 100000);
        if (!g.ok) report(FAIL, item, "I2C error");
        else if (fabs(g.v) < 0.002) report(PASS, item, "%.2f mV", g.v * 1000.0);
        else {
            report(WARN, item, "%.2f mV%s", g.v * 1000.0, saturated(&g) ? " (over range)" : "");
            hint("AIN%d should be wired to GND (unused input)", ch);
        }
    }
}

// ---- [5] Thermistor ----
/**
 * @brief Step [5]: measure the thermistor voltage V_TH (ADC2 AIN0), mean of 200 ms.
 *
 * - Above 95 % of 3V3A: the thermistor is open. This is reported as INFO, because it is normal when no
 *   electrode is plugged in.
 * - Below 0.02 V: WARN (the thermistor line is shorted to GND, or R6 is open).
 * - Otherwise the resistance and the uncalibrated temperature are printed: INFO when the resistance is
 *   between 3 kΩ and 500 kΩ, WARN when it is not.
 */
static void test_thermistor(void) {
    printf("\n[5] Thermistor (J2)\n");
    if (!have_t || isnan(v_exc)) {
        report(SKIP, "thermistor", "ADC2 or 3V3A not available");
        return;
    }
    meas_t m = measure(ADDR_T, MUX_SE(0), PGA_4V, 200000);
    if (!m.ok) {
        report(FAIL, "V_TH (ADC2 AIN0)", "I2C error");
        return;
    }
    if (m.v > 0.95 * v_exc) {
        report(INFO, "V_TH (ADC2 AIN0)", "%.4f V = open (OK if no electrode is plugged in)", m.v);
    } else if (m.v < 0.02) {
        report(WARN, "V_TH (ADC2 AIN0)", "%.4f V", m.v);
        hint("TH is at 0 V: the thermistor line is shorted to GND, or R6 is open");
    } else {
        double r = th_resistance(m.v, v_exc);
        int res = (r > 3000 && r < 500000) ? INFO : WARN;
        report(res, "V_TH (ADC2 AIN0)", "%.4f V, R = %.0f ohm, about %.1f C (uncalibrated)", m.v, r,
               th_temp(r));
    }
}

// ---- [6] to [8] Interactive tests ----
#define MAX_BLOCKS 200           ///< Largest number of 100 ms means in one series (200 = 20 s).
static double blk[MAX_BLOCKS];   ///< The 100 ms means of the last series [mV].
static bool blk_sat[MAX_BLOCKS]; ///< true where the mean in blk holds a conversion at the end of the range.

/**
 * @brief Take n means of 100 ms each from ADC1, one after another, into blk [mV] and blk_sat.
 *
 * @param mux         Input selection: MUX_01 or MUX_SE(n).
 * @param pga         Range: PGA_4V, PGA_2V, PGA_1V or PGA_256M.
 * @param n           Number of means (MAX_BLOCKS at most).
 * @param print_every If above 0, the progress is printed: one reading every print_every means.
 * @return true on success; false on an I2C error.
 */
static bool series(int mux, int pga, int n, int print_every) {
    for (int i = 0; i < n; i++) {
        meas_t m = measure(ADDR_PH, mux, pga, 100000);
        if (!m.ok) return false;
        blk[i] = m.v * 1000.0;
        blk_sat[i] = saturated(&m);
        if (print_every && (i + 1) % print_every == 0)
            printf("    %5.1f s   E = %9.3f mV%s\n", (i + 1) * 0.1, blk[i],
                   blk_sat[i] ? "  (over range)" : "");
        led_tick();
    }
    return true;
}

/**
 * @brief Step [6]: zero and noise with J1 shorted (centre pin to its own outer shell).
 *
 * AIN0-AIN1 is measured for 3 s on the ±1.024 V range (30 means of 100 ms).
 *
 * - Zero (mean): PASS within ±0.5 mV, WARN within ±2 mV, otherwise FAIL. A reading at the end of the range
 *   is a FAIL (U1 does not follow its input).
 * - Noise (standard deviation of the 100 ms means): PASS up to 20 µV rms, otherwise WARN.
 */
static void test_short(void) {
    if (!have_ph) {
        report(SKIP, "J1 short", "ADC1 not available");
        return;
    }
    if (!ask("[6] J1 short: zero and noise",
             "  Unplug the electrode. Short J1: connect its centre pin to its outer shell\n"
             "  (BNC shorting cap, or a short wire). Measures for 3 s."))
        return;
    sleep_ms(500);
    if (!series(MUX_01, PGA_1V, 30, 0)) {
        report(FAIL, "J1 short", "I2C error");
        return;
    }
    for (int i = 0; i < 30; i++)
        if (blk_sat[i]) {
            report(FAIL, "J1 short: zero", "reading is at the end of the +/-1.024 V range");
            hint("U1 does not follow its input: check U1 power (pin 6 = 3V3A, pin 3 = GND),");
            hint("pin 4 -> pins 8, 2, 7, the air wire J1 centre -> U1 pin 1, and the short itself");
            return;
        }
    stats_t s = stats(blk, 30, 0.1);
    int r = fabs(s.mean) <= 0.5 ? PASS : fabs(s.mean) <= 2.0 ? WARN : FAIL;
    report(r, "J1 short: zero", "E = %+.4f mV (limit +/-0.5 mV)", s.mean);
    double sd_uv = s.sd * 1000.0;
    r = sd_uv <= 20.0 ? PASS : WARN;
    report(r, "J1 short: noise", "%.1f uV rms, %.1f uV p-p of 100 ms means (= %.4f pH rms)", sd_uv,
           s.pp * 1000.0, s.sd / 59.16);
    if (r == WARN) hint("expected under 20 uV: close the case, keep the USB cable away from J1");
}

/**
 * @brief Step [7]: drift with J1 open (input leakage).
 *
 * After 2 s for the input to settle, AIN0-AIN1 is measured for 20 s on the ±2.048 V range (200 means of
 * 100 ms). A line is fitted to the readings before the first one that is over range.
 *
 * - Slope: PASS up to 10 mV/s, WARN up to 50 mV/s, otherwise FAIL.
 * - Over range within 1 s: FAIL.
 *
 * The slope is also printed as a leakage current, I = C x dV/dt with C = C_IN_PF.
 */
static void test_leak(void) {
    if (!have_ph) {
        report(SKIP, "J1 open", "ADC1 not available");
        return;
    }
    if (!ask("[7] J1 open: input leakage",
             "  Remove the short and leave J1 open (nothing plugged in).\n"
             "  Close the case lid if you can, then keep your hands away. Measures for 20 s."))
        return;
    printf("    waiting 2 s for the input to settle...\n");
    sleep_ms(2000);
    const int n = 200;
    if (!series(MUX_01, PGA_2V, n, 10)) {
        report(FAIL, "J1 open: drift", "I2C error");
        return;
    }
    int k = 0;
    while (k < n && !blk_sat[k]) k++;
    if (k < 10) {
        report(FAIL, "J1 open: drift", "over range within %.1f s", k * 0.1);
        hint("large leakage: clean flux around J1 and U1 pin 1 with IPA and dry well");
        return;
    }
    stats_t s = stats(blk, k, 0.1);
    double rate = fabs(s.slope); // mV/s
    int r = rate <= 10.0 ? PASS : rate <= 50.0 ? WARN : FAIL;
    report(r, "J1 open: drift", "%+.2f mV/s over %.1f s (limit 10 mV/s) = about %.3f pA", s.slope,
           k * 0.1, rate * 1e-3 * C_IN_PF);
    if (k < n) hint("the reading went over range after %.1f s", k * 0.1);
    if (r != PASS) hint("clean flux around J1 and U1 pin 1 with IPA, dry well, do not touch");
}

/**
 * @brief Step [8]: electrode voltage in a buffer of known pH (checks the signal path; optional).
 *
 * The user types the pH of the buffer (0 to 14); Enter alone skips the step. Then, 10 times (10 s in all),
 * the electrode voltage is averaged over 800 ms (AIN0-AIN1, ±1.024 V range) and the thermistor voltage
 * over 200 ms.
 *
 * - The mean voltage is compared with the theory, (7 - pH) x 59.16 mV x T / 298.15 K: PASS within ±40 mV,
 *   otherwise WARN. T is the mean uncalibrated temperature, or 25 °C when there is no temperature.
 * - FAIL when a reading is over range, or when the voltage does not move from 0 (mean under 2 mV and
 *   peak-to-peak under 0.5 mV) in a buffer that is 1 pH or more away from pH 7.
 * - The drift over the 10 s and the temperature are printed for information; an open thermistor is a WARN.
 */
static void test_electrode(void) {
    char buf[16];
    if (!have_ph) {
        report(SKIP, "electrode", "ADC1 not available");
        return;
    }
    printf("\n[8] Electrode: signal path (optional)\n"
           "  Plug in the electrode (BNC and 3.5 mm) and put it in a buffer, best pH 4.01.\n"
           "  Type the pH of the buffer and press Enter (just Enter = skip): ");
    read_line(buf, sizeof buf);
    char *end;
    double ph = strtod(buf, &end);
    if (end == buf || ph < 0.0 || ph > 14.0) {
        report(SKIP, "electrode", "skipped");
        return;
    }
    printf("    measuring for 10 s...\n");
    double e[10], t_sum = 0;
    int t_n = 0;
    bool sat_any = false, th_open = false;
    for (int i = 0; i < 10; i++) {
        meas_t m = measure(ADDR_PH, MUX_01, PGA_1V, 800000);
        if (!m.ok) {
            report(FAIL, "electrode", "I2C error");
            return;
        }
        e[i] = m.v * 1000.0;
        sat_any |= saturated(&m);
        double t = NAN;
        if (have_t && !isnan(v_exc)) {
            meas_t th = measure(ADDR_T, MUX_SE(0), PGA_4V, 200000);
            if (th.ok && th.v > 0.02 && th.v < 0.95 * v_exc) {
                t = th_temp(th_resistance(th.v, v_exc));
                t_sum += t;
                t_n++;
            } else if (th.ok && th.v >= 0.95 * v_exc) {
                th_open = true;
            }
        }
        printf("    %2d s   E = %9.3f mV   T = %6.2f C\n", i + 1, e[i], t);
    }
    stats_t s = stats(e, 10, 1.0);
    double tc = t_n ? t_sum / t_n : 25.0;
    double expect = (7.0 - ph) * 59.16 * (tc + 273.15) / 298.15;
    if (sat_any) {
        report(FAIL, "electrode: E", "over range (beyond +/-1.024 V)");
        hint("check the electrode plug and the air wire J1 centre -> U1 pin 1");
    } else if (fabs(ph - 7.0) >= 1.0 && fabs(s.mean) < 2.0 && s.pp < 0.5) {
        report(FAIL, "electrode: E", "%+.2f mV: does not move from 0", s.mean);
        hint("U1 pin 1 is not connected to J1 centre, or AIN0 and AIN1 are bridged");
    } else {
        int r = fabs(s.mean - expect) <= 40.0 ? PASS : WARN;
        report(r, "electrode: E", "%+.2f mV (theory for pH %.2f: %+.1f mV, allow +/-40)", s.mean, ph,
               expect);
        if (r == WARN) hint("electrode, buffer or wiring?");
    }
    report(INFO, "electrode: drift", "%+.3f mV/s over 10 s (a new buffer may need minutes)",
           s.slope);
    if (th_open) {
        report(WARN, "electrode: temp", "thermistor open");
        hint("is the 3.5 mm plug in J2?");
    } else if (t_n) {
        report(INFO, "electrode: temp", "about %.1f C (uncalibrated: R25 = 44k, B = 3950)", tc);
    }
}

// ---- The whole test ----
/**
 * @brief Run steps [1] to [8] in order, then print the summary.
 *
 * A failure does not stop the run: steps that need a part that failed are reported as SKIP.
 * The LED is on during the run. After it, the LED blinks fast if there was a FAIL and stays on if not.
 */
static void run_all(void) {
    memset(counts, 0, sizeof counts);
    n_issues = 0;
    have_ph = have_t = false;
    v_exc = NAN;
    led_mode = LED_ON;
    led_tick();

    test_i2c_lines();
    test_adcs();
    test_alrt();
    test_voltages();
    test_thermistor();
    test_short();
    test_leak();
    test_electrode();

    printf("\n==== Summary: %d PASS, %d INFO, %d WARN, %d FAIL, %d SKIP ====\n", counts[PASS],
           counts[INFO], counts[WARN], counts[FAIL], counts[SKIP]);
    for (int i = 0; i < n_issues; i++) printf("  %s\n", issues[i]);
    if (counts[FAIL]) printf("Fix the FAIL items first.\n");
    else if (counts[WARN]) printf("No FAIL. Look at the WARN items before measuring.\n");
    else printf("All checks passed. Next: copy build/ph_logger.uf2 to the Pico 2.\n");
    led_mode = counts[FAIL] ? LED_FAST : LED_ON;
}

/**
 * @brief Program entry: set up the hardware, then run the test each time Enter is pressed, for ever.
 *
 * Setup: the regulator in PWM mode, the LED, USB serial, I2C0 at 400 kHz, and the ALRT inputs GP6 and GP7
 * with pull-ups and falling-edge interrupts. The program waits until the USB serial port is open (the LED
 * blinks slowly until the first run starts), prints the title, waits for Enter and calls run_all().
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
    i2c_init(i2c0, 400 * 1000);

    gpio_init(PIN_RDY1);
    gpio_init(PIN_RDY2);
    gpio_pull_up(PIN_RDY1);
    gpio_pull_up(PIN_RDY2);
    gpio_set_irq_enabled_with_callback(PIN_RDY1, GPIO_IRQ_EDGE_FALL, true, gpio_cb);
    gpio_set_irq_enabled(PIN_RDY2, GPIO_IRQ_EDGE_FALL, true);

    char buf[8];
    bool first = true;
    for (;;) {
        while (!stdio_usb_connected()) {
            led_tick();
            sleep_ms(10);
        }
        if (first) sleep_ms(300);
        printf("\n==== 9618S direct logger: hardware test %s ====\n", TEST_VERSION);
        printf("Writes nothing to flash (the ph_logger calibration is kept).\n");
        printf("Press Enter to %s: ", first ? "start" : "run the test again");
        first = false;
        read_line(buf, sizeof buf);
        run_all();
    }
}
