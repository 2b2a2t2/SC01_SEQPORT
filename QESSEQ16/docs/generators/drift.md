_Docs home: [Teensy2048](../README.md) · [Cheat sheet](../cheatsheet.md) · [Glossary](../glossary.md)_

# DRIFT (POLY, TYPE = DRIFT)
- **DRIFT = a second progression derived from an existing one**: a POLY+DRIFT track reads the
  **FOLLOW feeder's stored chords** — not its sounding notes — and cuts them into **blocks**: one
  chord plus how many steps it lasts. Consecutive equal chords merge, an empty feeder step keeps
  the chord before it going — except at the end of the feeder's loop, where the tail silence is
  the loop's own and does not lengthen the last chord — and a chord outside the current key keeps
  its real root (the grammar
  only judges its in-key neighbours, so borrowed chords do not turn into nonsense). The blocks are
  fitted onto the DRIFT track's own pattern length and answered, then **written into its own
  steps** (`Drift.cpp`). Playback is the normal POLY path over those steps, so the pads show the
  derived progression, you can edit it by hand, and a third track can read it.
- **A one-step loop cannot flatten the answer**: when the read finds a single block, DRIFT looks
  on along the feeder's step table to the **furthest** stored chord (not merely the first one past
  the loop, which would answer the progression's first two chords and stop) and answers *that*
  phrase — so a feeder whose pattern length is one step (or shorter than the chords it stores)
  still feeds its whole progression. `M3` reports `Drift N Blk M St`: the blocks it cut the answer
  from and the steps it wrote — one block means the feeder really offers one chord.
- **M3 tap derives and writes**, `M3` hold undoes (the shared one-level step snapshot). Under
  `RHYTHM = FILL` the write uses the track's own **FILL** (and `ALGO = EUCLID` for placement)
  exactly like the HARM bake, so a rejected step becomes a rest. **Editing the feeder** re-derives
  only the steps the track already uses — the steps that are on stay on, and a step whose chord did
  not move is left alone. **The feeder's speed never matters**: the map counts steps, not time.
  **Changing the DRIFT track's own `LENGTH`** re-lays the answer onto the new length: the fit scales
  the blocks to that length, so a pattern that just grew would otherwise stay silent past its old
  end. It re-lays the whole pattern (the `RHYTHM` write), while a feeder edit keeps the rhythm.
- **M2 opens the DRIFT encoder page** (the click announces `Drift`, M2 breathes **violet**, and
  the control row names the track's keys — `M1 = EDIT`, `M2 = DRIFT`, `M3 = GEN`). Three
  F banks, each owning `ENC1..4`; `F4` is the **APPLY** gesture:
  - **F1 BASE** — `ENC1 = OCT` (the track's own octave shift: the register the answer is voiced
    in, so the knob moves the whole progression up and down and the written chords follow), `ENC2 = FILL` (how many of the
    track's steps get a chord when `M3` writes, under `RHYTHM = FILL`), `ENC3 = HOW` (`SAME` /
    `WALK` / `REPLY` / `PATH`, default `REPLY`; `REPLY` and `PATH` draw through the current
    `KEYMODE4` genre's grammar), `ENC4 = ANCHOR` (0–100 %: how often `REPLY` keeps the
    feeder's own chord instead of replacing it)
  - **F2 VOICE** — `SHAPE` (Close / Open / Drop) · `SIZE` (Triad / 7th / 9th) · `VOICE` (0–3
    octaves) · `INV` (`Nat` = nearest voice leading, or `1st`/`2nd`/`3rd` forced). These are the
    DRIFT track's own values; the HARM page's bank is a different set of knobs
  - **F3 FIT** — `ENC1 = SPAN` (`AUTO` keeps the feeder's rhythm of chord changes by scaling each
    block to the track's length; `1`–`8` forces that many steps per block and starts the
    progression again when the track is longer) · `ENC2 = READ` (`CHRD` decodes each feeder step's
    whole chord; `ROOT` takes its lowest note as the root and the quality from the current scale) ·
    `ENC3 = RHYTHM` (`BLOCK` / `FILL` / `STAB`, below) · `ENC4 = RATE` (movement, below)
  - **`ENC5..8` keep their plain-row jobs** while the page is open: `ENC5 = GATE` (10–100 % of a
    step), `ENC6 = VEL`, `ENC7 = ACC` (the accent velocity), `ENC8 = PROB` (the track's own
    probability). The page drops the `M1` edit radio, so these four have their own path — like the
    `ARP` page — and the value row prints the numbers they move.
  - A turn on any of these knobs re-derives the steps already in use, so the page is audible while
    it is open; `RHYTHM` is the exception (it decides which steps carry a chord, so it re-lays the
    pattern and takes the undo snapshot). Opening the page drops the `M1` edit radio (one
    radio, like ARP/BASS/LEAD/HARM/COMP/SKANK), and a channel / `TRACK` / `TYPE` / mode change
    closes it; `M2` again closes the page.
- **Four ways to answer the feeder** (`HOW`, default **`REPLY`**):
  - **SAME** — the mapping check: every step of a block plays the feeder's chord, re-voiced. Clear,
    no surprises; use it to hear what the read found. Not the default, because it is a *copy* of the
    feeder's progression rather than a second one.
  - **WALK** — the block's own chord on its first step, then chords that lead into the **next**
    block: on the last step of a block with room for three, the **dominant** of the next chord,
    otherwise a passing chord one scale step below it. This is what makes the answer move.
  - **REPLY** — **the default**, and the reason the engine exists: the block's chord is a **related
    chord** instead of the feeder's, so a fresh track derives a progression that is different from
    the feeder but still belongs to it. A root drawn through the current genre's transition table
    (the same 18-genre grammar KEYMODE4, HARM and SKANK use), biased toward the relative, the
    subdominant and the neighbours. `ANCHOR` is the
    chance to keep the feeder chord anyway, and the **last block of every cycle always comes home**
    to it, so each phrase ends where the feeder is. Inside a block, `REPLY` moves like `WALK`.
    The draw is **deterministic** (a hash of the block, the chord and a per-track seed), so the
    automatic update after a feeder edit produces the same answer; **`M3` bumps the seed**, so
    every write is a fresh answer.
  - **PATH** — `REPLY`'s draw **anchored at both ends** of the feeder's phrase, so the answer
    has a trajectory instead of only a destination. The feeder's **first** chord keeps block 0
    (plain `REPLY` draws that block from the feeder's *last* chord, as if a cycle that has not
    started were already continuing) and its **last** chord keeps the final block, exactly as
    every policy already does; between the two, the engine lays a **degree line** — the
    **shortest** way round the 7-degree cycle, never more than one degree per block, endpoints
    exact — and each drawn block is pulled toward the degree that line puts at its index. The
    pull is a **weight**, not a veto: the genre grammar, `ANCHOR`'s keep-chance and `RATE`'s
    rings all still decide inside it, so `PATH` is anchored, not on rails.
    - Why a line and not a **Lagrange** polynomial through the anchors: degrees are a **7-cycle**
      (6 → 0 is one step, and there is no degree 3.5), and a cubic through anchors at
      `0 / 4 / 0 / 4` evaluates to about `5.3` and `−1.3` between them — chords that do not exist,
      so the middle of the phrase would clamp onto one degree or spill into borrowed roots. A
      smooth curve belongs on a **continuous** quantity (the answer's register), not on a scale;
      that is a future option, not this one.
    - **When there is nothing to anchor it falls back to `REPLY` for that derivation**: a feeder
      that offers a single block, or an anchor chord outside the key (a borrowed root has no
      degree). A one-chord feeder cannot have a line.
    - `ANCHOR` keeps its job (chance to keep the feeder chord) on the level-0 blocks the draw
      still touches; the two **anchors themselves are kept unconditionally**, because a
      probability is not an anchor.
- **`RATE` is the movement** (`F3 FIT`, `ENC4`, 0–100 %, boot 50): without it the answer is one
  fixed snapshot — loop the pattern and bar 9 equals bar 1 forever, which is not what the name
  promises. With it, each **feeder cycle** (the source's playhead wrapping, not a bar) rolls the
  rate; on a hit **one block** of the answer advances, so the progression morphs a block at a time
  instead of changing all at once. A block's advance walks *out and back*: ring 1 keeps the draw on
  the near relations (relative, subdominant), ring 2 opens the neighbours and the chromatic-side
  degrees, ring 3 comes home to the feeder's own chord, then the ring restarts — so the harmony
  drifts away from the feeder and returns instead of jumping. `0` = static, the old behaviour.
  - **Per feeder cycle, not per bar**, because a bar boundary falls *inside* a chord: the block map
    counts whole feeder passes, so that is where a new harmonic turn belongs. A source with no
    feeder (`FOLLOW` off, the track answers its own chords) counts its own cycles.
  - **The advance is a real, stored write** (the automatic path: steps the track already uses, no
    `FILL` re-roll, unchanged steps skipped), so `A → DRIFT B → DRIFT C` chains hear the moved
    harmony, the pads always show it, and **`M3` hold still restores the pattern from before the
    last explicit gesture** — the drift never takes the undo slot, so a move can never eat an
    undo you were relying on.
  - **Only `REPLY` has an answer to move**: `SAME` and `WALK` keep the feeder's roots, so `RATE`
    is inert there (documented, not hidden). `ANCHOR` applies at level 0 only — once a block has
    drifted it is already away from the feeder, so the return is ring 3's job, not `ANCHOR`'s.
  - The advance count is **clamped** (200), so a long session never wraps the arc back to the
    start, and the level of every block is derived from that one counter (round-robin), so the same
    position always draws the same answer — a feeder edit, a chain re-derive or a `RATE` turn can
    never produce a different progression from the same state.
- **`RHYTHM` decides which steps of a block carry a chord** (`F3 FIT`, `ENC3`), because `POLY` holds
  a chord only for its own gate and **cannot sustain across steps** — a block that re-strikes every
  step reads as a pile of stabs rather than one chord with air after it:
  - **BLOCK** — the chord lands on the **first step of each block only** and every other step is
    left empty. One chord per block, ringing for the step's gate; this is the setting that makes
    the derived progression read as harmony. A block that comes round again (a short feeder under
    `SPAN`) re-strikes on its head. `WALK`/`REPLY`'s chords inside a block have nowhere to go, so
    under `BLOCK` only the head chord is heard.
  - **FILL** — the default, and the old behaviour: the track's own `FILL%` (and `ALGO = EUCLID`)
    rolls which steps of the block land, exactly the HARM bake's rhythm. Scattered chords, more
    motion, `FILL 0` = nothing but rests.
  - **STAB** — every step of the pattern gets a chord: a hard rhythmic re-strike of the harmony
    from start to finish.
  `FILL` and `ALGO` only matter under `FILL`; `BLOCK` and `STAB` ignore them, because which steps
  land is the point of the setting. Changing `RHYTHM` **re-lays the pattern immediately** — it is a
  real write, so it takes the undo snapshot (`M3` hold restores the previous rhythm), and it keeps
  the current `REPLY` answer instead of re-rolling it, so `BLOCK` / `FILL` / `STAB` can be compared
  on the same progression. The other page knobs re-derive the steps in use without a snapshot. An
  automatic re-derive under `BLOCK` also empties the steps inside a block (it still never
  *activates* a step the player cleared), so a block stays one chord plus rests when a feeder edit
  moves its boundaries.
- **`F4 = APPLY` re-harmonises in place** — the pass a feeder edit runs, on demand. Every step the
  track **already uses** takes the chord the engine places there (the block's answer, `WALK` /
  `REPLY`'s lead, the current voicing), and **its activation and rhythm are left exactly as they
  are**: no step is switched on or off, a `BLOCK` track does not empty its block interiors, and no
  `FILL` roll happens. That is the workflow it exists for: program or record a rhythm first, then
  press `F4` to fit chords to the feeder's progression — and press it again after editing the
  feeder instead of waiting for the automatic pass. It keeps the current `REPLY` answer (no seed
  bump) and takes the undo snapshot, so `M3` hold restores the chords from before the press. The
  header reports `Fitted N Steps` (`No Feeder` when the feeder has no chords); the page must be
  open.
- **Voicing** happens in the track's own register (its `KEYMODE` octave + 24, the HARM convention,
  **plus the track's own octave shift** — the `ENC1 = OCT` knob — so the derived progression is
  written in the octave you hear and follows the knob instead of staying at the key's octave),
  one chord per filled step. With `INV = Nat` each chord takes the inversion nearest the previous
  one.
- **Chains**: because the result is written, `A → DRIFT B → DRIFT C` works — B's stored chords are
  what C reads. `FOLLOW OFF` makes a DRIFT track read **its own** chords instead of the feeder, so
  it can answer itself. A DRIFT track **never mirror-follows**: unlike STEP/STRUM/HAND its active
  steps gate the rhythm but the notes come from its own written steps. A **SKANK** feeder's walked
  voicing is invisible to DRIFT: DRIFT reads stored chords, not send-time notes.
- **Timing, by example**: a 4-step feeder at `1/64` lasts 256 ticks = 16 bars, so each feeder chord
  lasts 4 bars. With the DRIFT track at **speed 1** (one bar per loop) and `SPAN = AUTO`, the four
  blocks get four steps each: the derived loop runs 4× per feeder chord and 16× per feeder
  progression — coherent, deliberately not locked to the feeder's clock. `RATE` is the one part
  that counts cycles, and it is not a new clock rule either: it reads the feeder's own wraps, so
  the derived loop simply drifts every few passes of the feeder progression. For the **time-locked**
  version leave the pattern at 16 steps, set `SPAN = 4` and the track's own speed to **1/16** (one
  step per bar): each derived chord then lasts exactly 4 bars, the same 16-bar arc. No new clock
  rule is involved — only the per-track speed that already exists.
- **Saved/settings**: the page knobs are **RAM only** (like HARM's), the written pattern is RAM
  only like every pattern, and an older build that reads type value `6` shows the track as `STEP`.
  `M3` hold restores the pattern from before the write.
- **LEDs**: **M2 = violet** (dim while the page is closed, breathing while it is open; touch still
  lights it white); with the page open, `F1`–`F4` wear the same violet — the armed bank bright
  (`F1 BASE` / `F2 VOICE` / `F3 FIT`), the other two dim, and `F4` (`APPLY`, a press not a bank)
  dimmest until it is touched. **M3** carries the slow hue cycle of the generator button.

See [HARM](harm.md) for the inverse direction (bass line → chords), [SKANK](skank.md) for
send-time voicing, and [Concepts](../concepts.md) for stored vs derived notes.
