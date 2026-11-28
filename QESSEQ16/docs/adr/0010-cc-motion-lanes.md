**Status** — Accepted (2026-11-28)

## Context

The sequencer had no automation: a CC knob move went straight out on the wire and was gone.
`docs/limitations.md` listed "arbitrary per-step automation lanes" as a deliberate non-goal,
because a lane per stored parameter (gate, velocity, probability, per-step octave …) would add
16 tracks × 64 steps × N bytes to a pattern table that already costs ~72 KB.

Two facts from the hardware shaped the answer. The eight knobs are the only continuous
controllers the instrument has, and `CcConfig.h` fixes their CCs to a **1..36** domain that the
per-CC-per-channel value store can hold — so "a lane per knob" is the natural unit, and any lane
number outside that domain would have nowhere to live. The mode matrix also fixes where the UI
can go: variant 3 is the **momentary** hold of a mode pad, so `ENCMODE3` is a screen you are
already holding, and its eight knobs were doing nothing but sending CCs there.

## Decision

Automation is a **fixed four CC lanes per channel** (channel = track in this firmware).

1. **Fixed, not arbitrary.** `MOT_LANES` is a compile-time constant (4; 2 is a one-line change).
   A lane stores one value per step, `uint8_t`, 64 steps — 4,288 B for all 16 channels, ~5.3 KB
   with its headers and the pattern-clipboard copy, plus 4 KB for the per-lane erase undo. No lane
   exists for anything that is not a knob.
2. **A lane rides a knob, not a CC number.** `DEST` = `ENC1..ENC8`; the CC is resolved at send
   time from the map and the channel's remembered F bank / M3 page group, so bank changes carry
   the automation with them and a remapped `CcConfig.h` stays the single source of truth.
3. **Recording is driven by the motion, not by the clock.** A knob turn is what starts a lane (at
   the head step of that channel, while the channel is armed and the transport runs); a lane nothing
   is turned on is never written, so a pass that touches nothing leaves nothing behind. Once a take
   has written a lane, each following step of that pass stores the knob's value too, so the lane is
   **one value per step** rather than a handful of turns with a hold across the gaps between them.
   The clock does bound the take: a take is **one pass over the pattern** — it counts the pattern's
   own length from the step the playhead is on and then clears the arm, so the take can never run
   longer than the pattern it plays.
4. **The lane has its own loop, inside the pattern.** `LEN` indexes the row with `head % LEN`, so
   automation can run a *shorter* cycle than the notes (a four-step fade inside a sixteen-step
   pattern). It can never run a **longer** one: a take is one pass over the pattern, so a lane
   reaching past the pattern would keep steps the take never wrote and only come round at its own,
   later step — heard as automation that lasts far longer than the steps that were played. `LEN` is
   therefore capped at the track's pattern length (the full 64 only on a silent `LEN 0` track), and
   the take and the playback index with the same `head % LEN` window; `SPEED` (1/64 … 1 updates per
   step) retimes the emission and `SMOOTH` ramps between values, both without adding storage.
5. **Where the UI lives.** `ENCMODE3` (hold `ENC`) owns the six parameter knobs and stops sending
   CCs; `SEQMODE` carries the arm as a `REC` tap — on **any** SEQ page, so arming never depends on
   holding `SEQ` into `SEQMODE3` — and `SEQMODE3` adds the bar view; the erase lives on the lane page
   itself (`ENC 7`: CW empties the selected lane, CCW puts back what that erase took). Erase-all moved from `REC` press to `REC` hold to free the tap. While a channel is
   armed, the eight knobs of the SEQ page under the hand **borrow the CC sends on the edit channel**
   — the armed one — and stand in for their own sequence jobs, so a take is played on the page it
   was armed on and never lands on an unarmed channel; the `ENCMODE 1/2/4` sends record as before.
6. **No EEPROM.** Lanes are pattern content: RAM only, like notes, step attributes and every
   other per-step field ([ADR 0003](0003-patterns-ram-settings-eeprom.md)).

## Consequences

- Four knobs can be automated at a time per track, and every lane is bound to one of the eight
  physical knobs — a parameter with no knob cannot be automated.
- Automation resolution is the step rate; with `SMOOTH` on, a step change is a ramp — the CC leaves
  what is on the wire and reaches the step's own value over the lane's update interval in about eight
  sends (never faster than 4 ms), so a sweep is a slope instead of a staircase at 125 ms
  (1/16, 120 BPM). Sub-step **capture** is still explicitly out of scope.
- `ENC 7` on the lane page is the only erase, and it keeps **one undo per lane** — each of the 64
  lanes holds its own snapshot (4 KB), so erasing another lane does not lose it, and only a second
  erase of the same lane does. Its CCW turn is the undo; a punch-in take is the other recovery. The pattern clipboard and the undo snapshot do **not** carry
  lanes (the clipboard does, deliberately; the one-level undo does not).
- The `ENC 3` screen no longer sends CC while it is up, and its eight dials no longer show CC
  values — a page, not a mixer.
- Three new books have to be kept: the lane rows in `Mot.cpp`, the `CC MOTION` page in
  `Display.cpp` / `Bindings.cpp`, and the bar in `ScreenPanel.cpp`. The 128×64 Teensy strip draws
  no bar (the cells there are text only).
