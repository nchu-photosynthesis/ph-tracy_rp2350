# pH-Tracy_rp2350

[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.25866775.svg)](https://doi.org/10.5281/zenodo.25866775)

Firmware and hardware design of the 9618S-10D pH electrode direct logger (Raspberry Pi Pico 2).

![The logger in its case, with the lid off](hardware/ph-tracy.jpg)

This repository is the device side of the pH-Tracy logger. A HORIBA 9618S-10D micro pH electrode (glass electrode, reference electrode and thermistor in one probe) is read directly. The circuit is an LMP7721 buffer, two ADS1115 ADCs and a Raspberry Pi Pico 2 (RP2350). The Pico 2 sends **one line every 0.1 s** to the PC over USB serial: the electrode voltage and the temperature. The firmware is written in C on the Raspberry Pi Pico SDK.

The repository holds two programs and the hardware design:

- **ph_logger** (`main.c`) sends the electrode voltage and the temperature. It does not compute pH: the PC program pH-Tracy converts the voltage to pH and does the pH calibration.
- **ph_test** (`ph_test.c`) checks the wiring and assembly of a newly built board.
- **[`hardware/`](hardware/)** holds the schematic, the parts list with prices, the board layout, the assembly guide and the case drilling template. See [Hardware design](#hardware-design) for what each file is.

Version 1.00. The [version history](https://github.com/nchu-photosynthesis/ph-tracy_rp2350/wiki/Version-history) in the wiki lists the versions and has the UF2 files of each one, ready to flash. The documentation is published at <https://ph-tracy-rp2350.readthedocs.io/>.

![Schematic, from the electrode to the PC](hardware/schematic.svg)

## Related repository

[**pH-Tracy**](https://github.com/nchu-photosynthesis/ph-tracy) is the PC program for this logger (Windows, Linux and macOS). It records the output of ph_logger, converts the voltage to pH, shows live graphs and does the pH calibration.

## Requirements

| To | You need |
|---|---|
| Build the hardware | The parts in [`hardware/parts_list_one_unit.pdf`](hardware/parts_list_one_unit.pdf): about NT$3,733 (US$113) per unit, with the USB isolator and without the electrode, shipping and tax. A soldering iron and a multimeter. The steps are in [`hardware/assembly_guide.md`](hardware/assembly_guide.md) |
| Build the firmware | The Raspberry Pi Pico SDK 2.x with its ARM GCC toolchain, CMake 3.13 or later and Ninja, on Windows, Linux or macOS. The Raspberry Pi Pico extension for VS Code installs all of them (see [Building the firmware](#building-the-firmware)) |
| Flash the firmware | A USB cable that carries data (USB-A to micro-B). No programmer is needed |
| Use the logger | The USB isolator (Adafruit 2107) and two USB cables between the Pico 2 and the PC. pH-Tracy on the PC, or any serial terminal |

## Files

| File | Content |
|---|---|
| `main.c` | ph_logger, the recording program |
| `ph_test.c` | ph_test, the hardware check program |
| `CMakeLists.txt` | Build settings for both programs (opens as is in the Raspberry Pi Pico extension for VS Code) |
| `pico_sdk_import.cmake` | Loads the Pico SDK (copied from the SDK) |
| `CITATION.cff` | Citation data: title, authors and DOI (see [Citation](#citation)) |
| `serial_term.ps1` | A minimal serial terminal for Windows PowerShell, for when Tera Term is not installed |
| `hardware/` | Hardware design: schematic (SVG and KiCad), parts list, board layout, assembly guide and case drilling |
| `usage/` | One-page procedure for starting and finishing a measurement, to print and keep next to the logger: [`start_stop_procedure.pdf`](usage/start_stop_procedure.pdf) (A4), made from [`start_stop_procedure.html`](usage/start_stop_procedure.html) |
| `docs/` | Documentation for Read the Docs: these pages and the reference of both programs, generated from the comments in the code |
| `build/` | Made by the build; holds `ph_logger.uf2` and `ph_test.uf2` (not in git) |
| `logs/` | Serial logs saved by `serial_term.ps1` (not in git) |

## Hardware design

### Design files

All design files are in [`hardware/`](hardware/).

| File | Content |
|---|---|
| [`design_notes.md`](hardware/design_notes.md) | Design notes: specifications, block diagram, parts table with prices, wiring table, points to watch in assembly, checks after assembly, ADC settings and formulas, grounding and isolation |
| [`schematic.svg`](hardware/schematic.svg) | Schematic, from the electrode to the PC (hand-written SVG) |
| [`kicad/`](hardware/kicad/) | The same circuit as a KiCad 10 project: [`ph-tracy_rp2350.kicad_pro`](hardware/kicad/ph-tracy_rp2350.kicad_pro) (project, open this one), [`ph-tracy_rp2350.kicad_sch`](hardware/kicad/ph-tracy_rp2350.kicad_sch) (schematic) and [`ph-tracy_rp2350.kicad_sym`](hardware/kicad/ph-tracy_rp2350.kicad_sym) (symbols of the parts that the KiCad libraries do not have). There is no board file, because the unit is built on a prototyping board |
| [`parts_list_one_unit.pdf`](hardware/parts_list_one_unit.pdf) | Parts used in one unit, with the USB isolator, on one A4 landscape page, with the prices as of 2026-12-07: store, store part number with a link, how the part is sold, the price of one piece, the quantity used and the subtotal, in NT$ and US$. Parts sold in packs are priced per piece (pack price ÷ number in the pack). It differs from the parts table in the design notes in two places: R1, R2, R5 and R4 are the ICShop packs of 10 (the design notes name Digi-Key parts of the same values), and the standoffs and screws that hold the board are listed |
| [`assembly_guide.md`](hardware/assembly_guide.md) | Assembly guide for the ICShop 5×7 cm double-sided board: points to watch, order of work and the hole tables (holes A–X × 1–18) |
| [`layout_1_component_side.svg`](hardware/layout_1_component_side.svg) | Figure 1: part placement, seen from the component side |
| [`layout_2_back_bare_wires.svg`](hardware/layout_2_back_bare_wires.svg) | Figure 2: bare tinned-copper wires on the back side (mirrored view) |
| [`layout_3_back_insulated_wires.svg`](hardware/layout_3_back_insulated_wires.svg) | Figure 3: insulated wires on the back side (mirrored view), numbered 1–14 as in the assembly guide |
| [`case_drilling.md`](hardware/case_drilling.md) | Case drilling: hole sizes and positions, dimensions for the fit, points to watch, checks after mounting |
| [`case_drilling_template_1590B.svg`](hardware/case_drilling_template_1590B.svg) | 1:1 drilling template for the Hammond 1590B case, A4 portrait |
| [`ph-tracy.jpg`](hardware/ph-tracy.jpg) | Photo of a finished unit in its case, with the lid off |

Prices are in New Taiwan dollars, with US dollars beside them. The US$ values are converted at US$1 = NT$33.06 (x-rates.com, 2026-12-07) and are a guide only.

Figures 1–3, the drilling template, the parts list and the KiCad files are generated by scripts that are not part of this repository. The schematic is hand-written SVG.

### Design values used by the firmware

If the hardware changes, change these constants.

| Design value | `main.c` (ph_logger) | `ph_test.c` |
|---|---|---|
| I2C0 on GP4 (SDA) and GP5 (SCL), 400 kHz | `PIN_SDA`, `PIN_SCL` | same names |
| ADC1 ALRT → GP6, ADC2 ALRT → GP7 | `PIN_RDY1`, `PIN_RDY2` | same names |
| ADC1 at 0x48 (ADDR open or GND), ADC2 at 0x49 (ADDR to 3V3A) | `ADDR_PH`, `ADDR_T` | same names |
| ADS1115 config words: pH 0x06E0, V_TH 0x42E0, V_EXC 0x52E0 | `CFG_PH`, `CFG_TH`, `CFG_EXC` | `CFG_RUN_PH`, `CFG_RUN_TH`, `measure()` arguments |
| R6 = 100 kΩ | default of `cfg.r6`; can be changed with `set r6` | `R6_OHM` |
| Thermistor R25 = 44 kΩ, B = 3950 K (placeholders until calibrated) | defaults of `cfg.r25`, `cfg.b`; set by `th 1` / `th 2` | `R25_OHM`, `B_K` |
| VMID divider R3 = 22 kΩ, R4 = 10 kΩ | not used | `VDIV_RATIO` |
| Input capacitance about 15 pF (to convert drift into leakage current) | not used | `C_IN_PF` |
| GP23 high: Pico 2 regulator in PWM mode (lower 3V3 noise) | `PIN_PS` | `PIN_PS` |

## Pico 2 connections

| Pico 2 | Connects to |
|---|---|
| GP4 (pin 6) | SDA of ADC1 and ADC2 |
| GP5 (pin 7) | SCL of ADC1 and ADC2 |
| GP6 (pin 9) | ALRT of ADC1 (pH, address 0x48) |
| GP7 (pin 10) | ALRT of ADC2 (temperature, address 0x49) |
| 3V3(OUT) (pin 36) | 3V3A through R7 (10 Ω) |
| GND (pin 38) | GND |

## Building the firmware

### Setting up the tools (once)

The firmware is built with the Raspberry Pi Pico SDK. The simplest way to get the SDK and its tools on Windows, Linux and macOS is the official Raspberry Pi Pico extension for Visual Studio Code. It downloads the SDK, the ARM GCC toolchain, CMake, Ninja and picotool by itself, into the `.pico-sdk` folder in your home folder.

1. Install [Visual Studio Code](https://code.visualstudio.com/).
2. In VS Code, open the Extensions view and install **Raspberry Pi Pico** (publisher: Raspberry Pi).
3. On Linux and macOS, install what the extension itself needs: on Ubuntu or Debian `sudo apt install python3 git tar build-essential`; on macOS `xcode-select --install`. On Windows nothing more is needed.
4. Open this folder in VS Code (**File → Open Folder**). The extension recognises the project from `CMakeLists.txt` and, the first time, downloads SDK 2.3.1, toolchain 15_2_Rel1 and picotool 2.3.1. This takes several minutes.

To use other versions, change `sdkVersion`, `toolchainVersion` and `picotoolVersion` in `CMakeLists.txt`.

### Building

In VS Code, click **Compile Project** (in the status bar or in the Raspberry Pi Pico panel).

To build from the command line instead, put the CMake and Ninja that the extension downloaded on the path, then configure and build. On Windows (PowerShell, in this folder):

```powershell
$env:Path = "$env:USERPROFILE\.pico-sdk\cmake\v3.31.5\bin;$env:USERPROFILE\.pico-sdk\ninja\v1.13.2;$env:Path"
```

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```powershell
cmake --build build
```

On Linux and macOS:

```bash
export PATH="$HOME/.pico-sdk/cmake/v3.31.5/bin:$HOME/.pico-sdk/ninja/v1.13.2:$PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The version folders (`v3.31.5`, `v1.13.2`) are the ones the extension installed; look in `.pico-sdk/cmake` and `.pico-sdk/ninja` if yours differ.

If you already have the Pico SDK and an `arm-none-eabi-gcc` toolchain without the extension, point CMake at the SDK instead: `cmake -S . -B build -DPICO_SDK_PATH=/path/to/pico-sdk -DCMAKE_BUILD_TYPE=Release`.

The build makes `build/ph_logger.uf2` (recording) and `build/ph_test.uf2` (hardware check). Both build without warnings (`-Wall -Wextra`).

## Flashing

The build writes the UF2 files into `build/`. Ready-made files of each version (`ph_test_1.00.uf2`, `ph_logger_1.00.uf2`) can be downloaded from the [version history](https://github.com/nchu-photosynthesis/ph-tracy_rp2350/wiki/Version-history) in the wiki.

1. Hold the BOOTSEL button on the Pico 2 and plug the USB cable into the PC.
2. A drive named `RP2350` appears.
3. Copy a `.uf2` file to that drive. The Pico 2 restarts by itself when the copy finishes.
   - After building a board, flash `build/ph_test.uf2` first.
   - When all checks pass, flash `build/ph_logger.uf2`.

Use the same steps to switch programs. ph_test writes nothing to flash, so the ph_logger calibration survives a round trip through ph_test.

## Serial terminal

The Pico 2 appears as a USB serial port. Any baud rate setting works. Only one program can open the port at a time, so close the terminal before you start pH-Tracy.

**Windows.** The port is `COMx`; find the number under "Ports" in Device Manager. Tera Term works. Without it, run `serial_term.ps1` in this folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\serial_term.ps1 -Port COM6
```

Characters you type go to the Pico 2, Enter sends CR, and Ctrl+C quits. Everything received is also saved to `logs\<port>_<date>_<time>.log`. When the Pico 2 is unplugged, the script prints `Disconnected` and exits; run it again after plugging back in.

**Linux.** The port is `/dev/ttyACM0` (or `ttyACM1`, ...). Your user must be in the `dialout` group (`sudo usermod -aG dialout $USER`, then log out and in). Use any terminal program, for example:

```bash
screen /dev/ttyACM0
```

**macOS.** The port is `/dev/cu.usbmodemXXXX`:

```bash
screen /dev/cu.usbmodem*
```

In `screen`, quit with Ctrl+A, then K.

## Hardware check (ph_test)

Flash `build/ph_test.uf2`, open the serial port and press Enter.

- Steps [1]–[5] run by themselves.
- Steps [6]–[8] ask you to short or open J1 or to insert the electrode, and wait for Enter. Type `s` and Enter to skip one of them.
  - J1 and the electrode are changed while the power is on. This is allowed (see [Starting and finishing a measurement](#starting-and-finishing-a-measurement)). Change them at the prompts, not while a step is measuring. If step [2] fails on a later run, unplug USB and plug it back in.
- The run always continues to the end: a failure does not stop it. Steps that need a part that failed are reported as `SKIP`.
- At the end the program prints a summary. Press Enter to run the check again.

| Step | What it checks | Pass |
|---|---|---|
| [1] I2C lines | SDA and SCL are pulled up (so the ADS1115 boards are powered) and not shorted to GND | pulled up |
| [2] ADS1115 | 0x48 and 0x49 answer; register write and read-back match | found, registers OK |
| [3] ALRT | ALRT line pull-ups; ADC1's RDY arrives on GP6 and ADC2's on GP7. Tells swapped, shorted and open lines apart | 774–946 conversions/s |
| [4] Voltages | 3V3A, VMID (3V3A × 10/32), ADC1 AIN2 and AIN3 at GND | 3.15–3.35 V; VMID within ±2.5 %; AIN2, AIN3 within ±2 mV |
| [5] Thermistor | Thermistor voltage and resistance. Without the electrode it should read "open" (about 3.2 V) | for information |
| [6] J1 short | Zero and noise with the J1 centre pin shorted to its own outer shell | within ±0.5 mV; noise under 20 µV rms |
| [7] J1 open | Drift with J1 open (input leakage) | under 10 mV/s |
| [8] Electrode | Electrode voltage in a buffer whose pH you type (checks the signal path; pH 4.01 is best) | theory ±40 mV |

- The zero and leakage limits ([6], [7]) are the same as in "checks after assembly" in `hardware/design_notes.md`. The voltage limits in [4] are a little wider than the multimeter check there (about 3.2–3.3 V and about 1.0–1.05 V).
- Each result is `PASS`, `INFO` (for information), `WARN` (look at it), `FAIL` (must be fixed) or `SKIP`. A `->` line under a `WARN` or `FAIL` says where to look.
- **[6]: short the centre pin to the J1 outer shell (the barrel the BNC plug locks onto), not to GND.** The outer shell carries VMID. J1 is an isolated jack, so its mounting thread, nut and the case are GND and are not the shell. With the centre at GND the reading sits at the end of the range and fails.
- [6] and [7] alone pass even when AIN0 and AIN1 are bridged by solder. Run [8] to see a real electrode voltage (about +170 mV in pH 4.01).
- Temperatures use the uncalibrated placeholders (R25 = 44 kΩ, B = 3950 K).
- LED: slow blink until the first run starts; on during the check, at the Enter prompts of steps [6]–[8], and after a run with no `FAIL`; fast blink after a run with a `FAIL`.
- The program also runs on a bare Pico 2 with no board. Steps [1]–[3] then fail (no pull-ups, no ADS1115) and the rest is skipped. This still shows that flashing and USB serial work.

## Recording (ph_logger)

Open the serial port and the lines start. Saving the log (for example with Tera Term's File → Log, or `serial_term.ps1`) gives a file that reads as CSV.

Lines that start with `#` are messages or command replies, not data. Skip them when reading the file.

```
# t_s,E_mV,T_C,n_E,n_T,flag,Rth_ohm
0.3,177.4765,25.001,81,92,0,43998.9
0.4,177.4761,25.000,81,93,0,43999.1
```

| Column | Content |
|---|---|
| `t_s` | Time since start [s] (end of the window) |
| `E_mV` | Electrode voltage [mV] (100 ms mean) |
| `T_C` | Temperature [°C] |
| `n_E` | Number of conversions averaged for the electrode voltage (normally 77–95) |
| `n_T` | Number of conversions averaged for temperature |
| `flag` | Sum of the values below (0 = normal) |
| `Rth_ohm` | Thermistor resistance [Ω], for thermistor calibration |

| flag | Meaning |
|---|---|
| 1 | The excitation voltage was measured in this window (once every 10 s). `n_T` drops from about 84 to about 63. The electrode voltage is not affected |
| 2 | No temperature: thermistor open or shorted, or no data from ADC2. `T_C` is `nan` |
| 4 | No data from ADC1 (electrode). `E_mV` is `nan` |
| 8 | A command was processed in this window. Saving settings to flash stops the program for about 50 ms, so the averages may use about half the usual number of conversions |

If an ADC gives no data for 1 s, the program prints a `# ERR ...` line and writes the ADC settings again. It repeats this every 5 s.

**LED:** steady on when normal; blinking when either ADC gives no data.

## Starting and finishing a measurement

USB is the only power supply. There is no switch: plugging USB in turns the logger on, and unplugging it turns the logger off. USB always goes through the USB isolator (Adafruit 2107): PC → USB cable → isolator → USB cable → Pico 2. The isolator must be fitted: in a test, the measured noise of the reading fell to half with it (see "Grounding and isolation" in `hardware/design_notes.md`).

**USB and the electrode (the BNC in J1 and the 3.5 mm plug in J2) can be plugged and unplugged in any order, with the power on or off.** Nothing in the design depends on the order:

- **J1.** The electrode voltage stays within ±0.5 V of VMID. With the power on, that is inside the input range of U1. With the power off, the LMP7721 input current is not specified, but the glass membrane (about 1 GΩ) limits it to about 1 nA at most.
- **J2.** The thermistor line is fed through R6 (100 kΩ). Even if the plug shorts the line to GND while it slides in, at most 33 µA flows, and 3V3A does not move.
- **ph_logger** measures from power-on, with or without the electrode and the PC. Without the electrode, `E_mV` floats and `T_C` is `nan` (flag 2). When an ADC gives no data, the program writes the ADC settings again by itself.
- **pH-Tracy** waits while the Pico 2 is not there. Recording can be started before USB is connected. Unplugging USB during a recording does not end it: the program waits, and continues in the same file when the Pico 2 is back.

### Start

The steps can be done in any order. This is one way:

1. Touch the metal case to discharge static. Plug the electrode BNC into J1 (push and turn to lock), and push the 3.5 mm plug fully into J2.
2. Connect USB, through the USB isolator. This turns the logger on.
3. On the PC, start pH-Tracy, choose the port and press **● Start recording**.
4. Check that both pH and temperature show values. If a value stays empty or `# ERR` lines keep appearing, check that both plugs are fully in. If that does not help, unplug USB, wait a few seconds and plug it back in. With the lid open, the Pico 2 LED also tells you: steady on is normal, blinking means an ADC is not answering.
5. Put the electrode in the solution. Use the values once they are steady (the traffic light of pH-Tracy turns blue). Allow a few minutes. Calibrate only after the reading is steady.

### Finish

1. On the PC, stop recording (**■ Stop recording**). This closes the file. Unplugging USB does not do that: the program keeps the file open and waits for the Pico 2.
2. Rinse the electrode and store it as its manual says. To remove it, turn the BNC to unlock it, and pull the 3.5 mm plug, not the cable.
3. USB and the electrode can stay connected or be unplugged, in any order.

### Leaving USB connected

- This is fine. The logger draws a few tens of mA at most, and running all the time does not wear the parts.
- While the power is on, the electrode may stay connected in its storage solution. The input current is then in the fA range.
- Next time, just start recording. ph_logger keeps measuring when no PC program has the port open, so USB does not need to be reconnected. `t_s` counts from power-on, so it starts from a large value.
- Turning the PC off usually cuts USB power too. The electrode may stay connected. If the logger will be without power for a long time, unplug the electrode, so that not even the current named above (about 1 nA at most) flows through it.

### When to reconnect USB

Only in one case: when readings stop and `# ERR` lines keep appearing (an ADC does not answer). Unplug USB, wait a few seconds and plug it back in.

## Commands

Type a command and press Enter. In Tera Term, turn on local echo (Setup → Terminal) to see what you type. Backspace removes the last character.

| Command | Action |
|---|---|
| `help` | List the commands |
| `show` | Show the current settings |
| `th 1 <°C>` | Thermistor calibration, first temperature (e.g. `th 1 23.4`) |
| `th 2 <°C>` | Thermistor calibration, second temperature. Computes R25 and B and saves them |
| `set r25 <Ω>`, `set b <K>`, `set r6 <Ω>` | Enter a value directly. A value outside the range is refused and nothing is saved: r25 1 kΩ–1 MΩ, b 2000–6000 K, r6 1 kΩ–10 MΩ |
| `default` | Thermistor settings back to their defaults |

`th` uses the **mean of the last 3 s**. Wait until the reading is steady before you send it. Settings are saved in the Pico 2 flash. They survive power-off and reflashing. There is no `cal` command: the firmware answers `# ERR ... Calibrate pH on the PC`. The pH calibration window of pH-Tracy has buttons that send `th 1`, `th 2` and `show`.

## Calibration

Calibrate the thermistor first, because pH temperature compensation (on the PC) uses the temperature.

### Thermistor (R25 and B)

The defaults are **placeholders: R25 = 44 kΩ, B = 3950 K**. Temperatures are not accurate until you calibrate.

1. Put the electrode in water at room temperature and read the water temperature with a thermometer. When the reading is steady, send `th 1 <temperature>`.
2. Put it in water at least 10 °C warmer or colder and send `th 2 <temperature>` in the same way.
3. The reply `# saved: R25 = ..., B = ...` means the calibration is done.

### pH

pH is calibrated on the PC, in the pH calibration window of pH-Tracy. It supports one-point and multi-point calibration, buffer temperature tables, a temperature calibration (buffers measured at several temperatures), buffer degradation checks from the calibration history, and a judgement of when calibration is needed. See the user guide of pH-Tracy.

## How it works

- Both ADS1115s convert continuously at 860 SPS and pull ALRT low at the end of each conversion. The Pico 2 sets a flag on the falling edge of GP6 or GP7, and the main loop reads the result.
- The 100 ms windows are timed by the Pico 2 clock, and the electrode voltage and temperature use the same windows. 100 ms is 6 cycles of 60 Hz and 5 cycles of 50 Hz, so mains noise cancels.
- The excitation voltage (3V3A) is measured every 10 s. ADC2 switches to AIN1, drops the first 3 conversions, averages for 16.7 ms and switches back to AIN0. A failed switch is retried, and the first measurement is retried every window until it succeeds.
- ADS1115 config words: pH 0x06E0, temperature 0x42E0, excitation 0x52E0. Lo_thresh = 0x0000, Hi_thresh = 0x8000.
- Settings are stored in the last 4 kB of flash.

## Known limitations

- ph_test step [7] judges the mean slope over 20 s. When the input settles toward a voltage far from 0 mV, the first seconds can drift faster than 10 mV/s and the step still passes. Look at the printed readings, not only the verdict.
- ph_test ends with "All checks passed" even when steps were skipped. Check that the summary shows `0 SKIP`.

## Documentation

The documentation is published on [Read the Docs](https://about.readthedocs.com/) at <https://ph-tracy-rp2350.readthedocs.io/>. It shows this README, the hardware documents, and a reference of both programs that Doxygen generates from the comments in `main.c` and `ph_test.c`. The `docs/` folder is the Sphinx project it is built from (`.readthedocs.yaml`). To build it yourself, install Doxygen, then:

```bash
python -m pip install -r docs/requirements.txt
python -m sphinx -b html docs docs/_build/html
```

## Citation

If you use this firmware or hardware design, please cite the version you used. For version 1.00:

> Sugimoto K, Terashima I (2027) pH-Tracy_rp2350: firmware and hardware design of the 9618S-10D pH electrode direct logger (Raspberry Pi Pico 2). Version 1.00. Zenodo. <https://doi.org/10.5281/zenodo.25866776>

To refer to it without a version, leave out "Version 1.00." and use the DOI [10.5281/zenodo.25866775](https://doi.org/10.5281/zenodo.25866775), which stands for all versions and leads to the newest one. Each release is archived at [Zenodo](https://zenodo.org/). The citation data is in [`CITATION.cff`](CITATION.cff); on GitHub, **Cite this repository** shows it in APA and BibTeX form.

The PC program pH-Tracy has its own DOI: [10.5281/zenodo.25866762](https://doi.org/10.5281/zenodo.25866762).

## Licence

Copyright (C) 2026-2027 Kazuhiko Sugimoto <sugimoto@nchu.edu.tw>, Ichiro Terashima <terashimaichiro@nchu.edu.tw>.

The firmware, the scripts, the drawings and the documents in this repository are free software: you can redistribute them and/or modify them under the terms of the GNU General Public License version 3 as published by the Free Software Foundation (version 3 only, `GPL-3.0-only`). They are distributed in the hope that they will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [LICENSE](LICENSE) for the full text.

`pico_sdk_import.cmake` is copied from the Raspberry Pi Pico SDK, which is under the BSD 3-Clause licence. The built firmware links the Pico SDK (BSD 3-Clause) and TinyUSB (MIT).
