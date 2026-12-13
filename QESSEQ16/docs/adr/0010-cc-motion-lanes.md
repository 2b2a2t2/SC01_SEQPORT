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
2. **A lane rides a knob and keeps its CC.** `DEST` = `ENC1..ENC8` says which knob records the
   lane; the lane also stores the CC number it was bound to, taken from the map with the channel's
   remembered F bank / M3 page group when `DEST` is assigned or when a take records the lane, and
   that stored number is what playback sends. Resolving the CC at send time instead (the first
   implementation) made a bank change hand a recorded lane to whatever CC the same knob sent on the
   new page — an `F4` lane's motion played on `F2`'s `ENC8` — so the number is part of the lane. A
   running take rebinds its lane to the page it is played on, and a lane with no number yet (the
   boot lanes on `ENC1..ENC4`) still resolves live. A remapped `CcConfig.h` stays the single source
   of truth.
3. **Recording is driven by the motion, not by the clock.** A knob turn is what starts a lane (at
   the head step of that channel, while the channel is armed and the transport runs); a lane nothing
   is turned on is never written, so a pass that touches nothing leaves nothing behind. Once a take
   has written a lane, each following step of that pass stores the knob's value too, so the lane is
   **one value per step** rather than a handful of turns with a hold across the gaps between them.
   The clock does bound the take: a take is **one pass over each lane's own `LEN`** — every lane
   counts its own length from the step the playhead is on, and the arm clears when the longest lane
   is done, so a take always ends where the last lane it writes ends.
4. **The lane has its own loop, and its own clock.** Automation is independent of the note pattern:
   each lane keeps a phase (`motPos`) that advances one entry per step of its channel and wraps at
   the lane's own `LEN`. A four-step fade inside a sixteen-step pattern and a **sixty-four-step
   sweep over a sixteen-step pattern** (four bars of automation, one value per note step) are the
   same mechanism, so `LEN` runs 1..64 whatever the track's length is. Recording, playback and the
   `BAR` cell all read that same phase, so what was played back is exactly what was stored. `SPEED`
   (1/64 … 1 updates per step) retimes the emission and `SMOOTH` ramps between values, both without
   adding storage.
5. **Where the UI lives.** `ENCMODE3` (hold `ENC`) owns the six parameter knobs and stops sending
   CCs; `SEQMODE 1/2` carries the arm as a `REC` tap (their note pass arms with it), while `SEQMODE3`
   keeps `REC` for the erase-all it has always had — the arm belongs to the channel, so a take armed
   on `SEQ 1/2` or an `ENC` page still records on the `SEQ 3` cells, which also draw the bar view.
   The lane erase lives on the lane page itself (`ENC 7`: CW empties the selected lane, CCW puts back
   what that erase took). While a channel is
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
- A lane outlives the pattern: changing the note length never truncates a lane, and a bar loop
  re-reads the notes while the automation keeps walking its own cycle, so a 64-step lane drifts
  against the loop instead of restarting with it.
- `ENC 7` on the lane page is the only erase, and it keeps **one undo per lane** — each of the 64
  lanes holds its own snapshot (4 KB), so erasing another lane does not lose it, and only a second
  erase of the same lane does. Its CCW turn is the undo; a punch-in take is the other recovery. The pattern clipboard and the undo snapshot do **not** carry
  lanes (the clipboard does, deliberately; the one-level undo does not).
- The `ENC 3` screen no longer sends CC while it is up, and its eight dials no longer show CC
  values — a page, not a mixer.
- Three new books have to be kept: the lane rows in `Mot.cpp`, the `CC MOTION` page in
  `Display.cpp` / `Bindings.cpp`, and the bar in `ScreenPanel.cpp`. The 128×64 Teensy strip draws
  no bar (the cells there are text only).
