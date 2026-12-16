# Live arpeggio from your DAW

**Goal** — hold a chord in the DAW and hear the device arpeggiate it, with nothing recorded.

**Before you start** — a MONO track with **TYPE = ARP**, and a DAW sending notes on a known
channel.

## Steps

1. `SEQUENCER 3`: **ENC6 = TRACK** to the ARP track, **ENC7 = TYPE** → `MONO`, transform
   → `ARP`. **ENC5 = INCH** to the channel the DAW sends on.
2. `SEQUENCER 4`: **ENC3 = EXT IN** → `LIVE`, **ENC4 = SRC** → `USB`.
3. Either leave the ARP track's steps **empty** (LIVE then plays the chord on every step), or
   press the steps you want as **live gates** to build a rhythm — with `LIVE` they store no
   chord and follow the incoming chord. LIVE only fills steps that have no stored content,
   so a programmed step keeps its own chord.
4. Start the transport. Either press **PLAY** (`SYNC = INT`, the device is master) or send
   clock from the DAW (`SYNC = EXT`).
5. Hold a chord in the DAW. The ARP walks it, gated by the pattern's rhythm. For a latch
   (the arpeggio continues after release), turn `SEQUENCER 3` **ENC1 = HOLD** `ON` on the
   ARP track.

## What you should hear

An arpeggio that plays while you hold the chord, or keeps playing after release when **HOLD**
is `ON`. With `HOLD` `OFF`, release rests those steps again.

## Variations

- **THRU** instead of LIVE forwards the notes out on the track's output channel — a per-track
  MIDI thru box.
- **Recording incoming notes works in `ON`, `THRU` and `LIVE`**: arm **REC** on the track
  (the keyboard does not need to be on its channel) and play from the DAW. In `CHORD`
  listen a held chord lands on the step under the playhead and each released note starts
  a fresh step; a DAW arpeggio of single notes lands one note per step. `THRU` still
  forwards the raw notes as it records them.
- To **keep the arpeggio you heard** rather than the held chord, arm **REC** with the
  step-edit row's **`LISTEN`** → `NOTE` (in `LIVE`): each arp note is written to the
  step it sounds on, one note per step, and the track's key edges stay out of the way.
  `PLAY` → `RECORDED` then plays that line back exactly as it was captured — see
  [Live recording](../modes/seqmode.md#live-recording).
- Swap the transform to `BASS` or `LEAD` and the same held chord becomes a different part.

## Traps

- Without **HOLD** (`SEQMODE3 ENC1` on the ARP track) the gesture must be **held**. Pending
  notes survive a release for the record workflow, but LIVE playback stops when the chord is
  let go.
- `SRC` must match the port the notes arrive on. A note-off only reaches tracks whose SRC
  allows that port — otherwise the track keeps its note.
- DRUM tracks ignore LIVE.
- Clock and transport are **USB only**; a 5-pin source cannot drive the transport.

See [Swing & external input](../modes/timing.md) and [ARP](../generators/arp.md).
