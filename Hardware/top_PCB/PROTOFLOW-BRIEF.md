# ProtoFlow brief — QESSEQ16 top PCB (PCB 1)

Paste the blocks below into ProtoFlow in order (Describe → Plan → Schematic →
Layout → Enclosure → Fab). Everything mechanical is already generated; the point
of this brief is to stop the AI from inventing geometry it cannot know.

## 0. Before you start

1. New project → **Import KiCad** → `QESSEQ16-Carrier.kicad_pcb`
   (and `QESSEQ16-Carrier.dxf` if you want the drawing separately).
2. Say **yes** when it offers to keep the imported placement. Nothing on this
   board may move: the holes are dictated by a panel that already exists.
3. Check that it found 42 electrodes, 50 `SK6812MINI-E`, 4 × `HDR-1x12-2.54`
   and 1 × `HDR-1x3-2.54`.

## 1. Describe the board (paste this)

> A 190 × 110 mm two-layer passive front-panel carrier. Front side: 42 bare-copper
> capacitive touch electrodes (circles, solder mask open) in three rows — 16 steps at
> the bottom, 16 above it (nine controls `PREV NEXT M1 M2 M3 F1 F2 F3 F4`, then a
> piano's white keys `C D E F G A B`), and 10 on top, half-pitch offset so each sits
> over a seam of the row below: the five mode and transport buttons over the control
> seams at the left, then the keyboard's black keys (`C# D#` · gap · `F# G# A#`) over
> their own white-key seams at the right — plus a 74 × 49.5 mm window for a 3.5" display
> and eight Ø4 mm holes for magnet-coupled encoder shafts, each with a Ø6 mm copper ring on the front and the back (soldermask open, nets MAG1..MAG8, unconnected) so the magnet mount can later work as a capacitive electrode. Back side: 50 reverse-mounted
> SK6812MINI-E addressable LEDs (LCSC C5149201, 3.2 × 2.8 mm, each in a 3.4 × 3.0 mm
> board cut-out so the light leaves on the front), four 1×12 2.54 mm SMD male headers
> and one 1×3 2.54 mm SMD male header for +5 V, LED data and ground, plus one 100 nF
> 0603 capacitor above every touch-pad LED (C1…C50; the eight knob LEDs have their cap
> beside them) and one 330 Ω 0603 series resistor (R1) in
> the data line at J5. No ICs, no
> regulators, no level shifter, no display connector: the board is electrically
> passive. Four Ø3.2 mm corner holes for M3 mounting screws; the display module has
> no holes in this board, plus five Ø6 mm holes at y 102.3 for 3.5 mm stereo jack
> bushings (PJ366ST, refs J7..J11 on the bottom PCB).
> Do not move, rotate or re-pitch any imported footprint, hole or cut-out.

## 2. Plan (paste this)

> Keep my placement exactly as imported. The electrical work is only:
> 1) 50 LEDs in one daisy chain, data in on J5 pin 2, through R1 (330 Ω) to the
>    `DIN` of the first LED, then `DOUT(k) → DIN(k+1)`, strip
>    index order 0…49; the chain's last `DOUT` stays unconnected.
> 2) The pad-to-pin list is fixed and comes with the placement: J1 `S1 PREV NEXT S2
>    M1 S3 ENC M2 S4 SEQ M3 S5`, J2 `F1 S6 KEY F2 S7 PLAY F3 S8 REC F4 C S9`, J3
>    `S10 C# D S11 D# E S12 F# F G S13 S14`, J4 `G# A S15 A# B S16`. J4 pins 7…12
>    stay unconnected on this board.
> 3) +5 V and GND on J5 pins 1 and 3, feeding all 50 LEDs.
> 4) No other nets, no test points, no copper other than what those need.
> 5) C1…C50 across 5 V and GND, pad 1 = 5 V, pad 2 = GND. R1: pad 1 = J5 pin 2, pad
>    2 = `LED0` (DIN of D1).

## 3. Schematic

Only three symbols exist: the LED (4 pins: 1 GND, 2 DIN, 3 VDD, 4 DOUT), the
1×12 header and the 1×3 header. The imported board already carries the nets, so a
"schematic from board" pass is enough; ERC should report nothing except the single
open `LED_END` and the six unused pins of J4.

## 4. Layout (paste this)

> Layers: 4, 1.6 mm, 1 oz, ENIG. Stackup 0.035 / 0.1 / 0.035 / 1.26 / 0.035 /
> 0.1 / 0.035 mm. Front copper is **electrode copper only** — no ground pour on
> the front at all.
>
> - In1.Cu: the 42 electrode traces (0.15 mm). B.Cu: LED pads, the 51 data links
>   (0.25 mm) and the short 0.3 mm stubs from each 5 V/GND pad to its via. In2.Cu:
>   the 5 V and GND trees (0.4 mm), one via per power pad.
> - Electrode traces: 0.15 mm on In1.Cu, from the 0.6/0.3 mm via that is already
>   placed at 6 o'clock on each electrode (do not move it) to a drop via 1.6 mm
>   before the header pin, then a 0.15 mm stub on B.Cu into the pin. The generator
>   routes them itself (A* on a 0.1 mm grid, right angles, 0.2 mm clearance) and
>   writes them into the board; all 42 route.
> - No ground pour. A plane under an electrode loads it, and this panel has 42 of
>   them sharing four MPR121s, so GND is a routed tree on In2.Cu.
> - Keep the 4 × 2 encoder area free of any copper other than the LED pads: the
>   magnets sit right behind it.
> - DRC target: the board rule is 0.2 mm copper-to-edge (fab minimum). The 42
>   electrode-vs-cut-out reports you will see are inherent to reverse-mount LEDs
>   (real pad-to-cut-out gap 0.247 mm) — leave them, they are not routing errors.
> - Keep each 100 nF cap (C1…C50) where it is: 2.2 mm above its touch-pad LED, inside
>   the electrode circle, and beside its LED for the eight knob LEDs. Keep R1 where it
>   is too. The placement is done, do not move or delete these 51 parts.

## 5. Enclosure (optional, paste only if you want a case)

> A 190 × 110 × 26 mm rear tray that carries PCB 1 on the front and PCB 2 on four
> 6 mm standoffs 11 mm behind it, with openings for the USB-C connector of the
> SC01 module and a 74 × 49.5 mm aperture lining up with the board window.

## 6. Fab output

* Gerber X2 + Excellon, 4 layers, 1.6 mm, ENIG, black solder mask on the front,
  green mask on the back, white silk both sides.
* The 51 board cut-outs (50 LED apertures + display window) must be **routed
  slots**, not drilled; keep every internal corner ≥ 0.8 mm radius or the fab will
  round them for you.
* BOM/CPL: 50 × `SK6812MINI-E` (LCSC **C5149201** — an *Extended* part at JLCPCB,
  so expect the feeder fee), 4 × 1×12 and 1 × 1×3 2.54 mm SMD headers, 50 × 100 nF
  0603 (25 V, X7R) and 1 × 330 Ω 0603, 42
  electrodes (copper features, not parts — drop them from the BOM if your exporter
  lists them).
* Single-sided assembly: everything is on the back.

## 7. After the export, back in this repo

```sh
cd Hardware/top_PCB
python3 gen_carrier.py verify                      # holes still where mech.json says
CLI="/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
"$CLI" pcb drc --output drc-protoflow.rpt --severity-all --units mm <exported>.kicad_pcb
"$CLI" pcb render -o protoflow-front.png --side top <exported>.kicad_pcb
```

Send back the exported `.kicad_pcb`, the DRC report and the render, and the
mechanical cross-check + Gerber/STEP export happen here.

## 8. What ProtoFlow must not do

* Move the magnet holes, the display window, the mounting holes or the five jack holes. They are
  shared with PCB 2 and with a panel that already exists.
* Add parts beyond the 50 LEDs, the 50 × 100 nF caps, R1 and the five headers. The
  level shifter belongs on PCB 2, next to the ESP32.
* Re-number pads. `kLedForPad` (see `README.md`) is written against this numbering.
