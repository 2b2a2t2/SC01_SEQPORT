# QESSEQ16 bottom PCB (PCB 2) — module backplane

The board behind PCB 1. It carries the modules, not chips:

| Part | Count | Size (from the product photos) |
| --- | --- | --- |
| AS5600 magnetic encoder board | 8 | 23.0 × 23.0 mm, 7 pads |
| TCA9548A I2C multiplexer board | 1 | 31.5 × 21.6 mm, 24 pads |
| MPR121 touch controller board | 4 | 31.0 × 20.5 mm, 18 pads |
| Header sockets for PCB 1 | 5 | J1–J4 = 1×12, J5 = 1×3, both 2.54 mm |
| Header for the SC01 extended IO | 1 | J6 = 1×8, 2.54 mm |
| WT32-SC01 Plus screen | 1 | D1 = 92 × 60 mm body, 4 × Ø2.3 mm holes, `PCB2:SC01Plus` |
| 3.5 mm stereo jack | 5 | J7–J11 = PJ366ST, 10 × 14.8 mm keep-out, pads T R S |

The breakouts hang on their pin headers, so no screw passes through this board and
their own mounting holes are not drilled. The body of every module and socket is
drawn at true size on the silkscreen (0.25 mm inside the board edge) and as a REF
outline in the DXF, so the assembler sees where each board sits.

The silkscreen also carries the labels: `U1 AS5600` … `U9 TCA9548A` … `U13 MPR121`
in the middle of each body. The AS5600 pin names fill its middle, so its name runs
flat in the free band above the top pin row (`name_dy` 7.5 mm) and a small `+`
cross (`chip_mark` 1.2 mm arms) marks the chip centre, where the magnet sits. The pin name sits beside every pad at 0.8 mm: flat and
stepped across the row on the AS5600, vertical on the TCA9548A and the MPR121
boards so a 2.54 mm row can hold a three- or four-letter name. The socket pin
numbers 1–12 stay flat under J1–J4, and `5V` / `DIN` / `GND` flat beside J5. J6
takes vertical names too: `5V GND IO1…IO6` run up from its pads, with
`J6 SC01 EXT IO` flat below them. The jacks J7–J11 carry their name inside the
keep-out, `J7 PJ366ST` … `J11 PJ366ST`, with `T R S` flat above their pads. Their
keep-out is drawn on `F.CrtYd`, and the silkscreen outline of the keep-out leaves
out every edge that would come closer than 0.6 mm to one of the wide jack pads —
that is the sleeve side, where the S pad sits 0.2 mm from the edge. So each jack
shows three silk sides, and the open side is the sleeve tab. DRC stays clean:
25 `lib_footprint_issues` and 110 unconnected pads, no silk warning.

Each MPR121 board sits on the same x as its own 1×12 socket (U10 over J1, U11
over J2, and so on), so its 12 electrode pins are straight above the socket pins
and the twelve runs are short verticals. The generator fails if they are not.
The TCA9548A board sits under the left AS5600 column (U1/U2), 0.50 mm below it,
with its left edge on U1's left edge (x 95.00) and 3.00 mm right of the display
body: its channel
pins face up toward the encoder boards and its control pins face down toward the
sockets. It has all 24 pins on its two long edges and nothing on the short
sides: `VIN GND SDA SCL RST A0 A1 A2 SD0 SC0 SD1 SC1` along the lower edge, and
the pairs 2–7 along the upper edge.

Every module is a set of 2.54 mm pins in a socket, so PCB 2 needs no module
soldering — the modules plug in and can be swapped.

The outline, the R3 corners and the four Ø3.2 mm M3 holes are the same as PCB 1,
so the two boards stack in the same enclosure and use the same datum (origin
bottom-left, front view, +Y up).

## What is fixed and what is a guess

Fixed: the 8 encoder positions. Each AS5600 board sits on a knob centre
(`encoders.x0` 106.5, pitch 24.0, `y0` 61.3, two rows), so its chip faces the
magnet that passes through PCB 1's Ø4.0 mm magnet hole. The generator fails if a
chip is not on a knob centre.

Fixed: the four sockets for PCB 1 sit on PCB 1's own pad positions — J1–J4 at
x 28 / 74 / 120 / 166, y 3.5, and J5 at x 3.5, y 16, turned 90°. If the two
boards ever mate through ribbon cable instead, these move and nothing else does.

A guess: the pad positions inside each module footprint. They come from the
three product photos in `../` and assume the common 2.54 mm pitch — they were not
measured with calipers. Correct them in `mech.json` (`modules.*.strips`) and
re-run the generator; the sheet, the DXF and the board all follow.

A guess: the AS5600 chip sits on the module centre (`chip_dx` / `chip_dy` = 0).
The photo shows the QFN a little left of centre, so measure it: if the chip is
off-centre, set `chip_dx` / `chip_dy` and the placement moves the whole module so
the chip is still on the magnet.

## Files

| File | What it is |
| --- | --- |
| `mech.json` | Single source of truth: board, module footprints, placements, net names. |
| `gen_backplane.py` | Generates everything below; validates `mech.json` first. |
| `fitcheck-pcb2-1to1.pdf` | **Print this first.** 1:1 board view with every module outline, plus a page with the three module footprints alone. |
| `PCB2-Backplane.dxf` | Outline, board and display holes, socket pads, REF outlines of every module body. |
| `PCB2-Backplane.kicad_pcb` | The placed board: Edge.Cuts, module footprints, sockets, nets. No routing yet. |
| `placement.csv` | refdes, value, footprint, side, X/Y from the bottom-left, rotation. |
| `render-front.png` | Module side of the board. |

## Regenerate and check

```sh
cd Hardware/bottom_PCB
python3 gen_backplane.py            # validate mech.json, write every artefact
python3 gen_backplane.py verify     # re-read DXF + KiCad, cross-check the counts

CLI="/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
"$CLI" pcb drc --output drc.rpt --severity-all --units mm PCB2-Backplane.kicad_pcb
"$CLI" pcb render -o render-front.png --side top --width 1800 --height 1100 PCB2-Backplane.kicad_pcb
```

`gen_backplane.py` refuses a board that is not buildable: a module off the
outline, two modules that overlap, a pad pair closer than 0.2 mm, a board or
display hole that hits a pad, a module under the display body, or an
AS5600 chip off a knob centre. All of those pass right now.

DRC reports 18 `lib_footprint_issues` (the generated footprints have no library
behind them — warning only) and 108 unconnected pads (nothing is routed). No
clearance, hole or silk violation.

## The layout

The module face of PCB 2 looks at PCB 1, so it is seen from the same side as PCB
1's front. The numbers below are PCB 1's numbers — there is no mirror.

| Ref | What | x | y |
| --- | --- | --- | --- |
| U1–U8 | AS5600, channels 0–7 | 106.5 / 130.5 / 154.5 / 178.5 (columns) | 61.3 / 85.3 (rows) |
| U9 | TCA9548A | 110.75 | 38.5 |
| U10–U13 | MPR121, groups 0–3 | 28 / 74 / 120 / 166 — one per socket | 16.0 |
| J1–J4 | electrode sockets, PCB 1 | 28 / 74 / 120 / 166 | 3.5 |
| J5 | +5 V, LED data, ground | 3.5 | 16.0 (90°) |
| J6 | SC01 Plus Extended IO, 1×8 | 74.0 | 37.0 |
| D1 | WT32-SC01 Plus screen, footprint `PCB2:SC01Plus` | 46.0 | 71.75 (body centre) |
| — | the four screen holes, Ø2.3 NPTH, are pads of D1 | 8.43 / 83.57 | 46.06 / 97.45 |
| J7–J11 | 3.5 mm stereo jacks, turned 90° | 102.540 / 120.495 / 138.450 / 156.405 / 174.360 | 102.3 (keep-out 14.83 × 10.0, y 97.3 … 107.3) |

The display module bolts to this board, not to PCB 1. It is a WT32-SC01 Plus. The
datasheet drawing (page 10, Fig.2) gives a 60 × 92 mm body with a 49.56 × 74.04 mm
active area and four Ø2.3 mm holes on a 51.39 × 75.14 mm pattern. We mount it in
landscape, so the pattern comes out 75.14 mm across the board and 51.39 mm up it.
The holes sit on the window centre (46, 71.75). PCB 1 carries only the window. The
screen is one KiCad footprint, `PCB2:SC01Plus`, ref `D1`: it holds the four Ø2.3 mm
NPTH pads, the 92 × 60 mm body and the 74 × 49.5 mm window on `F.Fab`, the casing
outline on `F.SilkS` (kept 0.25 mm off the left board edge), a `F.CrtYd` courtyard
and the label `D1 SC01 PLUS` on the silkscreen. The
window (74 × 49.5 at 9, 47) and the body size are copied from `../top_PCB/mech.json`
and the generator fails if they drift apart. Nothing else may sit under the body.

## J7 to J11, the 3.5 mm jacks

The AS5600 grid has moved down until it almost touches the TCA9548A board: U1's
bottom edge (y 49.80) is 0.50 mm above U9's top edge (y 49.30), and the two rows
now sit at y0 61.3 and 85.3. That leaves a free strip from y 96.8 (the top edge of
the upper AS5600 row) to the board edge at y 110, and from x 92 to the edge of the
top-right M3 hole at x 184.9. Five PJ366ST stereo jacks sit in it, all at y 102.3
and turned 90°, 0.50 mm above the AS5600 boards, with 2.70 mm to the top edge:
x 102.540, 120.495, 138.450, 156.405 and 174.360. The generator fails if a keep-out
touches another part.

Pad pattern and holes, from the Thonkiconn drawing and the KiCad PJ366ST
footprint: pads T, R, S in one line, 8.30 mm from T to R and 3.10 mm from R to S,
each 2.6 × 1.5 mm with a 1.6 × 0.6 mm oval slot. Hole centres, board space:

| Ref | x | T | R | S |
| --- | --- | --- | --- | --- |
| J7 | 102.540 | 107.460 | 99.160 | 96.060 |
| J8 | 120.495 | 125.415 | 117.115 | 114.015 |
| J9 | 138.450 | 143.370 | 135.070 | 131.970 |
| J10 | 156.405 | 161.325 | 153.025 | 149.925 |
| J11 | 174.360 | 179.280 | 170.980 | 167.880 |

All pads sit on y 102.3. The mounting origin is the bushing centre, so the 6 mm
panel holes in PCB 1 go at the x above, on y 102.3.

Why turned 90°: the pad line is 11.4 mm long and 12.9 mm with the pad widths, and
the free strip is only 10.5 mm deep. Turned 90° the pads run along the edge and
the 10.0 mm keep-out depth fits. The keep-out is 14.83 mm along the edge, because
that is what the part needs around the bushing.

Clearance, keep-out to keep-out, all with y 97.3 … 107.3. Every gap is the same,
3.125 mm: display body to J7, J7–J8, J8–J9, J9–J10, J10–J11, and J11 to the edge
of the top-right M3 hole. The boxes are:

| Ref | x |
| --- | --- |
| J7 | 95.125 … 109.955 |
| J8 | 113.080 … 127.910 |
| J9 | 131.035 … 145.865 |
| J10 | 148.990 … 163.820 |
| J11 | 166.945 … 181.775 |

To the AS5600 boards (their top edge is y 96.8) every jack is 0.50 mm away. Pad to
pad: the nearest pad of a jack is 6.56 mm from its neighbour's pad (T to S), and
13.20 mm from any other part (J9.R to U4.GPO).

Every AS5600 chip is exactly under a PCB 1 magnet hole: the generator reads
`../top_PCB/mech.json` and fails if a chip is not on one of the eight knob
centres. Channel `c` = column `c // 2`, row `c % 2`. Group `g` matches the PCB 1
header: J1 = pads 0–11 = MPR121 U10, J4 = pads 36–47 = U13, whose last six inputs
stay unused and are grounded here.

## Nets

* `5V` — J5 pin 1 to the TCA9548A's `VIN`.
* `3V3` — J5 has no 3.3 V pin; PCB 1's LED data is 5 V. The 3.3 V rail for the
  encoders and the touch boards comes from the Teensy link, which is not placed
  yet. This is the first open item.
* `SDA` / `SCL` — the main bus, TCA9548A upstream side to the Teensy, plus the
  four MPR121 boards.
* `SDA_C0..7` / `SCL_C7` — one pair per mux channel, each to one AS5600.
* `ELEg_nn` — electrode `nn` of group `g`, from the PCB 1 socket to the matching
  MPR121 pin. 48 of them.
* `IRQ0..3`, `ADDR0..3` — per MPR121 board. `ADDR` sets 0x5A…0x5D.
* `LED_DATA` — J5 pin 2 to the Teensy, with a 3.3 V→5 V level shifter in between
  (on this board, not placed yet). The 330 Ω series resistor is R1 on PCB 1.
* `TCA_RST`, `ANA0..7`, `GPO0..7` — wired but not used yet; the encoders are read
  over I2C, so `ANA`/`GPO` are spare.
* `J7_T` … `J11_S` — three pads per jack, one net each. They are not wired to
anything yet.
* `EXT_IO1..6` — J6 pins 3–8, the WT32-SC01 Plus Extended IO lines (GPIO 10 11 12
  13 14 21). J6 pins 1 and 2 are `5V` and `GND`, so the screen can feed the board
  or take 5 V from it. The order is the datasheet Tab.2 order.

## J6, the SC01 extended IO header

The screen's own Extended IO connection is an 8-pin 1.25 mm plug on the bottom of
the module (datasheet Fig.1 and Tab.2). J6 is the matching 2.54 mm header on this
board, so the link is a 1.25 mm 8-pin to 2.54 mm 8-pin lead. J6 sits in the free
band between the display body (its lower edge is at y 41.75) and the second
MPR121 board (U11, body top at y 26.25), straight above U11: 20.3 × 2.54 mm box
from x 63.84 to 84.16, y 35.73 to 38.27. It is clear of the display holes, the
board holes and every module, and the generator fails if it is not.

## Next steps

1. Print `fitcheck-pcb2-1to1.pdf` and put each module on its 1:1 outline. Fix any
   pad or hole that misses, and measure the AS5600 chip offset.
2. Place the Teensy 4.1 (or the ribbon pads to it) and the level shifter.
3. Route: 5 V, 3.3 V, ground, the main I2C bus, then the eight channel pairs.
4. Only then a ProtoFlow brief, like PCB 1 has.
