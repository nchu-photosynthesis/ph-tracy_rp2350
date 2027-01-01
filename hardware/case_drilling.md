# Drilling the case (Hammond 1590B)

Hole sizes, positions and the points to watch. The dimensions are from the manufacturers' drawings (Hammond 1590B, Amphenol 112431). J2 (ICShop 2043A) has no drawing: its 8 mm thread was measured, and its nut size of about 11 mm is estimated.

![Case drilling template](case_drilling_template_1590B.svg)

`case_drilling_template_1590B.svg` is a full-size template. Print it on A4 paper at 100% scale with no margins, and check with a ruler that the scale on the drawing measures 100 mm.

## Holes

| Hole | Diameter | Position |
|---|---|---|
| J1 (BNC) | 10 mm (the drawing specifies 9.70 mm) | Short side A: 11 mm to the left of the centre line, 14 mm above the outer face of the bottom |
| J2 (3.5 mm jack) | 8–8.5 mm (drill 8 mm, then file until the part fits) | Short side A: 13 mm to the right of the centre line, 14 mm above the outer face of the bottom |
| USB cable | 12 mm or 14 mm (whichever the body of the plug passes through) | Short side B: about 12.7 mm to the left of the centre line, about 17.5 mm above the outer face of the bottom (with 9 mm spacers; for other heights, spacer + 8.5 mm) |
| Board screws, 4 × M2 | 2.2–2.5 mm | Bottom: 43.5 mm towards side B and 22.5 mm towards side A from the centre, and 23.2 mm to each side (③ of the template) |

The positions on a side are seen from outside. A step drill bit for metal with 8, 10, 12 and 14 mm steps makes the three large holes.

## Dimensions for the fit

| Item | Dimension |
|---|---|
| Inside of the case | 107 × 55.5 × 27 mm (96 × 44.5 mm between the screw posts in the corners) |
| Length of J1 inside the case | About 16 mm |
| Length of J2 inside the case | Measure the real part (up to 29 mm, it does not hit the board) |
| Maximum size of the board | About 81 × 51 mm |

## Points to watch

- **The outer shell of J1 must not conduct to the case.** The shell is the reference electrode (VMID, about 1.03 V) and the case is GND. The Amphenol 112431 is insulated inside, so it mounts directly, without a plastic plate.
- Keep the holes of side A within 22 mm of the centre line: the screw posts of the lid are in the corners.
- Insert J1 from outside and tighten its nut from inside, to 1.4 N·m at most. Insert J2 from inside and tighten its nut from outside; wiring is easier with its terminals towards the lid.
- Keep the edge of the board about 8 mm from the inside of side B. Any closer, and the spacers hit the screw posts.
- The position of the USB hole is calculated. Place the real board and Pico 2 and mark the hole before drilling. With a board of the maximum size, only about 3 mm is left lengthwise.
- When building several units, finish one first and check the fit before drilling the rest.
- Remove all swarf and oil after drilling. Aluminium swarf causes shorts and leakage currents.
- **Case ground:** the threaded barrel of J2 should be connected to its sleeve terminal; check with a multimeter. If it is, wiring the sleeve to GND grounds the case at one point, and no separate ground wire is fitted. If it is not, fit one ground wire with a screw and a terminal lug.

## Checks after mounting (multimeter, before wiring)

| Where to measure | Correct result |
|---|---|
| Outer shell of J1 and the case | **No continuity** |
| Centre pin of J1 and its outer shell | No continuity |
| Flat terminal at the back of J1 and its outer shell | Continuity (the VMID wire is soldered here) |
| Sleeve terminal of J2 and the case | Continuity |

If the outer shell of J1 conducts to the case, do not wire it. Enlarge the hole to 20 mm and mount J1 through a plastic plate 2 mm thick.
