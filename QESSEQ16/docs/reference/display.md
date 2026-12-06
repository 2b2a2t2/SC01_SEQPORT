<!-- section moved from the old README; edit freely -->
_Docs home: [Teensy2048](../README.md) · [Cheat sheet](../cheatsheet.md) · [Glossary](../glossary.md)_

# Display

**Header** (y 0–15): the mode in whole words on the left (`ENCODER 1`, `SEQUENCER 3`, `KEYBOARD 2`; variant 3 reads `CHANNEL SELECT` while its pad overlay is up, and plain ENCMODE always does) and one **temporary message** on the right (2.5 s). Every message names the parameter that just moved and its value in full words — `Pattern Length 16`, `Accent Velocity 90`, `Kit Map GM` — never the 4-character main-screen code (`LEN`, `ACC`, `PROB`). A **scale change** announces only its mood (`Scale Happy`, `Scale Sad`), because the knob's own value line already shows which scale is selected. An open page takes the left slot (`ARP ORDER`, `GENERATOR`, `DRUM PATTERN`, `STRUM ADDS`, `PROBABILITY`, `CC CONFIG`). The band is 128 px (21 characters); a message too long for it is pinned to the left edge so its head stays readable instead of running off-screen. KEYMODE4 also keeps a **persistent right header** (the progression `V vi > I IV`; after `M3`/`F1`/undo it reads the written progression, `I V vi IV +8`); the 128 px strip overlays it with a transient and uncovers it again, while the panel keeps it in its slot and announces on the info stripe  
**Main screen** (y 16–63):
- Encoder grid 4×2: labels (top) + values (bottom) — **ENCMODE 1/2/4 replace both text rows** with the dial grid above (value inside the ring, CC number under it)
- Control button labels: row1 PREV NEXT M1 M2 M3, row2 M1 M2 M3 M4 (KEYMODE4 labels NEXT as **EMB** — the sticky EMB menu; ENCMODE 1/2/4 label row2 with each CC bank's row-flavor — **DIAL / LEVEL / ENV / LFO** — and the armed bank is filled; ENCMODE3 keeps the plain **F1–F4** channel-picker row, its ENC5–8 values show the live CC numbers per bank, and its `PREV` reads **CONFIG** — the `CC CONFIG` page key that exists on that page alone). **ENCMODE 1/2/4 draw no legend at all** — the dials take the whole band

Paged I2C write (1 page per `displayUpdate()` call, ~4 ms @ 400 kHz) to avoid blocking MIDI pump.

## SC01 panel (480 × 320)

The same content, laid out for the panel and with two things the 128 px strip has no room for.
There is **no mode row**: the family is named in the header (as on the strip) and the three mode
pads switch it.

| Band | y | |
|---|---|---|
| header | 0–35 | the page's name at 16 px; the right slot at 12 px carries the persistent note, and the temporary message no longer takes it |
| step lane | 37–64 | sixteen chips, 25 × 22 with the pad's own number (1–16) inside, 3 px of air above and below: the encoder bank's channel edged in cyan, the edited track's channel filled in cyan, the keyboard's channel underlined, a white number where the step carries notes, the playhead marked inside its square |
| cells | 66–195 | one rounded black card: 4 × 117 by two rows of 65, a 10 px caption over a 16 px value |
| help row | 197–234 | pictogram, the page's name and one line saying what the page is for, with the temporary message on the right of the name line |
| legend | 236–313 | three rows of chips, 3 + 3 + 4 columns |

The panel keeps the pre-redesign theme: **white values on black**, dark grey cards and chips
(`#1C1C1C`), crisp hairlines, light grey captions, and cyan reserved for what is live — the
accented chip, the lane's channel marks, the playhead, the dial pointer, the curves and the temporary
message on the info stripe.

A knob turn's announcement belongs to the **info stripe**, not the header: its right side carries
the temporary message right-aligned on the page name's line, so the header's persistent note stays
untouched. A message too wide for the box keeps its head and is cut at its last space; the
description below it keeps its full width. There is no step counter in the header (`TRACK 02 - STEP
08/16`): the lane's playhead and the pads already say which step is running.

The step lane is the exception to the chip grey: a square is the page's black inside its outline, so
the row reads as sixteen pads on the page. Each square carries its own pad number, and **all three
channel marks apply at once in every mode**: the encoder bank's channel is edged in cyan (drawn in
black where the square is already lit, so the outline stays visible), the sequence's edit channel is
filled cyan, and the keyboard's channel has its number underlined — the KEYMODE3 lock, which binds
the encoder and the keyboard to the sequence's channel, puts all three on the same square. A step
that carries notes has its number drawn white instead of grey, and the playhead is a bar at the
bottom of its own square. The help row's information strip is black as well, drawn
as its hairline outline only, so the pictogram and the page description sit on the page rather
than on a second grey card. The legend's chips follow it: an unarmed chip is black inside its
`#4A4A4A` outline, so the grey `#1C1C1C` is left only to the level-bar tracks.

A step costs two lane chips, not the screen: `scrStepLane()` compares against what is already
drawn and is a no-op on the 128x64 strip. The lane re-reads the three channels on every pass, so an
encoder or keyboard channel move repaints it as well, not only a sequencer one.
