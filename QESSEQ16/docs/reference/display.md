<!-- section moved from the old README; edit freely -->
_Docs home: [Teensy2048](../README.md) · [Cheat sheet](../cheatsheet.md) · [Glossary](../glossary.md)_

# Display

**Header** (y 0–15): the mode in whole words on the left (`ENCODER 1`, `SEQUENCER 3`, `KEYBOARD 2`; variant 3 reads `CHANNEL SELECT` while its pad overlay is up, and plain ENCMODE always does) and one **temporary message** on the right (2.5 s). Every message names the parameter that just moved and its value in full words — `Pattern Length 16`, `Accent Velocity 90`, `Kit Map GM` — never the 4-character main-screen code (`LEN`, `ACC`, `PROB`). A **scale change** announces only its mood (`Scale Happy`, `Scale Sad`), because the knob's own value line already shows which scale is selected. An open page takes the left slot (`ARP ORDER`, `GENERATOR`, `DRUM PATTERN`, `STRUM ADDS`, `PROBABILITY`, `CC CONFIG`). The band is 128 px (21 characters); a message too long for it is pinned to the left edge so its head stays readable instead of running off-screen. KEYMODE4 also keeps a **persistent right header** (the progression `V vi > I IV`; after `M3`/`F1`/undo it reads the written progression, `I V vi IV +8`); the 128 px strip overlays it with a transient and uncovers it again, while the panel keeps it in its slot and announces on the info stripe  
**Main screen** (y 16–63):
- Encoder grid 4×2: labels (top) + values (bottom) — **ENCMODE 1/2/4 replace both text rows** with the dial grid above (value inside the ring, CC number under it). Open pages name their own knobs: on the **DRUM page** the OLED encoder captions are explicit (`GENRE · VAR · FILL % · MOT %`, `KICK LN` / `KICK 1ST` / `KICK AMT` / `KICK %` / `KICK F%` / `KICK MOT` and their lane variants, `SNARE 2`), and the SC01 panel shows every caption in whole words (`VARIATION`, `LINE`, `FIRST HALF`, `AMOUNT`, `PROBABILITY %`, `FILL %`, `MOTION %`, `PERCUSSION`), wrapping a wide caption onto a second line inside its cell instead of abbreviating it
- Control button labels: row1 PREV NEXT M1 M2 M3, row2 M1 M2 M3 M4 (the **DRUM page** F row reads **GROOVE · VARY · FILL % · MOTION %**, the armed set filled on the panel and lit on its pad; with the page closed on a DRUM track the OLED F row reads **`--- · RATCH · ACC · PROB`** and the SC01 panel shows **`--- · RATCHET · ACCENT · PROBABILITY`** — F2 = RATCHET, F3 = ACCENT, F4 = PROBABILITY) (KEYMODE4 labels NEXT as **EMB** — the sticky EMB menu, and SEQMODE4 labels it **TAP** — the tap-tempo key; ENCMODE 1/2/4 label row2 with each CC bank's row-flavor — **DIAL / LEVEL / ENV / LFO** — and the armed bank is filled; ENCMODE3 keeps the plain **F1–F4** channel-picker row, its ENC5–8 values show the live CC numbers per bank, and its `PREV` reads **CONFIG** — the `CC CONFIG` page key that exists on that page alone; SEQMODE4 labels `PREV` as **MUTE** — the latched mute page, filled while it is up). **ENCMODE 1/2/4 draw no legend at all** — the dials take the whole band

Paged I2C write (1 page per `displayUpdate()` call, ~4 ms @ 400 kHz) to avoid blocking MIDI pump.

## SC01 panel (480 × 320)

The same content, laid out for the panel and with two things the 128 px strip has no room for.
There is **no mode row**: the family is named in the header (as on the strip) and the three mode
pads switch it.

| Band | y | |
|---|---|---|
| header | 0–35 | the page's name at 16 px; the right slot at 12 px carries the persistent note, and the temporary message no longer takes it |
| cells | 37–166 | one rounded black card directly under the header: 4 × 120 by two rows of 65, a 10 px caption over a 16 px value |
| step lane | 168–195 | sixteen chips, 27 × 22 with the pad's own number (1–16) inside, 3 px of air above and below: the encoder bank's channel edged in cyan, the edited track's channel filled in cyan, the keyboard's channel underlined, a white number where the step carries notes, the playhead marked inside its square |
| help row | 197–234 | the page's pictogram over the bars readout in the icon column, the page's name and one line saying what the page is for, with the temporary message on the right of the name line |
| legend | 236–313 | three rows of chips, 3 + 3 + 4 columns; the first row's third column has no button and is the keyboard legend (`scrKeyLegend()`): a dim `KEYS` caption over one word saying what the key row is doing |

Every band runs **full bleed**: the knob card, the step lane, the help row and the legend all use
x 0–479 instead of sitting inside a margin, so the 12 px the gutters used to take go to the content
(a cell is 120 px wide with a 108 px text box, the legend chips 154 and 114 px). Text keeps its own
inset inside the elements; only their borders reach the screen's edge.

The panel keeps the pre-redesign theme: **white values on black**, dark grey cards and chips
(`#1C1C1C`), crisp hairlines, light grey captions, and cyan reserved for what is live — the
accented chip, the lane's channel marks, the playhead, the dial pointer, the curves and the temporary
message on the info stripe. One **teal** sits beside it for inventory rather than activity: the inner
ring that says a bar already holds something.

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

The help row's icon column is two lines in an 80 px slot: the page's pictogram 12 px tall on the
first (a page that needs its own mark gets one: **two three-note chords and the arrow between
 them** for the KEYMODE4 progression on the `EDIT` row and on `KEYBOARD 4` (`HICON_CHORD`), a
**train of four cogwheels** (two 11 px and two 9 px, a pixel apart, the smaller pair
raised two pixels so it zigzags — 40 × 12 px) for the
ENCMODE3 lane page, whose header reads `MOTION Ch n Lane c` (`HICON_GEAR`),
a **200°–340° speedometer with its graduations** at icon scale (nine marks, every third longer, the
needle on the page's boot rung) for SEQMODE3's pattern page (`HICON_SPEEDO`, keyed on
`seq3PageActive()` rather than on the header, because that page's `CHANNEL SELECT` picker shares
its label with the other two families),
a **platter beside a two-fader strip** for the SEQMODE4 tempo row, whose header reads
`SEQUENCER 4` (`HICON_DECK`), and **four note heads with their short stems** for the ARP page and
every one of its sub-pages, whose headers all begin `ARP` (`HICON_ARP`): the page is a chord's notes
played in turn, so the heads *are* the walk, one per note in the order it takes them — climbing for
`UP`, falling for `DOWN`, turning at the top for `UPDOWN`, scattered for `RANDOM` and `RANDOM2` (the
same shuffle rerolled, so the same mark), both ends and then a step in for `OUTIN`, the middle pair
and then the ends for `INOUT`. `CONV` and `DIV` walk the same notes and differ only in which side of
the pivot the next one comes from, so they are **two arrows closing on / opening from the pivot's
own tick** instead. The mark follows the order that is really playing — the `MODE` knob's nine
shapes, or the F1 `ORDER` knob when it names one of its own (`seqArpWalkOf()`, the engine's own
resolution)), the bars readout on the second (`scrBarChips()`: four rounded 11 px squares 6 apart, radius
2 — the lane chips' rounding, scaled down). The readout is always **four** squares, drawn like a
lane chip: the bars the thing under the hand really has are outlined bright and the rest stay dim
(`#292929`), so a 16-step note pattern reads as one real square beside three dim ones and a 64-step
lane as four, and the row never changes size. A bar with **something written in it carries the
lane's inner ring in teal** (`#00B0B0`; black on the accent fill, so it stays visible while that bar
plays), the bar the playhead is in is **filled cyan**, and the bar an armed live take
will record into **pulses** (250 ms half period): recording marks the playhead's bar, an armed take
the next one the transport reaches — wrapping onto the pattern's head — and a stopped transport
starts at the head. What it counts depends on the family: in **SEQMODE** it is the edit track's
**note pattern** (`LEN`), in **every KEYMODE variant** it is the **keyboard channel's own sequence**
(the key row writes sequence N, so the bars follow the keyboard's channel), and on the **lane page**
(`ENCMODE3`) it is the selected **CC lane's own `LEN`**, which is independent of the pattern (a
4-step lane shows one real square even inside a 64-step pattern). Only the fill follows the
transport — stopped, no square is lit — and a page with no bar count (plain ENCODER 1/2/4, the
device settings page) leaves the line empty.

The **top legend row's third column** has no button, so it is the **keyboard legend**: a dim `KEYS`
caption over one word saying what the key row is doing — `NOTES` for free keys, `CHORDS` while the
chord engine runs (KEYMODE2 and KEYMODE4 share it), `DRUMS` when the keyboard channel is a DRUM
track, `CHANNEL` while the KEYMODE3 picker owns the pads. The key row is live on every page, so the
cell follows the keyboard's own state rather than the page's.

**Boot page.** While the board brings itself up the panel shows the bring-up report in the cells
and the lane, and the maker's mark — the round `wipidim` badge — in the **page's bottom-right
corner** (a 140 px square, `x 332–471`, from `y 172` down: it takes the three legend rows and,
above them, the right end of the step lane and of the info stripe — bring-up has no button labels
to name, and the mark is worth more there than the readout it hides for those few seconds; the
disc inside the square is 120 px across). The badge **turns on the spot** while the load lasts: 6°
a frame, 50 ms apart, so one turn takes 3 s. The rate is deliberate — the ring and the two sets of
wave arcs are almost the same at 0° and at 180° (only the wordmark is not), so a faster turn read
as two identical halves rather than a revolution; at this rate the lettering is slow enough to
follow. The page stays up for 3 s **after `setup()` returns** (`bootHandoff()` counts from the first pass of `loop()`) — long enough for the mark to
go round twice. `loop()` turns it (`scrBootLogoStep()`, called while the boot page is up) and
every stage's report puts it back up at the angle it is on (`scrBootLogoShow()`), so it never
snaps to the top. The picture is two 1-bit planes at two
samples per panel pixel (`fonts/logo_wipidim.h`, generated by `tools/logo_bitmap.py` from
`tools/Logo.jpeg`): the **disc**, drawn in the card's `#1C1C1C` so the badge reads as a disc on
the black page, and the **white ink** of the arcs and the wordmark. A frame samples the source
backwards about the centre, so the turn leaves no hole, and draws each row as the runs it is
made of (a dozen short lines a row, no sprite in RAM). The corner is the **page's** own:
`scrBootLogoEnd()` paints the whole square back to the page colour — a band repaint alone used to
leave a grey arc of the disc in the one-pixel gaps between the bands, which no repaint owns — and
then marks the lane, the help row and the legend band stale, so all three come back with their own
chips and text in the next `scrUpdate()`, with the rest of the page (`refreshMainScreen()`).

A step costs two lane chips, not the screen: `scrStepLane()` compares against what is already
drawn and is a no-op on the 128x64 strip. The lane re-reads the three channels on every pass, so an
encoder or keyboard channel move repaints it as well, not only a sequencer one.
