# 9618S-10D pH electrode read directly by a Pico 2 (LMP7721 + ADS1115)

This circuit reads a HORIBA 9618S-10D (a micro electrode with a glass electrode, a reference electrode and a thermistor in one probe) directly and logs it on a PC **every 0.1 s**. This document gives the specifications, the parts, the wiring and the points to watch. It assumes that you can read a schematic, solder and use a multimeter.

## Files

| File | Content |
|---|---|
| `schematic.svg` | Schematic, from the electrode to the PC |
| [`kicad/ph-tracy_rp2350.kicad_pro`](kicad/ph-tracy_rp2350.kicad_pro), [`kicad/ph-tracy_rp2350.kicad_sch`](kicad/ph-tracy_rp2350.kicad_sch) | The same schematic as a KiCad 10 project. Open the `.kicad_pro` file in KiCad |
| `parts_list_one_unit.pdf` | Parts for one unit with prices (one A4 landscape page) |
| `assembly_guide.md`, `layout_1_component_side.svg`, `layout_2_back_bare_wires.svg`, `layout_3_back_insulated_wires.svg` | Placement and wiring of the parts on the 5×7 cm board (with hole names) |
| `case_drilling.md`, `case_drilling_template_1590B.svg` | Holes in the case (the drawing is a full-size A4 template) |
| `ph-tracy.jpg` | Photo of a finished unit in its case, with the lid off |
| `design_notes.md` | This file |

![Schematic](schematic.svg)

## Specifications

| Item | Value |
|---|---|
| Electrode | HORIBA 9618S-10D: BNC plug (centre = glass electrode, outer = reference electrode) and 3.5 mm plug (thermistor) |
| Output | One line every 0.1 s over USB serial: electrode voltage [mV] and temperature [°C]. pH is calculated on the PC |
| Input buffer (U1) | LMP7721 voltage follower with a guard. Input current typically ±3 fA (±20 fA maximum at 25 °C) |
| Electrode voltage | 0 mV at pH 7; at most about ±0.46 V over pH 0–14 and 0–60 °C. The input of U1 is then at about 0.54–1.52 V |
| VMID (reference electrode) | About 1.03 V = 3V3A × 10/32, from U2 (MCP6002 follower) |
| ADC1 (pH) | ADS1115 at 0x48, AIN0−AIN1, ±1.024 V, one step 31.25 µV (about 0.0005 pH), 860 SPS |
| ADC2 (temperature) | ADS1115 at 0x49, AIN0, ±4.096 V, one step 125 µV (about 0.004 °C near 25 °C), 860 SPS. AIN1 measures the excitation voltage every 10 s |
| Averaging | 100 ms windows timed by the Pico 2 clock (6 cycles of 60 Hz, 5 cycles of 50 Hz), about 86 conversions per window |
| Thermistor | About 44 kΩ (measured), excited all the time from 3V3A through R6 = 100 kΩ. Self-heating about 0.02 mW |
| Supply | USB, through the USB isolator. 3V3A (about 3.2–3.3 V) is the 3V3(OUT) of the Pico 2 filtered by R7 (10 Ω) and C2 |
| Pico 2 pins | I2C0: GP4 = SDA, GP5 = SCL, 400 kHz. Conversion ready: GP6 (ADC1), GP7 (ADC2). GP23 high keeps the regulator in PWM mode |
| Case | Hammond 1590B (aluminium), connected to GND at one point |

## Block diagram

```
9618S-10D ─ BNC plug ─ J1 ─ U1 LMP7721 (buffer) ─ R1 ────────────┐
            (centre = glass, outer = reference)                  ├─ ADC1 ADS1115 (pH, 0x48) ────────────────────────────────────┐
          └ J1 outer = VMID (about 1.03 V, from U2 MCP6002) ─ R2 ┘   (AIN0−AIN1 differential)                                   ├─ I2C ─ Pico 2 ─ USB ─ isolator ─ PC
9618S-10D ─ 3.5 mm plug ─ J2 ─ thermistor ─ divider with R6 (excited continuously from 3V3A) ─ ADC2 ADS1115 (temperature, 0x49) ┘
```

## Parts

Prices and stock are those of December 2026; check them before ordering. Prices are in New Taiwan dollars (NT$). The US dollar (US$) columns are converted at US$1 = NT$33.06 (x-rates.com historical rates, 2026-12-07) and are a guide only.

| Ref. | Part | Maker and part number | Qty | Unit price (NT$) | Unit price (US$) | Subtotal (NT$) | Subtotal (US$) | Stock | Store page |
|---|---|---|---|---|---|---|---|---|---|
| U1 | Electrometer op amp (SOIC-8) | TI LMP7721MAX/NOPB | 1 | 309 | 9.35 | 309 | 9.35 | 3,883 | [search](https://www.digikey.tw/en/products/result?keywords=LMP7721MAX%2FNOPB) |
| U2 | Op amp (DIP-8, for VMID) | Microchip MCP6002-I/P | 1 | 16 | 0.48 | 16 | 0.48 | 11,337 | [product page](https://www.digikey.tw/en/products/detail/microchip-technology/MCP6002-I-P/500875) |
| — | SOIC-8 to DIP adapter board (pack of 6, for U1) | Adafruit 1212 | 1 | 100 | 3.02 | 100 | 3.02 | 6,377 | [product page](https://www.digikey.tw/en/products/detail/adafruit-industries-llc/1212/5022800) |
| ADC1, ADC2 | ADS1115 module (genuine TI chip; one for pH and one for temperature) | Adafruit 1085 | 2 | 545 | 16.49 | 1,090 | 32.97 | 4,396 | [product page](https://www.digikey.tw/en/products/detail/adafruit-industries-llc/1085/5761229) |
| MCU | Raspberry Pi Pico 2 H (with pin headers) | Raspberry Pi SC1632 | 1 | 219 | 6.62 | 219 | 6.62 | 4,465 | [product page](https://www.digikey.tw/en/products/detail/raspberry-pi/SC1632/26241102) |
| J1 | BNC jack (isolated, Teflon insulation, panel mount) | Amphenol RF 112431 | 1 | 207 | 6.26 | 207 | 6.26 | 1,946 | [product page](https://www.digikey.tw/en/products/detail/amphenol-rf/112431/1011725) |
| J2 | 3.5 mm jack (threaded; mounting hole 8–8.5 mm) | ICShop 3.5 mm headphone jack, through-hole, threaded (2043A) | 1 | 13 | 0.39 | 13 | 0.39 | not shown | [product page](https://www.icshop.com.tw/products/3680201005201) |
| R1, R2, R5 | Resistor 1 kΩ 1% metal film | Yageo MFR-25FBF52-1K | 3 | 3 | 0.09 | 9 | 0.27 | 16,027 | [product page](https://www.digikey.tw/en/products/detail/yageo/MFR-25FBF52-1K/13011) |
| R4 | Resistor 10 kΩ 1% metal film | Yageo MFR-25FBF52-10K | 1 | 3 | 0.09 | 3 | 0.09 | 7,987 | [product page](https://www.digikey.tw/en/products/detail/yageo/MFR-25FBF52-10K/13219) |
| R6 | Resistor 100 kΩ 1% 1/4 W (2–3 times the measured thermistor resistance of 44 kΩ) | ICShop 1/4 W 1% precision resistor, through-hole, 100K ohm (pack of 10, 3680102004709) | 1 | 8 | 0.24 | 8 | 0.24 | not shown | [product page](https://www.icshop.com.tw/products/3680102005485) |
| R3 | Resistor 22 kΩ 1% metal film | Yageo MFR-25FBF52-22K | 1 | 3 | 0.09 | 3 | 0.09 | 14,772 | [product page](https://www.digikey.tw/en/products/detail/yageo/MFR-25FBF52-22K/9138098) |
| R7 | Resistor 10 Ω 1% metal film | Yageo MFR-25FBF52-10R | 1 | 3 | 0.09 | 3 | 0.09 | 14,139 | [product page](https://www.digikey.tw/en/products/detail/yageo/MFR-25FBF52-10R/4191) |
| C3 | Film capacitor 0.1 µF | WIMA MKS2C031001A00KSSD | 1 | 22 | 0.67 | 22 | 0.67 | 4,079 | [product page](https://www.digikey.tw/en/products/detail/wima/MKS2C031001A00KSSD/19251365) |
| C1, C6, C7, C8 | Ceramic capacitor 0.1 µF X7R 50 V | TDK FG28X7R1H104KNT06 | 4 | 9 | 0.27 | 36 | 1.09 | 34,919 | [product page](https://www.digikey.tw/en/products/detail/tdk-corporation/FG28X7R1H104KNT06/5803202) |
| C2, C4, C5 | Electrolytic capacitor 10 µF 50 V | Panasonic ECA-1HM100 | 3 | 8 | 0.24 | 24 | 0.73 | 21,548 | [product page](https://www.digikey.tw/en/products/detail/panasonic-industry/ECA-1HM100/245037) |
| — | Aluminium case 112 × 60.5 × 31 mm | Hammond 1590B | 1 | 424 | 12.83 | 424 | 12.83 | 1,395 | [product page](https://www.digikey.tw/en/products/detail/hammond-manufacturing/1590B/131015) |
| — | Prototyping board 5×7 cm (glass epoxy, **double-sided**) | ICShop double-sided fibreglass prototyping board, 2.54 mm pitch (3680902000253) | 1 | 12 | 0.36 | 12 | 0.36 | not shown | [product page](https://www.icshop.com.tw/products/368090200044) |
| — | USB isolator (ADuM4160, supports Full Speed 12 Mbps) | Adafruit 2107 | 1 | 1,273 | 38.51 | 1,273 | 38.51 | 263 | [product page](https://www.digikey.tw/en/products/detail/adafruit-industries-llc/2107/6238004) |
| — | USB cable (USB-A to micro-B, 1 m): PC to isolator, and isolator to Pico 2 | ICShop Micro USB cable, 100 cm (368070100145) | 2 | 25 | 0.76 | 50 | 1.51 | 1,541 | [product page](https://www.icshop.com.tw/products/368070100145) |
| | **Total** | | | | | **3,821** | **115.58** | | |

- Of the total, NT$3,738 (US$113.07) is from Digi-Key and NT$83 (US$2.51) is from ICShop (J2, R6, the board and the two USB cables). Shipping is not included.
- The USB isolator (Adafruit 2107) is a required part (see "Grounding and isolation"). Each unit therefore needs two USB cables: PC to 2107, and 2107 to Pico 2.
- Also needed: solder, wire (see `assembly_guide.md`), isopropyl alcohol, and the M2 standoffs and screws that hold the board (listed in `parts_list_one_unit.pdf`).

## Wiring

| From | To | Parts on the way and notes |
|---|---|---|
| J1 centre (glass electrode) | U1 pin 1 (IN+) | **Air wire**. Pin 1 is not soldered to the adapter board: bend it up and leave it in the air |
| U1 pin 8 (IN−) | U1 pin 4 (OUT) | Direct (voltage follower) |
| U1 pins 2 and 7 (N/C) | U1 pin 4 (OUT) | Guard. The datasheet says to connect these pins to the guard |
| U1 pin 6 (V+) | 3V3A | C1 100 nF between pins 6 and 3, right next to the pins |
| U1 pin 3 (V−) | GND | |
| U1 pin 5 (N/C) | — | Leave unconnected |
| U1 pin 4 (OUT) | ADC1 AIN0 | R1 1 kΩ |
| 3V3A | VDIV | R3 22 kΩ |
| VDIV | GND | R4 10 kΩ in parallel with C4 10 µF (+ on the VDIV side) |
| VDIV | U2 pin 3 (+INA) | |
| U2 pin 2 (−INA) | U2 pin 1 (OUTA) | Direct |
| U2 pin 1 (OUTA) | VMID | R5 1 kΩ |
| VMID | GND | C5 10 µF (+ on the VMID side) |
| VMID | J1 outer (reference electrode) | Solder to the flat terminal at the back of J1. The outer shell of J1 is insulated from the case |
| VMID | ADC1 AIN1 | R2 1 kΩ |
| ADC1 AIN0 | ADC1 AIN1 | C3 100 nF film |
| ADC1 AIN2 and AIN3 | GND | Termination of the unused inputs |
| U2 pin 8 (VDD) | 3V3A | C6 100 nF between pins 8 and 4 |
| U2 pin 4 (VSS) | GND | |
| U2 pin 5 (+INB) | GND | Termination of the unused B half |
| U2 pin 6 (−INB) | U2 pin 7 (OUTB) | Same as above |
| 3V3A (EXC) | TH | R6 100 kΩ (2–3 times the measured thermistor resistance of 44 kΩ) |
| 3V3A (EXC, upper end of R6) | ADC2 AIN1 | For measuring the excitation voltage. C8 100 nF (AIN1–GND). Run it directly from the upper end of R6 |
| TH | J2 tip (thermistor) | |
| TH | ADC2 AIN0 | C7 100 nF (AIN0–GND) |
| J2 sleeve | GND | The thermistor has no polarity |
| Pico 2 pin 36 (3V3(OUT)) | 3V3A | R7 10 Ω |
| 3V3A | GND | C2 10 µF (+ on the 3V3A side) |
| VDD of ADC1 and ADC2 | 3V3A | |
| GND of ADC1 and ADC2 | Pico 2 pin 38 (GND) | |
| SCL of ADC1 and ADC2 | Pico 2 pin 7 (GP5) | Both ADCs are on the same I2C bus. The Adafruit 1085 has 10 kΩ pull-ups |
| SDA of ADC1 and ADC2 | Pico 2 pin 6 (GP4) | Same as above |
| ADC1 ADDR | GND | I2C address 0x48 |
| ADC2 ADDR | 3V3A | I2C address 0x49 |
| ADC1 ALRT | Pico 2 pin 9 (GP6) | Data-ready signal (RDY1). It is an open-drain output, so it needs a pull-up |
| ADC1 ALRT | 3V3A | R8 10 kΩ (pull-up). **Need not be fitted**: the same resistor is built into the Adafruit 1085 |
| ADC2 ALRT | Pico 2 pin 10 (GP7) | Data-ready signal (RDY2) |
| ADC2 ALRT | 3V3A | R9 10 kΩ (pull-up). **Need not be fitted** (same reason as R8) |
| Case | GND | At one point |
| Pico 2 USB | PC | Through the USB isolator (Adafruit 2107) |

## Points to watch in assembly

The glass electrode has a resistance of about 1 GΩ. A leakage of 1 pA shifts the reading by 1 mV (about 0.017 pH), so the accuracy depends on how the input node is built.

- **Air wire.** Pin 1 of U1 is not soldered to the adapter board. Join it to the centre pin of J1 in the air, with 1–2 cm of bare tinned-copper wire (0.3–0.5 mm in diameter).
- **Guard.** Pins 2, 7 and 8 of U1 go to pin 4 (output). Keep other wires away from the air wire.
- **Cleaning.** Wash the flux around J1 and U1 off with isopropyl alcohol, dry well, and do not touch the area afterwards.
- **J1 insulated from the case.** The outer shell of J1 is at VMID and the case is at GND. The Amphenol RF 112431 is an isolated jack and mounts directly in a 10 mm hole. Check after mounting that the shell does not conduct to the case.
- **Board.** Use a glass-epoxy board. Phenolic paper absorbs moisture, and the leakage current rises.
- **Case.** Connect the case to GND at one point. This reduces the noise picked up when a hand comes near.
- **Polarity.** C2, C4 and C5 are electrolytic: + on the 3V3A, VDIV and VMID sides.
- **R8 and R9** (ALRT pull-ups) are built into the Adafruit 1085 modules and are not fitted.

## Checks after assembly

Do checks 1–3 before connecting the electrode. The program ph_test does them by itself (see the README).

| No. | Check | How | Pass |
|---|---|---|---|
| 1 | Voltages | Multimeter | 3V3A about 3.2–3.3 V; VMID (outer shell of J1) about 1.0–1.05 V |
| 2 | Zero | Short the centre of J1 to its outer shell | AIN0−AIN1 of ADC1 within ±0.5 mV |
| 3 | Leakage | Remove the short, close the case, keep your hands away | The reading moves by 10 mV/s or less (about 0.15 pA at the input capacitance of about 15 pF). If it moves faster, suspect flux residue or dirt |
| 4 | Thermistor | Resistance at the 3.5 mm plug, with the electrode in water of a known temperature | About 44 kΩ at room temperature. If your electrode differs much, choose R6 as 2–3 times its value |
| 5 | Thermistor insulation | Electrode in a buffer; both terminals of the 3.5 mm plug against the outer shell of the BNC | No continuity. If they are connected, do not connect the J2 sleeve to GND |

## ADC settings and formulas

Both ADS1115s convert continuously and use ALRT as "conversion ready": Lo_thresh = 0x0000 and Hi_thresh = 0x8000. The Pico 2 reads each result on the falling edge of GP6 (ADC1) and GP7 (ADC2).

| ADC | Config register | Setting |
|---|---|---|
| ADC1 (0x48), pH | 0x06E0 | AIN0−AIN1, ±1.024 V, continuous, 860 SPS |
| ADC2 (0x49), temperature | 0x42E0 | AIN0 (thermistor voltage V_TH), ±4.096 V, continuous, 860 SPS |
| ADC2, every 10 s | 0x52E0 | AIN1 (excitation voltage V_EXC) for 16.7 ms, then back to 0x42E0. That line is flagged |

- The windows are timed by the Pico 2 clock, not by counting conversions. The oscillator of the ADS1115 can be off by about ±10 %, which would spoil the 60 Hz cancellation.
- Electrode voltage: E [mV] = mean reading × 1.024 ÷ 32768 × 1000
- Thermistor resistance: R_th = R6 × V_TH ÷ (V_EXC − V_TH). The ratio cancels an error in the supply voltage.
- Temperature (B-parameter equation): T [K] = 1 ÷ (1/298.15 + ln(R_th ÷ R25) ÷ B). R25 and B come from a calibration at two temperatures.
- Guide values for R25 = 44 kΩ, R6 = 100 kΩ and B ≈ 3,950 K: V_TH is about 1.97 V at 0 °C, 1.01 V at 25 °C and 0.33 V at 60 °C.
- The format of the line sent to the PC is in the README.

pH is calculated and calibrated by the PC program pH-Tracy, not by the Pico 2. With two buffers A and B measured at T_cal [°C]:

- Slope: k = (E_A − E_B) ÷ (pH_B − pH_A) [mV/pH]. The theoretical value at 25 °C is 59.16 mV/pH; an electrode is normal at 95–102 % of it.
- Converted to 25 °C: k25 = k × 298.15 ÷ (T_cal + 273.15)
- When measuring: pH = pH_B − (E − E_B) ÷ (k25 × (T + 273.15) ÷ 298.15)

## Electrode response

- HORIBA publishes no response time for the 9618S-10D. A typical glass electrode in a stirred solution makes about 90 % of a change in one to a few seconds, and settles to within ±0.01 pH in tens of seconds to several minutes.
- The glass membrane (about 1 GΩ) and the cable (about 100 pF) give an electrical time constant of about 0.1 s. A change faster than that is not the pH of the solution.

## Grounding and isolation

- **A USB isolator (Adafruit 2107) between the Pico 2 and the PC must be fitted.** In a test, the measured noise of the reading fell to half with the isolator. It can be used because the Pico 2 is a Full Speed (12 Mbps) device.
- Without the isolator, the GND of this circuit is connected to the GND of the PC, while the solution is held at VMID through the reference electrode. If other grounded equipment then touches the same solution (the electrode of another instrument, a stirrer with metal parts, a heater, a pump), a current flows through the reference electrode. The reading shifts or wanders, and the reference electrode can be damaged. The isolator breaks this path.
- Take special care when another instrument measures in the same beaker at the same time.

## Cautions in use

- **USB and the electrode can be plugged and unplugged in any order, with the power on or off.** With the power on, the input of U1 stays inside its range, and a short at J2 draws at most 33 µA through R6. With the power off, the glass membrane limits the input current to about 1 nA at most.
- If the logger will be without power for a long time, unplug the electrode.
- Touch the metal case before plugging in the electrode. The centre pin of J1 goes straight to the input of U1, which is rated for an electrostatic discharge of 2 kV (human-body model).
- Do not let the electrode dry out; keep it in its storage solution.

## References

- TI "LMP7721 datasheet" (SNOSAW6E): pinout (1 = IN+, 2 and 7 = N/C for the guard, 3 = V−, 4 = VOUT, 6 = V+, 8 = IN−), input current, input voltage range (−0.3 to 1.5 V at a 2.5 V supply, −0.3 to 4 V at 5 V), absolute maximum ratings.
- TI "ADS1115 datasheet": input ranges, and the MUX, PGA and DR settings.
- Raspberry Pi "Pico 2 datasheet": pin numbers, and GP23 (power-save mode of the regulator).
