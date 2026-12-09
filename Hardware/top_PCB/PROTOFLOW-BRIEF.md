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
> the bottom, 16 above it (a piano's white keys from A, then nine controls), and 10
> on top, half-pitch offset so each sits over a seam of the row below, reading as a
> keyboard's black keys (`C# D#` · gap · `F# G# A#`, with no A# at the left end)
> followed by the five mode and transport buttons — plus a 74 × 49.5 mm window for a 3.5" display
> and eight Ø4 mm holes for magnet-coupled encoder shafts, each with a Ø6 mm copper ring on the front and the back (soldermask open, nets MAG1..MAG8, unconnected) so the magnet mount can later work as a capacitive electrode. Back side: 50 reverse-mounted
> SK6812MINI-E addressable LEDs (LCSC C5149201, 3.2 × 2.8 mm, each in a 3.4 × 3.0 mm
> board cut-out so the light leaves on the front), four 1×12 2.54 mm SMD male headers
> and one 1×3 2.54 mm SMD male header for +5 V, LED data and ground. No ICs, no
> regulators, no level shifter, no display connector: the board is electrically
> passive. Four Ø3.2 mm corner holes for M3 mounting screws; the display module has
> no holes in this board, plus five Ø6 mm holes at y 102.3 for 3.5 mm stereo jack
> bushings (PJ366ST, refs J7..J11 on the bottom PCB).
> Do not move, rotate or re-pitch any imported footprint, hole or cut-out.

## 2. Plan (paste this)

> Keep my placement exactly as imported. The electrical work is only:
> 1) 50 LEDs in one daisy chain, data in on J5 pin 2, `DOUT(k) → DIN(k+1)`, strip
>    index order 0…49; the chain's last `DOUT` stays unconnected.
> 2) Each electrode `n` to pin `n mod 12 + 1` of header `n / 12 + 1`. Only pads
>    0…41 exist, so J4's pins 7…12 stay unconnected on this board.
> 3) +5 V and GND on J5 pins 1 and 3, feeding all 50 LEDs.
> 4) No other nets, no test points, no copper other than what those need.

## 3. Schematic

Only three symbols exist: the LED (4 pins: 1 GND, 2 DIN, 3 VDD, 4 DOUT), the
1×12 header and the 1×3 header. The imported board already carries the nets, so a
"schematic from board" pass is enough; ERC should report nothing except the single
open `LED_END` and the six unused pins of J4.

## 4. Layout (paste this)

> Layers: 2, 1.6 mm, 1 oz, ENIG. Front copper is **electrode copper only** — no
> ground pour on the front at all.
>
> - LED data 0.25 mm, 5 V 0.6 mm, GND 0.6 mm. Route the chain on the back.
> - Electrode traces: 0.15 mm on the back, from the electrode edge (via 0.3/0.6 mm
>   placed as far from the LED cut-out as the pad allows) to its header pin.
>   Keep them out from under any other electrode.
> - Ground pour on the back only, with a 1.0 mm clearance to every electrode
>   outline — a solid plane under an electrode loads it, and this panel has 42 of
>   them sharing four MPR121s. Hatch-fill (25 %) the region behind the pad block.
> - Keep the 4 × 2 encoder area free of any copper other than the LED pads: the
>   magnets sit right behind it.
> - DRC target: the board rule is 0.2 mm copper-to-edge (fab minimum). The 42
>   electrode-vs-cut-out reports you will see are inherent to reverse-mount LEDs
>   (real pad-to-cut-out gap 0.247 mm) — leave them, they are not routing errors.

## 5. Enclosure (optional, paste only if you want a case)

> A 190 × 110 × 26 mm rear tray that carries PCB 1 on the front and PCB 2 on four
> 6 mm standoffs 11 mm behind it, with openings for the USB-C connector of the
> SC01 module and a 74 × 49.5 mm aperture lining up with the board window.

## 6. Fab output

* Gerber X2 + Excellon, 2 layers, 1.6 mm, ENIG, black solder mask on the front,
  green mask on the back, white silk both sides.
* The 51 board cut-outs (50 LED apertures + display window) must be **routed
  slots**, not drilled; keep every internal corner ≥ 0.8 mm radius or the fab will
  round them for you.
* BOM/CPL: 50 × `SK6812MINI-E` (LCSC **C5149201** — an *Extended* part at JLCPCB,
  so expect the feeder fee), 4 × 1×12 and 1 × 1×3 2.54 mm SMD headers, 42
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
* Add extra LEDs, capacitors, resistors or a level shifter. The 330 Ω and the
  shifter belong on PCB 2, next to the ESP32.
* Re-number pads. `kLedForPad` (see `README.md`) is written against this numbering.
