# QESSEQ16 top PCB (PCB 1) — front panel

The board that replaces the device's metal front plate: **42 capacitive touch
electrodes** on the player-facing side, **50 reverse-mounted addressable LEDs**
shining through cut-outs in those electrodes, four 1×12 headers for the MPR121s
and one 1×3 header for the LED strip. **Nothing on this board is powered logic** —
no ICs, no regulators, no level shifter, no display connector. Everything else
stays on PCB 2 (AS5600 ×8 + TCA9548A + MPR121 ×4 + the SC01 connectors), which is
a later board built from the same `mech.json` datum.

The board is ordered with a **black solder mask on the front** (the panel face)
and a green mask on the back, white silk both sides. `mech.json` keeps this in
`board.mask` / `board.silk`, and the generator writes it into the KiCad stackup,
so the 3D view and the render show the true colours. Change the values there to
order another colour.

## The three rows

| Row | y (mm) | n | pitch | Ø electrode | what |
| --- | --- | --- | --- | --- | --- |
| T | 37.0 | 10 | 11.4 (half-offset) | 7.0 | `C# D#` · gap · `F# G# A#` · gap · `ENC SEQ` · gap · `KEY PLAY REC` |
| M | 23.0 | 16 | 11.4 | 7.0 | the piano whites from **A**: `A B C D E F G`, then `PREV NEXT M1 M2 M3 F1 F2 F3 F4` |
| B | 9.0 | 16 | 11.4 | 7.0 | `S1` … `S16`, the step pads |

All 42 electrodes are the same Ø7.0 pad on a 11.4 mm pitch, so the 4.4 mm gap
between neighbours is identical in every row.

16 + 16 + 10 = 42, which is exactly the firmware's function count (16 steps,
9 controls, 7 white keys, 3 modes, 2 transport, 5 black keys). Pad 42–47 have no
electrode at all: on the real panel those MPR121 inputs are simply never populated,
which is what the firmware's six "spare" slots always meant.

The top row sits on half-pitch offsets, so each of its buttons falls over the seam
between two buttons of the middle row, and it occupies **seams 2, 3 · 5, 6, 7 ·
9, 10 · 12, 13, 14** of the 15 seams available. That is the keyboard black-key
pattern `XX-XXX-XX-XXX` shifted two seams to the right, which is what a keyboard
starting on **A** looks like once the A# above the first A|B seam is left out: the
row opens with two empty seams, plays `C# D#`, skips the E–F gap, plays `F# G# A#`
(last of the five blacks, over the G|PREV seam), skips the B–C gap, and puts the
five mode/transport buttons in the remaining slots at the right-hand end.
`mech.json` stores exactly these offsets, so the sheet, the DXF and the PCB follow.

## Files

| File | What it is |
| --- | --- |
| `mech.json` | The single source of truth. Every dimension the board is built from, including the per-slot function map. |
| `gen_carrier.py` | Generates everything below; validates `mech.json` first. |
| `fitcheck-1to1.pdf` | **Print this first.** 1:1 front view, 100.000 mm calibration bar, every electrode labelled with its function, plus a pad↔function map. |
| `QESSEQ16-Carrier.dxf` | Outline, 8 magnet holes (with their Ø6 mm copper ring), display window, 4 mounting holes, 5 jack holes, reference circles. Import into ProtoFlow or send to the CNC. |
| `QESSEQ16-Carrier.kicad_pcb` | The placed board: Edge.Cuts, footprints, nets. Opens in KiCad 9 and imports into ProtoFlow. |
| `QESSEQ16-Carrier.kicad_pro` | Board rules (copper-to-edge at the fab minimum, 0.2 mm). |
| `placement.csv` | refdes, side, X/Y from the bottom-left, rotation — for ProtoFlow or a JLCPCB CPL. |
| `render-front.png`, `render-back.png` | What the board looks like; regenerate with the commands below. |
| `PROTOFLOW-BRIEF.md` | The paste-ready brief for ProtoFlow's design step. |

## Regenerate and verify

```sh
cd Hardware/top_PCB
python3 gen_carrier.py            # validate mech.json, write every artefact
python3 gen_carrier.py verify     # re-read DXF + KiCad, cross-check against mech.json

CLI="/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
"$CLI" pcb drc --output drc.rpt --severity-all --units mm QESSEQ16-Carrier.kicad_pcb
"$CLI" pcb render -o render-front.png --side top    --width 1800 --height 1100 QESSEQ16-Carrier.kicad_pcb
"$CLI" pcb render -o render-back.png  --side bottom --width 1800 --height 1100 QESSEQ16-Carrier.kicad_pcb
```

`verify` fails if a magnet hole, mounting hole or jack hole in the DXF is not
exactly where `mech.json` puts it, if the encoder pitch is not what `mech.json`
claims, or if the KiCad file does not hold 50 LEDs / 42 electrodes / 5 headers.
The generator itself refuses an uneven piano (two electrodes closer than one pitch
in the same row), a function index used twice, or anything off the board.

## What is verified, and what is not

Verified here: the generator's assertions (190.000 × 110.000, 24.000 pitch, Ø4.000
magnet holes with their 1.0 mm copper ring, 5 × Ø6.000 jack holes at y 102.3,
42 electrodes covering functions
0–41 exactly once, 50 unique LED indices,
nothing off the board, no two electrodes closer than a pitch), the DXF
cross-check, a KiCad 9 parse, DRC and two 3D renders.

DRC on the current file reports three classes — read them as follows:

| Class | Count | Meaning |
| --- | --- | --- |
| `unconnected_items` | 192 | **Expected.** Nothing is routed yet: that is ProtoFlow's step. |
| `lib_footprint_issues` | 97 | Warning only: the generated footprints have no library behind them. Harmless for fab, gone once ProtoFlow re-links them. |
| `copper_edge_clearance` | 42 | By design, one per pad LED — see below. |

The 42 are the electrode copper that surrounds each LED cut-out. A reverse-mounted
SK6812MINI-E sits in a hole in the board, so the electrode is a ring and its copper
meets the cut-out by construction. The real gap is the **0.247 mm pad-to-cutout** of
the land pattern (above JLCPCB's 0.2 mm minimum), and that is exactly what
`QESSEQ16-Carrier.kicad_pro` sets the board rule to. Every other clearance,
hole-spacing and courtyard check is clean.

**Not verified:** nothing has been fabricated, no part has been placed on a board,
and the mechanical numbers are still the values in `mech.json` — the fit-check print
is what confirms them.

## The fit-check, in one pass

1. Print `fitcheck-1to1.pdf` at 100% (no fit-to-page) and measure the calibration
   bar with calipers: it must read 100.000 mm. If it does not, the print is scaled
   and nothing below it means anything.
2. Lay it on the panel, datums on the outline, and check three things: the 8 knob
   positions against the real knobs, the display window against the glass, and the
   three button rows — each electrode on the sheet is labelled with the function it
   will play.
3. On the top row, check the black-key reading: two empty seams at the left, then
   `C# D#`, one empty seam, `F# G# A#`, one empty seam, `ENC SEQ`, one empty seam,
   `KEY PLAY REC`. Every top button must sit over a seam of the middle row (that is
   the half-pitch offset). If your plate has a different grouping, edit the `off`
   values in the `T` row of `mech.json` — nothing else depends on them.
4. Correct the wrong number (`count` via the `slots` list, `off`, `pitch`, `y`,
   `electrode_d`, the encoder `pitch` / `x0` / `y0`, the display aperture) and re-run
   `python3 gen_carrier.py`.

## Electrical contract

* **LED chain:** strip index `k` (0–49) is the LED the firmware paints for function
  `k`; 0–41 sit behind electrodes, 42–49 behind the knobs. Data comes in on J5 pin 2
  (`LED0` = DIN of LED 0) and chains `DOUT(k) → DIN(k+1)`. `LED_END` (DOUT of LED 49)
  is a dead end by design. J5 is the vertical 1×3 on the left-hand edge, centred in
  the gap between the bottom and middle rows (y 16), pin 1 (5 V) at the bottom.
* **Electrodes:** pad `n` goes to pin `n mod 12 + 1` of header `n / 12 + 1`, so
  J1 = pads 0–11, J2 = 12–23, J3 = 24–35, J4 = 36–41 and J4's remaining six pins are
  the unused MPR121 inputs — leave them unconnected here and ground them on PCB 2.
* **Power:** 5 V and GND on J5 only, 500 mA ceiling (the firmware already caps the
  strip at `setMaxPowerInVoltsAndMilliamps(5, 500)`). 50 LEDs at that ceiling need no
  bulk capacitance on this board; if the strip is ever raised, add 10 × 100 nF and
  one 470 µF.
* **Level shifting and the 330 Ω series resistor belong on PCB 2**, with the ESP32 —
  SK6812 needs ≥3.7 V, so a 3.3 V data line must be shifted there.

## Firmware, when the board exists

`kLedForPad` in `Buttons.cpp` maps pad → strip index. The carrier wires pad `n` to
the function this table names, so it must be replaced when the new panel is fitted
(do **not** flash it before the carrier exists — the current panel uses the current
table):

```c
static const int8_t kLedForPad[NUM_PADS] = {
   0,  1,  2,  3,  4,  5,  6,  7,  // pads  0.. 7  row B, steps 1-8
   8,  9, 10, 11, 12, 13, 14, 15,  // pads  8..15  row B, steps 9-16
  30, 31, 25, 26, 27, 28, 29, 16,  // pads 16..23  row M, A B C D E F G PREV
  17, 18, 19, 20, 21, 22, 23, 24,  // pads 24..31  row M, NEXT M1 M2 M3 F1 F2 F3 F4
  37, 38, 39, 40, 41, 32, 33, 34,  // pads 32..39  row T, C# D# F# G# A# ENC SEQ KEY
  35, 36, 42, 43, 44, 45, 46, 47   // pads 40..47  row T, PLAY REC, then the six empty inputs
};
```

`NUM_LEDS` stays **50** and `LED_PIN` stays **12**; `docs/hardware.md` carries the
same table next to the connector map.

## PCB 2, later

Each knob carries a 23 × 23 mm AS5600 breakout, so the four columns span
3 × 24 + 23 = 95 mm and `x0` 106.5 puts their right edge flush with the board's
right border, as on the prototype (178.5 + 11.5 = 190). That also leaves 3 mm
between the left column and the display module, and the 22 mm knobs still clear
the right edge by 0.5 mm. The knob LEDs sit 13 mm below each axis, 1.5 mm clear of
the breakout's lower edge.

Each of the 8 magnet holes carries a copper ring: `magnet_pad.ring` 1.0 mm, so a
Ø6.0 mm pad with the Ø4.0 mm hole through it, on the front and on the back, mask
open. It has its own net `MAG1` … `MAG8` and is wired to nothing, so the magnet
mount can be read as a capacitive electrode later. The hole is the drill of that
pad, so it is plated; the DXF still shows it as a Ø4 cut circle for the CNC.

Generated from the same `mech.json`, so the four mounting holes and the 8 × Ø4
magnet holes line up by construction: 8 × AS5600 on the 24.000 mm grid, a
TCA9548A, 4 × MPR121 (with the six unused inputs grounded), the SC01 connectors,
the level shifter, the 330 Ω and the capacitance this board deliberately leaves out.
