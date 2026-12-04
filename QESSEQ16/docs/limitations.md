# Limitations and non-goals

Things this firmware does not do, and things it will not do. The second list matters more
than the first: several "missing" features are load-bearing decisions.

## Deliberate non-goals

| Not supported | Why |
|---|---|
| Saving patterns to EEPROM | Patterns are RAM by design. The instrument is a live performance tool: what you program is for this session, and a power cycle gives you a clean slate instead of a stale set you have to clear. Settings persist; music does not. |
| A song mode / pattern chaining | There is no arrangement layer. Bar loop and follow chains cover the live cases without introducing a second timeline. |
| Quantised recording of external MIDI into a pattern | Live recording captures what you play, not a repaired version of it. |
| MIDI clock over the 5-pin DIN | Clock and transport are USB only, so two clock sources can never both advance the sequencer. DIN carries **notes only**. |
| Persisting the `KEY 4` progression | The progression is a function of (genre, mood, tension, motion, cadence, complexity, era, surprise). Storing the output as well as the inputs would let the two disagree. |
| Arbitrary per-parameter automation lanes | CC automation is a **fixed four lanes per channel**, driven by the eight knobs (the `ENC 3` page). A lane per stored parameter would multiply the RAM cost of 16 tracks × 64 steps — the cap is the point ([ADR 0010](adr/0010-cc-motion-lanes.md)). |
| A serial console over USB | USB Type is **MIDI**, so the board exposes no tty. Diagnostics use the two serial commands on a build that has serial, plus the OLED. |

## Hard limits

| Limit | Value | Consequence |
|---|---|---|
| Pads | 48 (4× MPR121, 12 each) | — |
| LEDs | 42 | Pads 42–47 have no LED |
| Encoders | 8 | Some pages use `---` placeholders rather than a ninth knob |
| Tracks | 16, one per MIDI channel | A track cannot be moved to a second channel |
| Steps per track | 16 base, up to 64 (4 bars) | Longer phrases require bar loop |
| Notes per chord | 8 | `CHORD_MAX` |
| OLED header | 21 characters | Longer messages are pinned left, not truncated mid-word |
| Scale table | 54 entries | — |
| CC storage | 36 CC × 16 channels | Knob positions are per channel, not global |
| CC motion lanes | 4 per channel, 1 value per step, 64 steps | Sub-step capture, pitch bend and aftertouch are out of scope |
| Key range | octave −2 … +8, default 3 (C3 = 60) | — |

## Behavioural sharp edges

These are documented because they surprise people, not because they are bugs.

- **Variant 3 restores the previous variant.** Releasing the mode pad is not "stay here".
- **A page and the edit radio cannot coexist.** Opening one closes the other, and the armed
  sub-page dies with its page.
- **Some per-step values are RAM only** even though the page knobs beside them persist:
  BASS's OCT / BRW / PROB and SKANK's locks. Every step field behaves this way.
- **Regenerating clears step content** for the steps it writes. M3-hold restores one level.
- **An armed attribute needs its prerequisites.** A TIE span on a bass track only works
  with the BASS page **closed** and M1 + TIE armed.
- **`FOLLOW OFF` ignores MAP and BRW.** The line plays as generated; only the chord changes
  make a difference.
- **Mute gates the output, not the engine.** A muted track still plays internally and still
  feeds followers.
- **An EEPROM save from an older build loads with defaults for the new fields**, except
  `ENC 4 + REC`, where an older block is ignored entirely.
- **ROOT / ARP take OCT but not MAP/BRW**; STRUM's rake takes neither.
- **DRIFT's `BLOCK` rhythm depends on the track's GATE.** `POLY` holds a chord only for the step's
  gate and cannot sustain across steps, so `RHYTHM = BLOCK` writes one chord per block and leaves
  the rest empty; a short gate makes that a short chord rather than a held one, and a long gate is
  what lets the block ring. `FILL` stays available when a busier rhythm is wanted.
- **DRIFT maps steps, not time.** A slow feeder does not stretch the answer: the derived loop
  keeps the DRIFT track's own speed. To follow a 4-step `1/64` feeder's 16-bar arc, set the
  DRIFT track to `1/16` with `SPAN = 4` (one step per bar, four bars per derived chord).
- **DRIFT reads stored chords only.** A SKANK feeder's send-time walk, a probability miss or an
  arp's current note are invisible to it — only what the feeder stores is answered.
- **DRIFT's `RATE` moves the pattern while it plays, and a move is not undoable on its own.** The
  advance is a stored write but takes no snapshot, so `M3` hold restores the pattern from before the
  last explicit gesture, not the previous drift step. `RATE 0` freezes the answer, and only `REPLY`
  drifts — `SAME` / `WALK` keep the feeder's roots, so the knob is inert there.
- **DRIFT page settings are RAM only** (like HARM's), and type value `6` reads as `STEP` on a
  firmware built before DRIFT existed.
- **A lane is independent of the note pattern.** Its `LEN` is 1–64 on any track length: a 4-step
  lane repeats inside a 16-step pattern, a 64-step lane sweeps across four repeats of it, and a bar
  loop keeps re-reading the notes while the automation walks on.
- **CC automation is RAM only, one value per step, with one undo per lane erase.** One value per step means
  a slow filter sweep is staircased at the step rate (125 ms at 1/16, 120 BPM) unless `SMOOTH` is on,
  which ramps each change over the lane's update interval (about eight sends per change). `ENC 7` on the lane page erases the selected lane (CW) and
  puts back what that erase took (CCW); a fresh punch-in take is the other recovery, and a
  power cycle clears every lane like it clears the notes.
- **A lane sends the CC its destination knob sends**, resolved with that channel's F bank and M3 page
  group: switching the bank moves the automation to the new number, and a map entry edited out of
  `CcConfig.h` makes the lane silent rather than sending something else.
- **The lane page is momentary and takes the CC sends with it.** It lives on `ENC 3` (hold `ENC`), where
  the eight knobs edit the lane instead of sending CC — the sends are on `ENC 1/2/4`. A take armed with
  a `REC` tap on `SEQ 1/2` borrows that page's eight knobs and sends on the edit channel,
  so recording never needs the `ENC` screens; `SEQ 3` records with the same arm but keeps its own `REC`
  for the erase-all. While the arm is on, the page's `OCT` / `LEN` / `SPEED` /
  channel / `TRACK` / `TYPE` / `BPM` knobs wait, and each keeps its value. Their captions and value
  cells keep naming those jobs — the header (`Mot CC n = v`) is what the turn reports.

## Tooling gaps

- **No automated test suite.** Verification is compiling (`arduino-cli compile`, see
  [Build & flash](build.md)) plus playing the instrument. The one executable check is `tools/header_lint.py`, which guards
  header width and forbidden shorthand.
- **No release tags.** The de-facto version marker is the EEPROM block size; see
  [Feature status](status.md).
- **No hardware-in-the-loop CI.** Flashing requires the board on a USB port of the machine
  running the command.
