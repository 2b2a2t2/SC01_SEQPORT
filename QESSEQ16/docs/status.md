# Feature status

What is safe to build a set around, and what is still moving.

**Status** means:

| Status | Meaning |
|---|---|
| **Stable** | Complete end-to-end, persisted where persistence is promised, no open tuning item, no reserved-but-inert slot in the way |
| **Beta** | Works and is documented, but a known limitation or an open tuning item remains — check the Notes column before depending on it |
| **Experimental** | Shipped and usable, but the shape may change (default off, reserved slots, grammar still being tuned) |
| **Absent by design** | Not a gap — a deliberate non-goal, see [Limitations](limitations.md) |

**Since** is the date of the first commit that introduced the feature in this repository
(`git log -S`), not a release number: the firmware has no tagged releases yet, and the
de-facto version marker is the EEPROM block size (see [Architecture](architecture.md)).
A blank means the feature predates the initial import or cannot be attributed to one commit.

## Keyboard

| Feature | Mode | Status | Since | Notes |
|---|---|---|---|---|
| Per-track keyboard octave | KEY 1–4 | Stable | 2026-11-04 | Each track keeps its own octave (default 3; a DRUM row 1); RAM only, like the octave itself |
| Chromatic pads, in-scale LEDs, octave/scale/key | KEY 1 | Stable | 2026-09-25 | MIDI 24 = C0; pads outside the scale stay dark |
| Drum-track pad row | KEY 1, DRUM | Stable | 2026-11-04 | One dim orange-red row, no scale/key/chord engine; defaults to octave 1 (the kit) and a pad press picks that drum voice for the step edit (which burns red on the row), and the step pads place/toggle that part in KEY 1/2 too |
| Chord engine, bass, spread, density, latch | KEY 2 | Stable | 2026-09-26 | 8-note maximum |
| Force-to-scale on inbound notes | KEY 1, 2, 4 | Stable | 2026-09-28 | `FScale` — always dialled on KEY 2 `ENC4` and KEY 4 `PREV` / TONALITY bank 1, on KEY 1 `ENC4` since 2026-11-16; ON also snaps the sequencer's stored steps into the scale at playback |
| Channel select + ENCOD/KBOARD links | KEY 3 | Stable | 2026-09-30 | Momentary; restores the previous base and variant; both links boot **locked** |
| Progression engine, 18 genres | KEY 4 | **Beta** | 2026-10-06 | The progression itself is not persisted — it is rebuilt from the knobs; phrase templates (on the encoder row as `ENC7`; `ERA` moved to the EMB page) and the cadence band selector are new — compiled, not yet auditioned on hardware; the plain row's `MOOD START` / `MOOD END` ramp the brightness bias across the pattern (equal ends = the old flat knob); the three alternate engines carry a `REST END` direction on the same ramp (Xenakis' pair sits inside `FORM` and `CLIMAX` retired, so all three arc peaks are the pattern's midpoint; Markov's runs `CASCADE ENC8` → `HARMONY ENC3`), Markov's `HARMONY` bank bounds the register (`OCT MIN` / `OCT MAX` / `SPAN`, after its chords reached the fifth octave with nothing over them), the bar-end plan is a retrograde Viterbi that clears itself when no path reaches the goal, `OPEN` / `LAND` on the EMB row constrain the phrase's start and landing in Viterbi and Markov (`FREE` included, where `HARD` governs the last step), and the operad stacks 1–6 voices — all compiled, none auditioned |
| KEYMODE4 step latch (MANUAL / AUDITION / WRITE) | KEY 4 | **Beta** | 2026-12-04 | Replaced the two-state WRITE latch on the M1 edit row; boots in AUDITION, MANUAL lands silently; compiled, not yet auditioned on hardware |
| Giraudo operad of multi-patterns (`Operads` tool) | KEY 4 | **Beta** | 2026-12-04 | Degree and rhythm patterns composed with `∘ᵢ` into `V` voices, each beat written as that step's chord; the algebra is checked on the host against the paper's examples (`tools/operad_test.cpp`), compiled, not yet auditioned on hardware |

## Sequencer

| Feature | Mode | Status | Since | Notes |
|---|---|---|---|---|
| 16 tracks, one per MIDI channel, up to 64 steps each | SEQ 1 | Stable | 2026-09-25 | `LEN` per track; the pads show one 16-step bar at a time |
| Polimeter / polyrhythm per track | SEQ 3 | Stable | 2026-09-30 | Length is per track, so tracks drift out of phase on purpose |
| Step edit radio (TIE / GLIDE / ACCENT / PROB), shift/transpose | SEQ 1 | Stable | 2026-09-30 | Attributes are step content and move with rotate |
| Live record | SEQ 1/2 | **Beta** | 2026-10-03 | `LISTEN` / `PLAY` / `OVERDUB` on the M1 step-edit row (`seqmode.md`); external MIDI records in EXT IN `ON` / `THRU` / `LIVE` without the keyboard channel match; the arp capture path is compiled, not yet auditioned on hardware |
| Bar loop, entered on the bar line | SEQ 1 | Stable | 2026-10-03 | Activation moves no playhead; global position kept in `chStepShadow` (ADR 0011) |
| Swing, 8 style tables | SEQ 4 | Stable | 2026-11-01 | Effective ratio = 50 + (AMT/100) × (max − 50) |
| External input, USB / DIN / BOTH | SEQ 4 | **Beta** | 2026-11-01 | DIN carries **notes only**; clock stays USB so two sources cannot double-advance |
| Follow (a track reading another's timeline) | SEQ 3 | Stable | 2026-10-03 | Single level, non-recursive |
| Overdub layers + hold-`M2` layer panel | SEQ 1/2/4 | **Beta** | 2026-11-04 | 4 layers/track picked per record pass; mute/erase/undo/redo/reset from the keyboard overlay; RAM only, not yet auditioned on hardware (`seqmode.md`) |
| Per-bar octave / transpose, held bar pad | SEQ 3 | Stable | 2026-11-03 | Playback-only, RAM only; folds into the track's octave/TRANS before `KLOCK` snaps |
| CC motion record: 4 automation lanes per channel | SEQMODE | **Beta** | 2026-11-28 | `REC` tap on `SEQ 1/2` arms (their note pass with it); `SEQ 3` keeps `REC` for its erase-all and records with an arm made elsewhere; a take is one pass over each lane's own `LEN` and the arm clears itself when the longest lane is done; while armed the eight knobs of that page send their CC on the edit channel and write (the page's own jobs wait), and `ENC 1/2/4` records the same way; the playhead replays with `LEN` / `SPEED` / `SMOOTH`, each lane on its own clock (one entry per step of its channel, wrapped at its `LEN` 1–64, so a lane can be shorter *or longer* than the note pattern), lanes are set up on the hold-`ENC` lane page. Compiled, not yet auditioned on hardware; RAM only; the lane page's `ENC 7` erases the lane and undoes the erase |
| Per-channel mode memory, `SEQ 4 + REC` | SEQ 4 | Stable | 2026-09-30 | 16 channels × base/variant |

## Generators and pages

| Feature | Mode | Status | Since | Notes |
|---|---|---|---|---|
| ARP + four sub-pages (order, motion, generative, options) | SEQ, MONO/ARP | Stable | 2026-10-04 | Sub-pages 2026-10-26; 20 per-track values, persisted. SEQMODE3 ENC1 = **HOLD** on an ARP track (latches the incoming live chord, packed in the PAD byte) and empty-step presses set **live gates** for the `LIVE` / feeder chord; compiled, not yet auditioned |
| Bassline generator (BASS page) | SEQ, MONO/BASS | Stable | 2026-10-09 | Per-step OCT/BRW/PROB are RAM only |
| LEAD melody generator with live contour flip | SEQ, MONO/LEAD | Stable | 2026-10-21 | Per-contour cache is session RAM |
| COMP chord stabs | SEQ, POLY/STEP | Stable | 2026-10-22 | ENC2–4 reserved |
| HARM progression inference (Viterbi over genres) | SEQ, POLY/HARM | Stable | 2026-10-20 | Re-bakes when the feeder changes |
| SKANK walking voicings | SEQ, POLY/SKANK | Stable | 2026-10-22 | Eight knobs + per-step locks (RAM only) |
| DRIFT derived progression (feeder chords → second progression) | SEQ, POLY/DRIFT | **Beta** | 2026-12-06 | Compiled and host-tested, not yet auditioned on hardware; page settings RAM only. `HOW = PATH` anchors the answer at both ends of the feeder's phrase |
| HAND strum zone | KEY, POLY/HAND | Stable | 2026-10-07 | Pink→seagreen string gradient, black keys are option toggles |
| 41 preset drum styles | SEQ, DRUM | Stable | 2026-12-15 | Style list is independent of the progression genre; HOUSE/TECHNO/DISCO/REGGAE accent every beat kick; the eight dynamic styles are four-bar phrases, a preset keeps the track's own pattern length (16 at boot) and the whole phrase sits in the steps past it, so raising LEN uncovers the rest; FUNK / BREAKS are transcriptions (Funky Drummer, Think + Apache); JUNGLE / DNB are the two-step with the chopped break on line B; JAZZ is the NMEA Set D fast swing (six-note ride, hat foot on 2 and 4, comping snare); each lane selector is A / B / VARY / OFF, VARY is available on every lane of all 41 styles (not only JUNGLE / DNB) and is a seeded integer chop of the lane's own line A (line B plays no part; VARY 0 = line A byte for byte) that plays a new chop at each loop pass: the lowercase core kicks and snares of line A are anchors that always keep their step and letter, and the locked steps 0..7 of every bar are anchors too while the lane's Vary 1st-half switch is LOCKED (M2 F1 GROOVE page, row 2 ENC5..8 = KICK FIRST HALF / SNARE FIRST HALF / HAT FIRST HALF / PERCUSSION FIRST HALF on the panel (OLED: KICK 1ST / SNR 1ST / HAT 1ST / PERC 1ST), LOCKED/OPEN, default LOCKED; saved as bit7 of the fill byte, block stays 1440 bytes; with OPEN moves may change steps 0..7 except the kick/snare anchors), all seven moves (REPEAT, SKIP, SWAP, PUSH, ROLL, DROP, PULL) act on the unlocked non-anchor hits (steps 8..15, and steps 0..7 with the switch OPEN) and are not knobs: VARY picks them itself, the knobs set only amount / probability / 1st-half switch; the M2 DRUM page F row reads GROOVE/VARY/FILL%/MOTION% and encoder labels name each value (SC01 panel in whole words: VARIATION, KICK LINE, KICK FIRST HALF, KICK AMOUNT, KICK PROBABILITY %, KICK FILL %, KICK MOTION %, PERCUSSION, with wide captions wrapped; OLED codes KICK AMT, KICK %, KICK F%, KICK MOT, KICK LN, KICK 1ST), on the snare lane VARY can add snares but an added hit keeps 2 clear steps around it in the looping line (copy moves land on the nearest clear step, ROLL blocked there; SNARE varies on 35 of 41 styles and adds a snare on 32, JUNGLE/DNB included) and every added snare survives Snare 2 at 100 %, hits VARY writes on empty steps are lowercase and not auto-accented; core (lowercase) KICK/SNARE hits always carry the accent; manual edits (step/voice toggle, accent, probability gate, ratchet) are kept in RAM and applied on top of every bake, so VARY re-chops and style/lane changes keep them; the two F2 Vary dials and the F1 switch turn at 4 values per turn (`detSlow`); M2 F2 VARY page = Vary amount per lane on ENC1..4 (0..3 moves per bar, 0 = pass-through) and Vary probability per lane on ENC5..8 (0..100 % per loop); M2 F3 FILL% page row 2 ENC5 = Snare 2 (0..100 %, default 100: chance to drop the second snare hit of a close pair 1 or 2 steps apart at bake time, checked against kept hits so 100 % leaves none, packed in spare genre/VAR bits with marker b[1261] = 2, old saves default 100 %; block stays 1440 bytes); host check tools/drum_vary_test.cpp (20739 checks); BOSSA / SAMBA / SON / RUMBA / CHACHA follow the Lumbeat Latin page, HARDROCK / POPROCK its rock page, FUSION / NEOSOUL / BOOGIE its funk page; SALSA is the salsa convention (clave 2-3, tumbao, shaker); MAMBO / MERENGUE / CUMBIA follow the Rhythm Dictionary pages (mambo bell, tambora + guira, guacharaca + llamador) |

## Encoder, I/O, persistence

| Feature | Mode | Status | Since | Notes |
|---|---|---|---|---|
| CC 17–20 + four F-banks × two page groups | ENC 1 | Stable | 2026-09-30 | Knob positions stored per CC × channel (36×16) |
| Dial grid screen (270° arcs, CC captions) | ENC 1/2/4 | Stable | 2026-10-26 | ENC 3 keeps the plain label/value screen |
| Locked channel picker | ENC 4 | Stable | 2026-09-30 | 16 pads = 16 encoder channels |
| `ENC 4 + REC` (36×16 values + channel) | ENC 4 | Stable | 2026-09-30 | An older save is ignored |
| ENCABLETONMODE (NEXT overlay, clip grid, CC 64–71 automap) | ENC, `NEXT` | **Beta** | 2026-11-04 | Compiles and follows the protocol; the Live handshake is still unconfirmed, so the clip grid is not yet auditioned. Needs the `Teensy2048` remote script; RAM only (no EEPROM change) |
| Companion remote script `Remote Scripts/Teensy2048/` | — | **Beta** | 2026-11-04 | Tracks, clip states, clip fills, parameter pages; state only, never clock (`modes/link.md`) |
| USB-MIDI device, notes/CC/clock | all | Stable | 2026-09-25 | USB Type **MIDI** — no serial tty |
| 5-pin DIN input (Serial2) | SEQ 4 | **Beta** | 2026-11-01 | Notes only, no clock/transport |
| SEQMODE4 + REC save/restore | SEQ 4 | Stable | 2026-09-30 | Block grows per feature; older saves load with defaults |
| OLED header lint | tooling | Stable | 2026-10-26 | `tools/header_lint.py`, 21-character band |

## What "still moving" looks like

Two things move independently of this table:

- **Open tuning work** lives in `TODO.md` under *Active — tuning & bug hunt*. A feature
  with an open item there is Beta by definition, even if it feels finished.
- **EEPROM compatibility** is a promise, not a status: every block change must load an
  older save with defaults. If a save is ignored entirely (ENCMODE4), that is called out
  in the table above.
