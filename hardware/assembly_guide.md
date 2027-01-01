# Board assembly guide (ICShop 5×7 cm board)

How to build one unit on the 5×7 cm double-sided prototyping board. The hole names follow the printing on the board (A–X, 1–18). The tables and the three figures hold everything that is needed. The text gives only the order of work and the points to watch.

| Figure | Content |
|---|---|
| `layout_1_component_side.svg` | Where the parts go (seen from the component side) |
| `layout_2_back_bare_wires.svg` | Wiring of the bare wires (tinned-copper wire) on the back |
| `layout_3_back_insulated_wires.svg` | Wiring of the insulated wires on the back |
| `ph-tracy.jpg` | Photo of a finished unit in its case (section 8) |

![Part placement](layout_1_component_side.svg)

## Points to watch

- **Board:** 24 holes (A–X) by 18 holes (1–18). Use the face on which A is on the left and 1 is at the top as the component side.
- **ADS1115 modules:** the form with two rows of 6 pins. The form with 10 pins in one row does not fit.
- **Pin 1 of U1 stays in the air.** Bend it up before soldering, fit no header pin in its hole (A7), and connect it only to the air wire.
- **U1 is sensitive to static electricity.** Discharge yourself first and use a grounded soldering iron.
- **Keep the input clean.** Wash the flux around U1 and J1 off with isopropyl alcohol, dry well, and do not touch the area afterwards.
- **Polarity:** C2 (+ at G9), C4 (+ at B17) and C5 (+ at A2).
- **Solder the Pico 2 directly, without a socket.** On a socket it sits about 8 mm higher, and the USB hole of the case no longer fits.
- **Place the parts loosely on the board before soldering**, to see that they fit.

## Order of work

1. Solder U1 to the adapter board (section 1).
2. Fit the parts, lowest first (section 2).
3. Wire the back: the bare wires (section 4), then the insulated wires (section 5).
4. Check with a multimeter before power-on (section 7).
5. Drill the case and mount J1, J2 and the board (`case_drilling.md` and section 8).
6. Wire the jacks, the air wire last (section 6). Wash and dry.
7. Connect through the USB isolator (section 9), check the voltages and run ph_test (see the README).

## 1. U1 (LMP7721) on the adapter board

Use the face of the adapter board (Adafruit 1212) marked "SOIC-8". Solder 7 pins and leave pin 1 lifted. With the "SOIC-8" text on the right and the circle mark at the lower left, the pins go to the holes below. Check this with a multimeter before fitting the adapter board.

| | Left | | | Right |
|---|---|---|---|---|
| Upper row (row 4 of the board) | Pin 8 → A4 | Pin 7 → B4 | Pin 6 → C4 | Pin 5 → D4 |
| Lower row (row 7 of the board) | Pin 1 (not used, A7) | Pin 2 → B7 | Pin 3 → C7 | Pin 4 → D7 |

## 2. Parts (Figure 1)

All resistors stand upright. The ceramic capacitors go into two neighbouring holes; only C3 (film) spans one empty hole.

| Part | Value | Hole 1 | Hole 2 | Notes |
|---|---|---|---|---|
| R1 | 1 kΩ | F4 | F3 | Resistor body on the hole 1 side |
| R2 | 1 kΩ | F6 | F5 | Resistor body on the hole 1 side |
| R3 | 22 kΩ | B15 | A15 | Resistor body on the hole 1 side |
| R4 | 10 kΩ | A17 | A16 | Resistor body on the hole 1 side |
| R5 | 1 kΩ | A9 | A10 | Resistor body on the hole 1 side |
| R6 | 100 kΩ | P5 | P4 | Resistor body on the hole 1 side. 100 kΩ because the thermistor measured 44 kΩ |
| R7 | 10 Ω | G7 | F7 | Resistor body on the hole 1 side |
| C1 | 0.1 µF ceramic | D2 | E2 |  |
| C2 | 10 µF electrolytic | G9 | F9 | + at G9 |
| C3 | 0.1 µF film | G3 | G5 |  |
| C4 | 10 µF electrolytic | B17 | C17 | + at B17 |
| C5 | 10 µF electrolytic | A2 | B2 | + at A2 |
| C6 | 0.1 µF ceramic | D9 | C9 |  |
| C7 | 0.1 µF ceramic | P3 | P2 |  |
| C8 | 0.1 µF ceramic | P7 | P8 |  |

| IC or module | How to place it |
|---|---|
| U2 (MCP6002) | Notch at the top. Pin 1 = A11, pin 4 = A14, pin 5 = D14, pin 8 = D11 |
| U1 (adapter board) | As in the table above |
| ADC1 (ADS1115, pH) | A− = I2 to A+ = I7, ALRT = N2 to VIN = N7 (the A0–A3 side on the left) |
| ADC2 (ADS1115, temperature) | A− = R2 to A+ = R7, ALRT = W2 to VIN = W7 (the A0–A3 side on the left) |
| Pico 2 | USB to the right. Pin 1 = X11, pin 20 = E11, pin 21 = E18, pin 40 = X18 |

- The ADDR pin of ADC1 (N3) is left unconnected. A built-in resistor connects it to GND, which gives 0x48.
- The ADS1115 modules overhang the top edge of the board by about 0.4 mm.

## 3. Wires

| Place | Size | Kind of wire | Insulation |
|---|---|---|---|
| ① J1 centre → U1 pin 1 (air wire) | 0.3–0.5 mm in diameter | Bare tinned-copper wire (solid) | **None** |
| ② Bare wires of Figure 2 | 0.5 mm in diameter (0.4–0.6 mm will do) | Tinned-copper wire (solid) | None |
| ③ The 14 insulated wires of Figure 3 | AWG 30–26 (conductor diameter 0.25–0.4 mm) | Solid copper wire. AWG 30 wire-wrap wire ("OK wire") is easy to handle | Any material (PVC will do). Outer diameter 1.3 mm or less |
| ④ J1 outer terminal → A8 | AWG 28–24 (0.3–0.5 mm) | Stranded copper wire | Any material (PVC will do) |
| ⑤ J2 tip → Q3, J2 sleeve → O10 | AWG 28–26 (0.3–0.4 mm) | Two stranded copper wires, twisted loosely | Any material (PVC will do) |

- Only the air wire ① has a strict specification. The other wires carry a few mA or less.
- Do not use nichrome, stainless or aluminium wire: they are hard to solder.
- ④ and ⑤ move when the board goes into the case, so use stranded wire.
- One unit needs about 0.6 m of the bare wire ② and about 0.6 m of the insulated wire ③.

## 4. Bare wires on the back (Figure 2)

Solder the wire at every hole it passes.

![Bare tinned-copper wires](layout_2_back_bare_wires.svg)

| Net | Holes the wire passes |
|---|---|
| GND | F10 → W10 |
| GND | G10 → G11 |
| GND | F9 → F10 |
| GND | C7 → C8 → E8 → E9 → F9 |
| GND | C8 → C9 |
| GND | B2 → B1 → E1 → E2 |
| GND | A14 → D14 → D17 → C17 → C18 → A18 → A17 |
| GND | I2 → J2 → J5 → I5 → I6 |
| GND | P2 → R2 |
| 3V3A | G7 → G9 → M9 |
| 3V3A | W3 → X3 → X7 → W7 |
| 3V3A | C4 → C3 → D3 → D2 |
| 3V3A | D9 → D11 |
| 3V3A | R7 → Q7 → Q4 → R4 |
| 3V3A | Q7 → P7 |
| 3V3A | Q5 → P5 |
| Guard (U1 output) | A4 → B4 → B7 |
| Guard (U1 output) | B6 → D6 → D7 |
| Guard (U1 output) | D6 → E6 → E4 → F4 |
| A0 | F3 → I3 |
| A1 | F5 → H5 → H4 → I4 |
| TH | P4 → P3 → R3 |
| VMID | A8 → A9 |
| U2 output | A10 → A12 |
| U2 pins 6–7 | D12 → D13 |
| VDIV | A15 → A16 → B16 → B17 |
| 3V3A | X3 → X1 → M1 → M9 |
| 3V3A | M7 → N7 |
| GND | G11 → G14 → D14 |
| GND | N6 → O6 → O10 |
| GND | W6 → V6 → V10 |
| GND | P8 → P10 |

## 5. Insulated wires on the back (Figure 3)

Solder only the two ends. The wire must not touch any other wire or hole on the way. The numbers are those of Figure 3.

![Insulated wires](layout_3_back_insulated_wires.svg)

| No. | Net | From | To |
|---|---|---|---|
| 1 | GND | E1 | E8 |
| 2 | 3V3 | T18 | F7 |
| 3 | 3V3A | G8 | C3 |
| 4 | 3V3A | G8 | D10 |
| 5 | 3V3A | D10 | B15 |
| 6 | VMID | A9 | F6 |
| 7 | VMID | A8 | A2 |
| 8 | VDIV | A13 | A15 |
| 9 | SCL | R11 | W5 |
| 10 | SCL | W5 | N5 |
| 11 | SDA | S11 | W4 |
| 12 | SDA | W4 | N4 |
| 13 | RDY1 | P11 | N2 |
| 14 | RDY2 | O11 | W2 |

## 6. Jacks

| From | To | Notes |
|---|---|---|
| Centre pin of J1 | The lifted pin 1 of U1 | **Air wire**, about 2 cm. Bare tinned-copper wire 0.3–0.5 mm in diameter (a cut-off component lead will do). Do not use nichrome wire. Leave it a little slack, and keep it from touching the board, the case and other wires. Fit it last, after J1 and the board are fixed in the case |
| Outer terminal of J1 | A8 | VMID |
| Tip terminal of J2 | Q3 | Run the wire between ADC1 and the Pico (above row 10). Keep it away from J1 and U1. Q3 is under the end of ADC2, so solder it before fitting ADC2, or solder it from the back |
| Sleeve terminal of J2 | O10 | GND. The case is also connected to GND here. Twist this wire loosely with the one above |

J2 (ICShop 2043A) has three terminals, and two are used:

- **Sleeve:** the terminal that has continuity to the threaded barrel with no plug inserted → O10 (GND).
- **Tip:** the terminal that shows about 44 kΩ to the sleeve with the electrode plugged in → Q3.
- The third terminal stays unconnected.

## 7. Checks before power-on (multimeter)

| Where to measure | Correct result |
|---|---|
| 3V3A (M9) and GND (N10) | No continuity (about 0 Ω means a short) |
| 3V3A (M9) and U1 pin 6 (C4), U2 pin 8 (D11), ADC2 VIN (W7) | Continuity |
| GND (N10) and U1 pin 3 (C7), U2 pin 4 (A14), ADC2 GND (W6) | Continuity |
| U1 pin 4 (D7) and pin 2 (B7), pin 7 (B4), pin 8 (A4) | Continuity (guard) |
| U1 pin 4 (D7) and GND, 3V3A | No continuity |
| VMID (A8) and GND, 3V3A | No continuity |
| Pico pin 36 (T18) and 3V3A (M9) | About 10 Ω (R7) |

After power-on, 3V3A must be about 3.2–3.3 V and VMID (A8) about 1.0–1.05 V. Connect the electrode only after that.

## 8. Board in the case

- Raise the board on four **M2×9 mm hex brass standoffs (female–female)**, fixed with eight M2×5 mm screws from above and from below. The holes in the corners of the board are about 2 mm in diameter, so only M2 fits. Do not enlarge them.
- The standoffs must not touch the solder joints near the corners, above all near **X18 (Pico pin 40, 5 V)** and A18 (GND). Keep the solder low there and stick insulating tape on the back of the board.
- Keep the edge of the board about 8 mm from the inside of side B, clear of the screw posts. The positions are in `case_drilling.md` and in ③ of `case_drilling_template_1590B.svg`.

![A finished unit in its case, with the lid off](ph-tracy.jpg)

A finished unit. J1 (BNC) is at the left, with the air wire to pin 1 of U1; J2 is below it; the USB cable leaves at the right.

## 9. USB isolator (Adafruit 2107)

```
PC ─ USB cable ─ 2107 (micro-USB side) │ isolation │ 2107 (USB-A side) ─ USB cable ─ Pico 2
```

- **The isolator must be fitted.** Always connect the Pico 2 to the PC through it: in a test, the measured noise of the reading fell to half with it (see "Grounding and isolation" in `design_notes.md`).
- Put the 2107 **outside the case**, in a plastic box or something similar. It is a bare board and must not touch metal.
- Set the speed switch to **FULL** (the Pico 2 is 12 Mbps).
- **Two USB cables per unit** (USB-A to micro-B, for data) are needed.
