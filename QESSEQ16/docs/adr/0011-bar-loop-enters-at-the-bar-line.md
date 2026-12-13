# 0011 — A bar loop is entered on the bar line, not by a jump

**Status** — Accepted (supersedes the bar-loop consequence of [0007](0007-per-track-length-and-speed.md))

## Context

0007 made the bar loop **teleport** the playhead to the looped bar on activation, so the loop would
not "silently drop" the rest of the pattern's time. On the panel that teleport is heard as a fault:
activating a loop on the bar that is playing (or on the bar after it) cuts the sounding bar in the
middle and restarts the loop from its first step. *User report, 2026-12-12: "when activating a loop
on a bar, there's a kind of jump (the sequencer starts playing the loop from the start of the bar
instead of continuing from where it was)."*

The time is kept by `chStepShadow[]`, which advances with the pattern whether or not a bar is
looped — that, not the teleport, is what protects the global position.

## Decision

**Activating a bar loop changes only the track's play range. The playhead is never moved by hand.**

- A head that is **already inside** the looped bar keeps counting and wraps at the bar's end.
- A head **before** the bar walks forward and enters it when it gets there.
- A loop on a bar **beyond the pattern length** is entered at the next pattern wrap, on the bar
  line, instead of being jumped into mid-pattern.
- Transport start still snaps the head to the range head, and **disabling** a loop still resumes at
  the shadow position.

## Consequences

- A loop starts on the bar's next pass, so the pattern is never cut mid-bar. Waiting up to one
  pattern length for it is the accepted cost.
- The loop still covers steps past a shorter pattern length (`headSounds`), so the wrap into a
  far bar is the only entry point that bar has.
- `loopWasOn[]` now only detects the **disable** edge; activation has no edge of its own to handle,
  which removes one place where the playhead could be written outside the walk.
