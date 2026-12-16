# Drum styles: review sheet

The DRUM page (M2 on a DRUM track) ships 41 styles. Each style has four lanes:
**KICK, SNARE, HAT, PERC**. Each lane has two authored lines, **A** and **B**,
plus two modes: **VARY** (a seeded chop of line A, built at play time) and **OFF**.
The lane knobs (`ENC5`..`ENC8`) pick A, B, VARY or OFF, so one style makes
4x4x4x4 = 256 patterns. `ENC1` picks the style, `ENC2` the bar-end fill, `ENC3`
the ghost density, `ENC4` the accent chance; on the **F1 GROOVE** page
`ENC5`..`ENC8` set the **Vary 1st-half switch** of each lane (LOCKED = steps
0..7 of every bar stay on line A, OPEN = moves may change them too except the
core kick / snare anchors); on the **F2 VARY** page `ENC1`..`ENC4` set the
**Vary amount** of each lane (0..3 moves per bar) and `ENC5`..`ENC8` its
**Vary probability** (0..100 % per loop); on the **F3 FILL %** page row 2
`ENC5` is the **Snare 2** knob (0..100 %, default 100).

The screen labels name each job. The F row reads **GROOVE · VARY · FILL % ·
MOTION %** while the DRUM page is open (the armed set is filled on the panel
and lit on its pad). On the 128x64 OLED the short codes are: encoder row 1
reads **GENRE · VAR · FILL % · MOT %** on the base row and F1, **KICK AMT ·
SNR AMT · HAT AMT · PERC AMT** on F2, **KICK F% · SNR F% · HAT F% · PERC
F%** on F3, and **KICK MOT · SNR MOT · HAT MOT · PERC MOT** on F4; row 2
reads **KICK LN · SNARE LN · HAT LN · PERC LN** on the base row (the line
selector), **KICK 1ST · SNR 1ST · HAT 1ST · PERC 1ST** on F1 (values
**LOCKED** / **OPEN**), **KICK % · SNR % · HAT % · PERC %** on F2 (Vary
probability), and **SNARE 2** on F3 ENC5. The SC01 panel shows every caption
in whole words, with no short form: **GENRE · VARIATION · FILL % · MOTION %**
on the base row and F1; **KICK LINE · SNARE LINE · HAT LINE · PERCUSSION
LINE**; **KICK FIRST HALF · SNARE FIRST HALF · HAT FIRST HALF · PERCUSSION
FIRST HALF**; **KICK AMOUNT · SNARE AMOUNT · HAT AMOUNT · PERCUSSION
AMOUNT**; **KICK PROBABILITY % · SNARE PROBABILITY % · HAT PROBABILITY % ·
PERCUSSION PROBABILITY %**; **KICK FILL % · SNARE FILL % · HAT FILL % ·
PERCUSSION FILL %**; **KICK MOTION % · SNARE MOTION % · HAT MOTION % ·
PERCUSSION MOTION %**; and **SNARE 2**. A caption wider than the cell wraps
onto a second line (for example `PERCUSSION` over `AMOUNT`), never cut
short.

This sheet is for reading the lines by hand. It is generated from the tables in
`DrumTables.h` (the tables `Drum.cpp` plays), so the characters are exactly what
the firmware stamps into the steps. The sheet prints lines A and B; a VARY line is
generated and is described in "The VARY lane" below.

## The list

| # | Style | Bars | What it is |
|---|-------|------|------------|
| 01 | **HOUSE** | 1 | Four on the floor, open hat on the offbeats, congas answering. |
| 02 | **TECHNO** | 1 | Driving kick, offbeat open hat, tom stabs and cowbell on B. |
| 03 | **BREAKS** | 4 | Think (bars 1-2) into Apache (bars 3-4), transcribed. |
| 04 | **HIPHOP** | 1 | Laid-back kick, ghost snares, lazy congas. |
| 05 | **TRAP** | 1 | Sparse kick, 16th hat line, 808 cowbell. |
| 06 | **JUNGLE** | 4 | Two-step: kick on 1 and the & of 3, snare on 2 and 4; chopped break on B. |
| 07 | **FUNK** | 4 | Funky Drummer: one-handed 16th hats, open hats on the e of 2 and 4. |
| 08 | **ROCK** | 1 | Straight backbeat, ghosted 16ths, cowbell and tom fill. |
| 09 | **JAZZ** | 4 | Fast swing: six-note ride 1 / 2 / 2a / 3 / 4 / 4a, hat foot on 2 and 4 on the short closed-hat voice `h`, comping snare (NMEA Set D). |
| 10 | **LATIN** | 4 | Son clave on the snare lane, conga tumbao. |
| 11 | **AFRO** | 1 | 3-2 feel, conga conversation. |
| 12 | **ELECTRO** | 1 | Machine kick, clap backbeat, cowbell. |
| 13 | **DNB** | 4 | Two-step: kick on 1 and the & of 3, snare on 2 and 4, ride 8ths, chop on B. |
| 14 | **GARAGE** | 4 | 2-step shuffle: swung hats, skipped kick. |
| 15 | **PUNK** | 1 | Fast straight 8ths, plain backbeat. |
| 16 | **SKA** | 1 | Offbeat skank, cowbell on the up-beats. |
| 17 | **DISCO** | 1 | Four on the floor, open hats, conga groove. |
| 18 | **REGGAE** | 4 | Steppers: kick on every beat, claves on the ONE, open hat + cowbell on the 4&. |
| 19 | **DRILL** | 2 | Half-time snare, 3-3-2 hats, sliding 808s (cheat sheet). |
| 20 | **BOOMBAP** | 2 | Swung 16ths, hard snare on 2 and 4 (cheat sheet). |
| 21 | **LOFI** | 2 | Lazy swing, soft kick, ghosted off-beat hats (cheat sheet). |
| 22 | **POP** | 2 | Kick and snare backbeat, steady 8th hats, clap on the snare (cheat sheet). |
| 23 | **RNB** | 2 | Laid-back swing, 16th hats with ghosts, clap on 2 and 4 (cheat sheet). |
| 24 | **JERSEY** | 2 | Five-kick pattern, claps on 2 and 4 (cheat sheet). |
| 25 | **AMAPIANO** | 2 | Soft four-on-the-floor, busy shaker, skipping rim (cheat sheet). |
| 26 | **DUBSTEP** | 2 | Half-time snare on 3, sparse kick, room for the bass (cheat sheet). |
| 27 | **REGGAETON** | 2 | Dembow: kick on every beat, snare on the 3-3-2 off-beats (cheat sheet). |
| 28 | **BOSSA** | 1 | Bossa nova: cross-stick clave on the rim, surdo kick, quarter hats, congas on the offbeats (Lumbeat). |
| 29 | **SAMBA** | 1 | Samba: surdo kick, rim 16ths, shaker and congas on the last 16th of each beat (Lumbeat). |
| 30 | **SON** | 2 | Son clave 3-2 over a conga tumbao, two bars (Lumbeat). |
| 31 | **RUMBA** | 2 | Rumba clave 3-2 (third stroke late) over congas and shaker (Lumbeat). |
| 32 | **CHACHA** | 1 | Chachacha: cowbell quarters, guiro 8ths, claves on the pulse, low conga on the 4& (Lumbeat). |
| 33 | **HARDROCK** | 1 | Half-time heavy rock: backbeat on 3 only, 8th hats, cowbell and a tom pickup (Lumbeat). |
| 34 | **POPROCK** | 1 | Driving pop rock: doubled kick on 1 and 3, even 8th hats, cowbell on the offbeats (Lumbeat). |
| 35 | **FUSION** | 1 | Linear jazz-funk: kick, snare and hats take turns; cowbell marks the 8ths (Lumbeat). |
| 36 | **NEOSOUL** | 1 | Neo-soul funk: snare ghost notes around the backbeat, 8th hats, cowbell and congas (Lumbeat). |
| 37 | **BOOGIE** | 1 | Open-hat boogie: open hats on the & of 2 and 4, offbeat kick, cowbell on the quarters (Lumbeat). |
| 38 | **SALSA** | 2 | Son clave 2-3 on the rim, conga tumbao, shaker 8ths and a soft bombo on the ONE (Latin convention). |
| 39 | **MAMBO** | 2 | Mambo bell 2-3 ("x.xx.xx. / x.x.xx.x") over the son clave and the conga marcha (Rhythm Dictionary). |
| 40 | **MERENGUE** | 2 | Tambora: palitos on the rim, muted slap on 3, three open tones into the downbeat; guira 8ths (Rhythm Dictionary). |
| 41 | **CUMBIA** | 2 | Guacharaca "chk - chk-chk", llamador on 2 and 4, alegre on the off-beats, kick on 1 and 3 (Rhythm Dictionary). |

The first 18 are the hand-drawn styles. Styles 19 to 27 follow
`docs/reference/drum-patterns-cheat-sheet.pdf` (The Sonic Secrets): two bars of
16ths, folded into the four lanes; each of the nine also carries a cowbell / conga / tom
line on the PERC lane (A and B differ), and the `VAR` bar-end fill adds its snare and tom
run on top of that lane. Styles 28 to 37 follow the Lumbeat
drum-machine reference (`lumbeat.com/drum-machine/patterns/`: the Latin, rock
and pop, and funk and soul pages): the page's own 16-step grids, folded into the
same four lanes, the two clave grids (SON, RUMBA) spread over two bars. Style 38,
SALSA, is the salsa convention rather than a page grid: son clave 2-3 on the rim,
a conga tumbao, shaker 8ths and a soft bombo on the ONE, over two bars. Styles 39
to 41 follow Rhythm Dictionary (`rhythmdictionary.com/p/`, the mambo bell, merengue
and cumbia pages): their stated figure is written straight into the lanes - the
mambo bell text grid, the tambora parts, the guacharaca long-short-short.

## How to read a line

- `-` is a rest.
- `a`..`h` is a hit, using that lane's voice table below.
- `A`..`H` is a soft ghost hit: it plays only when the lane's FILL % rolls it in
  (60 % at boot). Line A has the ghosts optional, line B has them always on.
- A row is one bar, split into four groups of four steps, so each group is one beat.
- A 32-step line is two bars, a 64-step line four bars. The track plays its own
  length, 16 steps by default, so bar 1 loops until you raise LEN.

## The VARY lane

VARY does not author a third line. It plays a chop of the lane's own line A,
generated by seeded integer moves (`DrumVary.h`, checked on the host by
`tools/drum_vary_test.cpp`). Line B is a separate authored alternate and plays
no part in VARY:

- **VARY works on every lane of all 41 styles** (not only JUNGLE and DNB).
- **Base**: line A, same length (16, 32 or 64 steps). **VARY 0 is line A byte
  for byte**.
- **Anchors**: the lowercase core kicks and snares of line A (KICK and SNARE
  lanes) are anchors. They keep their step and their letter whatever the VARY
  amount, pass or switch: VARY never cancels, moves or rewrites an anchor
  kick or snare. While the lane's **Vary 1st-half switch** is LOCKED, steps
  0..7 of every bar (the first two beats) are locked too (anchors for every
  lane). The switch sits on the **F1 GROOVE** page, row 2 (`ENC5`..`ENC8` =
  KICK FIRST HALF / SNARE FIRST HALF / HAT FIRST HALF / PERCUSSION FIRST
  HALF on the SC01 panel; OLED codes KICK 1ST / SNR 1ST / HAT 1ST / PERC
  1ST; values LOCKED / OPEN, default LOCKED). With OPEN, the moves may change steps 0..7 too, except the kick and
  snare anchors.
- **Added snares keep a clear gap**: on the SNARE lane VARY can add snares,
  but only on a step with 2 clear steps around it (within 2 steps of no other
  hit; the whole line loops). Copy moves from an anchor (REPEAT, PUSH, PULL)
  place the copied hit on the nearest empty step in their direction that is
  clear; ROLL is blocked, so VARY never adds a close snare double. Across the
  41 styles the SNARE lane varies on 35 and adds a snare on 32 (dense lines
  have no clear step left). In JUNGLE / DNB the snare adds hits between the
  anchors (line A hits 4 and 12 stay); every added snare survives Snare 2 at
  100 %.
- **Unlocked non-anchor steps carry all seven moves**: steps 8..15 of every
  bar are open, and so are steps 0..7 when the switch is ON. Every unlocked
  hit that is not an anchor may be repeated, skipped, swapped, pushed, pulled,
  rolled or dropped; all seven moves fire across the table (HAT, PERC and the
  KICK copies are the main movers). Across the 164 lane lines at VARY 1..3
  (first pass, switch off) 158 differ from line A, 79 lose a hit, 131 gain one
  and 69 move one with the same count. Anchors can be a copy source (a copy
  may land on a free step; on the SNARE lane it lands on the nearest clear
  step) but never change.
- **Moves** on the unlocked non-anchor steps (and on steps 0..7 when the
  switch is ON):

| Move | What it does |
|------|--------------|
| REPEAT | play slice n twice (n, n+1) |
| SKIP | drop slice n |
| SWAP | swap slices n and n+1 |
| PUSH | move slice n to n+2, leaving a gap |
| ROLL | double the bar's last hit into steps 14 and 15 |
| DROP | remove the last hit of the bar |
| PULL | move slice n one step earlier |

- **Limits**: no move writes or clears a locked step or an anchor (a core kick
  or snare hit); on the SNARE lane an added hit must keep 2 clear steps around
  it (the whole line loops) and ROLL is blocked; two moves never overlap
  or sit next to each other (a touched step blocks itself and its neighbours
  for the rest of the bar); at most 3 moves per bar; a move only copies, moves
  or removes a hit already in the bar (never a new voice) and never empties
  the bar. A copy from a locked step (REPEAT, PUSH, PULL, ROLL) leaves the
  locked hit in place and adds a hit on the target; a move from an unlocked
  hit removes the source. SWAP can trade a hit with a rest. The drawn move
  type and step are tried first, then the next   step, then the other six move
  types; a move is skipped only when the bar has no legal move at all.

**The moves are not knobs.** No knob picks one move type or one slice. VARY
chooses the moves itself from its seed (track, style and lane). The knobs set
only: **Vary amount** (F2 VARY row 1, `ENC1`..`ENC4`, 0..3 moves per bar; 0 =
line A unchanged), **Vary probability** (F2 VARY row 2, `ENC5`..`ENC8`, 0..100
% per loop) and the **Vary 1st-half switch** (F1 GROOVE row 2, `ENC5`..`ENC8`,
LOCKED / OPEN). On
  JUNGLE and DNB the anchors keep kick 0 and 10 and snare 4 and 12 of every
  bar; the snare adds hits between them (Vary 2 adds snares 9 and 15 of the
  bar) and the hats, perc and kick copies vary. Snare 2 (default 100 %)
  removes close doubles from authored snare lines and keeps the added snare
  hits.
- **Added hits are lowercase**: when VARY writes a hit on a step where line A
  was empty (REPEAT's copy, ROLL's two hits, the new step of PUSH / PULL /
  SWAP), the letter is lowercase. Such a note plays as a normal hit (MOT can
  still accent it by chance) and never becomes an upper-case optional /
  accent hit. A hit that lands on a step where line A already had a hit
  (SWAP between two hits, a locked step) keeps its authored letter.
- **Seed**: track, style and lane, hashed with FNV-1a (`drumVarySeed`), then
  one 32-bit LCG draw per move (`next = seed * 1664525 + 1013904223`, upper 24
  bits used). Integer maths only; the same knobs always give the same chop
  (track 1 differs from track 2).
- **Amount**: 0..3 moves per bar, per lane: **F2 VARY** page, row 1
  (`ENC1`..`ENC4`). **0 is a pass-through**: the line is line A unchanged.
  **1, 2 and 3 give three different chops** (each pass draws one more move
  from the same stream).
- **Probability**: 0..100 % in eight steps (0, 15, 30, 45, 60, 75, 90, 100):
  **F2 VARY** page, row 2 (`ENC5`..`ENC8`). When a track plays the last step of
  its loop pass, each VARY lane rolls it. On a hit the lane moves to its next
  chop (`drumVarySeedAlt`: the seed XOR pass count times 2654435761), so the
  next pass plays a new line. 100 % = a new chop every loop, 0 % = the same
  chop held.
- **Dial feel**: both F2 VARY dials turn slower than the list knobs: 4 values
  per turn (`detSlow` in `Drum.cpp`: 24 counts per value on the SC01
  detentless knobs, 8 on the quadrature ones, twice the list step). Amount
  0..3 takes 3/4 turn; the 8 probability levels take two turns. The F1 1st-half
  switch turns at the same slow rate (`detSlow`).

Example lines, so a generated chop can be checked by eye (track 1, Vary 2,
first pass, 1st-half switch off; the lane flags keep the core anchors and
add snares only on a step with 2 clear steps around it:
`drumVaryLine(line A, drumVarySeed(0, style, lane), 2, false, flags, out)`;
the Snare 2 filter runs later at bake time):

```
JUNGLE, Vary 2
KICK  a--------aa---aaa---------aa--aaa--------aa---aaa---------a-a-aa
SNARE ----a----a--a--a----a---a---a--a----a---a---a--a----a---a---a--a
HAT   a-a-a-a-a-a-----a-a-a-a-a-a-----a-a-a-a-aa--aa--a-a-a-a--aa-aab-
PERC  d-d----d------aad-d----d-a----aad-d----d------dd--a-d-a--e--ff--

DNB, Vary 2
KICK  a---------aa--aaa---------a-a-aaa---------aa--aaa---------aa--aa
SNARE ----a---a---a--a----a---a---a--a----a---a---a--a----a----a--a--a
HAT   a-a-a-a-a-a-----a-a-a-a-aa--a---a-a-a-a----aa-a-a-a-a-a-aad-a---
PERC  --------------------------------------------------------------e-
```

## What each letter plays (CUSTOM kit, the default)

| Lane | Letter | Note |
|------|--------|------|
| KICK | `a` .. `h` | 36 bass drum |
| SNARE | `a` | 40 snare |
| SNARE | `b` | 37 hand clap |
| SNARE | `c` | 49 claves |
| SNARE | `d` | 40 snare (ghost) |
| SNARE | `e` .. `h` | 40 snare |
| HAT | `a` | 38 closed hat |
| HAT | `b` | 39 open hat |
| HAT | `c` | 50 maracas |
| HAT | `d` | 51 cymbal |
| HAT | `e` .. `h` | 38 closed hat |
| PERC | `a` | 43 hi conga |
| PERC | `b` | 42 mid conga |
| PERC | `c` | 39 open hat |
| PERC | `d` | 41 low conga |
| PERC | `e` | 46 hi tom |
| PERC | `f` | 45 mid tom |
| PERC | `g` | 48 cow bell |
| PERC | `h` | 38 closed hat (short - the hi-hat foot chick) |

On the General MIDI map, PERC `h` is 42 closed hat and HAT `h` is the same.
Use `h` for a foot chick: the perc lane had no closed hat before this letter, so
the foot had to be read on `c` (39 open hat), which rings over the bar.

## Knobs that change what you hear

- **FILL %** (60 at boot) rolls the upper-case hits in, per lane.
- **MOT %** (20 at boot) accents a hit by chance: the accent rides the
  per-voice drum accent mask, so the hit plays louder. **Anchor kicks and
  snares always carry the accent**: every core (lowercase) hit of the KICK and
  SNARE lanes is accented whatever MOT rolls. On a VARY line only a hit that
  sits on a step where line A has a hit is accented; VARY-added lower-case
  hits stay unaccented unless MOT rolls them. Uppercase ghost hits are not
  auto-accented. The four-on-the-floor styles (HOUSE, TECHNO, DISCO, REGGAE,
  AMAPIANO) still accent the kick on every beat.
- **VAR** adds a rolled snare and tom fill at the bar end (`fill4` is the last
  beat, `fill8` the last half bar), inside the track's own length.
- **Vary 1st-half switch** (F1 GROOVE page, `ENC5`..`ENC8`, LOCKED / OPEN,
  default LOCKED): LOCKED keeps steps 0..7 of every bar on line A; OPEN lets
  the VARY moves change steps 0..7 too, except the core KICK / SNARE anchors.
  Per lane, saved with the other page settings.
- **Snare 2** (F3 FILL % page, row 2 `ENC5`, 0..100 %, default 100): lowers the
  chance of two close snare hits. When the pattern bakes, a snare hit that
  follows a **kept** snare hit within 2 steps (1 = a 16th apart, 2 = an 8th
  apart: 4 & 5, 4 & 6, 12 & 13, 12 & 14) is dropped with this percent chance;
  the earlier kept hit stays. It works on the SNARE lane whatever line it
  plays (A, B or VARY), and VARY itself already forbids adding a close snare
  hit. The line loops, so step 0 follows the last step of the line. At the
  default 100 % the second hit of every close pair is dropped, so no two
  snare hits sit 1 or 2 steps apart; lower the knob to let some through (90 %
  keeps about one in ten). An older save without the marker reads 100 %.
- **Vary amount** (F2 VARY page, `ENC1`..`ENC4`, 0..3): how many moves per bar
  the VARY mode makes on that lane. 0 = pass-through (line A unchanged).
- **Vary probability** (F2 VARY page, `ENC5`..`ENC8`, 0..100 %): the chance
  that the lane rolls a new chop at the end of each loop pass.
- **Manual edits survive a bake**: a step you toggle by hand (for any drum
  voice, including a voice the style does not use), its accent, its
  probability gate and its ratchet are kept in RAM and applied on top of the
  style result at every bake, so a VARY re-chop and a style or lane change
  keep your changes. They are RAM only, like the patterns themselves.

---

## 01. HOUSE (1 bar)

Four on the floor, open hat on the offbeats, congas answering.

```
KICK A     |a---|a---|a---|a---|
KICK B     |a---|a---|a-a-|a-a-|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a---|a-a-|a---|

HAT A      |--b-|--b-|--b-|--b-|
HAT B      |aAaA|aAaA|aAaA|aAaA|

PERC A     |c-a-|--a-|--a-|--a-|
PERC B     |ca-d|--a-|-d-a|--a-|
```


## 02. TECHNO (1 bar)

Driving kick, offbeat open hat, tom stabs and cowbell on B.

```
KICK A     |a---|a---|a---|a---|
KICK B     |a---|a---|a-a-|--a-|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a---|a-a-|a---|

HAT A      |--b-|--b-|--b-|--b-|
HAT B      |AaAa|AaAa|AaAa|AaAa|

PERC A     |c--e|----|---f|----|
PERC B     |c-g-|--a-|--g-|--a-|
```


## 03. BREAKS (4 bars)

Think (bars 1-2) into Apache (bars 3-4), transcribed.

```
KICK A b1  |a---|----|a--a|----|
        b2 |a---|--a-|--a-|----|
        b3 |a---|----|a--a|----|
        b4 |a---|--a-|--a-|-a--|
KICK B b1  |a---|----|a---|a---|
        b2 |a---|a---|--a-|----|
        b3 |a---|----|a---|a---|
        b4 |a---|a---|--a-|-a--|

SNARE A b1 |----|A--a|-a--|A---|
        b2 |----|A--a|-a--|A---|
        b3 |----|A--a|-a--|A---|
        b4 |----|A--a|-a--|A---|
SNARE B b1 |----|A---|----|A-aa|
        b2 |----|A---|----|A-aa|
        b3 |----|A---|----|A-aa|
        b4 |----|A---|----|A-aa|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-b-|
        b3 |a-a-|a-a-|a-a-|a-a-|
        b4 |a-a-|a-a-|a-a-|a-b-|
HAT B b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|b-a-|
        b3 |a-a-|a-a-|a-a-|a-a-|
        b4 |a-a-|a-a-|a-a-|b-a-|

PERC A b1  |d---|a---|d---|a---|
        b2 |d---|a---|d--a|----|
        b3 |d---|a---|d---|a---|
        b4 |d---|a---|d--e|-f--|
PERC B b1  |d---|a---|d---|a---|
        b2 |--a-|d---|d---|a---|
        b3 |d---|a---|d---|a---|
        b4 |d---|a---|d--e|-f--|
```


## 04. HIPHOP (1 bar)

Laid-back kick, ghost snares, lazy congas.

```
KICK A     |a---|--a-|a---|----|
KICK B     |a--a|--a-|--a-|-a--|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a--A|a-a-|a--A|

HAT A      |aAaA|aAaA|aAaA|aAaA|
HAT B      |--b-|--b-|--b-|--b-|

PERC A     |c---|----|d---|a---|
PERC B     |---a|--d-|---a|--d-|
```


## 05. TRAP (1 bar)

Sparse kick, 16th hat line, 808 cowbell.

```
KICK A     |a---|--a-|--a-|-a--|
KICK B     |a---|a---|a-a-|--a-|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a--a|---a|--a-|

HAT A      |aaaa|aaaa|aaaa|aaaa|
HAT B      |aAaA|aAaA|aAaA|aAaA|

PERC A     |c--g|----|g---|g---|
PERC B     |--a-|a--a|--a-|A--A|
```


## 06. JUNGLE (4 bars)

Two-step: kick on 1 and the & of 3, snare on 2 and 4; the Apache bongo figure on the perc lane, the chopped break on B.

```
KICK A b1  |a---|----|--a-|----|
        b2 |a---|----|--a-|----|
        b3 |a---|----|--a-|----|
        b4 |a---|----|--a-|----|
KICK B b1  |a-a-|----|--a-|----|
        b2 |a-a-|----|--aa|----|
        b3 |a-a-|----|a-a-|----|
        b4 |--aa|----|--a-|----|

SNARE A b1 |----|a---|----|a---|
        b2 |----|a---|----|a---|
        b3 |----|a---|----|a---|
        b4 |----|a---|----|a---|
SNARE B b1 |----|a--a|-a--|a---|
        b2 |----|a--a|-a--|a---|
        b3 |---a|a---|---a|a---|
        b4 |----|a--a|-a--|a--a|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-a-|
        b3 |a-a-|a-a-|a-a-|a-a-|
        b4 |a-a-|a-a-|a-a-|a-b-|
HAT B b1   |aaaa|aaaa|aaaa|aaaa|
        b2 |aaaa|aaaa|aaaa|aaaa|
        b3 |aaaa|aaaa|aaaa|aaaa|
        b4 |aaaa|aaaa|aaaa|aaaa|

PERC A b1  |d-d-|---d|-a--|----|
        b2 |d-d-|---d|-a--|d---|
        b3 |d-d-|---d|-a--|----|
        b4 |--a-|d-a-|--e-|f---|
PERC B b1  |d--a|-d--|a--d|-a--|
        b2 |--a-|d--a|--d-|-a-d|
        b3 |d-a-|-d-a|--a-|d-a-|
        b4 |---e|-f-e|---a|-d-a|
```


## 07. FUNK (4 bars)

Funky Drummer: one-handed 16th hats, open hats on the e of 2 and 4.

```
KICK A b1  |a-a-|----|--a-|----|
        b2 |a-a-|----|--a-|-a--|
        b3 |a-a-|----|--a-|----|
        b4 |a-a-|----|--a-|-a--|
KICK B b1  |a-a-|----|--a-|----|
        b2 |a-a-|-a--|--a-|----|
        b3 |a-a-|----|--a-|----|
        b4 |a-a-|-a--|--a-|-a--|

SNARE A b1 |----|A--a|-a--|A--a|
        b2 |----|A--a|-a--|A--a|
        b3 |----|A--a|-a--|A--a|
        b4 |----|A--a|-a--|A--a|
SNARE B b1 |----|A--a|-a--|A---|
        b2 |----|A--a|-a--|A---|
        b3 |----|A--a|-a--|A---|
        b4 |----|A--a|-a--|A---|

HAT A b1   |aaaa|aaaa|aaaa|aaaa|
        b2 |aaaa|abaa|aaaa|aaaa|
        b3 |aaaa|aaaa|aaaa|aaaa|
        b4 |aaaa|abaa|aaaa|abaa|
HAT B b1   |aAaA|aAaA|aAaA|aAaA|
        b2 |aaaa|abaa|aaaa|aaaa|
        b3 |aAaA|aAaA|aAaA|aAaA|
        b4 |aaaa|abaa|aaaa|abaa|

PERC A b1  |g---|----|----|----|
        b2 |----|----|----|----|
        b3 |----|----|----|----|
        b4 |----|----|----|--ef|
PERC B b1  |----|----|----|----|
        b2 |----|----|----|----|
        b3 |g---|----|----|----|
        b4 |----|----|----|--ef|
```


## 08. ROCK (1 bar)

Straight backbeat, ghosted 16ths, cowbell and tom fill.

```
KICK A     |a---|--a-|--a-|----|
KICK B     |a---|--a-|--a-|-a-a|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a---|-a--|a-a-|

HAT A      |aAaA|aAaA|aAaA|aAaA|
HAT B      |--b-|--b-|--b-|--b-|

PERC A     |c---|--g-|----|g---|
PERC B     |c--e|--f-|-e--|f---|
```


## 09. JAZZ (4 bars)

Fast swing (NMEA Set D): the six-note ride 1 / 2 / 2a / 3 / 4 / 4a, hi-hat foot on 2 and 4 (`h` closed-hat voice), feathered bass drum and a comping snare.

```
KICK A b1  |a---|a---|a---|a---|
        b2 |a---|a---|a---|a---|
        b3 |a---|a---|a---|a---|
        b4 |a---|a---|a---|a---|
KICK B b1  |a---|a---|a---|a---|
        b2 |a---|a---|a-a-|a---|
        b3 |a---|a---|a---|a---|
        b4 |a---|a---|a-a-|a---|

SNARE A b1 |----|--a-|---a|----|
        b2 |----|----|----|--a-|
        b3 |----|--a-|--a-|----|
        b4 |----|--a-|----|a---|
SNARE B b1 |----|----|--a-|----|
        b2 |----|--a-|----|--a-|
        b3 |----|----|----|-a--|
        b4 |----|--a-|--a-|--a-|

HAT A b1   |a---|a--a|a---|a--a|
        b2 |a---|a--a|a---|a--a|
        b3 |a---|a--a|a---|a--a|
        b4 |a---|a--a|a---|a--a|
HAT B b1   |a---|a-a-|a---|a-a-|
        b2 |a---|a-a-|a---|a-a-|
        b3 |a---|a-a-|a---|a-a-|
        b4 |a---|a-a-|a---|a-a-|

PERC A b1  |----|h---|----|h---|
        b2 |----|h---|----|h---|
        b3 |----|h---|----|h---|
        b4 |----|h---|----|h---|
PERC B b1  |----|h---|----|h---|
        b2 |----|h---|----|h---|
        b3 |----|----|----|h---|
        b4 |----|h---|----|h---|
```


## 10. LATIN (4 bars)

Son clave on the snare lane, conga tumbao.

```
KICK A b1  |a--a|--a-|--a-|-a--|
        b2 |a--a|--a-|--a-|-a-a|
        b3 |a--a|--a-|--a-|-a--|
        b4 |a--a|--a-|a-a-|-a--|
KICK B b1  |a--a|--a-|--a-|a-a-|
        b2 |a--a|--a-|--a-|a---|
        b3 |a--a|--a-|--a-|a-a-|
        b4 |a--a|--a-|--a-|a-a-|

SNARE A b1 |c--c|--c-|--c-|c---|
        b2 |c--c|--c-|--c-|c---|
        b3 |c--c|--c-|--c-|c-c-|
        b4 |c--c|--c-|--c-|c---|
SNARE B b1 |----|b---|----|b---|
        b2 |----|b---|--b-|b---|
        b3 |----|b---|----|b---|
        b4 |----|b---|--b-|b-b-|

HAT A b1   |aAaA|aAaA|aAaA|aAaA|
        b2 |aAaA|aAaA|aAaA|aAaA|
        b3 |aAaA|aAaA|aAaA|aAaA|
        b4 |aAaA|aAaA|aAaA|aAAa|
HAT B b1   |--b-|--b-|--b-|--b-|
        b2 |--b-|--b-|--b-|--b-|
        b3 |--b-|--b-|--b-|--b-|
        b4 |----|b---|b---|b-b-|

PERC A b1  |c--d|--a-|--d-|-a--|
        b2 |c--d|--a-|d-d-|-a--|
        b3 |c--d|--a-|--d-|-a-d|
        b4 |c-d-|-a-d|--a-|d-a-|
PERC B b1  |--a-|a--d|--a-|a--d|
        b2 |--a-|a--d|-a-a|-a--|
        b3 |--a-|a--d|--a-|a--d|
        b4 |--a-|a--d|--a-|a-d-|
```


## 11. AFRO (1 bar)

3-2 feel, conga conversation.

```
KICK A     |a---|--a-|--a-|-a--|
KICK B     |a--a|--a-|--a-|a---|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a---|--a-|--a-|

HAT A      |aAaA|aAaA|aAaA|aAaA|
HAT B      |--b-|--b-|--b-|--b-|

PERC A     |c-a-|-d-a|--a-|-d-a|
PERC B     |--a-|a--d|--a-|a--d|
```


## 12. ELECTRO (1 bar)

Machine kick, clap backbeat, cowbell.

```
KICK A     |a---|--a-|--a-|----|
KICK B     |a--a|--a-|a-a-|----|

SNARE A    |----|b---|----|b---|
SNARE B    |----|b--b|---b|--b-|

HAT A      |aAaA|aAaA|aAaA|aAaA|
HAT B      |--b-|--b-|--b-|--b-|

PERC A     |c---|---g|---g|----|
PERC B     |--g-|-g--|-g--|g---|
```


## 13. DNB (4 bars)

Two-step: kick on 1 and the & of 3, snare on 2 and 4, ride 8ths and the crash on the & of 3; the jungle chop on B.

```
KICK A b1  |a---|----|--a-|----|
        b2 |a---|----|--a-|----|
        b3 |a---|----|--a-|----|
        b4 |a---|----|--a-|----|
KICK B b1  |a-a-|----|--a-|----|
        b2 |a-a-|----|--aa|----|
        b3 |a-a-|----|--a-|----|
        b4 |--aa|----|--a-|----|

SNARE A b1 |----|a---|----|a---|
        b2 |----|a---|----|a---|
        b3 |----|a---|----|a---|
        b4 |----|a---|----|a---|
SNARE B b1 |----|a--a|-a--|a---|
        b2 |----|a--a|-a--|a---|
        b3 |----|a--a|-a--|a---|
        b4 |----|a--a|-a--|a--a|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-a-|
        b3 |a-a-|a-a-|a-a-|a-a-|
        b4 |a-a-|a-a-|a-d-|a-a-|
HAT B b1   |aaaa|aaaa|aaaa|aaaa|
        b2 |aaaa|aaaa|aaaa|aaaa|
        b3 |aaaa|aaaa|aaaa|aaaa|
        b4 |aaaa|aaaa|aaaa|aaaa|

PERC A b1  |----|----|----|----|
        b2 |----|----|----|----|
        b3 |----|----|----|----|
        b4 |----|----|----|--ef|
PERC B b1  |----|----|g---|----|
        b2 |----|----|g---|----|
        b3 |----|----|g---|----|
        b4 |----|----|g---|----|
```


## 14. GARAGE (4 bars)

2-step shuffle: swung hats, skipped kick.

```
KICK A b1  |a---|----|--a-|----|
        b2 |a---|----|--a-|----|
        b3 |a---|----|--a-|-a--|
        b4 |a---|----|--a-|a---|
KICK B b1  |a---|--a-|--a-|--a-|
        b2 |a---|--a-|--a-|--a-|
        b3 |a---|--a-|a-a-|--a-|
        b4 |a---|--a-|--a-|a-a-|

SNARE A b1 |----|a---|----|a---|
        b2 |----|a---|----|a---|
        b3 |----|a---|----|a---|
        b4 |----|a---|a---|a-a-|
SNARE B b1 |----|a--a|----|a--a|
        b2 |----|a--a|----|a--a|
        b3 |----|a--a|--a-|a--a|
        b4 |----|a--a|---a|-a-a|

HAT A b1   |a--a|a--a|a--a|a--a|
        b2 |a--a|a--a|a--a|a--a|
        b3 |a--a|a--a|a--a|a--a|
        b4 |a--a|a--a|a--a|a-aa|
HAT B b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-a-|
        b3 |a-a-|a-a-|a-a-|a-a-|
        b4 |a-a-|a-a-|a-a-|a-aa|

PERC A b1  |c---|a---|d---|a---|
        b2 |c---|a---|d---|a---|
        b3 |c---|a---|d---|a-d-|
        b4 |c---|a-d-|a---|a-d-|
PERC B b1  |--a-|-d-a|--a-|-d-a|
        b2 |--a-|-d-a|--a-|-d-a|
        b3 |--a-|-d-a|--a-|-d-a|
        b4 |--a-|-d-a|--a-|d-a-|
```


## 15. PUNK (1 bar)

Fast straight 8ths, plain backbeat.

```
KICK A     |a---|----|a---|----|
KICK B     |a---|--a-|a---|--a-|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a--a|----|a--a|

HAT A      |a-a-|a-a-|a-a-|a-a-|
HAT B      |AaAa|AaAa|AaAa|AaAa|

PERC A     |c---|--e-|----|f---|
PERC B     |----|e--f|----|e--f|
```


## 16. SKA (1 bar)

Offbeat skank, cowbell on the up-beats.

```
KICK A     |a---|----|a---|----|
KICK B     |a---|a---|a---|a---|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a---|a---|a-a-|

HAT A      |--a-|--a-|--a-|--a-|
HAT B      |--b-|--b-|--b-|--b-|

PERC A     |c-g-|--g-|--g-|--g-|
PERC B     |c-a-|a--a|-a--|a-a-|
```


## 17. DISCO (1 bar)

Four on the floor, open hats, conga groove.

```
KICK A     |a---|a---|a---|a---|
KICK B     |a---|a---|a-a-|a-a-|

SNARE A    |----|b---|----|b---|
SNARE B    |----|b---|b---|b--b|

HAT A      |--b-|--b-|--b-|--b-|
HAT B      |aAaA|aAaA|aAaA|aAaA|

PERC A     |c--a|---a|---a|---a|
PERC B     |---a|-d-a|---a|-d-a|
```


## 18. REGGAE (4 bars)

Steppers: kick on every beat, claves on the ONE, open hat + cowbell on the 4&.

```
KICK A b1  |a---|a---|a---|a---|
        b2 |a---|a---|a---|a---|
        b3 |a---|a---|a---|a---|
        b4 |a---|a---|a---|a-a-|
KICK B b1  |a---|a-a-|a---|a-a-|
        b2 |a---|a-a-|a---|a-a-|
        b3 |a---|a-a-|a---|a-a-|
        b4 |a---|a-a-|a-a-|a-a-|

SNARE A b1 |c---|a---|----|a---|
        b2 |c---|a---|----|a---|
        b3 |c---|a---|----|a---|
        b4 |c---|a---|c---|a---|
SNARE B b1 |----|b---|----|b--c|
        b2 |----|b---|----|b--c|
        b3 |----|b---|----|b--c|
        b4 |----|b---|--c-|b--c|

HAT A b1   |a--a|a--a|a--a|a-b-|
        b2 |a--a|a--a|a--a|a-b-|
        b3 |a--a|a--a|a--a|a-b-|
        b4 |a--a|a--a|a--a|a-b-|
HAT B b1   |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|
        b3 |c-c-|c-c-|c-c-|c-c-|
        b4 |c-c-|c-c-|c-c-|c---|

PERC A b1  |b---|--c-|--a-|--g-|
        b2 |b---|--c-|--a-|--g-|
        b3 |b---|--c-|--a-|--g-|
        b4 |b---|--c-|--a-|a-g-|
PERC B b1  |---a|--d-|-a--|-g--|
        b2 |---a|--d-|-a--|-g--|
        b3 |---a|--d-|-a--|-g--|
        b4 |---a|--d-|-a-a|-g--|
```


## 19. DRILL (2 bars)

Half-time snare, 3-3-2 hats, sliding 808s (cheat sheet).

```
KICK A b1  |a---|----|--a-|----|
        b2 |--a-|----|----|----|
KICK B b1  |a---|----|--a-|----|
        b2 |--a-|----|--a-|----|

SNARE A b1 |----|---A|a---|-c--|
        b2 |----|--c-|----|a--A|
SNARE B b1 |----|---a|a---|-c--|
        b2 |----|--c-|----|a--a|

HAT A b1   |a--a|--a-|a--a|--a-|
        b2 |a--a|--a-|a--a|-aa-|
HAT B b1   |aaaa|aaaa|aaaa|aaab|
        b2 |aaaa|aaaa|aaaa|aaab|

PERC A b1  |g---|--b-|--g-|----|
        b2 |--g-|--b-|----|----|
PERC B b1  |----|a---|g---|a---|
        b2 |----|a---|g---|a---|
```


## 20. BOOMBAP (2 bars)

Swung 16ths, hard snare on 2 and 4 (cheat sheet).

```
KICK A b1  |a---|---a|--a-|----|
        b2 |a-a-|----|--a-|-a--|
KICK B b1  |a---|---a|--a-|----|
        b2 |a---|----|a---|----|

SNARE A b1 |----|a---|----|a---|
        b2 |----|a---|----|a---|
SNARE B b1 |----|a-A-|----|a---|
        b2 |----|a-A-|----|a---|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-aa|
HAT B b1   |a-a-|a-a-|a-a-|a-b-|
        b2 |a-a-|a-a-|a-a-|a-b-|

PERC A b1  |--b-|--b-|--b-|--b-|
        b2 |--b-|--b-|--b-|--b-|
PERC B b1  |----|g--a|----|g---|
        b2 |----|g--a|----|g---|
```


## 21. LOFI (2 bars)

Lazy swing, soft kick, ghosted off-beat hats (cheat sheet).

```
KICK A b1  |a---|---a|--a-|----|
        b2 |a---|----|a---|--a-|
KICK B b1  |a---|---a|--a-|----|
        b2 |a---|----|a--a|----|

SNARE A b1 |----|a---|----|a---|
        b2 |----|a---|----|a---|
SNARE B b1 |----|a--A|----|a---|
        b2 |----|a--A|----|a---|

HAT A b1   |a-A-|a-A-|a-A-|a-A-|
        b2 |a-A-|a-A-|a-A-|a-Aa|
HAT B b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-aa|

PERC A b1  |--a-|----|--a-|--d-|
        b2 |--a-|----|--a-|--d-|
PERC B b1  |a---|--b-|----|--b-|
        b2 |a---|--b-|----|--b-|
```


## 22. POP (2 bars)

Kick and snare backbeat, steady 8th hats, clap on the snare (cheat sheet).

```
KICK A b1  |a---|---a|-a--|----|
        b2 |a---|---a|-a--|-a--|
KICK B b1  |a---|---a|-a--|----|
        b2 |a---|---a|-a--|----|

SNARE A b1 |----|b---|----|b---|
        b2 |----|b---|----|b---|
SNARE B b1 |----|b---|----|b---|
        b2 |----|b---|----|b--b|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-b-|
HAT B b1   |aaaa|aaaa|aaaa|aaaa|
        b2 |aaaa|aaaa|aaaa|aaba|

PERC A b1  |g---|----|g---|----|
        b2 |g---|----|g---|----|
PERC B b1  |--b-|--b-|--b-|--b-|
        b2 |--b-|--b-|--b-|--b-|
```


## 23. RNB (2 bars)

Laid-back swing, 16th hats with ghosts, clap on 2 and 4 (cheat sheet).

```
KICK A b1  |a---|---a|--a-|----|
        b2 |a-a-|----|--a-|----|
KICK B b1  |a---|---a|--a-|----|
        b2 |a---|----|--a-|--a-|

SNARE A b1 |----|b--C|----|b-C-|
        b2 |----|b---|---C|b---|
SNARE B b1 |----|b--c|----|b-c-|
        b2 |----|b---|---c|b---|

HAT A b1   |a-aA|a-aA|a-aA|a-aA|
        b2 |a-aA|a-aA|a-aa|a-aA|
HAT B b1   |a-aa|a-aa|a-aa|a-aa|
        b2 |a-aa|a-aa|a-aa|a-aa|

PERC A b1  |--a-|--d-|--a-|--d-|
        b2 |--a-|--d-|--a-|--d-|
PERC B b1  |----|g---|----|g---|
        b2 |----|g---|----|g---|
```


## 24. JERSEY (2 bars)

Five-kick pattern, claps on 2 and 4 (cheat sheet).

```
KICK A b1  |a---|a---|a-a-|--a-|
        b2 |a---|a---|a-a-|--a-|
KICK B b1  |a---|a---|a-a-|--a-|
        b2 |a---|a---|a-a-|a--a|

SNARE A b1 |----|b---|----|b---|
        b2 |----|b---|----|b---|
SNARE B b1 |----|b---|---b|b---|
        b2 |----|b---|---b|b---|

HAT A b1   |--a-|--a-|--a-|--a-|
        b2 |--a-|--a-|--a-|--a-|
HAT B b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-a-|

PERC A b1  |a---|g---|----|g---|
        b2 |a---|g---|----|g---|
PERC B b1  |--a-|--a-|--a-|--a-|
        b2 |--a-|--a-|--a-|--a-|
```


## 25. AMAPIANO (2 bars)

Soft four-on-the-floor, busy shaker, skipping rim (cheat sheet).

```
KICK A b1  |a---|a---|a---|a---|
        b2 |a---|a---|a---|a---|
KICK B b1  |a---|a-a-|a---|a---|
        b2 |a---|a-a-|a---|a---|

SNARE A b1 |c--c|b-c-|--c-|b---|
        b2 |c--c|b-c-|--c-|b---|
SNARE B b1 |c--c|b-c-|--c-|b-b-|
        b2 |c--c|b-c-|--c-|b-b-|

HAT A b1   |c-bc|--b-|--b-|c-b-|
        b2 |c-bc|--b-|--b-|c-b-|
HAT B b1   |cccc|cccc|cccc|cccc|
        b2 |cccc|cccc|cccc|cccc|

PERC A b1  |--a-|d-a-|--a-|d-a-|
        b2 |--a-|d-a-|--a-|d-a-|
PERC B b1  |---b|---b|---b|---b|
        b2 |---b|---b|---b|---b|
```


## 26. DUBSTEP (2 bars)

Half-time snare on 3, sparse kick, room for the bass (cheat sheet).

```
KICK A b1  |a---|----|--a-|----|
        b2 |a---|--a-|----|----|
KICK B b1  |a---|----|--a-|----|
        b2 |a---|----|a---|----|

SNARE A b1 |----|----|a---|----|
        b2 |----|----|a---|----|
SNARE B b1 |----|----|a---|----|
        b2 |----|---a|a---|----|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-a-|
HAT B b1   |aaaa|aaaa|aaaa|aaab|
        b2 |aaaa|aaaa|aaaa|aaab|

PERC A b1  |g---|----|----|e---|
        b2 |g---|----|----|e---|
PERC B b1  |----|----|g---|--f-|
        b2 |----|----|g---|--f-|
```


## 27. REGGAETON (2 bars)

Dembow: kick on every beat, snare on the 3-3-2 off-beats (cheat sheet).

```
KICK A b1  |a---|a---|a---|a---|
        b2 |a---|a---|a---|a---|
KICK B b1  |a---|a---|a---|a-a-|
        b2 |a---|a---|a---|a-a-|

SNARE A b1 |---a|--a-|---a|--a-|
        b2 |---a|--a-|---a|--a-|
SNARE B b1 |---a|--a-|---a|--a-|
        b2 |---a|--a-|---a|----|

HAT A b1   |a-a-|a-a-|a-a-|a-a-|
        b2 |a-a-|a-a-|a-a-|a-a-|
HAT B b1   |a-a-|a-a-|a-a-|a-ab|
        b2 |a-a-|a-a-|a-a-|a-ab|

PERC A b1  |---g|----|---g|----|
        b2 |---g|----|---g|----|
PERC B b1  |--d-|--a-|--d-|--a-|
        b2 |--d-|--a-|--d-|--a-|
```


## 28. BOSSA (1 bar)

Bossa nova: cross-stick clave on the rim, surdo kick, quarter hats, hi conga on the & of every beat and the low conga on 2 and 4.

```
KICK A     |a--a|a--a|a--a|a--a|
KICK B     |a---|a---|a---|a---|

SNARE A    |c--c|--c-|--c-|-c--|
SNARE B    |c--c|--c-|c-c-|-c--|

HAT A      |a---|a---|a---|a---|
HAT B      |aAaA|aAaA|aAaA|aAaA|

PERC A     |--a-|d-a-|--a-|d-a-|
PERC B     |--a-|b-a-|--a-|b-aa|
```


## 29. SAMBA (1 bar)

Samba: surdo kick, rim 16ths, shaker on the last 16th of each beat, congas walking underneath: hi conga on the 8ths with the low conga on that same 16th.

```
KICK A     |a--a|a--a|a--a|a--a|
KICK B     |a---|a--a|a---|a--a|

SNARE A    |c-cc|--c-|-cc-|-c-c|
SNARE B    |c-cc|--c-|ccc-|-c-c|

HAT A      |---c|---c|---c|---c|
HAT B      |cccc|cccc|cccc|cccc|

PERC A     |a-ad|a-ad|a-ad|a-ad|
PERC B     |a-bd|a-bd|a-bd|a-bd|
```


## 30. SON (2 bars)

Son clave 3-2 over a conga tumbao, two bars.

```
KICK A b1  |a---|----|a---|----|
        b2 |a---|----|a---|----|
KICK B b1  |a---|----|a---|----|
        b2 |a---|----|----|----|

SNARE A b1 |c---|--c-|----|c---|
        b2 |----|c---|c---|----|
SNARE B b1 |c---|--c-|----|c---|
        b2 |----|c---|c---|--c-|

HAT A b1   |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|
HAT B b1   |c-c-|c-c-|c-c-|c-cb|
        b2 |c-c-|c-c-|c-c-|c-cb|

PERC A b1  |a-a-|a---|a-a-|d-d-|
        b2 |a-a-|--a-|a-a-|d-d-|
PERC B b1  |b-a-|a-b-|a-a-|b---|
        b2 |a-a-|--a-|a-a-|--b-|
```


## 31. RUMBA (2 bars)

Rumba clave 3-2 (third stroke late) over congas and shaker, two bars.

```
KICK A b1  |a---|----|----|----|
        b2 |a---|----|----|----|
KICK B b1  |a---|----|a---|----|
        b2 |a---|----|----|----|

SNARE A b1 |c---|--c-|----|--c-|
        b2 |----|c---|c---|----|
SNARE B b1 |c---|--c-|----|--c-|
        b2 |----|c---|c---|c---|

HAT A b1   |c---|c---|c---|c---|
        b2 |c---|c---|c---|c---|
HAT B b1   |c---|c---|c---|c--b|
        b2 |c---|c---|c---|c--b|

PERC A b1  |--a-|a---|--a-|d---|
        b2 |--a-|a---|--a-|d---|
PERC B b1  |--a-|a---|--a-|d-d-|
        b2 |--a-|a---|--a-|d-d-|
```


## 32. CHACHA (1 bar)

Chachacha: cowbell quarters, guiro 8ths, claves on the pulse, low conga on the 4&.

```
KICK A     |a---|----|----|--a-|
KICK B     |a---|----|a---|--a-|

SNARE A    |----|c---|----|c---|
SNARE B    |----|c---|----|c--c|

HAT A      |c-c-|c-c-|c-c-|c-c-|
HAT B      |c---|c-c-|c---|c-c-|

PERC A     |g---|g---|g---|g---|
PERC B     |g---|g---|g---|g-d-|
```


## 33. HARDROCK (1 bar)

Half-time heavy rock: backbeat on 3 only, 8th hats, cowbell on the quarters and a tom pickup on the last beat.

```
KICK A     |a---|---a|--a-|----|
KICK B     |a---|---a|--a-|--a-|

SNARE A    |----|----|a---|----|
SNARE B    |----|----|a---|a---|

HAT A      |a-a-|a-a-|a-a-|a-a-|
HAT B      |a-a-|a-a-|a-a-|a-b-|

PERC A     |g---|g---|g---|g-ef|
PERC B     |----|g---|----|gefe|
```


## 34. POPROCK (1 bar)

Driving pop rock: doubled kick on 1 and 3, even 8th hats, plain backbeat, cowbell on the offbeats.

```
KICK A     |a-a-|----|a-a-|----|
KICK B     |a-a-|----|a-a-|--a-|

SNARE A    |----|a---|----|a---|
SNARE B    |----|a---|----|a--a|

HAT A      |a-a-|a-a-|a-a-|a-a-|
HAT B      |a-a-|a-a-|a-a-|a-b-|

PERC A     |--g-|g---|--g-|g---|
PERC B     |--g-|----|--g-|eeff|
```


## 35. FUSION (1 bar)

Linear jazz-funk: kick, snare and hats take turns, no two drums on one step; the cowbell marks the 8ths as a separate layer.

```
KICK A     |a--a|----|--a-|----|
KICK B     |a--a|----|--a-|--a-|

SNARE A    |----|a--A|----|a--A|
SNARE B    |----|a--a|----|a--a|

HAT A      |-aa-|-aa-|aa-a|-aa-|
HAT B      |a-a-|a-a-|a-a-|a-a-|

PERC A     |g-g-|g-g-|g-g-|g-g-|
PERC B     |--g-|--g-|--g-|--g-|
```


## 36. NEOSOUL (1 bar)

Neo-soul funk: snare ghost notes around the backbeat, 8th hats, cowbell and congas on the backbeat.

```
KICK A     |a-a-|---a|--a-|----|
KICK B     |a-a-|---a|--a-|--a-|

SNARE A    |----|a-A-|-A--|a-A-|
SNARE B    |----|a-a-|-a--|a-a-|

HAT A      |a-a-|a-a-|a-a-|a-a-|
HAT B      |aAaA|aAaA|aAaA|aAaA|

PERC A     |----|g-b-|----|g-b-|
PERC B     |--a-|--d-|--a-|--d-|
```


## 37. BOOGIE (1 bar)

Open-hat boogie: open hats on the & of 2 and 4, offbeat kick, cowbell on the quarters.

```
KICK A     |a--a|----|a--a|----|
KICK B     |a--a|----|a--a|--a-|

SNARE A    |----|a---|----|a--A|
SNARE B    |----|a---|----|a--a|

HAT A      |a-a-|a-b-|a-a-|a-b-|
HAT B      |a-a-|a-a-|a-a-|a-a-|

PERC A     |g---|g---|g---|g---|
PERC B     |--b-|--b-|--b-|--b-|
```


## 38. SALSA (2 bars)

Salsa: son clave 2-3 on the rim, conga tumbao, shaker 8ths and a soft bombo on the ONE, two bars.

```
KICK A b1  |a---|----|----|----|
        b2 |a---|----|----|----|
KICK B b1  |a---|----|a---|----|
        b2 |a---|----|----|----|

SNARE A b1 |----|c---|c---|----|
        b2 |c---|--c-|----|c---|
SNARE B b1 |----|c---|c---|c---|
        b2 |c---|--c-|----|c-c-|

HAT A b1   |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|
HAT B b1   |cccc|cccc|cccc|cccc|
        b2 |cccc|cccc|cccc|cccc|

PERC A b1  |a--b|--d-|a--b|--d-|
        b2 |a--b|--d-|a--b|--d-|
PERC B b1  |a---|d-b-|a---|d-b-|
        b2 |a---|d-b-|a---|d-b-|
```


## 39. MAMBO (2 bars)

Mambo bell 2-3 ("x.xx.xx. | x.x.xx.x") over the son clave and the conga marcha, two bars (Rhythm Dictionary).

```
KICK A b1  |a---|--a-|----|----|
        b2 |a---|--a-|----|----|
KICK B b1  |a---|----|a---|----|
        b2 |a---|----|a---|----|

SNARE A b1 |----|c---|c---|----|
        b2 |c---|--c-|----|c---|
SNARE B b1 |----|c---|c---|----|
        b2 |c---|--c-|----|c-c-|

HAT A b1   |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|
HAT B b1   |c-c-|c-c-|c-c-|c-cb|
        b2 |c-c-|c-c-|c-c-|c-cb|

PERC A b1  |g---|g-g-|--g-|g---|
        b2 |g---|g---|g-g-|--g-|
PERC B b1  |----|a-b-|----|d-d-|
        b2 |----|a-b-|----|d-d-|
```


## 40. MERENGUE (2 bars)

Tambora: palitos on the rim, muted slap on beat 3, three open tones into the next downbeat; guira 8ths, two bars (Rhythm Dictionary).

```
KICK A b1  |a---|----|a---|----|
        b2 |a---|----|a---|----|
KICK B b1  |a---|--a-|a---|--a-|
        b2 |a---|--a-|a---|--a-|

SNARE A b1 |c-c-|c-c-|----|----|
        b2 |c-c-|c-c-|----|----|
SNARE B b1 |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|

HAT A b1   |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|
HAT B b1   |cccc|cccc|cccc|cccc|
        b2 |cccc|cccc|cccc|cccc|

PERC A b1  |----|----|e---|-ddd|
        b2 |----|----|e---|-ddd|
PERC B b1  |----|----|e---|e-dd|
        b2 |----|----|e---|e-dd|
```


## 41. CUMBIA (2 bars)

Guacharaca "chk - chk-chk", llamador on 2 and 4, alegre on the off-beats, kick on 1 and 3, two bars (Rhythm Dictionary).

```
KICK A b1  |a---|----|a---|----|
        b2 |a---|----|a---|----|
KICK B b1  |a---|--a-|a---|--a-|
        b2 |a---|--a-|a---|--a-|

SNARE A b1 |--b-|--b-|--b-|--b-|
        b2 |--b-|--b-|--b-|--b-|
SNARE B b1 |--b-|c-b-|--b-|c-b-|
        b2 |--b-|c-b-|--b-|c-b-|

HAT A b1   |c-cc|c-cc|c-cc|c-cc|
        b2 |c-cc|c-cc|c-cc|c-cc|
HAT B b1   |c-c-|c-c-|c-c-|c-c-|
        b2 |c-c-|c-c-|c-c-|c-c-|

PERC A b1  |--a-|d-a-|--a-|d-a-|
        b2 |--a-|d-a-|--a-|d-a-|
PERC B b1  |--b-|d-a-|--b-|d-a-|
        b2 |--b-|d-a-|--b-|d-a-|
```
