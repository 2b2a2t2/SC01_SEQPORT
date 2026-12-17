# Changelog

User-visible changes, newest first. The firmware has **no tagged releases** yet, so the
de-facto version marker is the size of the saved-settings block (see
[Compatibility](#compatibility)).

## Unreleased

- **Step timing: legend band split into rows and chips, black-on-black card fill removed**
  (`ScreenPanel.cpp`): the board `DIAG` showed `lat=` up to 17.4 ms on mode / channel
  changes. The largest single paint region was `drawLegendBand()` (480 x 84 px fill
  plus 11 chips in 3 rows, ~17-23 ms of SPI). It now paints each row's fill in two
  halves and each chip as its own piece, with `seqStepBreath()` between the pieces;
  `drawKeyLegend()` and the 6 px strip under the last row get a breath around them.
  The `mainDirty` block no longer runs `fillRoundRect` for the card ground: `COL_GRIDBG`
  equals `COL_BG` (both black), so that 480 x 130 px fill (~15 ms) was invisible and held
  every mode or channel switch. Same pixels, same order, same single pass. Compiled
  (818 079 B flash / 62 %, RAM 216 780 B / 66 %, 110 900 B free); **not flashed /
  not auditioned** (no board).

- **Step timing: knob sweep split 4 + 4 with a step dispatch between reads**
  (`Encoders.cpp`, `TouchChips.cpp`, `QESSEQ16.ino`): the first real `DIAG` at
  120 BPM showed the clock tight (`jit=` 16–66 µs, `drop=0`) but step notes
  1.0–4.2 ms late in steady play (`lat=`, `stp=` ~0.9 ms), with `in=` holding the
  loop 3.9–4.4 ms every pass for the 8-knob I2C sweep. `pollEncoders()` now
  reads four knobs per pass (the other four the next pass, ~10 ms later) and
  calls `seqStepBreath()` before each read; `pollTouchChips()` calls it between
  chips and `loop()` calls it before `ledsFlush()`. A due step should wait for
  one I2C read (~0.5 ms) instead of the whole sweep. Compiled (818 015 B flash /
  62 %, RAM 216 780 B / 66 %, 110 900 B free); **not flashed / not auditioned**
  (no board).

- **Stability: save buffers off the loop stack, EXT clock-loss timeout, USB
  unplug all-notes-off, touch I2C guards, fixed Serial command buffer**
  (`Keyboard.cpp`, `Events.cpp`, `SeqClock.cpp`, `UsbMidiShim.cpp/.h`,
  `ScreenPanel.cpp`, `TouchChips.cpp`, `QESSEQ16.ino`):
  - `seqCfgSave`/`seqCfgLoad` (1440 B) and `encCcSave`/`encCcLoad` (579 B) now
    use static blocks instead of a local array on `loop()`'s 8 KB stack. Static
    RAM grows by ~2 KB (214 556 → 216 580 B, 66 %), the stack no longer holds
    a 1.4 KB or 579 B array during a save or load. They are reached through an
    array reference (`uint8_t (&b)[SEQ_EE_LEN]`): `EEPROM.get()`/`put()` take
    the block size from the array type, so a plain pointer would move only 4
    bytes and clobber itself (boot panic in `seqCfgLoad`).
  - EXT sync: 300 ms with no incoming 0xF8 now acts like Stop (`uClock.stop()`,
    notes released, `CLK LOST` printed once), so a pulled cable or a paused
    DAW no longer leaves the transport running.
  - USB mount/unmount (core `ARDUINO_USB_STARTED_EVENT` / `STOPPED_EVENT`) sets
    a flag that `pollSeqClock()` handles in loop context: it drops the stale RX
    ring, releases tracked notes (`seqStepStop()`) and sends All Sound Off
    (CC 120) + All Notes Off (CC 123) on all 16 channels (`USB link reset`).
  - Touch I2C: pad-bus timeout cut from 20 ms to 5 ms per transaction
    (`Wire.setTimeOut(5)`); the header-tap read (`scrTapHeader()`, LovyanGFX
    FT5x06) turns itself off after 3 reads slower than 10 ms.
  - `loop()`'s Serial command buffer is a fixed `char[16]`, not a `String`.
  Compiled (818 067 B flash / 62 %, RAM 216 580 B / 66 %, 111 100 B free),
  `header_lint.py` clean; **not flashed / not auditioned** (no board).

- **Timing diagnostics: `lat=` and `jit=` and a split `DIAG` line** (`SeqClock.cpp`,
  `SeqClock.h`, `QESSEQ16.ino`): the board `DIAG` at 120 BPM showed 23–24 ms
  `pump=` spikes, a 4 ms input section and a 3 ms display section, but the line did
  not say which part held `loop()`. `seqDiagNote()` now only stores the worst per
  section and `seqDiagTick()` prints the line once a second at the end of `loop()`,
  outside every timed section. New columns: `lat=` (µs from the step edge to the
  note dispatch, the real step lateness), `jit=` (worst difference between two
  0xF8 spacings and the nominal 24 ppqn period), `mid=` (`seqPumpMidi`), `stp=`
  (`seqStepBreath`), `p2=` (second `pollSeqClock`), `rbk=` (the rebake/drift
  polls); `pump=` and `dsp=` now time only the rest of the first `pollSeqClock`
  and `displayUpdate`. The line prints every second (it used to print only over
  1 ms), so `lat=` and `jit=` stay visible when every section is fast. It is
  built in a static `diagLine[192]` and fed to `Serial` in chunks as
  `availableForWrite()` reports room: the CDC TX FIFO is only 64 bytes
  (`CONFIG_TINYUSB_CDC_TX_BUFSIZE`), so a one-shot print of the ~160-char line
  blocked on a `>176` guard and never showed. Compiled (817 967 B flash / 62 %,
  RAM 216 772 B / 66 %, 110 908 B free); **not flashed** (no board).

- **Lower RAM use: layer undo/redo keeps 4 steps per direction instead of 8**
  (`Keyboard.cpp`, `Keyboard.h`): the 16 `LaySnap` snapshots behind the hold-M2
  layer overlay (`layStack[2][8]`) were the largest RAM block, and the static RAM
  use crossed the 75 % warning line (246 308 B of 327 680 B). `LAY_UNDO_N` is now
  4, so mute / erase / flatten undo and redo walk 4 steps instead of 8 and everything
  else is unchanged. Static RAM is now 214 516 B (65 %), about 113 KB free.
  Compiled; **not auditioned** (no board).

- **EXT clock no longer wobbles when a button is touched** (`UsbMidiShim.cpp`,
  `UsbMidiShim.h`, `SeqClock.cpp`, user report: with MIDI clock from Ableton,
  every button touch made the beat jitter): in EXT sync uClock computes the
  external tempo and the phase lock from `micros()` at each `clockMe()` call,
  and on SC01 that call ran only when `loop()` polled `usbMIDI.read()`. A button
  event that repainted the panel held `loop()` for a few milliseconds, so
  several 0xF8 ticks were read back to back and the external tempo jumped for a
  beat. The USB-MIDI receive callback (`tud_midi_rx_cb`, the high-priority USB
  task) now drains the TinyUSB FIFO into a software ring; a 0xF8 clock byte
  calls the clock handler right there at arrival, and all other packets wait in
  the ring for `usbMIDI.read()` in `loop()` as before. The CLKGAP / CLKBURST
  diagnostic prints moved to `pollSeqClock()`, so the USB task never waits on
  `Serial`. Compiled; **not flashed** (no board).

- **DRUM lane `OFF` saved on SEQMODE4 + REC now loads as `OFF`** (`Keyboard.cpp`,
  user report: the PERC lane set to `OFF` came back as `VARY` after a reboot): the
  lane enum is `A B VARY OFF`, but the EEPROM code is `A0 B1 OFF2 VARY3`. The
  save mapped only `VARY` to 3 and left `OFF` (enum value 3) as 3, so both saved
  as 3 and both loaded as `VARY`. The save now writes `OFF` as 2. Block size
  stays 1440 bytes, load code unchanged. Compiled; **not flashed** (no board).

### ARP: one live arp voice on LIVE, octave applied to the keyboard arp

- **ARP track on `EXT IN = LIVE`: no more double arp note on octave change**
  (`Keyboard.cpp`, user report: changing the octave on an ARP track set to `LIVE`
  made the output the live played note plus a transposed octave): the live
  keyboard arp voice ran beside the track's own `LIVE` pass, which applied the
  track octave while the keyboard voice did not. The keyboard voice is now
  skipped while the keyboard channel's track is `EXT IN = LIVE` (that track's
  engine owns the gesture, with its steps, gates and HOLD), and on other tracks
  it applies the same playback transpose (octave, per-bar OCT/TRANS, TRANS,
  Klock) as the engine. Compiled; **not auditioned** (no board).

### ARP track: HOLD on SEQMODE3 ENC1, live-gate steps

- **SEQMODE3 ENC1 = `HOLD` on a MONO+ARP track** (`Keyboard.cpp`, `SeqClock.cpp`,
  `Events.cpp`, `Display.cpp`): replaces the octave shift on that track (the octave
  stays on the ARP page's ENC1 in SEQMODE 1/2/4). `ON` keeps the incoming live chord
  latched after the keys or external notes are released — `EXT IN = LIVE` and the live
  keyboard arp keep walking it; `OFF` rests the live steps again. Packed in bit 1 of
  the per-track PAD byte, so the SEQ EEPROM block stays 1440 bytes and older saves
  load with HOLD = OFF.
- **ARP steps can be activated with an empty feeder or `EXT IN = LIVE`**
  (`Keyboard.cpp`): pressing an empty step on an ARP track used to be refused
  (`Feeder track empty` / `No notes to record`) or stored a chord, so a rhythm could
  not be built for the live chord. It now marks a **live gate** (no chord stored): in
  `LIVE` the gated steps play the incoming chord and, once any gate exists, the other
  empty steps rest; in `FOLLOW` the gates play the feeder chord. Click again to
  disable; the flags travel with rotate / copy / paste / repeat / undo. Compiled;
  **not auditioned** (no board).

### External MIDI can be live-recorded on a track

- **EXT IN `LIVE` / `THRU` now record incoming notes** (`Keyboard.cpp`, user
  report: track 5 MONO ARP with EXT INPUT `LIVE` or `THRU` could not record a
  channel 5 chord or arpeggiated notes): `extNoteOn` never fed the live
  recorder, the `LIVE` arp-capture hook was rejected by the keyboard-channel
  guard when the keyboard sat on another track, and `REC` could not even be
  armed (or was disarmed on a keyboard channel change) without the keyboard
  channel matching the edit track. Incoming notes now record like a keyboard
  gesture — a held chord lands on the playhead step, each released note starts
  a fresh step — in `ON`, `THRU` and `LIVE`; `LIVE` + MONO + `LISTEN = NOTE`
  keeps capturing the arp output one note per step; and a track with `EXT IN`
  ≠ `OFF` arms and keeps a pass with the keyboard on any channel. `EXT IN =
  OFF` tracks still need the keyboard channel match. Compiled; **not auditioned**
  (no board).

### Drum page: F-row legend fixed, encoder captions made explicit

- **DRUM page F-row labels fixed** (`Display.cpp`): with the M2 DRUM page
  open the F row had no legend branch, so F1/F2 fell through to `M1`/`M2` and
  F3/F4 to `ACC`/`PROB`, and the panel never filled the armed set. It now
  reads **`GROOVE · VARY · FILL % · MOTION %`** (F1..F4), and
  `writeLegends()` marks the armed set in the panel legend. With the page
  closed on a DRUM track the F row now reads **`--- · RATCH · ACC · PROB`**
  on the OLED (**`--- · RATCHET · ACCENT · PROBABILITY`** on the SC01 panel;
  F2 = RATCHET, F3 = ACCENT, F4 = PROBABILITY) instead of falling through
  to `M1`/`M2` for F1/F2.
- **Encoder captions name each value** (`Display.cpp`, `ScreenPanel.cpp`):
  base/F1 row 1 = `GENRE · VAR · FILL % · MOT %`; base row 2 = `KICK LN ·
  SNARE LN · HAT LN · PERC LN` (line selector); F1 row 2 = `KICK 1ST · SNR
  1ST · HAT 1ST · PERC 1ST` with values **LOCKED** / **OPEN** (was bare
  `ON` / `OFF`); F2 row 1 = `KICK AMT · SNR AMT · HAT AMT · PERC AMT` (Vary
  amount), F2 row 2 = `KICK % · SNR % · HAT % · PERC %` (Vary probability);
  F3 row 1 = `KICK F% · SNR F% · HAT F% · PERC F%` and row 2 = `SNARE 2`
  (was `SNR2`); F4 row 1 = `KICK MOT · SNR MOT · HAT MOT · PERC MOT`. The
  SC01 panel spells `MOT` / `MOTION`, `LN` / `LINE`, `AMT` / `AMOUNT`, `SNR`
  / `SNARE` and the `%` captions out in full through `kFullNames`; the
  F1 switch announcement reads `Kick 1st Open` / `Locked` (`Events.cpp`).
  `tools/screen_states_preview.html` full-name table follows.
- **No abbreviations on the SC01 panel labels** (`ScreenPanel.cpp`,
  `tools/screen_states_preview.html`; user: "didn't we agree not to use
  abbreviations anymore?"): the DRUM page full-name table now spells every
  word out — `VAR` = `VARIATION` (was `VARIANT`), `PERC` = `PERCUSSION`,
  `1ST` = `FIRST HALF`, `PROB` = `PROBABILITY` — so the panel reads `KICK
  LINE · SNARE LINE · HAT LINE · PERCUSSION LINE`, `KICK FIRST HALF · SNARE
  FIRST HALF · HAT FIRST HALF · PERCUSSION FIRST HALF`, `KICK AMOUNT · … ·
  PERCUSSION AMOUNT`, `KICK PROBABILITY % · … · PERCUSSION PROBABILITY %`,
  `KICK FILL % · … · PERCUSSION FILL %`, `KICK MOTION % · … · PERCUSSION
  MOTION %`. A cell caption wider than the 108 px text column now wraps onto
  a second line (value dropped to `y+30`) instead of being cut short. The
  closed DRUM-track F row already expands to `--- · RATCHET · ACCENT ·
  PROBABILITY` on the panel; the 128x64 OLED keeps its documented short
  codes (see `docs/glossary.md`).
- **The seven VARY moves are not knobs** (docs): REPEAT, SKIP, SWAP, PUSH,
  ROLL, DROP and PULL are chosen by VARY itself from its seed. There is no
  knob for a single move or slice. The knobs are **Vary amount** (F2 VARY
  row 1, `ENC1`..`ENC4`, 0..3 moves per bar), **Vary probability** (F2 VARY
  row 2, `ENC5`..`ENC8`, 0..100 % per loop) and the **Vary 1st-half switch**
  (F1 GROOVE row 2, `ENC5`..`ENC8`, LOCKED / OPEN). Clarified in
  `docs/reference/drum_styles.md`, `docs/generators/drum-styles.md`,
  `docs/modes/drum.md`, `docs/reference/display.md`, `docs/status.md`.
- SC01 compile exit 0 (flash 62 %, RAM 244 836 B / 74 %, 82 844 B free
  locals; see the build log for the exact flash size); `header_lint.py`
  exit 0; **not flashed, not viewed** (no board attached).

### Drum page: VARY can add snares again (clear gap, anchors hold, Snare 2 100 %)

- **VARY adds snares on the SNARE lane again** (`DrumVary.h`, user: "now
  vary adds no snares at all"): the old 2-step gap blocked every copy target,
  so sparse snare lines such as JUNGLE / DNB stayed line A. Now on the SNARE
  lane a copy move (REPEAT, PUSH, PULL) places the copied hit on the nearest
  empty, anchor-free step in its direction that has 2 clear steps around it
  (within 2 steps of no other hit) in the whole looping line; ROLL is still
  blocked. Anchors (lowercase core kicks / snares of line A) still hold their
  step and letter always (any amount, pass, 1st-half switch), SWAP / SKIP /
  DROP still never touch an anchor, and no close snare double is written. The
  gap uses the whole line, so an added hit near a bar edge cannot be dropped
  by Snare 2 and cannot push an anchor out. Across the 41 styles the SNARE
  lane varies on 35 and adds a snare on 32 (dense lines with no clear step
  stay line A); every added snare keeps its place under Snare 2 at 100 %.
  Overall: 158 of 164 lane lines differ from line A, 79 lose a hit, 131 gain
  one, 69 move one; 41 of 41 styles vary; 474 of 492 alt-pass chops differ;
  151 of 164 lanes change steps 0..7 with the switch ON. This supersedes the
  "VARY adds no close snare" entry below.
- Host check `tools/drum_vary_test.cpp`: new SNARE checks (JUNGLE / DNB
  snare varies and adds a snare; every added snare keeps 2 clear steps in the
  looping line and survives Snare 2 at 100 %; SNARE varies on 35 / adds on 32
  of 41 styles; a no-slot snare line stays line A). **20739 checks, 0
  failures**. SC01 compile exit 0 (815 147 B flash / 62 %, RAM 244 836 B /
  74 %, 82 844 B free locals); `header_lint.py` exit 0; **not flashed, not
  turned, not heard** (no board attached).
- Docs: review sheet (new rule, counts, regenerated JUNGLE / DNB sample
  lines), generators doc, `docs/modes/drum.md`, `docs/status.md`,
  `docs/build.md`.

### Drum page: VARY anchors hold; VARY adds no close snare; Snare 2 100 %

- **Anchor kicks and snares hold under VARY again** (`DrumVary.h` flags
  `DRUM_VARY_KEEP_CORE` / `DRUM_VARY_SNARE_GAP`, set per lane in `Drum.cpp`):
  the lowercase core hits of line A on the KICK and SNARE lanes keep their
  step and letter always - whatever the Vary amount, loop pass or 1st-half
  switch. The switch OFF still locks steps 0..7 of every bar for all lanes;
  with ON, moves may change steps 0..7 except the kick/snare anchors. This
  supersedes the two VARY / Snare 2 entries below (anchors-only-locked-half
  and default 90 %).
- **VARY adds no close snare**: on the SNARE lane a move never writes a hit
  within 2 steps of another hit (circular inside the 16-step bar) and ROLL is
  blocked. Copy moves from an anchor (REPEAT / PUSH / PULL / ROLL) cannot land
  near the anchor, so a sparse snare line such as JUNGLE / DNB (hits 4 and 12
  only) stays exactly line A; uppercase ghost snares may still skip / move
  where the gap allows. HAT / PERC and non-anchor hits keep all seven moves:
  130 of 164 lane lines differ from line A, 79 lose a hit, 99 gain one, 65
  move one; 41 of 41 styles vary; 390 of 492 alt-pass chops differ; 126 of 164
  lanes change steps 0..7 with the switch ON.
- **Snare 2 default 100 % and compares against kept hits** (`drumSnareThin`,
  `Drum.h`): a hit that follows a **kept** snare hit within 2 steps is dropped
  with the knob's percent chance; the earlier kept hit stays. Comparing the
  output (not the raw input) restores alternate hits (0, 3, 7, 11 from
  `a-aa---a---aa---` at 100 %) and at 100 % leaves no two snare hits 1 or 2
  steps apart in any style. Default 100 % (was 90 %); `SEQ_S2MARK = 2` at
  `b[1261]`, so saves without the marker or with old marker 1 get 100 %.
  EEPROM block stays 1440 bytes.
- Host check `tools/drum_vary_test.cpp`: new anchor, gap and Snare 2 checks;
  **16978 checks, 0 failures**. SC01 compile exit 0 (814 711 B flash / 62 %,
  RAM 244 836 B / 74 %, 82 844 B free locals); `header_lint.py` exit 0; **not
  flashed, not turned, not heard** (no board attached).
- Docs: review sheet (new VARY rules + regenerated JUNGLE/DNB sample lines),
  generators doc, `docs/modes/drum.md`, `docs/status.md`, `docs/build.md`.

### Drum page: anchor accents and manual edits that survive a bake

- **Anchor kicks and snares always carry the accent** (`Drum.cpp`): every
  lowercase (core) hit of the KICK and SNARE lanes is accented whatever MOT
  rolls. On a VARY line only a hit on a step where line A has a hit is
  accented, so VARY-added hits stay unaccented unless MOT rolls them. Uppercase
  ghost hits are not auto-accented; the four-to-the-floor beat kick and the
  BREAKS/FUNK uppercase snare accent stay.
- **Manual edits survive VARY and style changes**: a manual step toggle (any
  drum voice, including a voice the style does not use), a manual accent, a
  probability gate and a ratchet are kept in RAM and applied on top of the
  style result at every bake. `Drum.h` / `Drum.cpp`: `drumManualNote` /
  `drumManualAccent` overlay (`dManNoteOn/Off`, `dManAccOn/Off`, 16 tracks ×
  64 steps × 16 voices, 8 KB static); `drumBake` merges the overlay after the
  style phrase roll. `Keyboard.cpp`: `stepDrumToggle`, `stepAttrToggle` and
  `liveRecAppend` record manual notes/accents; `stepDrumWriteTo` keeps the
  step's probability gate mask and ratchet row across the bake. So changing
  genre, lane, FILL / MOT / VAR or a VARY re-chop at the loop end no longer
  erases your own steps or settings. RAM only, like the patterns.
- Host check `tools/drum_vary_test.cpp`: unchanged rules, **17531 checks, 0
  failures**. SC01 compile exit 0 (814 391 B flash / 62 %, RAM 244 836 B / 74
  %, 82 844 B free locals); `header_lint.py` exit 0; **not flashed, not
  turned, not heard** (no board attached).
- Docs: review sheet, generators doc, `docs/modes/drum.md`, `docs/status.md`.

### Drum page: VARY moves act on all unlocked hits; Snare 2 catches close doubles

- **VARY anchors are only the locked first half** (`DrumVary.h`): while a lane's
  Vary 1st-half switch is OFF, steps 0..7 of every bar are the only anchors.
  Steps 8..15 are open: every hit there can be repeated, skipped, swapped,
  pushed, pulled, rolled or dropped, so REPEAT, SKIP, SWAP, PUSH, ROLL, DROP
  and PULL all occur on any lane (the old rule made every line A hit an anchor,
  so only copies around anchors happened: SKIP/SWAP/DROP were nearly dead and
  a PUSH from snare 4/12 gave the 4 & 6 / 12 & 14 doubles). No dense-lane
  beat-grid fallback is needed. With the switch ON there are no anchors. Still
  VARY 0 = line A, line B unused, only line A voices, lowercase added hits,
  1..3 moves per bar, no overlap, never empty; all 164 lane lines change at
  VARY 1..3 (131 lose a hit, 137 gain one, 116 move one) and all 492 alt-pass
  chops differ.
- **Snare 2 widened to close pairs and default 90 %** (`drumSnareThin`,
  `Drum.cpp`): a snare hit that follows another within 2 steps (1 = a 16th,
  2 = an 8th: 4 & 5, 4 & 6, 12 & 13, 12 & 14) is dropped with the knob's
  percent chance; the earlier hit stays. Range stays 0..100 %. EEPROM: same
  packed spare bits, `b[1261] = 1` marks the value as real; a save without the
  marker (or an older block) gets the default 90 %. Block stays 1440 bytes.
- Host check `tools/drum_vary_test.cpp`: new rules (anchors = locked first half
  only; all seven moves driven directly on an unlocked bar, so SKIP/SWAP/DROP/
  ROLL cannot go dead; lanes with fewer/more/moved hits 131/137/116 of 164;
  lanes that change steps 0..7 with the switch ON 161 of 164; Snare 2 100 %
  drops snares 6 and 14 after 4 and 12 and leaves no hits 1 or 2 steps apart in
  any style). **17531 checks, 0 failures**.
- Docs: review sheet (VARY section + new sample lines), generators doc,
  `docs/modes/drum.md`, `docs/status.md`, `docs/build.md`. SC01 compile exit 0
  (813 643 B flash / 62 %, RAM 236 644 B / 72 %, 91 036 B free locals);
  `header_lint.py` exit 0; **not flashed, not turned, not heard** (no board
  attached).

### Drum page: Snare 2 knob lowers two consecutive snares

- New **Snare 2** knob on the **M2 F3 FILL%** page, row 2 ENC5 (0..100 %,
  default 0): when the pattern bakes, a snare hit that directly follows
  another snare hit is dropped with this percent chance (`drumSnareThin` in
  `DrumVary.h`). It works on the SNARE lane whatever line it plays (A, B or
  VARY); the line loops, so step 0 follows the last step of the line.
- Saved in the spare high bits of the per-track genre and VAR bytes
  (`Keyboard.cpp`): 2 low bits in `b[666+i]` bits 6..7, 5 high bits in
  `b[682+i]` bits 2..6. The EEPROM block stays 1440 bytes; an older save has
  those bits 0 and reads Snare 2 = 0 % (off).
- Host check: `tools/drum_vary_test.cpp` adds Snare 2 checks (0 % unchanged,
  100 % leaves no two consecutive hits, wrap pair at line end, length kept,
  determinism, all-rest and empty lines, every snare line of the table).
  **18537 checks, 0 failures**.
- Docs: review sheet, generators doc, `docs/modes/drum.md`, `docs/status.md`.
  SC01 compile exit 0 (813 695 B flash / 62 %, RAM 236 644 B / 72 %);
  `header_lint.py` exit 0; **not flashed, not turned, not heard** (no board
  attached).

### Drum page: VARY works on line A, F1 knob for steps 0-7

- **VARY now works on line A only** (`DrumVary.h`): line B is a separate
  authored alternate and plays no part in VARY. VARY 0 is line A byte for byte;
  the hits of line A are the anchors (they keep their step and letter); a move
  only copies or moves notes on the other unlocked steps.
- **First half locked by default**: steps 0..7 of every bar (the first two
  beats) stay on line A. New per-lane **Vary 1st-half switch** on the **F1
  GROOVE** page, row 2 (`ENC5`..`ENC8` = KICK / SNARE / HAT / PERC, OFF / ON,
  clamped 0/1, `detSlow`). With ON, moves may change steps 0..7 too: 159 of
  164 lanes change in steps 0..7 at amount 1..3.
- **Dense lanes** are now the lanes with no empty unlocked step in line A
  (7 lanes with the switch off, e.g. the TRAP 16th hats): there the anchors are
  the beat hits (step 0, 4, 8, 12 of the bar) and the other unlocked hits may
  move. Every dense lane changes at amount 1..3.
- Copy moves from an anchor (REPEAT, PUSH, PULL, ROLL) leave the anchor and add
  a hit on the new step.
- **EEPROM**: the 1st-half switch is bit7 of the per-lane fill byte
  (`b[762 + i*4 + l]`); fill stays 0..100 (7 bits), and an older save has bit7
  = 0 (OFF). Block length unchanged at 1440 bytes.
- **Host check** `tools/drum_vary_test.cpp` rewritten for line A: VARY 0 = line
  A, anchors, only line A voices, lowercase added hits, steps 0..7 locked for
  every style/lane/amount/pass while the switch is off, switch on changes steps
  0..7, dense lanes, ROLL from upper-case `A`, single hit never dropped,
  all-rest line safe. **18390 checks, 0 failures**; 41 of 41 styles vary; 164 of
  164 lane lines differ from line A at amount 1..3; 492 of 492 alt-pass chops
  differ; 7 of 7 dense lanes change.
- Docs: review sheet (new VARY section + JUNGLE/DNB sample lines), generators
  doc, `docs/modes/drum.md`, `docs/status.md`. SC01 compile exit 0 (813 099 B
  flash / 62 %, RAM 236 564 B / 72 %); `header_lint.py` exit 0; **not flashed,
  not turned, not heard** (no board attached).

### Drum page: VARY-added hits are lowercase (not accented/optional)

- A hit VARY writes on a step where line B was empty comes out **lowercase**
  (`drumVaryLower` in `DrumVary.h`): REPEAT's copy, ROLL's two hits, the new step
  of PUSH / PULL, and SWAP onto an empty step. An upper-case letter in the tables
  is an optional hit (FILL% may drop it) and the accent carrier, so VARY-added
  notes came out upper-case when the source hit was (e.g. TRAP 16th hats, BOOMBAP
  snare). They are now normal notes: always played, accented only by the usual MOT
  roll. A hit that lands on a step where line B already had a hit (SWAP between two
  hits) keeps its authored letter; anchors and VARY 0 are untouched.
- Host check: new rule "a hit VARY adds at an empty step is lowercase" over every
  style, lane and amount, plus a synthetic ROLL from an upper-case `A` that must
  add `a` at 14 and 15 and keep the authored `A`. **9251 checks, 0 failures**;
  492 of 492 lane lines differ from B at amount 1..3; 32 of 32 dense lanes change;
  JUNGLE / DNB sample lines unchanged.
- Docs: review sheet "Added hits are lowercase", generators doc. SC01 compile exit
  0 (812 843 B flash / 62 %, RAM 236 492 B / 72 %); `header_lint.py` exit 0; **not
  flashed, not turned, not heard** (no board attached).

### Drum page: dense VARY lanes change again; F2 VARY dials slower

- **Dense lanes fixed**: on 32 lanes line A covered every hit of line B, so the
  line A anchors left no free step and VARY returned line B (TRAP 16th hats, FUNK
  snare, HIPHOP/ROCK/AFRO/ELECTRO hats, BOSSA and SON kick ...). Only on those
  lanes the anchors now fall back to a beat grid (`drumVaryDense` /
  `drumVaryAnchorAt` in `DrumVary.h`): a line B hit on step 0, 4, 8 or 12 of a bar
  stays; a bar with no hit on a beat keeps its first hit. Other lanes keep the
  line A anchors (JUNGLE/DNB kick 0/10, snare 4/12 unchanged).
- **Move-type fallback**: the drawn move type and step are tried first, then the
  next step, then the other six move types; a move is skipped only when the bar
  has no legal move at all. Needed for the dense lanes whose only legal move is
  ROLL (BOSSA / SON kick): they now change at amount 1..3. Side effect: **all 492
  lane lines differ from line B at some amount 1..3** (was 355) and all 492
  alt-pass chops differ (was 374). JUNGLE/DNB sample lines in the review sheet
  were regenerated.
- **Host check**: adds the dense-lane rule: all 32 dense lanes change at amount
  1..3 first pass, TRAP hat anchors are its beat hits and VARY 2 differs from line
  B, FUNK snare VARY 2 differs from line B, synthetic no-beat bar keeps its first
  hit, and every lane line differs from B at some amount 1..3. **8102 checks, 0
  failures**.
- **M2 F2 dials slower**: Vary amount (row 1) was 1 count per move and Vary
  probability used the list step (8 values per turn). Both now use `detSlow`
  (`Drum.cpp`): twice the stepped width — 24 counts per value on the SC01
  detentless knobs (4 values per turn), 8 counts on the quadrature ones. Amount
  0..3 takes 3/4 turn; the 8 probability levels take two turns.
- Docs: review sheet ("Dense lanes fall back to a beat grid", "Dial feel", new
  sample lines), generators doc, `docs/modes/drum.md`, `docs/status.md`. SC01
  compile exit 0 (812 683 B flash / 62 %, RAM 236 492 B / 72 %);
  `header_lint.py` exit 0; **not flashed, not turned, not heard** (no board
  attached).

### Drum page: VARY applies to all 41 styles (docs and check clarified)

- No code limit existed: `drumBake()` / `drumVaryPoll()` already accept VARY on
  every lane of all 41 styles. The docs and the sample lines named JUNGLE and DNB
  only, which made it read as if VARY was for those two styles.
- Review sheet and generators doc now say it plainly: VARY works on every lane of
  all 41 styles; anchors are the hits of that style's line A (HOUSE kick 0/4/8/12,
  ROCK snare 4/12, JUNGLE/DNB kick 0/10 and snare 4/12); a lane whose line A covers
  every hit of line B (TRAP 16th hats) plays line B unchanged. Every style has 2 to
  4 lanes that change.
- Host check adds "every style has a lane whose VARY differs from line B":
  **41 of 41 styles, 7996 checks, 0 failures**. Firmware unchanged this round (no
  new compile); not flashed, not heard (no board attached).

### Drum page: the VARY generator fills in the whole plan

- **Anchors are the hits of line A** (were "same hit in line A and line B"), so on
  JUNGLE / DNB the kick 0 and 10 and the snare 4 and 12 of EVERY bar are fixed (bar 4
  of the kick used to leave step 0 free). VARY rearranges only the non-anchor steps.
- **Two moves added**: **ROLL** (double the bar's last hit into steps 14 and 15) and
  **DROP** (remove the last hit of the bar). Seven moves now: repeat, skip, swap, push,
  roll, drop, pull.
- **Limits in code**: no move touches an anchor; two moves never overlap or sit next to
  each other in a bar; at most 3 moves per bar; no new voice; the bar is never emptied;
  a move with no legal position is skipped. On JUNGLE / DNB the snare anchors keep the
  4 hits per two bars.
- Host check grown (`tools/drum_vary_test.cpp`): **7955 checks, 0 failures**; it now
  also pins that A and B differ on every lane, no authored line is silent, the anchors
  are exactly kick 0/10 and snare 4/12 of every JUNGLE/DNB bar, and VARY 0..3 give four
  different chops. 355 of 492 lane lines (amount 1..3) differ from B; 374 of 492
  alt-pass chops differ.
- Docs: the review sheet's "The VARY lane" rewritten with the moves table, the limits
  and sample first-pass (seed 0) VARY 2 lines for JUNGLE and DNB; JUNGLE / DNB rows say
  VARY chops line B further; `docs/generators/drum-styles.md` updated. `DrumVary.h`,
  `tools/drum_vary_test.cpp`. SC01 compile exit 0 (812 415 B flash / 61 %, RAM 236 492 B
  / 72 %); **not flashed, not heard** (no board attached).

### Drum page: the F2 VARY page, and VARY rolls a new chop each loop

- **F2 on the DRUM page is now the VARY page**: row 1 (`ENC1`..`ENC4`) = **Vary amount**
  per lane (KICK / SNARE / HAT / PERC, 0..3 moves per bar, 0 = pass-through), row 2
  (`ENC5`..`ENC8`) = **Vary probability** per lane (0..100 % in eight steps: 0, 15, 30,
  45, 60, 75, 90, 100). The lane selectors (A · B · VARY · OFF) stay on the base row's
  `ENC5`..`ENC8`; the F2 header reads `Vary`, and the header announces `Kick Vary 2` /
  `Kick Vary 45%`.
- **VARY now varies each loop.** When a DRUM track plays the last step of its loop pass
  (`seqPatPassEndTake`, Keyboard.cpp), each VARY lane rolls its probability
  (`drumVaryPoll`, called from `QESSEQ16.ino` beside `driftPoll`). On a hit the lane
  takes its next chop (`drumVarySeedAlt`: the known seed plus the pass number) and the
  track is stamped again through `stepDrumWriteOf`, so the next pass plays a new chop
  with the anchors fixed. The re-stamp also rolls that pass's FILL ghosts / MOT accents
  and takes no undo snapshot. A page knob turn resets the lanes to their first chop.
- Saved: SEQ block 1416 → **1440 bytes** (5 bits per track-lane: 2 moves + 3 probability
  bits, bit-packed into 40 bytes, marker b[1438]). It ends exactly before the CC block
  at 1600; a 1416 or older save keeps loading (VARY moves kept, probability = 100 %).
- Host check `tools/drum_vary_test.cpp`: 7513 checks, 0 failures (adds the per-loop alt
  chops). `Drum.h/cpp`, `DrumVary.h`, `Keyboard.h/cpp`, `Events.cpp/h`, `Display.cpp`,
  `QESSEQ16.ino`, review sheet, `docs/generators/drum-styles.md`, `docs/modes/drum.md`,
  `docs/build.md`, `docs/status.md`, EEPROM sizes in the other pages. SC01 compile exit
  0 (811 559 B flash / 61 %, RAM 236 492 B / 72 %); **not flashed, not heard** (no board
  attached).

### Drum page: VARY lane mode (a seeded chop) and its host check

- The lane selector (ENC5..8 on the base row, ENC1..4 on the F2 LINES page) now reads
  **A · B · VARY · OFF**. **VARY** plays a seeded chop of the lane's line B: the
  **anchors** (steps where line A and line B carry the same hit: kick 0/10, snare 4/12,
  the 8th hats) never move; **repeat / skip / swap / push / pull** moves run on the other
  steps only, never add a new voice and never empty the bar. Seed = track + style + lane
  (FNV-1a, then a 32-bit LCG), so the same knobs always give the same chop. Works on all
  four lanes of all 41 styles.
- The move count is per lane: **F2 LINES** page, row 2 (`ENC5`..`ENC8`) = 0..3 moves per
  bar. **0 is a pass-through** (line B unchanged). Header echoes `Kick Vary 2`.
- `DrumVary.h` (the generator), `DrumTables.h` (the style tables moved out of `Drum.cpp`
  so the host check includes the real data), `tools/drum_vary_test.cpp`: 4889 checks,
  0 failures (anchors, legal 16/32/64 length, only line B's voices, pass-through at 0,
  determinism, JUNGLE/DNB kick 0/10 + snare 4/12 on every bar).
- EEPROM: the VARY moves are packed 2 bits per lane in the SEQ block (16 bytes, marker
  b[1414]) — 1398 → **1416 bytes**. The lane lines are still stored A=0 B=1 OFF=2
  (VARY=3), so older saves keep their OFF lanes.
- `Drum.h/cpp`, `Keyboard.cpp`, `Events.cpp/h`, `Display.cpp`, review sheet rebuilt
  (`docs/reference/drum_styles.md`: VARY section, 4x4x4x4 = 256 combinations),
  `docs/generators/drum-styles.md`, `docs/modes/drum.md`, `docs/build.md`,
  `docs/status.md`, EEPROM sizes in the other pages. SC01 compile exit 0 (810 487 B
  flash / 61 %, RAM 236 276 B / 72 %); **not flashed, not heard** (no board attached).

### The clock is not disturbed by the panel

- **One strip write per loop pass.** `ledsShow()` now only marks the frame dirty while the pass
  runs, and `loop()` calls the new `ledsFlush()` once at the end. A step edge that used to ask for
  the playhead, a blink and a mode repaint - three or four writes of ~1.5 ms each on this panel -
  now costs one. The pixels and their colours are unchanged; the only difference is that the strip
  goes up at the end of the pass instead of at each change inside it.
- **The 0xF8 clock byte leaves from uClock's tick, without waiting on the USB lock.** The tick
  calls `usbMIDI.sendClock()` directly, so the spacing follows the clock and not the length of a
  `loop()` pass - on a dense pattern one pass lasts longer than the 5.2 ms between ticks at 120 BPM.
  The new real-time path in `UsbMidiShim.cpp` (`emitRealtime()`) still takes the USB TX lock, because
  a 4-byte packet must not interleave with `loop()`'s, but it waits at most ~250 us for it and then
  drops the byte and counts it - so uClock's task never sits behind a SysEx dump or a chord. The
  count shows as `drop=` in the `DIAG` line and has to stay 0 in normal use.
- **The brightness record is saved once per gesture**, not once per detent. A sweep of the LED or
  screen knob sets a pending flag, and `settingsTouchPoll()` commits after 300 ms without a turn (or
  when the page closes / the mode changes). One NVS commit per sweep instead of dozens of flash
  writes under a playing sequencer.
- **The touch log can no longer block the loop.** `TouchChips.cpp` printed every touch change with
  no `availableForWrite()` guard, so with no host reading the CDC port the print waited and stalled
  `pollSeqClock()` - a random stall that reads as clock lag. A line is now dropped when the buffer
  has under 32 bytes free.
- **`seqDiagNote()` reports from 1 ms** (was 3 ms) and has a fifth section, `sav=`, which times
  `EEPROM.commit()` itself - the flash write every save pays for - so the 1 Hz `DIAG` line names the
  stall instead of hiding it inside `ev=`.
- **`seqPumpMidi()` drains up to 128 messages per call** (was 64). In EXT sync the incoming clock
  is read only there, twice per loop, so anything the bound left over was direct phase error.
- `Buttons.cpp/.h` (`ledsShowDeferred`, `ledsFlush`, `stripShow`), `QESSEQ16.ino`, `SeqClock.cpp`
  (0xF8 from the tick, `seqPumpMidi`, `seqDiagNote`), `UsbMidiShim.cpp/.h` (`emitRealtime`,
  `realtimeDrops`), `Settings.cpp`, `TouchChips.cpp`,   `Events.cpp` (`cfgStoreCommit`),
  `docs/architecture.md`. Compiled for the SC01 target
  (809 283 B flash / 61 %, RAM 235 940 B / 72 %); **not flashed, not auditioned** (no board
  attached) - watch the 1 Hz `DIAG` line while a dense pattern plays and the clock stays steady.

### The boot page turns the maker's mark

- The `wipidim` logo now sits in the **page's bottom-right corner** while the board brings
  itself up — a 140 px square (disc 120 px across) over the three legend rows where the button
  labels would be, and over the right end of the step lane and the info stripe above them:
  bring-up has no buttons to name, and the mark is worth more there than the readout it hides.
  It **turns on the spot** for as long as the load lasts: 6° every 50 ms, one turn in 3 s.
- The page stays up for 3 s **after `setup()` returns**, not 3 s after the board was switched on:
  counting from the switch-on left the page barely a second of `loop()`, so the mark turned about
  90° and looked like it arrived last. The clock now starts on the first pass of `loop()`, so the
  wait is the user's and the mark goes round twice.
- The badge is drawn from the logo itself, not redrawn by hand: `tools/logo_bitmap.py` turns
  `tools/Logo.jpeg` into two 1-bit planes at two samples per panel pixel
  (`fonts/logo_wipidim.h`) — the disc, in the card's grey, and the white ink of the arcs and the
  wordmark — and the panel samples them backwards about the centre, 2 × 2 per pixel, one angle at
  a time. Nothing outside the disc is drawn, so the JPEG's white paper never becomes a white
  square (and a square could not turn).
- **The turn is slower, so it reads as one revolution.** The badge's ring and its two sets of wave
  arcs are almost the same at 0° and at 180° (only the wordmark is not), so 9° every 40 ms — a turn
  in 1.6 s — read as two identical halves: the mark seemed to turn half way and start again. It is
  now 6° every 50 ms, so a turn takes the whole 3 s the page stays up and the lettering is slow
  enough to follow.
- The mark now leaves a **clean corner**. It is taller than the legend band, so it sits on the
  step lane and the help row too, and the one-pixel gaps between those bands belong to no repaint:
  the old hand-back repainted only the band and left a grey arc of the disc behind. `scrBootLogoEnd()`
  now paints the whole square back to the page colour and marks the lane, the help row and the band
  stale, so each comes back with its own text and chips.
- Every bring-up report keeps the angle it is on, so the mark turns through the whole boot
  instead of snapping back to the top at each stage; when the UI takes the page back the corner
  returns to the legend band.
- `QESSEQ16.ino` (`bootPageMs`, `bootHandoff()`), `Display.cpp` (`displayShowBoot()`,
  `displayUpdate()`, `refreshMainScreen()`), `PORT_NOTES.md`,
  `Screen.h`, `ScreenPanel.cpp` (`drawBootLogo()`, `scrBootLogoShow/Step/End()`),
  `ScreenOled.cpp` (no-ops: the 128x64 strip has no corner to spare), `fonts/logo_wipidim.h`,
  `tools/logo_bitmap.py`, `docs/reference/display.md`. Compiled for the SC01 target (808 951 B flash /
  61 %, RAM 235 932 B / 72 %); **not flashed, not seen on the panel** (no board attached).  The source
  bitmap is 280 x 280 (two samples per panel pixel of the 140 px square), 9 800 bytes a plane.
  The frame was rendered on the host from the same sampling as `drawBootLogo()` at 0°, 6°, 17°,
  90°, 137° and 270°: every pixel of the square is painted, the mark stays round and readable, and
  the wordmark is bigger than the first cut's.

### SEQMODE4: `PREV` is the `MUTE` page

- `PREV` on the timing screen is now a **latched mute page** (tap on, tap again off), and the strip
  labels it `MUTE` and fills it while the page is up. It takes the `SHIFT` / `TRANS` hold away from
  this variant only.
- While it is up the panel is one mute board: **step pad N mutes output channel N+1** and the
  **twelve keyboard keys mute the drum voices**, each key the note it would play, so the keyboard's
  octave shift reaches the upper part of the kit. Pads read dim orange-red = playing, bright
  orange-red = muted (and flash while the channel sounds); keys read dim orange-red = on, orange =
  muted, and flash **dim green** while their voice sounds on any drum track (the kit's meter on the
  keyboard row).
- The page **opens on the keyboard's octave 1** (C1 = 36 under the twelve keys) whatever octave the
  edit track sat on, so the keys are the kit; the `OCTAVE` knob still walks up from there for the top
  of the kit. Closing the page (or leaving the mode) **restores the selected track's own octave** —
  turns made on the page are never written to the track's per-track octave.
- Both stores are the ones the ENCMODE overlays use, so a mute set on one screen reads on the other.
  Mute gates playback only; recording, pending chords and the live keyboard stay untouched. RAM only,
  and a mode or variant change clears the page.
- `Keyboard.cpp` (`seq4MuteSet`, `seq4MutePage`, `keyDrumNoteOf`, `encMuteActive`), `Keyboard.h`,
  `Events.cpp` (`PREV` tap, the keyboard keys), `Modes.cpp` (key LEDs, the mode-change clear),
  `Display.cpp` (`MUTE` label, the filled key), `docs/modes/timing.md`, `docs/cheatsheet.md`,
  `docs/reference/display.md`. Compiled for the SC01 target (788 515 B flash / 60 %, RAM 235 916 B /
  71 %); **not flashed, not heard** (no board attached).

### SEQMODE4: `NEXT` is now `TAP` — tap tempo

- Tap the `NEXT` key on the timing screen once per beat and the tempo follows: the average of the
  last four gaps sets the whole BPM **and its hundredths** (a steady tap at 123,4 leaves `BPM 123`
  and `DEC 40`), clamped to 40–240. One sloppy gap cannot throw the number, and the header reads
  `Tap 120,00` after a set tap.
- A pause longer than two seconds starts a new series; the first tap of a series only arms it
  (header `Tap Tempo`), since there is no gap to read yet. The press is the beat, not the release.
- The key is labelled **`TAP`** on this variant instead of `NEXT`, and it no longer sets the
  KEYMODE2 `Sus` chord quality it inherits on the other variants.
- `SeqClock.cpp` (`seqTapTempo`), `SeqClock.h`, `Events.cpp` (the `NEXT` press), `Display.cpp`
  (the label), `docs/modes/timing.md`, `docs/cheatsheet.md`, `docs/reference/display.md`.
  RAM only, like the rest of the tempo. Compiled for the SC01 target (787 543 B flash / 60 %,
  RAM 235 900 B / 71 %); not heard here (no board attached).
- First build never moved the tempo: the series' "not armed" test was `tapGapN == 0`, which the
  arming press itself leaves at zero, so every press re-armed and no gap was ever read (the header
  said `Tap Tempo` and the BPM stayed put). `seqTapTempo` now keeps a separate `tapArmed` flag.
  Checked on the host: taps at 120, 90 and 160 BPM land on 120,00 / 89,95 / 160,00, a 60 ms bounce
  is ignored, and a pause over two seconds re-arms without touching the tempo.

### SEQMODE4: the `NUDGE` knob is less sensitive

- The jog bend now moves **4 counts per BPM** instead of 2, so one detent is one BPM. On the panel's
  detentless knobs a light touch no longer crosses a whole BPM and a turn no longer pins the ±12 BPM
  clamp at once. Leftover counts still carry, so a slow push adds up. The clamp, the ~120 ms hold and
  the spring-back home are unchanged.
- `SeqClock.cpp` (`seqBendAdjust`, `SEQ_BEND_COUNTS`), `SeqClock.h`, `docs/modes/timing.md`.
  Compiled for the SC01 target (786 843 B flash / 60 %, RAM 235 884 B / 71 %); **not flashed, not
  heard** (no board attached).

### CC motion: `SMOOTH` waits for the take to end

- A CC lane records properly with `SMOOTH` on. While a motion take is armed on a channel, that
  channel's lanes send their step values as stored and no longer mirror onto the knobs; `SMOOTH`
  ramps again when the arm clears. So smoothing now comes **after** the recording, not during it.
- Why it broke: the armed channel's lane still played back through the ramp, about eight sends per
  step, and every send wrote its value back into the knob's stored position (`encCcIncoming`). The
  take reads that position as its base, so the next count added its step to a ramp value instead of
  the position under the hand — a new lane came out as jumps and could not be laid down.
- `Mot.cpp` (`motPoll`), `docs/modes/encmode.md`, `docs/modes/seqmode.md`. Compiled for the SC01
  target (786 839 B flash / 60 %, RAM 235 884 B / 71 %); **not flashed, not heard** (no board
  attached).

### SEQMODE3: a length change keeps the playhead's place

- Halving a pattern no longer throws playback back to step 1. The playhead folds into the new
  length instead: a 16-step pattern cut to 8 while step 13 was sounding carries on at step 5, the
  same place in the bar. The same fold runs on the `LENGTH` dial, a paste and the undo of a paste;
  doubling never moves the playhead. A looped bar that starts at or past the pattern end keeps its
  own 16 steps, so those positions are left alone.
- `Keyboard.cpp` (`seqPlayheadFoldToLen`), `Keyboard.h`, `SeqClock.cpp` (`patLenApply`,
  `seqPatLenAdjust`), `docs/modes/seqmode.md`. Compiled for the SC01 target (786 823 B flash /
  60 %, RAM 235 884 B / 71 %); **not flashed, not heard** (no board attached).

### Drum page: a short closed hat on the perc lane (`h`)

- The lane voice map grows from seven to **eight letters** (`a`..`h`, ghosts `A`..`H`).
  **PERC `h` is 38 closed hat** (42 on the General MIDI map) — the short, dry hat that
  a hi-hat foot plays.
- Why: the perc lane mapped no closed hat. To read a foot chick you had to use `c`, the
  39 open hat, which rings over the bar. `h` fixes that without touching any existing
  letter, so all 41 styles play exactly as before.
- JAZZ now writes its hi-hat foot on `h` instead of `c`.
- `Drum.h` (`DRUM_VOICES 8`), `Drum.cpp` (voice map, the `A`..`H` ghost range, JAZZ),
  `docs/reference/drum_styles.md` (letter rules, voice table, JAZZ row). Compiled for the
  SC01 target (786 699 B flash / 60 %, RAM 235 884 B / 71 %); **not flashed, not heard**
  (no board attached).

### Drum page: JAZZ is the fast swing

- **JAZZ** is rewritten from the NMEA All-State Jazz Drum Kit Style Patterns **Set D**
  (nmeanebraska.org, "Fast Swing with Sticks", h = c. 132). The ride now plays the
  six-note pattern **1 / 2 / "2 a" / 3 / 4 / "4 a"** — steps 0/4/7/8/12/15 of each bar on
  this straight 16th grid — instead of the dense eighth line, the hi-hat closes with the
  foot on 2 and 4 (perc lane), the bass drum feathers the quarters instead of playing 1
  and 3 only, and the snare comps in short off-beat figures instead of running a groove.
  Line B moves the comping, drops the bar-3 foot hat and adds the bass drum bomb. Four
  bars stay: the comping answers itself and the phrase turns around in bar 4.
- `Drum.cpp` (the JAZZ block), `docs/reference/drum_styles.md` (section 09 rebuilt), the
  JAZZ text in `docs/generators/drum-styles.md` and `docs/status.md`. Compiled for the
  SC01 target (786 687 B flash / 60 %, RAM 235 884 B / 71 %); **not flashed, not heard**
  (no board attached).

### Drum page: a real B line on every lane

- The 25 lanes whose line B was the same bar as line A now have a second authored line, so
  the lane selector changes something on every lane of every style. Checked with a script:
  no lane has A == B any more, every line is 16, 32 or 64 steps and no lane is silent.
- Per lane: **BREAKS / FUNK** snare B moves the two-in-a-row onto the bar line, **DRILL**
  kick B adds the 3-3-2 push in bar 2 and the hats go to 16ths with an open hat,
  **BOOMBAP** kick and snare B go sparse with a ghost on the `a` of 2 and the hats get the
  open hat on the 4&, **LOFI** kick drops the last push and the snare gains a ghost,
  **POP** kick / clap / hats get a pickup, a last-16th clap and 16ths with an open hat,
  **RNB** kick gets the 4& push, **JERSEY** gets the five-kick variation, a double clap
  and straight 8ths, **AMAPIANO** gets the log-drum push, a clap answer on the rim line
  and 16th shaker, **DUBSTEP** kick moves to beat 3 with the snare rolling into it and
  16th hats, **REGGAETON** kick gains the 4& push, the dembow drops its last hit and the
  hats get the open hat.
- `docs/reference/drum_styles.md` rebuilt; the `kGenre` header comment now says line B is
  never a copy of line A. Compiled for the SC01 target (786 751 B flash / 60 %, RAM
  235 884 B / 71 %); **not flashed, not heard** (no board attached).

### Drum page: MAMBO, MERENGUE and CUMBIA

- Three styles after SALSA (values 38..40, slots 39..41), each with authored lines on all
  four lanes and A and B different, each written from a page whose figure can be diffed:
- **MAMBO** — Rhythm Dictionary, *Mambo bell (timbale bell, 2-3)*
  (`rhythmdictionary.com/p/mambo-bell`): the page gives the bell as "x.xx.xx. | x.x.xx.x"
  on the eighth-note grid, i.e. steps 0/4/6/10/12 | 16/20/24/26/30 here, so line A is
  that bell. The 2-3 son clave sits on the snare lane as claves, the hats are the 8th
  shaker, line B is the conga marcha (slap on 2, open tones on 4 and 4&) and the kick
  pushes the fifth on the `&` of 2.
- **MERENGUE** — Rhythm Dictionary, *Merengue (piano jaleo + tambora)*
  (`/p/merengue-jaleo`): tambora palitos on the rim through the first half of each bar
  (snare lane), muted slap on beat 3 (hi tom), three open tones rolling into the next
  downbeat (low drum), güira scrape on every eighth (hat lane), kick on 1 and 3.
- **CUMBIA** — Rhythm Dictionary, *Cumbia* (`/p/cumbia`): guacharaca "chk - chk-chk" (a
  hit on each beat, two short ones on the `&` and the `a`) on the hat lane, llamador on 2
  and 4 and alegre on every off-beat (perc lane), kick on 1 and 3, and the snare lane
  reads the style's off-beat chord stab as a clap.
- `DRUM_GENRES` 38 → 41 (`Drum.h`), the three blocks + names + `kFourFloor` (`Drum.cpp`),
  `docs/reference/drum_styles.md` rebuilt (41 sections), the counts in
  `docs/start-here.md`, `docs/status.md`, `docs/modes/drum.md`,
  `docs/recipes/four-on-the-floor.md`, `docs/README.md` and
  `docs/generators/drum-styles.md`. Compiled for the SC01 target (786 015 B flash /
  59 %, RAM 235 884 B / 71 %); **not flashed, not heard** (no board attached).

### Drum page: the study names become genres, and SALSA

- **HALFTIME → HARDROCK, DRIVE → POPROCK, LINEAR → FUSION, GHOST → NEOSOUL, OPENHAT →
  BOOGIE.** Those five were named after the Lumbeat page headings ("half-time rock",
  "driving eighths", "a linear groove", "ghost notes around the backbeat", "open hats on
  the offbeat") — pattern descriptions, not genres. The style list is a genre list, so
  each slot now shows the genre it plays. **Values 32..36 do not move**, so a saved track
  keeps its beat; only the name changes.
- **New style 38: SALSA** — son clave 2-3 on the rim (snare lane, claves), conga tumbao
  on the perc lane (hi conga on the beats, mid conga answering, low conga open tone on
  the `&` of 2 and 4), shaker 8ths on the hat lane and a soft bombo on the ONE, over two
  bars; line B adds the cascara answer on the clave.
- `DRUM_GENRES` 37 → 38 (`Drum.h`), `kGenreName` + the SALSA block + `kFourFloor`
  (`Drum.cpp`), `docs/reference/drum_styles.md` rebuilt (38 sections), the counts in
  `docs/start-here.md`, `docs/status.md`, `docs/modes/drum.md`,
  `docs/recipes/four-on-the-floor.md`, `docs/README.md` and
  `docs/generators/drum-styles.md`. Compiled for the SC01 target (785 535 B flash / 59 %,
  RAM 235 884 B / 71 %); **not flashed, not heard** (no board attached).

### Drum page: ten more styles, from the Lumbeat reference

- The DRUM page grows from **27 to 37 styles**. The ten new ones come from the Lumbeat
  drum-machine reference grids (`lumbeat.com/drum-machine/patterns/`): **BOSSA, SAMBA,
  SON, RUMBA, CHACHA** (Latin page), **HARDROCK, POPROCK** (rock and pop), **FUSION,
  NEOSOUL, BOOGIE** (funk and soul). Values 27..36, appended after `REGGAETON`, so every
  saved style keeps its number. The last five shipped as the study names HALFTIME,
  DRIVE, LINEAR, GHOST and OPENHAT and were renamed in the entry above.
- Each style is the page's own 16-step grid folded into the four lanes: rimshot / clave
  → SNARE `c` (claves on the CUSTOM kit, side stick on GM), shaker / guiro → HAT `c`
  (maracas), cowbell → PERC `g`, high / low conga → PERC `a` / `d`, open hat → HAT `b`,
  soft hits on a line A written upper-case so they ride `FILL %`, line B promoting them.
  **SON** and **RUMBA** are two-bar (32-step) lines: the page counts the clave in
  eighths over two bars, so every stroke sits on a 16th of the 32 steps.
- **BOSSA and SAMBA also carry conga lines** on the PERC lane, so no lane is dead on
  them: BOSSA has the hi conga on the `&` of every beat and the low conga on 2 and 4,
  SAMBA the hi conga on the 8ths with the low conga on the last 16th of each beat; line
  B swaps in the mid conga and (BOSSA) a pickup on the last 16th. **HALFTIME, DRIVE,
  LINEAR, GHOST and OPENHAT carry percussion too**: cowbell on the quarters with a tom
  pickup (HALFTIME), cowbell on the offbeats (DRIVE), cowbell on the 8ths as a separate
  layer so the linear kit keeps its one-drum-per-step rule (LINEAR), cowbell and congas
  on the backbeat (GHOST), cowbell on the quarters with the mid conga on the `&` of each
  beat on line B (OPENHAT).
- The tempo and the 12/8 jazz grids of the site do not fit this engine (16 steps per
  bar, no swing offset), so the five jazz and shuffle grids and the reggae page are not
  used here.
- `DRUM_GENRES` 27 → 37 (`Drum.h`), the table + `kGenreName` + `kFourFloor` (`Drum.cpp`),
  `docs/reference/drum_styles.md` (37 sections), the counts in `docs/start-here.md`,
  `docs/status.md`, `docs/modes/drum.md`, `docs/recipes/four-on-the-floor.md`,
  `docs/README.md` and `docs/generators/drum-styles.md`. Compiled for the SC01 target
  (785 343 B flash / 59 %, RAM 235 884 B / 71 %); **not flashed, not heard** (no board
  attached).

### Drum page: JUNGLE and DNB are the two-step again

- **JUNGLE and DNB** now start from the **two-step** their genre is known by: kick on
  beat 1 and on the `&` of beat 3 (steps 0 and 10), snare on beats 2 and 4 (steps 4 and
  12), so the bar reads "boom, tchak ... boom, tchak". Both were transcriptions of the
  break canon (the Amen's bars 3-4, the Think chop) and the backbeat pulse was lost.
- **Line A** is the clean two-step: DNB ride/hat 8ths with the crash on the `&` of 3 of
  bar 4, JUNGLE ride 8ths with the Apache bongo figure on the perc lane. **Line B** is
  the chopped break over 16th hats: the Amen's e-of-1 kick, the double kick on the `&`/`a`
  of 3, the a-of-2 snare pickup, plus (JUNGLE, bar 3) the Think break's two-in-a-row
  snare into 2 and 4. DNB perc B is the cowbell on the `&` of 3, perc A the tom pickup
  into the next phrase.
- Style numbers do not move, so saved tracks keep their patterns: the change is inside
  slots 05 (JUNGLE) and 13 (DNB). `Drum.cpp`, `docs/reference/drum_styles.md`
  (regenerated from the tables), `docs/generators/drum-styles.md`, `docs/status.md`,
  `docs/TODO.md`; SC01 compile exit 0 (783 247 B / 59 %, RAM 235 884 / 71 %); **not
  flashed, not heard** (no board attached).

### Drum page: nine more styles, from the patterns cheat sheet

- The DRUM page (`M2` on a DRUM track) grows from **18 to 27 styles**. The nine new
  ones follow the two-bar grids in `docs/reference/drum-patterns-cheat-sheet.pdf` (The
  Sonic Secrets): **DRILL, BOOMBAP, LOFI, POP, RNB, JERSEY, AMAPIANO, DUBSTEP, REGGAETON**
  (values 18..26, appended after `REGGAE`, so every saved genre keeps its number and the
  pattern it played). The 18 existing styles are unchanged.
- Each new style is the sheet's two bars of 16ths (32 steps) folded into the four lanes:
  Kick → KICK; Snare / Clap / Rim → SNARE (`a` / `b` / `c`, the rim read as claves on the
  CUSTOM kit and side stick on GM); Closed / Open / Crash / Shaker → HAT (`a` / `b` / `d` /
  `c`). A sheet **ghost note** is written upper-case, so it rides that lane's `FILL %` as a
  soft layer, and line B is the same pattern with the ghosts promoted to plain hits. The
  sheet's 1/32 **rolls** have no step here, so a rolled hit is a plain hit. PERC started
  empty on the nine; it was filled in a later change (see below), and the `VAR` bar-end
  fill adds its snare/tom run on top of whatever the perc lane plays.
- **All nine carry percussion now**, A and B different, so no lane is dead: DRILL cowbell
  stabs with the kick (B: cowbell on 2 and 4, hi conga answering), BOOMBAP mid conga on the
  offbeat 8ths (B: cowbell on the backbeat, hi conga on 7 and 23), LOFI lazy hi conga (B:
  mid conga offbeats, hi conga on the ONE), POP cowbell on the quarters (B: mid conga
  offbeats), RNB hi conga with the low conga answering (B: cowbell on the clap), JERSEY
  cowbell with the clap (B: hi conga offbeats), AMAPIANO hi conga 8ths with the low conga
  on the beats (B: mid conga on the `a` of each beat), DUBSTEP cowbell with the drop kick
  plus hi tom (B: cowbell on the backbeat, mid tom), REGGAETON cowbell with the dembow (B:
  hi conga on the dembow, low conga answering).
- A 32-step line needs no engine change: `drumProduce()` already stamps `cell % len` over
  the 64-cell phrase. The track still boots at LEN 16, so bar 1 loops until you raise LEN.
  `AMAPIANO` and `REGGAETON` join the four-on-the-floor accent list (`HOUSE`, `TECHNO`,
  `DISCO`, `REGGAE`): their kick is accented on every beat whatever `MOT` rolls.
- `DRUM_GENRES` 18 → 27 (`Drum.h`), the table + `kGenreName` + `kFourFloor` (`Drum.cpp`),
  `docs/reference/drum_styles.md` regenerated for the 27, the style counts in
  `docs/start-here.md`, `docs/status.md`, `docs/recipes/four-on-the-floor.md` and
  `docs/generators/drum-styles.md`. Compiled for the SC01 target (783 591 B flash / 59 %,
  RAM 235 884 / 71 %) — **not flashed or heard** (no board attached here).

### Halving a pattern also shortens a bar it is looping

- **`C#` (length ÷2) now affects the pattern while a bar loop is armed on it.** The play range of a
  looped bar was always its full 16 steps, so with a loop on the bar you were looking at, halving 16
  to 8 steps left the pads showing and reading all 16 — `SEQMODE3` said 8, the sequence still ran
  16. `seqPlayRange()` now clips a looped bar to the pattern length when the length runs through it,
  so the loop plays, records and lights only the steps the pattern still has; a bar that starts at
  or past the pattern end keeps its full 16 steps, which is the only place its content can play
  ([`seqmode.md`](modes/seqmode.md)).

### A MONO STRUM track plays its per-step OCT and TRANS

- **A per-step OCT or TRANS now applies on a MONO `STRUM` track**, like on `ARP`, `LEAD`, `BASS`
  and `ROOT`. The rake was built from the stored notes and sent straight through `shNoteK()`, so
  the step's own pitch modifiers never reached it. Both now go through `stepPitchMod()`, which
  applies the OCT (still gated by the step's modifier roll) and the TRANS, then snaps the sum into
  the scale when the track's `KLOCK` is ON. The ascending rake order is taken before the shift, so
  the scratch still runs from the lowest note up.

### A per-step TRANS stays in scale with `KLOCK` on a MONO/ARP track

- **A step's TRANS no longer leaves the scale when the track's `KLOCK` is ON.** On the MONO paths
  (`ARP`, `LEAD`, `BASS`, `ROOT`) the per-step OCT/TRANS were added **after** `shNoteK()`, so the
  scale snap had already run and the extra semitones went out raw; POLY was right because its
  per-step TRANS goes in before the snap. Both MONO send sites (the single-note engine and the
  OVERDUB/RECORDED stack) now go through a new `stepPitchMod()`, which applies the step's OCT (when
  its modifier roll allows it) and TRANS, then snaps the **sum** with `klockSnap()` when the track's
  `KLOCK` is ON. Nothing is stored differently: it is still a playback-only modifier.

### A bar loop starts on the bar line, not with a jump

- **Activating a loop no longer moves the playhead.** It used to teleport the head to the looped
  bar, so turning a loop on cut the bar that was sounding and restarted from that bar's first step
  — an audible jump. Activation now only changes the track's play range: a head already inside the
  bar keeps counting and wraps at its end, a head before it walks in, and a loop on a bar past the
  pattern length is entered at the next pattern wrap. Transport start still snaps to the range head
  and disabling a loop still resumes at the shadow position, so the loop starts on that bar's next
  pass and nothing is cut mid-bar ([ADR 0011](adr/0011-bar-loop-enters-at-the-bar-line.md)).

### SEQMODE4 is reachable from an open M2 page

- **A mode change now closes the open M2 page and hands the row back.** The DRUM pattern page (and
  the ARP / BASS / LEAD / HARM / COMP / SKANK / DRIFT pages) belongs to the variant that opened it:
  the page's own context tests the mode family and the track, so leaving `SEQMODE` or moving the
  track always dropped it — but a **variant** change inside `SEQMODE` did not. With `DRUM PATTERN`
  up, a double tap on `SEQ` did switch the variant, yet the row kept the page's eight knobs and the
  header kept reading `DRUM PATTERN`, so `SEQMODE 4` looked unreachable. Any mode change now
  dismisses the page and lands back on step edit (radio on, `M1` `STEPS`), the same exit a channel /
  `TRACK` / `TYPE` switch takes — so `SEQ 4` shows its own `NUDGE` / `BPM` / `DEC` row and its
  `SEQUENCER 4` header. `M2` in `SEQMODE 4` opens the page again (`seqPageDismissAll()` in
  `Events.cpp`, called from `modeOnEvent()`).

### A CC motion lane keeps the CC it was recorded for

- **A lane no longer follows its knob onto another F bank.** Recording `ENC8` on `F4` and then
  switching to `F2` used to replay that motion as `F2`'s `ENC8` CC, because the lane stored only the
  knob and the CC was resolved at send time from the page under the hand. A lane now stores its own
  CC number as well: `DEST` still says which knob records it, the number is taken when `DEST` is set
  or when a take writes the lane, and playback sends that stored number — so the `F4` lane keeps
  playing `F4`'s CC whatever page is on screen.
- **The same rule keeps a page switch from stealing the knob.** With no take running, a knob turn
  feeds only the lane bound to the CC that knob sends now, so turning `ENC8` on `F2` no longer moves
  an `F4` lane's value. A **running take** rebinds its lane to the page it is played on, so `ENC8` on
  `F2` can still be recorded — arm, turn, and the lane sends `F2`'s number.

### Four pages get a pictogram that says what they are

- **KEYMODE4 draws the chord progression** (`HICON_CHORD`): two three-note chords with an arrow
  between them, each triad staggered two pixels a note like a strummed voicing, instead of the
  keyboard the KEYBOARD family lent it — the page is the progression, not the keys.
- **ENCMODE3 draws a train of four cogwheels** (`HICON_GEAR`): two 11 px cogs and two 9 px cogs a
  pixel apart, the smaller pair raised two pixels so the train **zigzags** instead of sitting on one
  line, spread over the same 40 px the SEQMODE4 platter mark occupies — so the lane page reads as
  settings rather than as one more knob. At 12 px a gear's teeth are one pixel deep and four rims
  built from circles merge into a chain long before the teeth show, so the train is a 40 × 12 row
  bitmap drawn as its runs, not a handful of shape calls.
- **SEQMODE4 draws a platter and a mixer strip** (`HICON_DECK`): a 9 px record with its hub pixel
  beside two fader rails with their knobs at different heights, because that variant is the tempo
  row — `NUDGE` (the CDJ-style jog bend), `BPM` and the tempo's decimals — and not another step
  grid. All three go in the help row's 80 px icon column, 12 px tall, above the bars readout.
- **SEQMODE3 draws a speedometer** (`HICON_SPEEDO`): the pattern-setup page's one instrument is the
  `SPEED` knob, so its mark is a **200°–340°** rim at icon scale — an 11 px radius arc open at
  the bottom with **nine graduations** inside it (every third longer, the way a car's scale steps)
  and the needle resting on the page's boot rung, `1`. It
  replaces the sequencer's step grid there, so the page reads as the pattern's setup rather than as
  one more step editor.
- **They are keyed on the header the page really carries**, which is neither family name: ENCMODE3
  reads `MOTION Ch n Lane c` and KEYMODE4's default page reads `EDIT` (the M1 edit row), so the
  rows match `MOTION` and `EDIT`, with `KEYBOARD 4` kept for the page with the menu closed;
  SEQMODE4 keeps its `SEQUENCER 4` label, so that row matches the whole variant. **SEQMODE3 is the
  one keyed on the page instead of its header** (`seq3PageActive()`): its channel picker reads
  `CHANNEL SELECT`, the same label KEYMODE3 and ENCMODE3 carry, so the speedometer has to follow the
  mode and not the text. The lane page's
  line also drops the CC-send wording it inherited, which was untrue there: it reads `Lane length,
  speed and destination`, the edit row `Genre, mood, tool and step type`, and the tempo row `Tempo,
  nudge and the jog bend`.

### The ARP pictogram draws the walk that is playing

- **`HICON_ARP` for the arpeggiator page** — the base row and all four sub-pages, whose headers all
  begin `ARP` — is **four note heads with their short stems**, one per note in the order the arp
  plays them, so the row says *which* order is running and not merely that an arpeggiator is: the
  heads climb for `UP`, fall for `DOWN`, turn at the top for `UPDOWN`, scatter for `RANDOM`, come in
  from both ends for `OUTIN`, start on the middle pair for `INOUT`. `RANDOM2` rerolls the same
  shuffle, so it keeps `RANDOM`'s mark. `CONV` and `DIV` walk the same notes and differ only in
  which side of the pivot the next one comes from, so they are **two arrows closing on / opening
  from the pivot's own tick**. The mark follows the order that actually plays — the `MODE` knob's
  nine shapes, or the F1 `ORDER` knob when it names one of its own — through the engine's own
  resolution (`seqArpWalkOf()`), so the pictogram can never show a shape the arp is not playing. It
  had the eight-point spark it shared with STEP FX, ACCENT and GENERATOR, where a burst says
  "something is being applied" and nothing about an order.

### The panel goes full bleed

- **The 6 px gutters are gone.** The knob card, the info stripe and the legend now run from x = 0 to
  x = 479 instead of sitting between two 6 px margins, and the step lane's sixteen squares grew to
  27 px with 3 px gaps so the band uses the width the gutter gave back. Each band gains 12 px: a
  cell goes 117 → 120 px wide, its text box 101 → 108, the legend's wide chips 150 → 154 and its
  narrow ones 111 → 114 — both derived from the grid's width, so the strip can never drift off the
  card's edge again.
- **DUBTECHNO fits on one line.** The cell inset drops 8 → 6 px, so the 16 px value column is
  108 px, and the longest genre name in the KEYMODE4 edit row measures 105 px from the font's own
  advances (the LVGL outputs' 1/16 px widths, which also reproduce PROBABILITY's 83 px) — it reads
  as one word instead of breaking mid-name.

### The bars readout gets the lane's manners

- **The sequencer has a pictogram of its own.** The four chips that stood for it were the same
  drawing as the bars readout two lines below, so the help row now shows the **step grid**: eight
  steps across three rows, a handful lit like a drum machine's page. `HICON_STEP` is redrawn in place
  (it also serves DRUM PATTERN, EMBED and PROBABILITY, where a step grid fits at least as well).
- **Rounded like a lane chip**: `HELP_BAR_R` = 2 on the 11 px square, so the readout speaks the same
  shape language as the pad row it counts (the lane's 3 on 22, scaled down).
- **A bar with something written in it carries the lane's inner ring** — one bit per bar, from the
  stored chords (`stepChordAtCh()` in SEQMODE / KEYMODE) or from the lane's own cycle (new
  `motLaneWritten()`), so a written bar is told from an empty one at a glance; the ring is
  **teal** (`COL_TEAL` `#00B0B0`) while that bar is not the one playing, and black on the accent fill
  when it is, exactly as the lane's locked ring does — an inventory mark, not a live one.
- **The bar an armed live take will record into pulses.** `seqRecState()` (0 off / 1 armed /
  2 recording) picks it: recording marks the playhead's bar, an armed take the next bar the transport
  reaches (wrapping onto the pattern's head), and a stopped transport the head. The panel blinks it
  on a 250 ms half period from `scrUpdate()`, the one square on the panel that repaints on a clock
  rather than on an event. `scrBarChips()` gained `written` and `recBar` (and keeps repainting only
  on a change).
- **KEYMODE shows the bars too, in every variant**: the key row writes sequence N, so the readout
  follows the **keyboard channel's own** pattern length, written bars and playhead instead of the
  edit track's — `seqPatLenOf()` / `seqHeadStep()` on `keyChannel()`.

### The lane goes above the info stripe, the bars move into its icon, and the spare legend cell names the keys

- **The step lane sits between the knob card and the help row** (168–195), and the help row and the
  legend are back on the coordinates they had before the last move (197–234, 236–313): header 0–35,
  card 37–166, lane 168–195, help 197–234, legend 236–313, still one pixel of page background between
  the bands. `ScreenPanel.cpp` derives each band from the one above it (`GRID_Y` from the header,
  `LANE_Y` from the card, `INFO_Y` from the lane, `LEGEND_Y` from the help row), so only the macro
  block and its comments changed.
- **The help row's icon column is two lines**: the page's pictogram 12 px tall on the first, the bars
  readout on the second. The pictograms kept their shapes and horizontal extents and lost half their
  height to make the room (`HELP_ICON_Y` 202, `HELP_ICON_H` 12; the bars at `HELP_BAR_Y` 217).
- **The bars readout is always four squares**, and it moved out of the legend's third column into the
  icon column (`scrBarChips()`): the bars the thing under the hand really has are outlined bright and
  the rest stay dim (`COL_GRID`), so a 16-step note pattern reads as one real square beside three dim
  ones and a 64-step CC lane as four without the row ever changing size; the played bar is filled cyan
  and a page with no bar count leaves the line empty. The count rule is untouched — SEQMODE counts the
  edit track's note pattern, the ENCMODE lane page the selected lane's own `LEN`, never mixed.
- **The first legend row's third column is the keyboard legend** — the cell that has no button
  (`scrKeyLegend()`, a no-op on the 128×64 strip): a dim `KEYS` caption over `NOTES` / `CHORDS` /
  `DRUMS` / `CHANNEL`, read from `keyDrumTrack()`, the KEYMODE3 picker and `keyChordMode()`, so the one
  cell without a button finally says what the pads are doing. It is up on every page, settings
  included, because the key row is live on every page.

### The page's card moves up, the pads' stripe moves down

- **The encoder grid now sits directly under the header**, and the **step lane sits under the info
  stripe**, just above the legend rows. The card is the page — it belongs with the title, not one
  band away from it — and the lane is the pads' own picture, so it reads beside the legend that names
  the same buttons instead of splitting the header from the page. Nothing changed size: header
  0–35, cells 37–166, help row 168–205, lane 207–234, legend 236–313, the same 1 px of air between
  bands and the same 6 px under the legend. `ScreenPanel.cpp` derives the bands from each other
  (`INFO_Y` from the card, `LANE_Y` from the info stripe, `LEGEND_Y` from the lane), so the two
  previews (`tools/screen_states_preview.html`, `tools/panel_redesign_preview.html`) were moved with
  it.

### The legend's empty cell shows the bar you are in

- **The top legend row's third column was the one slot with no button under it** (the row reads
  `PREV NEXT ·`), so it now carries a **bar readout**: up to four little squares, one per bar the
  thing under the hand has, with the **played bar filled**. The count is what separates the two
  lengths — in **SEQMODE** it shows the edit track's **note pattern** (`LEN`), so a 16-step pattern
  is one square and a 64-step one four; on the **lane page** (`ENCMODE3`) it shows the selected
  **CC lane's own `LEN`**, which is independent of the pattern and can be 4 steps inside a 64-step
  pattern. The squares stay while the transport is stopped and only the fill goes out. New
  `scrBarChips()` (a no-op on the 128x64 strip) and `motLaneLen()` / `motLanePhase()` for the lane's
  own clock.

### ENCMODE1 shows channel traffic, and the blink no longer costs the clock

- **Plain ENCMODE's step pads double as a traffic meter.** The 16 channel pads (dim
  yellow / selected bright yellow) now flash **green** for a step whenever their channel
  sounds — full green on the encoder's own channel, a dim green (`TRAFFIC_DIM` 64) on the
  other fifteen so the selection stays the brightest pad. A **muted channel keeps flashing,
  in orange-red instead of green**: mute gates the USB output only, so the track keeps
  playing internally and its traffic is real — the flash just wears the mute colour, which
  also separates it from a live channel at a glance. The same flash runs in the two mute
  overlays — per channel while `M2` is
  held (a muted channel is silent, so its pad simply stops flashing) and per drum   voice while `M1` is held (only the voices the drum tracks are sounding, bright on the
  step edit's voice and dim on the rest), a muted voice likewise flashing orange-red.
  KEYMODE3 and
  SEQMODE3 pickers keep their plain yellow and the Ableton clip overlay keeps its states.
- **The flash is one small targeted repaint instead of four full-board refreshes per
  step.** The step-edge blinks called `refreshAllLeds()` for the keyboard on and off and
  again for the F row, which at speed 1 meant ~32 full repaints a second and more as
  `SPEED` rose. `loop()` is the only place `usbMIDI.read()` runs and `clockMe()` only runs
  from it, so that loop time surfaced as random MIDI-clock lag. A new
  `refreshLedsMasked()` paints only the pads that carry a flash (the keyboard, the F row,
  and the ENC pads on the traffic screens) and one shared painter budgets it to a single
  paint per 30 ms — the rate the page pulses already run at. The blink itself is unchanged:
  60 ms per step, cleared at once when the chord or step ends.
- `Buttons.h/cpp` (`refreshLedsMasked`), `Modes.cpp` (one flash driver + the traffic mask),
  `docs/modes/encmode.md`, `docs/reference/leds.md`; compiled for the SC01 target
  (`FLASH: code:778863`, 59 %, RAM 235796 / 71 %) — **not yet flashed or heard** (no board
  attached here). On the board, watch the 1 Hz `seqDiagNote` line while a busy pattern
  plays: the touch/inputs+LED section must stay under 3 ms.

### Playback and attribute blinks follow the step, not a 250 ms timer

- **A bar of active steps blinks once per step.** The keyboard's playback flash and the
  F1–F4 attribute flash ran on a 250 ms on/off wave, so a 16-step bar at speed 1 only
  fitted four flashes — a full row of steps read as a slow pulse, and a tied / glided /
  accented / probability step could pass without F1–F4 ever lighting for it. Both now
  flash green for 60 ms on every step the playhead advances, so the number of flashes is
  the number of steps at any tempo and the F row shows each attributed step as it plays.
  A finished chord or step still clears the green at once.
- Compiled for the SC01 target (`FLASH: code:776383`, 59 %, RAM 235764 / 71 %); the LEDs
  were **not viewed** (no board attached here).

### DRUM: step pads edit the selected voice in KEYMODE too

- **A step press no longer erases the voice already on it.** On a DRUM edit track the step
  pads toggled the selected part only in SEQMODE; in KEYMODE they fell through to the
  generic step toggle, which clears a step that already holds notes. With the keyboard row
  picking the voice, a step written in another voice was wiped on the first press and only
  took the new voice on the second one. The pads now follow the edit track's type in
  **KEYMODE 1/2** as well and toggle the **selected part** at that step — adding it to the
  voices already there. KEYMODE3 stays the channel picker and KEYMODE4 keeps its own focus
  gesture.
- **The selected voice still blinks green when its steps play.** The red selection check
  ran before the playback blink, so a selected voice never showed that it was sounding;
  the blink now wins (the pad settles back to red between hits) and a muted voice keeps
  its dim orange underneath both.
- Compiled for the SC01 target (`FLASH: code:776279`, 59 %, RAM 235764 / 71 %); the pads
  were **not viewed** (no board attached here).

### DRUM: the selected voice burns red on the drum keyboard

- **The drum keyboard says which voice you are editing.** On a DRUM track the pad row is
  one dim orange-red grid with no KEY/SCALE, so nothing marked the voice the step edit
  was pointed at — pressing a pad picks it, and hold `M1` + a step pad does the same, but
  the row gave no answer. The selected voice now burns **red**, above the muted (dim
  orange) and playing (dim green blink) states, so the part the next step toggles stays
  findable even when it is muted or sounding.
- Compiled for the SC01 target (`FLASH: code:776231`, 59 %, RAM 235764 / 71 %); the LED
  itself was **not viewed** (no board attached here).

### DRUM: the preset plays the track's own length — 16 steps by default

- **A drum preset no longer stretches the track to 64 steps.** A bake used to grow a
  factory-default 16-step DRUM track to the four-bar phrase, so auditioning a style
  silently made the pattern four bars long. The track keeps the length it has — **16
  steps at boot**, so a preset loops its first bar — and a dynamic style's later bars
  wait in the steps past that length: raising `LEN` (SEQMODE3 ENC2, or `D#` twice)
  uncovers bars 2–4 with no second bake, while a one-bar style just repeats there.
- **The bar-end VAR fill still ends the track, not the phrase.** It is gated to the
  track's own last beat / half bar, so a 16-step track fills into its step 16 and the
  stored bars after it carry the plain pattern.
- Checked on the host with the shipped `Drum.cpp` and stub headers (a 16-step bake
  returns 16 and leaves the length alone, all 64 cells written, step 16 already bar 2,
  the cells identical at `LEN` 64, a one-bar style repeating past the length, no fill
  past it, an OFF kick lane silent, a player-set 32/64 left alone); compiled for the SC01
  target (`FLASH: code:776215`, 59 %, RAM 235764 / 71 %) — **not yet auditioned** (no
  board attached here).

### KEYMODE4: Markov's register window, and the tool rows' legends

- **A Markov chord can no longer leave its octaves.** The MSM's root took the track octave, then
  `INTENS`'s spread (±1 octave at its boot setting, ±3 at the top) and the `FORM` arc went on top of
  that with no ceiling over either, so a strong step sat four octaves above the track and a `9TH`
  chord reached the sixth octave — chords arriving two registers too high is what a player heard as
  a fault. The `HARMONY` bank's `ENC1` / `ENC2` / `ENC8` are now **`OCT MIN` · `OCT MAX` · `SPAN`**: the
  pair clamps the octave the root may take (1–5, the range the chord builder reads, and crossed ends
  still give a range, so `MIN 4` / `MAX 2` sounds 2–4; it boots at 2–3), and `SPAN` (1–3 octaves) folds any note more than that
  far above the root back inside — a 9th reads as its 2nd instead of sounding two registers up, and
  the tonic landing on the last step is windowed with the rest. The law lives in `MarkovReg.h` and
  is checked on the host (`tools/markov_reg_test.cpp`, 104 checks).
- **`QUAL` retired to make room, and `GENRE` moved to a slot of its own.** The quality source was the
  one knob the rest of the MSM did not read: its three settings are gone and the engine takes its
  qualities through `deriveProposal`, the plain chain step's reading, so `DIAT` and `FLIP` no longer
  exist. `GENRE` (which `HARMONY`'s `ENC2` used to mirror) keeps a byte of its own on the base row's
  `ENC5` — the same press it always was — so the engine still has the genre table it scores with.
- **Markov's `F3` was showing another tool's knob names.** The `encLabels` legend table in
  `Bindings.cpp` listed the three tools' base rows *after* their sixteen bank rows while the
  `EncSet` enum declares them *before*, so from `ENC_XEN_S1` down every row read the legend of the
  row above it: `F3` on Markov (`HARMONY`) printed the Operads `PATTERN` names — `VOICES`, `DEPTH`,
  `ARITY` … — over the harmony values, and Xenakis' and Operads' banks were shifted the same way.
  The table now follows the enum, and Markov's `CASCADE` / `REGISTER` rows were brought up to what
  their slots hold (`LEVELS · DENS · GAMMA · BARRIER · MULTIPLIERS · CLOCK · GHOST · REST`,
  `OFFS · LEAP · SPREAD · SHAPE · SIZE · INV · CEIL · INTENS` — they still read `DEPTH · DENS · REG ·
  RULE` from the bit-cascade that the MSM replaced).

### HARM: locks, an opener, and an inversion that follows the bass

- **A locked step is kept.** `M3` — and the automatic re-bake, and step activation — wrote or
  cleared every step it rolled with no lock test, so a chord pinned in KEYMODE4 (`F2` on the step)
  was overwritten by the next bake and could be deleted by the `FILL` roll. The lock now does what
  it does for the KEYMODE4 generator: the roll and the write skip the step, and its stored chord's
  degree is the only one the Viterbi may pick there, so the inference passes through the pinned
  chord and re-anchors either side of it. Locks are still set from KEYMODE4 on the HARM track's own
  channel — SEQMODE's `F` pads are `FX` / `TYPE` / `ACC` / `PROB`.
- **The bake opens on the genre's arrival weights.** Step 0 of `harmInferPath()` was scored on the
  emission alone, so a feeder resting on step 1 (or an arp fit that suits every degree equally) left
  the opening chord to a tie-break. It now carries the same `openWeight()` prior KEYMODE4's
  `K4_NO_PREV` opener reads, weighted to about one genre transition: it settles a tie and never
  outvotes a real bass fit.
- **`INV` gained a fifth state, `Bass`** (`Nat · 1st · 2nd · 3rd · Bass`), which seats the chord
  tone the feeder's bass note names — so with `SRC = BASS` the harmony sits where the bassline is
  instead of always in root position. The bake, the live follow, step activation and the `F2`
  re-voice all read it; `SRC = ARP`, a rest, and a bass note the chord does not hold fall back to
  `Nat`'s bass. Appended after `3rd`, so every existing pattern keeps its voicing.

### KEYMODE4: `M3` generates, `F1` applies

- **The generate button is `M3` now.** `M3` and `F1` were the same generation call with one
  difference — the seed: `M3` re-wrote the progression the boot's seed had already drawn (only `F1`
  reseeded), and every knob/genre/key/mood/`TOOL` turn already regenerates live from that same seed,
  so a press of `M3` changed nothing you could hear. `M3` tap is now VARIATION — reseed and write
  every unlocked step, or apply the `ARC` bank's `VAR` operator transform when one is armed — and
  `M3` hold is still undo. `F1` takes over the old `M3` job, APPLY: re-write the same draw, which is
  what fills in around locked or hand-edited steps without changing the progression. The pads read
  `VARY` (`M3`) and `APPLY` (`F1`) and the legend follows; `M3` is never shadowed by a page, while
  `F1` still picks the `M2` page's banks while that page is open.

### KEYMODE4: the progression opens where the genre arrives

- **The first chord is no longer "the chord after I".** Step 0 of a generated progression used to be
  scored as if the tonic had just played: `k4ApplyBody()` seeded the chain with `prev = 0`,
  `scorePc()` read the genre table's row 0, and the voice-leading block then paid the tonic a bonus
  only the tonic can collect (three common tones at no motion). Over the 18 tables that opened on
  `I` in 21–61% of seeds (44% overall) and in every genre but CLASSICAL. The chain now starts on a
  `K4_NO_PREV` sentinel: the opener is drawn from the genre's **arrival weights** (the column sums of
  `trans`, `k4OpenWeight()`) and every term that needs a predecessor is skipped, so changing `GENRE`
  changes where a progression opens. `OPEN` (the `EMB` row) is still the one control that pins the
  opening — `I` / `V` / `I-vi`.
- **The header follows a hand-edited chord.** Holding a step and turning `DEG` (also `INV` / `VOICE`)
  wrote the chord but never re-ranked, so the persistent progression kept the chords it showed before
  the edit. It re-ranks and re-announces now, and where the pattern has no chord before the focus the
  walk opens on the chord stored in the focused step — `IV > …` — instead of an invented `I` derived
  from "what follows the tonic".
- **A locked step carries the chain** in the Viterbi path, as it already did in Xenakis: the chord
  kept on a locked step is the harmony the next generated step follows, instead of the step after a
  lock starting over.

### DRIFT: `HOW = PATH` anchors the answer at both ends

- **`HOW` gained a fourth value, `PATH`** (user request: *"could we improve the SEQMODE drift
  engine? add lagrange anchors?"*). `SAME` / `WALK` / `REPLY` keep their numbers, so nothing stored
  or announced changes meaning; `REPLY` stays the default. Under `PATH` the answer is anchored at
  **both** ends of the feeder's phrase — the feeder's first chord keeps block 0 (plain `REPLY`
  draws that block from the feeder's *last* chord, as if a cycle that had not started were already
  continuing) and its last chord keeps the final block, as before — and the blocks between are
  drawn toward a **degree line** joining the two: the shortest way round the 7-degree cycle, never
  more than one degree per block, endpoints exact.
- **Anchored, not on rails.** The line enters `driftDrawReply` as one more weight term
  (`+3500 − 500 × degree distance`, on the same scale as the relative/subdominant bonuses), so the
  genre grammar, `ANCHOR`'s keep-chance and `RATE`'s near/far/home rings still choose among the
  candidates. `PATH` falls back to `REPLY` for a derivation with nothing to anchor: a single block,
  or an anchor chord outside the key (a borrowed root has no degree).
- **No Lagrange polynomial, deliberately** (the request's own wording). Degrees are a 7-cycle
  (6 → 0 is one step, there is no degree 3.5) and a cubic through anchors at `0/4/0/4` evaluates to
  ≈`5.3` and ≈`−1.3` between them — the middle blocks would clamp onto one degree or spill into
  borrowed roots. A smooth curve belongs on a continuous quantity (the answer's register); the
  DRIFT page has no free encoder for an `OCT` start/end pair, so that stays a future option.
- `DriftPath.h` holds the line (`driftPathDeg`) as pure code so the new host test can reach it:
  `tools/drift_test.cpp` pins endpoints, the shortest way round the wrap (6 → 1 goes up through 0,
  not down), `n = 1/2`, `A == B`, monotone motion and the one-degree-per-block bound across every
  pair and length. `Drift.cpp` / `Drift.h` / `docs/generators/drift.md` / `docs/status.md` changed
  with it.

### KEYMODE4: the plain row opens and closes on a mood arc

- **The plain row's `GENRE` slot became `MOOD START` and its `MOOD` slot `MOOD END`**
  (user request: *"In KEYMODE4 (menu edit OFF) we should replace ENC1 Genre ... by a
  MoodStart and replace ENC2 MOOD ... by a MoodEnd"*). The pair is the brightness bias
  at the pattern's **first** and **last** step, and the scoring ramps linearly between
  them by step index, so a progression can open `DARK` and end `LIGHT` — or close where
  it started. Both ends boot at `50`, which is the flat mood the single knob carried, so
  an arc nobody moves sounds exactly as before. The ramp feeds `scorePc`'s bright/dark
  term and the borrowed chord's major/minor choice, and it is read at each step's own
  place in the arc, so the ranking at the focus and `M3`/`F1`'s writes agree.
- **`GENRE` and `MOOD` stay on the `M1` edit row, on `ENC5` / `ENC6`.** The genre is a
  set-up choice rather than a performance one, and `MOOD` is *the same byte* `MOOD START`
  writes — one value with two labels, so the two rows can never disagree: an arc dialled
  on the plain row reads in the edit menu as its opening mood.
- **KEYMODE4: a direction for each alternate engine, and constraints for the phrase**:
  `REST END` turns each engine's fixed silence amount into a ramp — Xenakis (slot 28,
  beside `REST` inside `FORM`, where `CLIMAX` retired so the arc's peak is the pattern's
  midpoint in all three engines and slot 19 went back to the `ERA` mirror), Operads
  (slot 15) and Markov (slot 18) read `REST -> REST END` at each step's own place
  through the same `k4Ramp()` the mood pair uses, and both halves announce the pair
  (`Rest 0 > 40`). The bar-end plan is a **retrograde Viterbi** (7 degrees × 4 bars)
  instead of one greedy bar end at a time, so the landing plan is a path to the cadence
  rather than a chain of locally good bar ends. The `EMB` row's idle `ENC4`/`ENC5` became
  `OPEN` (`ANY` / `I` / `V` / `I-vi`, the phrase's first degree) and `LAND`
  (`SOFT` / `HARD`, the planned landing as a near-veto); both scale `scorePc` and never
  zero it, so a step whose whole set is blocked falls back to the soft score instead of
  falling silent. `OPEN` and `LAND` reach Viterbi **and Markov** — `planBuild` runs before
  the engine dispatch and the cascade's `pickPc` takes the bar-end plan, so `PHRASE`
  shapes it too (the letter-map restatement stays Viterbi's); Xenakis' pitch comes from
  the sieve and Operads never asks the chain. Under the boot template `FREE`
  there is no bar-end plan, so `HARD` still governs the last step and `LAST` overrides it;
  and a table with no path to the goal now clears the plan instead of landing on the goal
  at every bar. Operads gained `WALK MEM` (`1ST` / `2ND`: a leap of three degrees or more
  turns back on the next interval) and `VOICES` 1–6 (`MAX_VOICES` 4 → 6, +252 B, the extra
  rows only sounding at 5–6). `MOOD` gave up its window on Markov's `HARMONY` bank, its
  replacement being the plain row's `MOOD START` / `MOOD END` pair; `ERA` keeps its Xenakis
  window.
- **The header shows the arc, not the end that moved**: dialling either mood slot
  announces `Mood DARK > LIGHT` while the two ends sit in different bands, and the plain
  single word (`Mood MIXED`) when they do not — a two-unit move inside one band is not an
  audible arc, and `LIGHT > LIGHT` would read as a fault. The `M1` edit row's `MOOD`
  announces the same pair, since it writes the ramp's start.
- `Key4.cpp/.h` (`sMoodEnd`, `moodAt`, `k4MoodEndAdjust`, `k4MoodArcName`,
  `k4MoodStartName` / `k4MoodEndName`, and `k4Knob(0)` is the ramp start),
  `Events.cpp` (the row's two slots
  and their `Mood Start DARK` / `Mood End LIGHT` announcements), `Display.cpp` (the row's
  value column), `Bindings.cpp` (`MOODST` / `MOODEND`, the OLED's 7-character cells),
  `ScreenPanel.cpp` (the panel spells them out as `MOOD START` / `MOOD END`),
  `docs/modes/keymode.md`, `docs/cheatsheet.md`, `docs/reference/bindings.md`,
  `docs/glossary.md`, `docs/status.md`.

### KEYMODE4: `Xenakis` crosses its sieve stochastically

- **The `Xenakis` engine's roots are chosen by a Dynamic Stochastic Synthesis pitch
  walk**, the half of Xenakis' method the tool was missing: a sieve fixes *which*
  pitch classes exist, and a stochastic process decides *how they are crossed*. Every
  new chord displaces a breakpoint by a draw from a chosen law, scaled by `STRIDE`,
  folds it back inside `FENCE`'s **elastic barrier**, and then reads it in the sieve —
  the root is the sieving class closest to the breakpoint *in pitch space*, so the
  octave follows the walk instead of the phase grid. `ORDER` keeps the walk
  first-order (a fresh displacement each chord) or second-order (the previous
  displacement acts as velocity, so a line keeps going the way it was going), and
  `DIST` picks the law: `UNIF` / `CAUCHY` (Xenakis' own heavy tail — rare leaps out
  of a still background) / `LOGIST` / `GAUSS`. After Radna, *Dynamic Stochastic
  Wavetable Synthesis* (DAFx23) §2.3 and the *Xenos* plug-in's walk, with the sieve in
  the role its Scala scale plays as quantiser.
- **The walk lives on the `M2` base row**, which now reads
  `SIEVE · PHASE · STEP · GENRE · STRIDE · ORDER · FENCE · DIST`; `CPX` / `ERA` /
  `SURP` keep their places on the `HARMONY` bank and `CLASS` on the `SIEVE` bank. The
  four new slots default neutral (`STRIDE OFF`, `ORDER 1ST`, `FENCE 3oct`, `DIST
  UNIF`), so a pattern generated after the update sounds exactly as it did until
  `STRIDE` is turned up. Every draw hashes from the pattern seed, so `M3` replays a
  walk and `F1` deals a new one.
- **`OCT`'s `ALT` stops alternating once `STRIDE` is up.** A walked root already
  carries the register its breakpoint gave it, and `ALT` exists to make the *sweep*
  jump an octave every other phase, so it is the one position the walk replaces: `UP`
  and `DOWN` still transpose the walked root a full octave, and the `FORM` arc still
  climbs and falls. The `CEILING` is the barrier's upper wall — the walk's window is
  fitted inside it — so a wide `FENCE` stops where the ceiling is instead of being
  folded back down an octave at a time.
- **The four walk knobs read their values on the row.** `xenLabel()` still returned
  `--` for every slot past 32, so `STRIDE` / `ORDER` / `FENCE` / `DIST` showed a name
  and no value while the bank slots showed theirs.
- **The walk is checked on the host**: `XenWalk.h` now holds the walk's arithmetic
  (the draws, the reflection, the sieve read and the octave shift), the way `Operads.h`
  holds the algebra, so `tools/xen_walk_test.cpp` runs the *shipped* code with no board:
  `clang++ -std=c++11 -Wall -Wextra -O1 tools/xen_walk_test.cpp -o /tmp/xen_walk_test`.
  It asserts that `fold()` mirrors at both walls and never leaves the barrier (a walk
  pushed at a wall comes back instead of sticking), that all four `DIST` laws stay finite
  at both clamped ends of `u`, stay inside their bounds and are centred (exactly
  antisymmetric for `UNIF`/`CAUCHY`/`LOGIST`, ~0 mean for `GAUSS`), that the sieve read
  always returns a class the sieve passes at the nearest grid line with that line's own
  octave (the walked register survives the read), and that the octave shift plus
  `CEILING`/floor clamps only ever move whole octaves — 93 checks, 0 failures. Writing it
  caught one real defect: the read rounded with `(int)(c + 0.5f)`, which truncates toward
  zero, so every negative pitch rounded to the wrong semitone; the octave is an integer
  now and the read is exact for both signs (unreachable from the engine, whose window
  starts at 24, but wrong in a helper that is now public).
- `Key4.cpp/.h` (`sXen` grew to 36 slots, `xenMax`/`xenNames`/`xenBaseMap`, a
  `k4SetSlots()` guard so Operads and Markov keep 32, the walk's window fitted inside
  `CEIL`, the selection block and the `xenLabel` guard that had hidden the four values),
  `XenWalk.h` (new: the walk's arithmetic), `Bindings.cpp` (the base row's labels),
  `tools/xen_walk_test.cpp` (new: the host check), `docs/modes/keymode.md`,
  `docs/cheatsheet.md`, `docs/TODO.md`; compiled for the SC01 target (`FLASH:
  code:772527`, 58 %, RAM 235124 / 71 %), `tools/header_lint.py` 0 findings — **not yet
  auditioned** (no board attached here).

### DRUM: BREAKS is Think + Apache, JUNGLE chops the Winstons' other bars

- **BREAKS is the two canonical breaks, transcribed end to end** instead of a generic
  chop grid: bars 1-2 are the **Think break** (Lyn Collins, *Think (About It)*, John
  "Jabo" Starks, 1972) — one kick on the ONE plus the &-of-2 skip, the backbeat entered
  by two-in-a-row 16th snares, the open hat on beat 1 of its second bar, the tambourine
  on the hat B line read as maracas — and bars 3-4 the **Apache break** (Incredible Bongo
  Band, 1973): the documented bongo figure (low bongo on the 1, the & of 1 and the a of
  2, high bongo answering on the e of 3) on the perc lane, over a kit backbeat with an
  open hat on the & of 3.
- **JUNGLE is the chop of the break canon**: bars 1-2 are the Winstons' other sections —
  the Amen's bar 3 with its snare delayed onto the 4&, then bar 4 with beat 1 left empty,
  the e-of-1 pickup and the early crash on the & of 3 — and bars 3-4 chop the Think
  break's 16th snare doubles and its &-of-2 kick skip against the Apache bongo figure.
  Line B is the same chop doubled under 16th hats.
- **The perc lane stays live on both rows** (the Apache bongos, a conga answer), so the
  A / B / OFF selectors still change what you hear at `FILL` 0.
- Checked on the host with the shipped `Drum.cpp` compiled against stub
  `Arduino`/`Keyboard`/`SeqClock`/`Gen`/`Encoders` headers: all 18 styles' line lengths,
  legal characters, A≠B and perc hits, the Think and Apache cells, the Amen bar-3/4 cells
  and the Think-chop cells asserted one by one, the 16→64 raise, a player-set 32 honoured,
  an OFF kick lane silent and a one-bar style repeating inside the phrase; compiled for
  the SC01 target (`FLASH: code:772687`, 58 %, RAM 235124 / 71 %), `tools/header_lint.py`
  0 findings — **not yet auditioned** (no board attached here).

### DRUM: FUNK is Funky Drummer, DNB is the Amen break

- **FUNK is authored after Clyde Stubblefield's *Funky Drummer***: one-handed
  16th hats with the open hats on the e of 2 (bar 1, played on its own) and on the
  e of 4 with the kick (bar 2), kick on 1 / &1 / &3 / e4, snare on 2 and 4 with
  the a-of-2 and a-of-3 ghost pickups, and the bar-4 ghost flurry. Line B is the
  bonus-beat reprise (the open hat moved to the a of 2).
- **DNB is the Amen break** (*Amen, Brother*, The Winstons, Gregory C. Coleman):
  ride/hat 8ths throughout, kick on 1 and the & of 1 plus the double kick before
  beat 4 (bars 1-2), snare on 2 and 4 with the a-of-2, e-of-3 and a-of-4 ghost
  pickups, the bar-3 turnaround and the crash on the & of 3 of bar 4. Line B is
  the jungle chop: the same break under 16th hats with the doubled kick.
- **Both rows keep the perc lane live** (a cowbell on the phrase's ONE and a
  hi/mid-tom run into the loop), so the A / B / OFF selectors still change what
  you hear at `FILL` 0.

### DRUM: four-bar phrases

- **BREAKS, JUNGLE, FUNK, JAZZ, LATIN, DNB, GARAGE and REGGAE are authored as
  four-bar (64-step) phrases** with per-bar variation and a turnaround bar; the other ten
  styles stay one bar and repeat inside the phrase.
- **The phrase is stored whole and played as far as the track's length reaches** — the
  16-step default loops bar 1 and raising `LEN` uncovers the later bars (the behaviour is
  the entry above).
- **The bar-end VAR fill now lands on the track's last beat / half bar** instead of the
  old 16-step cell, and the bake writes up to 64 steps.

### DRUM: REGGAE is a steppers groove, not a one-drop

- **The REGGAE preset is re-authored as steppers**, after Online Sequencer's
  *Reggae Beat* (`onlinesequencer.net/1730623`): kick on every beat, snare on 2 and 4,
  closed hats pushed on the 16th before each beat with the open hat + cowbell on the
  4& lifting into the next bar, claves on the ONE, a conga tumbao on line B and a
  shaker 8th line on the hat B. The old one-drop (kick + snare only on 3) is gone.
- **REGGAE joins the four-to-the-floor accent rule**: its beat kick is accented every
  time, whatever `MOT` rolled, like HOUSE / TECHNO / DISCO.

### DRUM: the four-to-the-floor kick is always accented

- **HOUSE, TECHNO, DISCO and REGGAE accent every kick on the beat** (steps 0/4/8/12)
  in the preset drum patterns, whatever `MOT` rolled. The pulse of a four-on-the-floor beat is
  the style's identity, so it no longer depends on the per-hit accent chance (~20 % by
  default); `MOT` still shapes the snare, the hats and the perc lane, and any off-beat
  kick a line B adds. A kick lane set to `OFF` stays silent — nothing is ghosted in.

### KEYMODE4: `Operads` is Giraudo's operad of multi-patterns

- **The `Operads` tool is now the operad itself** (Giraudo, *Generation of musical
  patterns through operads*, arXiv:2104.12432). A phrase is a **multi-pattern**: `V`
  voices (rows) over one rhythm word, built by composing short rules into the unit —
  `m := m ∘ᵢ r` adds the grafted beat's degree to every degree of the rule (the degree
  operad `DP`) and puts the rule's whole word where that beat was (the rhythm operad
  `RP`), so `|x ∘ᵢ y| = |x| + |y| − 1` beats and `ℓ(x) − 1 + ℓ(y)` cells. Each beat's `V`
  degrees are read in the current scale and written as that step's chord, so the harmony
  is what the composition says it is rather than a chord symbol picked afterwards.
  `MIRROR` is `mir`, `STRETCH`/`DEGMULT` are φ(α,β), `COLOUR` is the coloured gate that
  forbids a graft whose chord would hold a 2nd or a tritone, and `ALGO` runs the paper's
  partial or synchronous generation algorithm.
- **The pad-per-bar engine is gone**, so its `SPREAD`/`SIZE`/`SHAPE`/`INV`/`BARS` row and
  its `PAD`/`MOTION`/`HARMONY` banks went with it: `M2` now opens
  `VOICES · DEPTH · ARITY · RHYTHM · SET · STEP · SPAN · DIR` and `F1`–`F4` open
  `PATTERN`, `CELLS`, `COMPOSE` and `FORM`. `GENRE`/`MOOD`/`SURP` no longer reach this
  tool — the harmony comes from the composition — while `KEY`/`SCALE`/`FSCALE` moved onto
  the `COMPOSE` bank, because a degree only means something in a key and a scale.
- **The phrase covers the pattern instead of being stretched over it**: the word is
  grown by composing rules until it is as long as the pattern in steps (one cell per
  step), so a 64-step pattern carries about four times the chords a 16-step one does —
  before, a five-beat phrase was laid proportionally over the whole pattern, which is
  what made 64 steps sound like two chords and no movement. `RHYTHM` now sets how many
  steps a chord lasts (`EVEN` 1, `DOT` 2, `SWING` 3, `SPARSE` 4) and `DEPTH` grafts
  extra rules into the finished phrase instead of setting its length. Each rule also
  varies its own walk, so a phrase is not periodic. The rhythm words are one beat plus
  rests — `SWING`'s old `■□□■□` word carried two beats while its rule claimed one, which
  let the reader index past the filled degrees.
- **The phrase ends on a beat the pattern can hear**: a rule is only grafted while its
  whole word still fits inside the pattern, and the finished phrase is then fitted to it,
  dropping whole beats from its end and the rests the last one no longer reaches. Before,
  the growth overshot (71 cells on a 64-step pattern) and the pattern's end simply stopped
  reading the word, so the phrase's last chords never played and its ending was silently
  chopped in half. Now 16 steps come out at 16 cells / 6 beats and 64 steps at 64 cells /
  22 beats, each with its final beat starting inside the pattern.
- **The algebra is checked on the host**: `tools/operad_test.cpp` runs the paper's own
  example (`01234 ∘₂ 1̄10 = 0021234`), the unit laws, associativity (eq. 12), locality
  (eq. 13), `mir` and φ, plus the phrase builder: the word covers 16 and 64 steps without
  running past either, the phrase's last beat always starts inside the pattern and the
  pattern's last step sounds it (and `fit()` keeps only whole beats), the word's beats
  always equal   the arity, and 64 steps change chord 20 times against 4 for 16 — 74 checks,
  0 failures. Compiled on the SC01 target; not yet auditioned on hardware (no board
  attached).
- **The `Operads` banks hold only knobs that do something.** `ORDER` is folded into
  `ALGO`, which now clamps through three states — `PART`, `FULL DN` (the paper's
  descending synchronous composition) and `FULL UP` — so no knob exists for an order that
  only matters in one mode. `MOTION` and `TENS` are gone from the `CELLS` bank: they steer
  the Viterbi chain and this engine never asks it, so turning them changed nothing; the
  two slots read `--` and ignore their knobs. `ARITY` clamps 2–4 beats, because its old
  one-beat position built exactly the phrase the two-beat one did, and every idle slot now
  reads `--` in the value column instead of a stale number. The three knobs that still
  only bite in one mode are documented as such in
  [docs/modes/keymode.md](docs/modes/keymode.md): `ALGO` shapes `DEPTH`'s rounds,
  `MELODY`/`COLOUR` need `VOICES` 2 or more, `STRETCH` needs rests (`RHYTHM` ≠ `EVEN`),
  `REPEAT`/`CELL` need two bars, and `TAIL` needs steps left after the last chord.
- **The bank knobs turn at a playable rate.** A set-row slot used to step on the mere
  **sign** of the turn — one value per raw count — and the panel's knobs are detentless
  AS5600s at 96 counts a turn, so a nudge was already a couple of values and a turn
  crossed a three-state slot thirty times: every `Operads` knob (and the `Xenakis` /
  `Markov` banks, which share the row) ran past its whole range before the hand had moved.
  Slots now step through `encStepN()` with a width of their own — 24 counts for a 2–4
  state slot (4 values a turn), 16 up to 8 states, 12 up to 16, 2 for a mid range and
  1 count = 1 unit for the 0–100 ones — so one turn covers the slot's range, the weight
  every other knob on the panel has, and the leftover counts carry between turns instead
  of being thrown away.

### KEYMODE4: `M1` ENC8 is a `STEP` latch, and `Operads` is now `Operads`

- **`M1` ENC8 is a three-state `STEP` latch, not a two-state `WRITE`
  toggle**: it cycles `MANUAL` / `AUDITION` / `WRITE` and still boots in
  `AUDITION`. `MANUAL` lands a pad's chord silently, `AUDITION` hears the
  chord and writes nothing, `WRITE` both writes and hears it; the title bar,
  the value column and the M1 pad (white / dim red / bright red / amber in
  `MANUAL`) follow the latch.
- **`Operads` is now `Operads`**: the name came from a misspelling in the
  `KEYMODE4` commit (`Xenekis` for Xenakis too, corrected here only). The
  engine behind the tool was then *one spread pad chord per bar, held across
  it*; the operad of multi-patterns above replaced it.

### KEYMODE4: `M1` is an edit menu, and `TOOL` picks the engine

- **Markov is now a real MSM — a Markov-switching multifractal — instead of a bit cascade.**
  The engine follows Calvet–Fisher, the econometric model Fenophone's instrument is built
  on: `k` multipliers (`LEVELS`, 1–6) each renew with `γᵢ = 1 − (1 − γ₁)^(bⁱ)`, where
  `GAMMA` is the renewal rate of the fastest level and `BARRIER` (`1.5`/`2`/`2.5`/`3`/`4`)
  is how much slower every level above it is; their unit-mean product is each step's
  **intensity**. Intensity is now what plays the pattern: `DENS` gates which steps sound
  (`p = DENS · (0.2 + 1.6 · I)`, with `I` normalised in the log domain so a typical step
  sits at 0.5), `INTENS` spreads the register over it (0–3 octaves),
  `QUAL` `FLIP` takes major/minor from it, and `FILL`/`MOTIF` act on its contour (the last
  bar replays or inverts bar 1's). `MULTIPLIERS` picks the pair the values come from
  (`BINOM` 1.5/0.5, `WIDE` 1.8/0.2, `NARROW` 1.2/0.8) and `CLOCK` counts renewal per
  `STEP`/`BEAT`/`BAR`. Every draw hashes from the pattern seed, so the same seed replays
  the same score. The `CASCADE` bank and its labels changed (`DEPTH · DENS · REG · RULE ·
  OFFSET · BIAS · REST · PHASE` → `LEVELS · DENS · GAMMA · BARRIER · MULTIPLIERS · CLOCK ·
  GHOST · REST`, and `OCT` became `INTENS` in `REGISTER`); the base row is now `LEVELS ·
  DENS · GAMMA · RATE · GENRE · MOOD · TENS · SURP`.
- **`M1` now opens a sticky edit row, and a fresh `KEY 4` lands on it.** The eight knobs
  are **OCT · SCALE · KEY · FSCALE · GENRE · MOOD · TOOL · WRITE** — the four tonal
  controls the `PREV` row borrows, the two generator biases, the `TOOL` selector and, on
  `ENC8`, the `WRITE ⇄ AUDITION` latch that used to be `M1` itself (the `M1` pad still
  reads dim red in `AUDITION`, bright red in `WRITE`, and white while the menu is open).
  Opening it closes the `EMB` menu and the M2 page, and the row comes back after a held
  step or `PREV` is released.
- **`M2` is the composition menu: one base row plus four F banks.** It opens on the eight
  generator encoders the old main screen carried — **GENRE · MOOD · TENS · MOTION · CAD ·
  CPX · PHRASE · SURP** — and `F1`–`F4` open the four banks of eight on top of it (the
  header reads `COMPOSITION` while no bank is open). The open bank's own pad again hands
  the row back to the composition row, so `CAD`, `CPX`, `PHRASE` and `SURP` keep their
  knobs now that the old row is no longer the entry screen.
- **`TOOL` names the engine and no longer wraps.** The readout is **Viterbi · Xenakis ·
  Operads · Markov** — the genre chain, the modulo-sieve roots, the spread pad per bar,
  and the binomial cascade that sets density and register — and the knob clamps at both
  ends instead of cycling. Locks, `M3`-hold undo, `F1` variation and the M2 pages apply
  to every tool.
- **Every tool owns its own `M2` base row, with `F1`–`F4` as proper encoder sets on top.**
  The composition page now re-labels itself to the engine picked in `M1`, so its knobs
  shape that engine instead of only `MOTION`: **Xenakis** `SIEVE · PHASE · OCT · QUAL ·
  GENRE · MOOD · TENS · SURP` (residue family, phase length, octave rule, quality source),
  **Operads** `SPREAD · SIZE · SHAPE · INV · GENRE · MOOD · BARS · SURP` (the pad's
  voicing and how many bars it is held), **Markov** `DEPTH · DENS · REG · MOTION · GENRE ·
  MOOD · TENS · SURP` (cascade depth, density floor, register rule). Viterbi keeps the
  generator row. The slots a tool does not use forward to the shared generator knobs, so
  `GENRE` / `MOOD` / `TENS` / `MOTION` / `SURP` stay on every page; every knob clamps at
  its own ends and the header's left slot names the engine. The four `F` banks are
  unchanged eight-knob sets and open above whichever row the tool owns, their pad handing
  the row back to it. Each row's defaults are the values that engine wrote before it had
  one, so nothing sounds different until a knob moves.
- **Xenakis now has its own four `F1`–`F4` sets instead of the shared banks.** The
  sieve engine never scores through `pickPc`, so `TONAL`/`CHROMA`/`VOICE`/`ARC` were
  almost dead for it; its `M2` page now opens **`SIEVE` · `REGISTER` · `HARMONY` · `FORM`**
  — `SIEVE` (*SIEVE · PHASE · STEP · CLASS · MODUL · SHIFT · COMPL · RESET*) turns the one
  hard-coded residue rule into a real sieve (phase advance, condition count, third modulus,
  its own transposition, complement, and where the phase clock restarts), `REGISTER`
  (*OCT · OFFS · LEAP · SPREAD · SHAPE · SIZE · INV · CEIL*) places and voices what the
  sieve picks, `HARMONY` (*QUAL · GENRE · CPX · ERA · SURP · KEY · SCALE · FSCALE*) holds
  the live quality controls, and `FORM` (*RATE · REPEAT · CELL · REST · ARC · CLIMAX ·
  LAST · END*) shapes the pattern — a chord every 1–4 steps, bar restatement at 1–4-bar
  cells, silence, a register arc with its climax quarter, a tonic landing and a held final
  bar. The Xenakis base row is now eight shortcuts into the same 32 bytes
  (`SIEVE · PHASE · STEP · CLASS · GENRE · CPX · ERA · SURP`), so it can never disagree
  with the banks; the four dead knobs (`OCT`/`QUAL` are in `REGISTER`/`HARMONY`, and the
  dialect-only `MOOD`/`TENS` are gone) left the row.
- **Operads and Markov got the same four `F1`–`F4` sets, so every alternate tool now owns
  its banks.** The pilot's shape became one shared bank structure — a 32-byte table per
  engine (`sOrp`, `sMrk` beside `sXen`), a base row that reads eight of the same bytes
  through a base map, and one set of `k4Set*` accessors (mirrors, clamps, set and bank
  names) for all three, so a tool's base row can never disagree with its banks. Viterbi
  alone keeps the shared `TONAL`/`CHROMA`/`VOICE`/`ARC`. **Operads** opens **`PAD` ·
  `MOTION` · `HARMONY` · `FORM`** — `PAD` (*SPREAD · SIZE · SHAPE · INV · BARS · TOP ·
  BASS · STACK*) adds a top-voice shift, a fifth or octave under the bass and a stacked
  octave, `MOTION` (*LEAD · WALK · OCT · ROTATE · COMMON · PEDAL · MOTION · TENS*) adds
  voice-led inversions, a root-walk limit that repeats a pad instead of leaping, a
  pad-by-pad octave offset, a rotating inversion cycle, the old top voice kept as a common
  tone and a pedal bass, and `FORM` (*RATE · REPEAT · CELL · REST · ARC · LAST · TAIL ·
  FILL*) adds a pad rate, restatement, silent pads, a register arc, a tonic landing and a
  tail — its base row is `SPREAD · SIZE · SHAPE · INV · BARS · GENRE · MOOD · SURP`.
  **Markov** opens **`CASCADE` · `REGISTER` · `HARMONY` · `FORM`** — `CASCADE` (*DEPTH ·
  DENS · REG · RULE · OFFSET · BIAS · REST · PHASE*) makes the bit rule itself editable
  (`BIN`/`GRAY`/`REV`/`MIRR`), rotates the cascade inside the bar, adds ghost steps below
  the density floor and a `PAT`/`BAR`/`BEAT` clock, `REGISTER`/`HARMONY` place and voice
  what the cascade picks, and `FORM` (*RATE · REPEAT · CELL · ARC · LAST · END · FILL ·
  MOTIF*) adds restatement, a register arc, a tonic landing, a held final bar and a last
  bar that replays or inverts bar 1 — its base row is `DEPTH · DENS · REG · RATE · GENRE ·
  MOOD · TENS · SURP`.

### `M3`'s `F1`-`F4` pages keep flavors of their own

- **The M3 page group's four CC pages no longer inherit the default group's `FLAVOR`s.** A
  flavor now belongs to the track type **and** the CC page group **and** the F bank — 3 x 2 x 4
  = 24 of them — so `F2` can draw `DIAL` on `CC1..16` and `ENV` on the M3 page (`CC21..36`).
  The two groups send different numbers, so they are different pages and read best differently;
  `M3`'s choices come back when you switch to it and the default group's are left untouched.
  The stored record is repacked to fit: the 24 flavors go two bits each into **8 bytes at
  `2184..2191`** (magic `0xD1`), where the old record was 14 bytes at `2184..2197`. A board
  carrying the old `0xD0` record keeps the twelve flavors it had — they are migrated into the
  default group on the first boot after the update — and the M3 pages start as `DIALS`.

### The `CC CONFIG` page is a real (latched) toggle

- **`CC CONFIG` now stays on after releasing `ENC`.** Tapping `PREV` in `ENCMODE3` flips the page
  on or off, and once it is on it is latched: releasing `ENC` keeps `ENCMODE3` (and the page)
  visible instead of dropping back to the previous mode, so the eight CC numbers stay on screen
  until `PREV` is tapped again or `ENC` is clicked to leave `ENCMODE3`. Releasing with it off
  exits normally. The page is no longer dismissed by a mode/variant change or by releasing `ENC`

### `ENCMODE4` says how to reach the flavor menu

- **The information strip names the gesture on the `ENCODER 4` page**: *Hold F1-F4 to flavor
  each CC page*. The header showed only the family (`ENCODER 4`), and the generic family line
  ("Knobs send CCs, F picks the bank") never mentioned that an F pad held on this variant opens
  its own `FLAVOR` row.

### SEQMODE3's tempo reads the fraction too

- **`SEQMODE 3`'s `BPM` cell and the tempo header print the hundredths** (`120,87`), not just the
  whole BPM: the `DEC` knob on `SEQMODE 4` moves the clock between two whole values, and this readout
  used to keep saying `120` while the sequencer ran at `120,87`. A whole tempo reads `120,00`. One
  formatter (`tempoValueText()`) now feeds the SEQMODE3 cell, both tempos' headers and the `DEC`
  announcement, so the readouts cannot drift apart again.

### Every grid label and value is centred

- **The eight knob cells centre their text on the cell's own axis**, on both the 128×64 strip and
  the SC01 panel: the caption and the value of a cell now share one centre line instead of starting
  at the cell's left edge, so short (`87`, `9%`) and long (`PROBABILITY`, `Harmonic Minor`)
  readings sit the same way. Multi-line values are centred per line; a run too wide for the cell is
  still wrapped or cut exactly as before.

### SEQMODE4 drops gate/velocity and gives the tempo its decimals

- **`SEQMODE 4` no longer carries `GATE` / `VEL`.** The row is now **SWING · AMT · EXT IN ·
  SRC · -- · NUDGE · BPM · DEC**: the two track knobs stay on `SEQMODE 1/2/3`, and `ENC5` is idle.
- **`ENC6` is the `NUDGE` jog bend** (it was on `ENC7`): the cell reads `<>` at rest and `<<` /
  `>>` while the knob bends the running tempo, which springs back to the stored one when it stops.
  `2 counts = 1 BPM`, clamped to ±12 BPM, heard with `SYNC = INT` only, nothing saved.
- **`ENC7` is the tempo** (moved from `ENC8`): 40–240 BPM clamped, header `Tempo k`, and a page
  that owns the slot keeps it. It is now **half as fast** as it was — **8 counts = 1 BPM**, about
  twelve BPM a turn.
- **`ENC8 = DEC` sets the tempo's decimals** — **00–99 hundredths of a BPM**, **4 counts = 1
  hundredth**, so the clock can sit between two whole values. The fraction **wraps into the whole**
  (up from `99` = next BPM at `00`, down from `00` = previous BPM at `99`), so the pair behaves as
  one continuous tempo dial and stops at the same 40 / 240 limits. `ENC7` prints the whole BPM
  (`120`), `ENC8` the fraction (`87`). The fraction is RAM only, like the tempo itself.
- The DRUM `RATCHET` arm and the POLY `FX` / `TYPE` arms still take `ENC6` / `ENC7` while they are
  engaged, so step editing behaves as before.

### `M1` never turns the edit off

- **A click on the SEQMODE `M1` (`EDIT`) key now lands the step-edit radio on `STEPS`** instead of
  toggling it: from an armed `TIE` / `GLIDE` / `ACCENT` / `PROB` (or the POLY `FX` / `TYPE` / the
  DRUM `RATCHET` target) it hands the pads back to the steps, and from `STEPS` it only re-announces
  `Step Recording`. The off state left the MONO pads inert — recording nothing and editing nothing —
  with the same key as the only way back, so a press could leave the sequencer in "no edit mode".
  Leaving an armed target already landed on `STEPS` for that reason; `M1` now follows the same rule
  on every track type. `F1`–`F4` still arm the attributes, and their own second click lands on
  `STEPS` as before.

### `CC CONFIG` lives on `ENCMODE3` only

- **The `CC CONFIG` page now opens from `PREV` only while `ENC` is held** (`ENCMODE3`) — the page
  whose cells carry the lane parameters and no CC number, so the map is the only thing to read
  there. On `ENCMODE 1/2/4` the dials already print their CC number under the ring, so a `PREV`
  tap there no longer swaps the grid: it keeps the momentary KEYMODE2 chord overlay. The control
  row names the key `CONFIG` where the page exists, and nothing else about the tap changed (a
  second tap closes the page, releasing `ENC` or the NEXT Live overlay closes it too).

### KEYMODE 4's page rows show all eight knobs

- **`ENC5`–`ENC8` have their values back on the M2 `TONALITY` banks and on the `PREV` overlay.** Both
  rows were labelled and their knobs worked, but the value cells were left blank, so `SUB` / `INV` /
  `PAS` / `COL` (the four embellishment amounts) and each bank's last four slots read as dead knobs.
  The bank values follow `F1`–`F4` like the first row; the `PREV` row shows the four percentages.
- **A mirrored slot reads the control it forwards to.** `KEY`, `SCALE`, `FSCALE`, `SURP`,
  `VOICE-LEAD` and `PHRASE` showed the neutral default they never store instead of what the knob has
  been moving (`KEY` now reads the root, `FSCALE` `ON`/`OFF`, `PHRASE` `AABA`) — on both rows of the
  page and in the header announcement.

### The transpose knobs are four times finer

- **Holding a step and turning `TRANS` now moves one semitone per four encoder counts** instead of
  one per count, on both the plain step row (`ENC1`) and the `SKANK` lock row (`ENC8`, which shares
  the same value). A turn now sweeps the whole `-12…+12` range instead of a quarter turn crossing it;
  the leftover counts carry between turns (a newly held step starts clean), and the clamp and the
  `Step N Transpose +k` header are unchanged.
- **The other two `TRANS` knobs move at the same rate**: the per-track `TRANS` on the `PREV` row
  (`ENC2`) and the held-bar `TRANS` on `SEQ 3` (`ENC2`) also take **4 counts = 1 st** now, each with
  its own leftover counts so neither knob spends the other's. Their clamps (`−12…+12`), headers
  (`Transpose +k` / `Bar 3 Transpose +5`) and stored values are unchanged.

### The temporary message moves to the info stripe

- **Announcements no longer take over the header.** A knob turn's `Pattern Length 16` now appears
  on the **right side of the info stripe** (the help row between the knob card and the legend),
  right-aligned on the page name's line in the same 12 px face and cyan. A message too wide for its
  half keeps its head and is cut at its last space, and the one-line page description below keeps
  its full width.
- **The header's step counter is gone.** `TRACK 02 - STEP 08/16` (and `TRACK 02 - SILENT`) no longer
  sits in the header: the lane's playhead and the pads already say which step is running, so the
  right slot is left to the persistent KEY4 progression. `scrStatus()` is removed with it.
- **A knob turn no longer hides the KEY4 progression.** On the SC01 panel the right slot used to
  blank itself for the 2.5 s the announcement ran, so turning any `KEYMODE 4` knob made the
  progression vanish and reappear. The slot now keeps its own copy of the persistent note
  (`scrHeaderNote()`), so the temporary message stays on the info stripe and the progression above
  it keeps reading. The 128×64 strip is unchanged: its one line still gives way to the message.
- **A generate lands in the header, not beside it.** `M3` / `F1` / undo announced the written
  progression (`I V vi IV +8`) on the info stripe while the header kept the walk and proposals of
  the pattern that gesture had just replaced — two progressions on screen, and the one in the header
  was the stale one. The written progression now takes the header's own slot
  (`k4AnnouncePattern()` → `headerSetStick()`), so the header reads the chords that were actually
  stored, and the next knob turn or focus move re-ranks it. Its numerals are appended whole
  (`annAppend()`), so a `sus`/`dim` chord can no longer be cut into a different one, and the `TOOL`
  engines (Xenakis/Operads/Markov) re-anchor the context (`histRebuild()` + `k4Refresh()`) like the
  Viterbi path, instead of leaving the header's ranking on the replaced pattern.

### CC motion record — four automation lanes per channel

- **Every track can record and replay knob motion.** A channel carries **four CC lanes**, one value
  per step, up to 64 steps each, and the playhead sends them with the pattern (pattern length, bar
  loop, speed and swing included). A lane loops on its **own** length, independent of the note
  pattern: automation can run a 4-step cycle inside a 16-step pattern, or a 64-step sweep over four
  bars of it (see below).
  RAM only, like every pattern field; ~5.3 KB for all
  sixteen channels (`Mot.h/cpp`, [ADR 0010](docs/adr/0010-cc-motion-lanes.md)).
- **A `REC` tap on `SEQ 1/2` arms the motion record** for the edit channel: the `REC` pad lights like
  a note pass and the header says `Mot Armed Knobs` (their own note pass arms with it, and the header
  reads `Rec+Mot Armed`). The arm belongs to the **channel**, so a take armed here (or on an `ENC`
  page) keeps recording on `SEQ 3`, whose knobs then borrow the sends - that page keeps `REC` for its
  erase-all.
  Turning a knob while the transport runs then writes that knob's lane at the head step; a knob that
  never moves records nothing. **The take is played on the page you are on**: while the arm is on, its
  eight knobs send their CC on the edit channel instead of running `OCT` / `LEN` / `SPEED` / channel /
  `TRACK` / `TYPE` / `BPM` (which wait, and keep their values); `SEQ 3` also draws the lane bars, and
  `ENC 1/2/4` records the same way when you are there. **`REC` in `ENCMODE` (every variant but the
  `ENC 4` save page) taps the same arm for the encoder channel** — the channel those knobs send and
  capture on — so an encoder-screen take needs no trip to a SEQ page. A turn with the transport parked sends the CC but stores
  nothing and reads `Mot: Play to rec`. DAW CC echoes and the Live automap (CC 64–71) are never
  recorded. **`REC` on `SEQ 3`** still erases the complete pattern — all sixteen tracks, every step
  and every lane — on the **press**, exactly as before the lanes arrived.
- **A motion take is one pass over each lane's own length and ends by itself.** The take starts on the
  step the playhead is on, every lane records its own `LEN` (1–64) and the arm clears when the longest
  lane is done, so the `REC` pad goes dark at the end of the take: a 64-step lane on a 16-step
  pattern records **64** steps, and a 4-step lane on that same pattern records 4 — never a tail on to
  the end of the row. Stopping the transport mid-take starts the take over on the next run; a silent
  (`LEN 0`) track has no steps to run over, so that arm stays on until tapped
- **A take records one value per step, and playback moves at the sequencer's step.** The turn starts
  a lane; from then on every step of that pass stores the knob's position too, so a lane is a
  step-by-step line instead of three turns with a hold across the gaps. Playback also paced itself
  10× too slowly (the step duration was computed with `600000` instead of `60000`, so `SPEED = 1`
  sent once per **ten** steps, ~1.25 s at 120 BPM, and `SMOOTH` ramped 10× long): it now sends one
  value per step at 120 BPM ≈ 125 ms, which is what the ladder says it does.
- **A lane plays on its own cycle, whatever the note pattern does.** `LEN` is no longer capped at the
  track's pattern length: each lane keeps a phase of its own, advanced one entry per step of its
  channel and wrapped at its own `LEN` (1–64), so a 4-step fade repeats inside a 16-step pattern and
  a 64-step sweep runs over four bars of it. Recording, playback and the `BAR` cell read that same
  phase, so a take and its playback always agree, and changing the pattern length never truncates a
  lane.
- **The lane page is `ENC 3` (hold `ENC`)**: `ENC1` lane A–D, `ENC2` length 1–64, `ENC3` smoothing
  on/off, `ENC4` speed (1/64 … 1 updates per step), `ENC5` destination knob (`ENC1`–`ENC8`), `ENC6`
  overdub on/off. Those eight knobs **no longer send CC** there; the sends own `ENC 1/2/4`. A lane
  sends the CC its destination knob sends on its own channel, so F-bank and page-group changes carry
  the automation along.
- **`SMOOTH` is a real ramp now.** It used to sample the interpolation once, right at the step
  boundary, so the CC went out at (almost) the value it was leaving and the motion only got
  shallower instead of smoother. A smoothed lane now **emits the ramp as it travels** — about eight
  sends per lane update, never faster than 4 ms — from the value on the wire to the step's own value,
  so a step change is a slope and the full depth arrives by the end of the step. With `SPEED` slower
  than one update per step the ramp stretches over the whole update interval.
- **`ENC 7` on the lane page erases the selected lane, and its counter-clockwise turn undoes it.** The
  cell reads `EMPTY` when the lane holds nothing and `ERASE` when it does; a **clockwise** turn empties
  the lane's values (`Lane Erased`; destination, length, speed and smoothing stay set) and a
  **counter-clockwise** turn puts back that lane's last erase (`Lane Undone`, or `Nothing To Undo`)
  — each lane keeps its own snapshot, so erasing another lane never costs it.
  The old hold-`M3` + turn delete is gone, so `M3` is the page group there again. While `SEQ` is held
  each of the eight cells draws its knob's lane as a bar along the cell's bottom on the SC01 panel.
- **Lanes follow the pattern**: erase clears them, `PREV`-held rotate turns the lane rows with the
  steps, `D#` doubling copies them, and `F#`/`A#` copy/paste carries destination, length, speed and
  values with the step content. The lane erase keeps **one undo per lane** (`ENC 7` counter-clockwise)
  and a fresh punch-in take is the other recovery.

### SEQMODE 4: ENC7 is a NUDGE (CDJ-style jog bend)

- **`ENC7` on `SEQMODE 4` bends the running tempo instead of editing the track's accent
  velocity.** Turning it pushes the clock up (`>>`) or down (`<<`) while the knob moves and the
  tempo springs back to its stored value when the knob stops, like nudging a jog wheel; the cell
  reads `<>` at rest, and nothing is saved — `ENC8 = BPM` remains the tempo itself. **2 counts =
  1 BPM**, clamped to **±12 BPM** around the stored tempo, held ~120 ms after the last count and
  then glided back in ~150 ms. Heard with `SYNC = INT` only; dropped on transport stop. The accent
  velocity keeps `ENC7` on variants 1/2, and a page that owns the slot (ARP INSERT, BASS TIE, LEAD
  DENSITY, SKANK TES%) or a POLY step-edit FX/TYPE arm still wins it.

### SEQMODE 4 carries the tempo (ENC8 = BPM)

- **`ENC8` on the `SEQMODE 4` timing screen is the tempo**, 40–240 BPM, clamped, exactly like
  `SEQMODE 3`: the label reads `BPM`, the value row prints the BPM, and a turn announces `Tempo`.
  The slot used to be the edit track's `PROB`; variants 1/2 keep that, and a page that owns
  `ENC8` (`ARP` / `DRIFT` / `SKANK`) keeps its own knob while it is open.
- **The `SEQMODE 4` tempo knob is a quarter as fast as `SEQMODE 3`'s**: 4 counts = 1 BPM, so the
  detentless panel knobs (96 counts a turn) cross the range in about eight turns instead of two,
  with the leftover counts carried in a residual so a slow nudge still lands.

### DRIFT page: the voicing banks and the four live knobs actually move

- **`ENC1` on `F2 VOICE` / `F3 FIT` changes `SHAPE` / `SPAN`, not the octave.** The ordinary
  `ENC1` octave handler ran before the page's own branch and its guard list did not mention the
  `DRIFT` page, so the first knob of every bank was taken by the octave shift while the label read
  `SHAPE`. The page now owns `ENC1..4`, and the octave lives where its label says it does — on
  `F1 BASE`, inside the page.
- **`ENC5` / `ENC6` / `ENC8` are live again while the page is open** (`GATE` / `VEL` / `PROB` of the
  track, `ENC7` stays `ACC`). Opening the page drops the `M1` edit radio, which is what those three
  were gated on, so a turn moved nothing and the row printed the raw encoder position — small
  unrelated numbers instead of `48%` / `100` / `100%`. They now have their own path, like the `ARP`
  page, and print their real values.
- **The page keeps its row on the `SEQMODE 4` timing screen too**: the swing style (`ENC1`) and the
  input row (`ENC3`/`ENC4`) no longer take the knobs out from under an open `DRIFT` page.

### DRIFT page: the labels match the knobs, and OCT moves the answer

- **`ENC1` on the `F1 BASE` bank reads `OCT`, not `GENRE`.** The knob was always the SEQ octave
  shift — handled by the page itself now, so the other banks can take the slot — but the label said `GENRE` and the
  value row stayed on the genre name, so the one knob that moved the register was the one the
  page mislabelled. The value row now prints the track's octave shift, and the page's `GENRE`
  branch is gone with it.
- **The octave knob actually moves the derived progression.** `k4VoicedChordIn` voiced the answer
  at the `KEYMODE` octave only; `stepChordWrite` stores notes pre-compensated by `-12 × shift`
  and playback adds the shift back, so the two terms cancelled and a DRIFT track stayed in its
  `3`–`4` octave whatever `OCT` said. The register now includes the track's own octave shift, so
  the written chords and the sound follow the knob; step recording (`driftStepChord`) subtracts
  the same shift so a recorded step matches a baked one.
- **The control row names the DRIFT track's keys**: `M1 = EDIT` (a tap toggles the edit master on
  any non-DRUM SEQ track, not just MONO), `M2 = DRIFT` (the page's own button) and `M3 = GEN`
  (derive + write, hold = undo) — instead of the generic `M1` / `M2` / `M3`.

### SC01 panel: the lane names all three channels at once

- **Every lane square shows its own pad number, 1–16.** It used to repeat the number of the channel
  the current mode was on in all sixteen squares, which said nothing about which square was which.
- **All three channel marks apply in every mode at the same time**: the encoder bank's channel is
  edged in cyan, the sequence's edit channel fills its square, the keyboard's channel has its number
  underlined. KEYMODE3 binds the encoder and the keyboard to the sequence's channel, so the locked
  square carries all three marks on the same pad. The outline is drawn in the page's black where the
  square is already lit — a cyan edge on a cyan fill would show nothing.
- **The lane follows all three channels, not only the sequencer's.** `scrStepLane()` reads
  `seqEditChannel()`, `encChannel()` and `keyChannel()` itself, so an encoder or a keyboard channel
  move repaints the band; its `chan` argument (and `panelStripChannel()` with it) is gone, since no
  single channel decides the picture any more.
- **A step that carries notes keeps a mark of its own.** The accent edge it used to have now belongs
  to the encoder channel, so a used step's number is drawn white instead of grey. The playhead bar
  is unchanged, at the bottom of its square, clear of the new underline.

### SC01 panel: black lane pads, and a strip that breathes

- **The step lane's squares are the page's black.** An empty square was `#080808` and a step that
  carried notes `#212121`, which drew the strip above the header as a grey band on the black page.
  Both fills are `#000000` now, so the row is sixteen pads on the page itself; a step with notes
  is told apart by its cyan edge, and the lit channel square (solid cyan) and the playhead are
  unchanged.
- **The lane keeps 3 px of air above and below its chips** instead of 2: the band is 28 px around
  the same 22 px squares (37–64), and every band under it moved down two pixels — the knob card
  66–195, the help row 197–234, the legend 236–313, with 6 px of black left under it.

### SC01 panel: a tighter lane, a larger status line, and no cut labels

- **The step lane is a strip again.** Each of the sixteen chips is 25 × 22 instead of 25 × 26, so
  the band is 37–62 and the knob card starts at 64; the number still sits inside its chip. The
  row reads as a strip along the top of the page instead of a second key row above the card.
- **The header's right slot is set in the 12 px face**, not the 10 px one: the temporary message
  and `TRACK 02 - STEP 08/16` were the smallest type on the panel and were hard to read from
  where the panel actually sits. The slot starts a pixel higher so it stays centred against the
  16 px page name beside it.
- **A turning encoder no longer cuts its label.** Repainting one dial clears the 29 px box around
  it, which has to reach the pointer's lowest point — in the top rows of the CC caption's ink.
  The caption is now drawn back after the dial, so `CC17` stays whole while the knob moves
  instead of losing its top half.

### SC01 panel: the pre-redesign palette is back

- **White values on black, the palette the panel used before the mockup restyle.** The layout is
  unchanged; only the colour roles move. Cell values, bars, the header's page name and the help
  row's name are white `#FFFFFF`, the page and the knob grid are black `#000000`, cards and chips
  are the old dark grey `#1C1C1C`, captions are a light grey `#C6C6C6`, the lane's dim numbers
  the old `#8C8C8C`, hairlines `#292929` and chip edges `#4A4A4A`. Cyan `#00FFFF` is back to
  meaning *live* only: the accented chip, the lit lane square, the playhead, the dial pointer,
  the curves and the transient message. The redesign had made cyan the value colour as well,
  which flattened the hierarchy and read harder at 16 px.
- **An unlit lane square is almost black.** The step lane's squares were drawn in the chip grey
  `#3C3C3C`, which made the row brighter than the page above it and competed with the one lit
  square. An empty square is `#080808` now and one that carries notes `#212121` — still a shade
  off the page, still edged in cyan, but the row reads as sixteen empty pads and the mode's
  channel is again the only thing that draws the eye.
- **The help row is black too.** Its card was the same dark grey as the knob card, which made the
  information strip a third grey band between two black ones. It is filled in the page's black
  with only its hairline edge kept, so the pictogram, the page's name and its one-line
  explanation now sit directly on the page.
- **The legend's chips are black as well**, so the bottom band matches the strip above it: an
  unarmed chip is the page's black inside its `#4A4A4A` outline, an armed one stays solid cyan.
  The `#1C1C1C` fill now survives only on the level bars (the dial track, the bar cell and the
  envelope readouts), where it is a track rather than a button.

### SC01 panel: the strip names the channel, and the numbers moved inside

- **The step lane is sixteen numbered squares**, 25 × 26 with each pad's number drawn inside it
  instead of under a 13 px bar — so the numbers sit where the hand already is and the band is the
  squares plus 2 px of air above and below.
- **The square of the channel the mode is on is lit**: `SEQMODE` lights the edited track's square,
  `KEYMODE` the keyboard's channel, `ENCMODE` the encoder bank's CC channel (`panelStripChannel()`
  in `Display.cpp`). Editing channel 1 lights the first square, controlling the keyboard on
  channel 8 lights the eighth, whatever the pattern length — a silent track still shows which
  channel its mode is on. `scrStepLane()` takes that channel in place of the old window's first
  step; a square that carries notes is filled in grey, and the playhead is a bar inside its
  own square.

### SC01 panel: black grid, and a channel switch repaints the track

- **The knob grid is black.** The big card's ground and every cell fill are `#000000` rather than
  the card's `#0B1D28`, so the grid reads as a black working area with steel hairlines in it. The
  page and the help card keep the palette; the card's rounded corners are filled once per full
  repaint (`scrUpdate`'s `mainDirty` branch), which the cell repaints never reached before.
- **Changing the edited channel now repaints the whole page.** `Display.cpp` tracks the channel
  once per loop (`channelFollow()`) and, when it moves, clears the model and refills it for the
  new track. Before, only the paths that refreshed by hand did anything - and even then the
  per-cell string comparison could see no change (two tracks of the same type on the same knob
  values) and leave the old track's grid up. Every way the focus moves is covered now: the
  channel pads, the KEYMODE3 channel link, an undo or a paste that lands on another track, and a
  restored session.

### SC01 panel: the mockup redesign

- **The panel is drawn in the reference mockup's language**: a navy page, the knob grid as one
  rounded card with hairline dividers, chips in steel blue, cyan for anything live and a pale
  blue-grey for text that is only read. Nothing about the content moved — the same eight cells,
  nine legend slots and header text — it is the drawing layer that changed.
- **Captions are 10 px over 16 px values** (was 12 px for both). That hierarchy is what gives the
  screen its look: `OCTAVE` small over `0` big, `PROBABILITY` small over `100%` big. The three
  faces were already embedded, so nothing new is stored.
- **A step lane under the header** (37..66) shows the edited track's own pads: one chip per step of
  the edit window, lit for a step that carries notes, the playhead in cyan, the step numbers under
  them. It is the pads' picture, read from the same functions (`seqStepViewBase`, `seqStepUsed`,
  `seqStepPlayPad`), and a step repaints two chips rather than the row. New panel-only call:
  `scrStepLane()` (a no-op on the 128x64 strip, where the pads already are the picture).
- **The header's right slot is a 10 px status slot**: `TRACK 02 - STEP 08/16` (or `- SILENT`),
  with the temporary message taking the slot while it is up — so the announcement no longer needs
  a line of its own and the name is never disturbed. `scrStatus()` feeds it from `Display.cpp`,
  which rebuilds it only when the track, length, window or playhead changes.
- **A help row** (199..236): a pictogram, the page's name and one line saying what the page is for —
  `GENERATOR` / `Writes a pattern into this track`, `PROBABILITY` / `Chance the step plays`,
  `TIE` / `Holds the step into the next one`. The line is looked up from the header's own label in
  a table in `ScreenPanel.cpp`, so it follows whatever page the screen is on; a page the table does
  not know gets its name only.
- **The legend is 3 + 3 + 4** — the mockup's split: 150 px chips nine apart in the first two rows,
  111 px eight apart in the last — and an empty slot keeps its column standing as an outline
  instead of pulling the row left.
- **The mode row is gone**: the family is named in the header (as it always was on the 128x64
  strip) and the three mode pads switch it, so its 32 px went to the lane, the help row and the
  taller chips. `scrModeRow()` is still called — the help row falls back on the family when the
  header shows a page name instead.

### SC01 panel: the temporary message has a line of its own

- **The header is two lines**: the 16 px label / status line on top, and the temporary
  announcement (2.5 s) under it on **a line of its own in the 10 px Nasalization cut**
  (`kFontNasa10`, already embedded), starting at the panel's left edge instead of a right-aligned
  tail that shrank to the grid size or squeezed the label when it was long. The band is 58 px
  and the accent rule sits at its bottom.
- **The knob rows paid for it**: a cell is 67 px instead of 75 (caption 10..22, value 29..41,
  its wrapped second line 42..54 - still a dozen pixels of air at the bottom), and the on-screen
  buttons are 24 px instead of 26 on 32 px mode and legend rows. Dial rings are 48 px across
  (was 52) with the caption still in the notch, and the ENVELOPE / LFO row moved up with the
  cell (curve 7..38, bars 43..48, readouts 51..63). The ENCMODE4 row preview follows the new
  cell height.

### SC01 panel: the grid face is 12 px

- **The mode row, every cell caption and value and every legend button are drawn two pixels
  taller**: the grid face moved from the 10 px Nasalization cut to the 12 px one
  (`kFontNasa12`, embedded from `fonts/nasa12.bin`), and the cell's lines moved up with the
  shorter line height (13 px - caption at 10..22, value at 29..41, its wrapped second line at
  42..54).
- **12 px is the largest cut the fixed furniture takes**, measured on the face: the widest
  caption (`INPUT CHANNEL`) is 104 px inside the 108 px text box, the widest legend
  (`PROBABILITY`) 83 px in the 104 px button, and the mode labels fit with room
  (`SEQUENCER` is 79 px).
  A 14 px cut would put `INPUT CHANNEL` at 122 px, so captions would lose their tails. The
  16 px header band is untouched. `ScreenPanel.cpp`'s type comments now carry the measured
  numbers instead of the old 8 px-per-character estimate, and the ENCMODE4 row preview draws
  its captions at 12 px to match the panel.

### `DRIFT`: a second progression from an existing one

- **New `POLY` track type `DRIFT`** (type value 6, after `SKANK`): it reads the `FOLLOW` feeder's
  **stored chords** as a progression, cuts them into blocks (one chord plus how many steps it lasts),
  fits the blocks onto its own pattern length and writes a related progression into its own steps.
  `M3` derives and writes (one undo snapshot, the track's `FILL`/`ALGO` rolls the rhythm), `M3` hold
  undoes. Editing the feeder's notes or length re-derives only the steps the track already uses;
  the feeder's speed never matters, because the map counts steps, not time.
- **Three answers** (`M2` → `F1 BASE`, `ENC3 = HOW`): `REPLY` is the default — a fresh DRIFT track
  derives a *second* progression instead of copying the feeder, replacing each block's chord with a
  related one drawn from the genre grammar while `ANCHOR` keeps the original. `SAME` stays as the
  mapping check (it repeats the feeder chord through a block, so it is a copy by design) and `WALK`
  lands on it then leads into the next one (the dominant on the last step of a block with room).
  `F3 FIT` sets `SPAN` (`AUTO` keeps the feeder's rhythm of chord changes, 1–8 forces a fixed block
  length) and `READ` (`CHRD` reads the whole chord, `ROOT` takes the lowest note as the root).
  `F2 VOICE` carries this engine's own `SHAPE` / `SIZE` / `VOICE` / `INV`.
- **`RHYTHM` decides how a block fills its steps** (`M2` → `F3 FIT`, `ENC3`): `BLOCK` puts the chord
  on a block's first step only and leaves the rest empty, so one block is one chord with air after
  it — `POLY` holds a chord only for its gate and cannot sustain across steps, so this is what makes
  the derived progression read as harmony instead of a pile of repeated stabs. `FILL` keeps the old
  behaviour (the track's `FILL`/`ALGO` roll, the HARM bake's rhythm) and `STAB` puts a chord on every
  step. `FILL` and `ALGO` only matter under `FILL`. Changing `RHYTHM` re-lays the pattern at once and
  takes the undo snapshot (the other page knobs keep re-deriving in place), so `M3` hold restores the
  previous rhythm.
- **`F4 = APPLY` fits chords to a rhythm you already wrote** (`M2` → DRIFT page): the pass a feeder
  edit runs, on demand — every step the track already uses gets the chord the engine places there,
  while its activation and rhythm stay exactly as they are (no `FILL` roll, no step switched on or
  off, a `BLOCK` track keeps its block interiors). It keeps the current `REPLY` answer and takes the
  undo snapshot, so `M3` hold restores the previous chords; the header reports `Fitted N Steps`.
- **A feeder loop shorter than its progression no longer flattens the answer**: when the read finds
  only one block (a one-step loop, or a pattern length left below the chords the track stores),
  `DRIFT` reads on to the furthest stored chord and answers that whole phrase instead of stretching
  the first chord across the pattern. The `M3` header now prints `Drift N Blk M St` — blocks read,
  then steps written — so a feeder that really does offer one chord is visible at a glance.
- **Fixes from the first hardware pass**: the feeder's **trailing loop silence no longer lengthens
  the last block** — a four-chord phrase sitting in the first four steps of a sixteen-step feeder
  loop used to read as spans `1/1/1/13`, which the fit evens out at four steps but not at sixteen,
  so the answer stopped following the progression and sat on one chord; **a short feeder loop now
  answers the whole stored phrase** (the fallback scans to the *furthest* stored chord, not just the
  first one past the loop, which answered only the first two chords); **`HOW` boots as `REPLY`** as
  documented (it was booting `WALK`); **changing the DRIFT track's own length re-lays the answer**
  onto the new length instead of leaving chords fitted to the old one (the fit is a function of that
  length); and **`M2`'s DRIFT page now paints `F1`–`F4`** in the page hue (they kept the generic dark
  blue, so pressing `M2` on a DRIFT track changed nothing on the F row).
- **`RATE` makes the answer drift instead of being one snapshot** (`M2` → `F3 FIT`, `ENC4`, 0–100 %,
  boot 50 %): the source's playhead wrapping — one feeder cycle, the harmonic unit the block map
  already counts — rolls the rate, and on a hit **one block** advances, so the progression morphs a
  block at a time rather than re-drawing at once. A block's advance walks out and back (ring 1 near
  relations, ring 2 neighbours and chromatic side, ring 3 home), so the harmony drifts away from the
  feeder and returns. `RATE 0` is the old static behaviour. The advance is a stored write on the
  automatic path (steps in use only, no `FILL` re-roll, unchanged steps skipped), so chains read it,
  the pads show it, and it never takes the undo slot — `M3` hold still restores the pattern from
  before the last explicit gesture. Only `REPLY` has an answer to move, so `RATE` is inert under
  `SAME` / `WALK`.
- Chains work because the result is stored: `A → DRIFT B → DRIFT C`. `FOLLOW` off makes a DRIFT
  track read its own chords instead. The page settings and the written steps are RAM only, like the
  other generators; an older build reading type 6 shows the track as `STEP`.

### `SEQ` / `DRUM`: picking another voice lands back on step edit

- **A drum-voice pick returns the pads to step edit**: with an attribute target armed (say
  `PROB`, lines on the snare), choosing another part — the `M1` part-select overlay or a keyboard
  pad — now comes back on the **`STEPS`** target with the edit radio still on, so the next step tap
  places the new voice instead of editing the previous voice's attribute. Picking the voice you are
  already on changes nothing. The reset lives in `stepEditVoiceLand()` (`Events.cpp`) and is called
  from `drumPartSet()`, the single funnel every voice pick goes through, so it only ever fires in
  SEQMODE on a DRUM track.

### `HARM`: the chords follow their own track's octave

- **Turning the keyboard octave on one track no longer transposes every `HARM` track**: the
  harmonizer built its chords in whichever octave the keyboard happened to be on, so a turn on any
  track moved every HARM track's chords — baked, auto re-baked and live-followed alike. The register
  is now the **HARM track's own channel octave** (its per-track KEYMODE octave, default 3) plus the
  **feeder sequence's playback octave shift** (ENC1 on the bass/arp track), so shifting the bassline
  up carries the harmony with it while an octave turned on an unrelated track leaves the HARM track
  alone. One new reader, `keyOctaveOf(ch)` in `Keyboard.cpp`, exposes a track's octave without the
  keyboard sitting on it.

### `ENVELOPE` / `LFO` filter: framed in its own rectangle

- **The filter graph now sits in a rectangle the size of the `ENC1` cell**: the curve is inset four
  pixels inside a 116 x 71 frame that fills the container, instead of floating in the row's upper
  half, so it reads as its own little instrument panel. The plot is taller as a result (69 rows
  against 48), so the passband, the peak and the fall all gain resolution; the curve may reach the
  frame's top and right sides, so only the left keeps its air. The dB window is now symmetric
  (+32 / -32 dB) instead of +24 / -32, which puts the passband — the flat run the curve starts
  with on the left — on the frame's **middle row**; it used to sit four rows above centre.
  The resonance's height and the curve's right-hand end are the two points below.
- **The curve is the module's own LP24 response, drawn tight**: a 4-pole Butterworth
  (`|H|^2 = 1 + u^8`) on the log-frequency axis — flat at 0 dB up to the corner, exactly −3 dB (0.707) at
  it — with the slope fixed at 24 dB/oct, because the slope belongs to the filter and not to the knob.
  At this width the fall is fifteen of the curve's 111 columns: a tight knee and a wall-like drop that is
  still a curve, never a corner or a vertical line. Earlier revisions varied the order with the cutoff
  (1, 2, 4, 8, 16 poles) chasing the look, which made the shape either a hill or a cut; the knee's radius
  is what reads as "curvy", and 24 dB/oct is where that radius and the steepness both land. With the
  resonance at 0 there is no bump at all.
- **A maxed resonance touches the top side of the frame**: the bell is a stated 32.5 dB of amplitude over a
  response that is already a decibel or two down at the corner, i.e. the 31.9 dB that puts the spike's tip
  one pixel under the frame's top line, with no clipping in the 128 x 128 cutoff/resonance sweep. It was a
  14.5 dB bump before. The curve uses the frame's whole interior (rows 3–71, still symmetric about the
  passband's row 37), so the tip has the top line to reach.
- **The fall ends on the bottom row, and the floor is not drawn on**: the line closes where the response
  leaves the dB window and stops there, instead of running along the bottom to the frame edge, where it
  read as part of the border. The cutoff's top value puts the corner at 2.6 of the three decades — the far
  right — so a wide-open filter is a horizontal line across the frame whose knee and fall land in the
  bottom-right corner.

### `LFO` row: readouts flush right, and the filter peak keeps its headroom

- **The `LFO` row's four readouts are right-aligned**: the last value ends 4 px from the panel's
  right edge and `DEPTH` / `RATE` / `SHAPE` / `SYNC` run left from there, instead of starting under
  `ENC2` and sliding about whenever a value changed width. Each pair is still `label: value` on one
  line.
- **The filter curve sits a little lower, so a maxed resonance is a spike and not a flat top**: the
  band's headroom above the passband is 24 dB instead of 16, and the peak is a stated 20 dB
  (`FLT_DB_PEAK`) instead of a multiple of the headroom. At resonance 127 the peak now lands about
  seven of the band's 48 rows below the top on the panel (and clear of the top row on the OLED)
  rather than one row under it, where it read as truncated; the passband moved down with it, from
  row 17 to row 22.

### `ENVELOPE` / `LFO` row: the filter curve actually falls

- **The filter is drawn in dB, so the roll-off is a fall instead of a flat line at the end**: an
  amplitude plot of a low-pass cannot look right on this half — the tail plunges and then
  approaches zero asymptotically, which drew as a short horizontal run along the bottom of the
  band. The curve is now a passband at 0 dB above the middle of the band, a resonance peak using
  the headroom above it, and a fall below it; the passband itself leaves the band 32 dB down,
  so the curve **ends on the bottom row** where the response runs out rather than trailing along
  it. The cutoff's corner was also pulled in (`0.18 .. 1.78` of the three decades) so the fall has
  the same readable width at every cutoff instead of becoming a wall at the top of the dial and
  ending a quarter of the way across at the bottom. Same maths on the OLED strip and in
  `tools/env_row_preview.html`.
- **…and the passband no longer meets the fall at an angle**: the roll-off was `max(0, f - corner)`,
  which is flat right up to the corner and then straight — a drawn angle, not a curve. It is now
  easiest in with a soft knee (`FLT_DB_KNEE`, 0.16 decades), so the passband bends progressively
  into the fall and reaches the full slope only past the corner: no step between two columns is
  more than 3 of the band's 48 rows, and the peak is stated in dB so it keeps its height whatever
  the headroom is set to.

### `FLAVOR` per track type — and it finally survives a reboot

- **The row flavor is now kept per TRACK TYPE as well as per F bank**: DRUM, MONO and POLY
  each remember their own four flavors (twelve values), and the set that applies is the **edit
  channel's TRACK** — the same track whose CCs the row shows. A drum page can draw `LEVEL`
  bars while the poly page on the same channel keeps its `ENVELOPE`, and turning `TRACK`
  brings that type's own choices back instead of overwriting them. The `F1–F4` legend labels
  follow the edit track too.
- **The flavors were being overwritten by the brightness setting**: both the FLAVOR block and
  the device-settings record (LED % / screen %) lived at EEPROM address **2184**, so the first
  LED or screen brightness change replaced the flavor magic and every boot fell back to
  `DIALS`. The setting moved to **2200**, the flavor block is now 14 bytes at **2184..2197**
  (`magic 0xD0 | 3 × 4 flavors | checksum`, with a new magic because the old 6-byte layout has
  a different length), and `CFG_EE_BYTES` grew to 2208 to cover both.
- **`ENCMODE4 + REC` now saves the flavors with the CC values**, instead of CCs only — the
  REC is the one save gesture on that page, so it stores everything the page owns. The
  release-time write stays, `encFlavorHold(false, …)` also flushes when a mode change drops the
  menu, and `loop()` calls `encFlavorFlush()` so a pending edit is committed as soon as no F pad
  is held (still one write per edit, never mid-turn).

### `ENVELOPE` row: a readable resonance peak and a real envelope knee

- **The filter curve now has a visible resonance peak and a rounded corner**: the passband was a
  flat line that met a brick wall at a right angle, with the bump buried in the wall. The shelf
  now sits at half the band with the top half left as headroom, the resonance lifts a broad hump
  out of it at the corner (a wider shoulder below the corner than above it), and the 24 dB/oct
  drop is a quartic knee instead of `1/sqrt(1 + x^48)` — it still reaches the floor a third of a
  decade past the corner, but the bend is a curve, not a corner.
- **`ATTACK` at 0 is now an instant jump**: the attack segment had a 5 % floor, so even a zero
  attack drew a 12 px ramp and the stage always kept an angle. It is one pixel now — the note
  starts at full level — and the knob stretches it from there. The rest of the shape is
  unchanged: straight rise to the peak, bending decay to the sustain level, flat hold, bending
  release back to zero, with the axes as they were (time left to right, level bottom to top).

### The F-bank `FLAVOR`s survive a power cycle

- **Each bank's row flavor (DIALS / BARS / ENVELOPE / LFO) is now remembered at boot**: it was
  RAM-only by design, so a reboot always drew dials and every bank had to be set again. The four
  bytes live in their own EEPROM block after the CC values — `magic | 4 flavors | checksum` at
  **2184..2189** — and are written **when the F pad being edited is released**, not on every
  detent: one NVS commit per edit instead of one per click, and no knob turn ever waits on the
  store. `encFlavorLoad()` runs at boot next to `encCcLoad()`, before the first draw. A blank or
  corrupt block (a board that never stored one, or an older firmware) leaves the dials exactly
  as before, and the block is separate from the CC block so neither can invalidate the other's
  checksum.

### `PLAY` works in KEYMODE and ENCMODE

- **The transport's `PLAY` button now starts and stops the sequence in `KEYMODE` (all four
  variants) and in `ENCMODE` 1/2/4**, not only in SEQMODE and KEYMODE4: the sequencer keeps
  playing across a mode change, so the button that started it has to travel with you instead of
  going dead on the page you switched to. Same Start / Stop-while-INT behavior as SEQMODE.
  **ENCMODE3** keeps its documented exception — there `PLAY` toggles the clock source
  (`INT` / `EXT`) and never touches the transport.

### Panel knobs: the list knobs step at the shared rate

- **Every list / enum knob now steps through `encStep()`, not a hard-wired 4 counts**: on this
  panel the knobs are **detentless AS5600s driven at 96 counts a turn**, so the old `4 counts =
  1 value` blocks meant **24 values per revolution**. SEQMODE3 `SPEED` / `TRACK` / `TYPE`,
  SEQMODE4 `EXT INPUT` / `SOURCE`, the ARP page's `SPAN` / `MODE` / `INST` / `ORDER` / `STEP` /
  `PIVOT` (and every other non-% ARP slot), the BASS `TONES` / `RANGE` / `LOW` / `ALGO` and the
  LEAD `CONTOUR` / `GD` knobs, `FOLLOW`, the three live-record knobs, `PAD`, `MAP`, swing style,
  `INPUT` and the per-step `TYPE` / `RATCHET` arms now move **one value per 12 counts (8 a
  turn)** on the panel and keep one value per detent on the Teensy's quadrature knobs. The BASS
  options were the worst of them: they ran through `encDrain` (1 count = 1 unit), so a four-value
  list passed 24 times in one turn.
- **Wide stepped ranges keep their old rate on purpose**: `PAT LEN` (0–64), `VELOCITY` and
  `ACCENT VEL` (1–127), the generator's per-step `OCT` / `BRW` / `PROB` and the `SHIFT` rotation
  stay at 4 counts per value — 8 a turn would make a 127-value sweep 16 turns of the knob.

### `FLAVOR` row: slower knob, taller filter, tight readouts

- **The `FLAVOR` knob now steps at the shared list-knob rate**: the hold-F knob advanced one
  state for every raw encoder edge, so a flick walked DIALS → BARS → ENVELOPE → LFO in one
  movement. It goes through **`encStep()`** now — the helper GENRE / SCALE / PHRASE use — which
  is one detent (4 counts) on the Teensy's quadrature knobs but a wider **12 counts** on this
  panel's detentless AS5600 knobs: 8 states a turn instead of 24, i.e. a real quarter turn per
  flavor, was a rate this list was never tuned against. The residue is kept per F bank, so
  changing pads cannot spend a turn in progress. Still no wrap at either end.
- **The filter is drawn in the `ENC1` column only, and taller**: it used to span a cell and a
  half at the ADSR's 36 px; the width it gave up went back as height (48 px), so the LPF24
  shelf, resonant bump and wall read as a real curve instead of a flat strip. Same maths, and
  the right half (ADSR or LFO) is untouched.
- **The `F1–F4` buttons now name their bank's flavor**: the control legend read a bare
  `F1 F2 F3 F4`, so which bank drew what was only visible by arming it. Each button now
  carries that bank's row flavor — **`DIAL` / `LEVEL` / `ENV` / `LFO`** (the spelled-out
  `ENVELOPE` / `BARS` would not fit the OLED's 25 px slot) — on ENCMODE 1/2/4, with the armed
  one still filled. The NEXT Live overlay (where the pads are clip actions) and ENCMODE3's
  channel picker keep the plain `F1..F4`.
- **The LFO readouts are `label: value` on one line** (`DEPTH: 75%`, `RATE: 1.2HZ`,
  `SHAPE: RANDOM`, `SYNC: BEAT`): the value used to be right-aligned at the end of a 90 px
  slot, which read as four loose numbers. The pairs are measured and laid out from the `ENC2`
  column, leaning left over the free space beside the filter if they need it. The 128 px OLED
  keeps them stacked, but the value now sits left-aligned directly under its caption.

### `FSCALE` on KEYMODE's ENC4

- **KEY 1's ENC4 now dials `FSCALE` (force-to-scale)**: the slot idled at `--`, but the
  switch it controls was never KEY 2-only — with it **ON** the sequencer snaps every stored
  step into the current scale **as it plays it** (the stored notes stay raw), so turning
  `ENC2` (scale) there recolors recorded progressions live; **OFF** plays a recording
  exactly as stored. It is the *same* global state as KEY 2's `ENC4` and KEY 4's `PREV` row
  / TONALITY bank 1 (`chordFScale()`), so the knob that was turned last decides, and the
  value line reads `ON` / `OFF` like the other two.
- **Nothing else moved**: KEY 3 keeps `ENC4` = `KBOARD` (its channel-link switch) and
  KEY 4's main row keeps `ENC4` = `MOTION` (`FSCALE` stays on its `PREV` row). No LED pass
  on the turn — FScale changes what sounds, never which pads are lit — and no settings
  format change (the switch is RAM-only, as it always was).
- Docs follow the labels: cheat sheet, bindings reference, keyboard-modes page and the
  status table.

### `GATE` / `VEL` on every track type

- **`GATE` (ENC5) and `VEL` (ENC6) now shape DRUM and POLY playback too, not only MONO**: the
  row has always *labelled* those two slots `GATE` / `VEL` on every track, and with the
  **step-edit radio armed** the knobs now turn on a DRUM or POLY track as well — they edit the
  **edit channel's** own values and the track **hears** them: notes leave at the track's `VEL`
  and release at the `GATE` % of the step, exactly the shaping MONO always had (accented hits
  still use the accent velocity).
- **Compatibility — DRUM/POLY note velocity changed**: those tracks were sent at a hard-wired
  `KEY_VEL` **100** and now use the track's `VEL`, which **boots at 90** (the value MONO has
  always used). `VEL` has been saved per channel in the SEQ block all along — it simply was
  not read on playback — so a channel you once dialled as MONO keeps the value you set and an
  untouched one now plays at **90**. `GATE` boots at **100 = hold to the step boundary**, so
  gate length is unchanged until you turn it. A side benefit: the accent velocity (boot
  **101**) now sits clearly above the default instead of one count above it.
- The knobs keep the **radio gating** (they only turn with the M1 edit radio on) and still
  **yield the slot to whatever owns it**: the DRUM `RATCHET` target keeps `ENC6` for its armed
  count, POLY's `EMB` target keeps `ENC5` / `ENC6` as `SUB` / `INV`, and an open M2 page keeps
  its own bindings. A **ratcheted, strummed or COMP-stabbed** step keeps its own release
  timing — those queues own the voice, so the gate timer stays unarmed on them (firing would
  cut the repeats short, the same reason MONO's TIE/GLIDE steps skip it).

### The BASS page drops the GNR8 name

- **The MONO/BASS M2 page is now called `BASS` everywhere**: the control legend reads `BASS`
  (it said `GNR8`), and the docs and comments use the name too (`docs/generators/gnr8.md` is
  now `bass.md`). GNR8 was the shorthand from when this was the *only* generator — with LEAD,
  HARM, SKANK, ARP and the drum styles around it no longer meant anything, while the track
  type has said BASS all along. No behavior change: the header still reads `GENERATOR`, M3
  still generates/undoes, and saved settings are untouched (`SEQ_EE_LEN_GNR8` keeps the
  historical constant name).

### ENCMODE: `PREV` opens a CC CONFIG page

- **A `PREV` click in ENCMODE now opens a `CC CONFIG` page**: the eight knobs listed as
  `ENC1 CC17` … `ENC8 CC4` — the numbers the dials can only fit as a 4×6 caption in the
  ring's bottom notch. The page reads the live `encCcNum()`, so `F1–F4` and the `M3` page
  group move what it prints, and the header names the encoder channel it sends on. It is
  informational: every knob keeps sending while it is up. A second click returns to the
  dials, and the page closes with the family like every other page; `PREV`'s control label
  reads `CONFIG` while the family is up.
- **The map behind those numbers is now a file you can edit**: `CcConfig.h` holds the four
  fixed CCs and the 4×4 block per page group, and `encCcNum()` only looks numbers up there —
  a remap therefore moves the MIDI send, the dial captions and the `CC CONFIG` page at once,
  with no other code touched. Entries are clamped to **CC 1–36**, the range the
  per-CC-per-channel value store (RAM + the 579-byte EEPROM block) can hold.

### ENCMODE4: a `FLAVOR` for each F bank's second row

- **The `ENC5–8` row can now be drawn four ways in ENCMODE4** — `DIALS` (as everywhere),
  `BARS` (a level bar per CC, which reads better for a volume or expression number) and
  `ENVELOPE`, which splits the row with a blank band down the middle: the left half (under
  `ENC1`/`ENC2`) draws a **24 dB/oct low-pass** — a shelf at about half the band's height, a
  resonant bump at the corner (cutoff moves it, resonance lifts it), then the steep drop — with
  no readout under it, since those two numbers are the dials directly above; the right half the
  **ADSR** of `ENC5` attack, `ENC6` decay, `ENC7` sustain, `ENC8` release at half the row's
  width, with a straight attack, bending decay/release, and a tight bar plus **A / D / S / R**
  under each stage. The envelope is laid out left to right, so the release's end moves with the
  release knob and stops short of the row's right edge. The filter's slope is drawn as a wall
  (the plot is deliberately steeper than the 24 dB/oct it describes), so the end of the picture
  reads as a low-pass rather than as a diagonal. Each F bank keeps its own flavor, and the row
  draws the armed bank's: the F hold (and the FLAVOR knob itself) arms the bank being edited, so
  the presentation you pick stays on screen and comes back with that bank after leaving and
  re-entering ENCMODE instead of showing another bank's `DIALS`. Holding an F pad to set the flavor arms that bank, so the row keeps the
  flavor you chose instead of falling back to the previously armed bank's dials.
- **A third flavor, `LFO`, splits the row like the envelope's and draws a still waveform on
  the right**: the filter (same LPF24, same width) stays on the left under `ENC1`/`ENC2`, and
  the right half carries the waveform plus its four values. `ENC5` = depth
  (`0–100 %`, a flat line at 0), `ENC6` = rate (`0.01–10 Hz`, also the number of cycles
  squeezed across the row), `ENC7` = shape (`SINE` / `TRI` / `RISE` / `FALL` / `SQUARE` /
  `RANDOM`, the last a stepped sample-and-hold), `ENC8` = sync (`HZ` free-running, `BEAT`
  whole cycles with a rule at each boundary, `TRIG` one shot: a single cycle as wide as one
  cycle at the current rate, then the flat line it leaves behind, with a rule where the shot
  ended — so `ENC6` still changes the picture with `TRIG` selected instead of every rate
  drawing the same full-width cycle). Nothing moves — the knobs only change the picture — and
  each readout prints what its value means (`DEPTH 75%`, `RATE 2.53HZ`, `SHAPE RANDOM`,
  `SYNC BEAT`) instead of the raw 0–127 the dial above it already carries, caption and value
  on **one line** in four 90 px slots that start at the `ENC2` column and use the empty band
  under the filter's tail (the curve ends above it) — `SHAPE RANDOM` does not fit the ADSR's
  52 px column, and the whole line would have to be two lines there. The mapping lives in `Screen.h`, so the panel, the OLED and the
  readout text cannot disagree.
- **The flavor follows the bank across the family**: it is drawn on **ENCMODE 1, 2 and 4**, not
  only on 4 — clicking from ENCMODE4 back to plain ENCMODE used to repaint the second row as
  dials (the draw was gated on `modeVariant == 4`), which read as the flavor resetting even
  though the bank still held it. Only ENCMODE3, whose pads are the channel overlay, keeps its
  label/value screen; the `FLAVOR` menu itself is still the variant-4 F hold.
- **Hold an F pad and the row previews that bank with `ENC1` = `FLAVOR`**: one state per
  turn, no wrap, every other knob idle while the hold lasts; releasing puts the row back on
  the armed bank. One flavor per F bank, RAM only — and it is a drawing choice, so the CC
  numbers, the stored values and the MIDI send are exactly what they were.

### Leaving a page (or moving TRACK / TYPE) lands back on step edit

- **Closing an M2 page with its own `M2` press — and turning the `TRACK` or `TYPE` knob — now
  lands back on step edit**: the edit radio comes back on with **M1 (STEPS)**, exactly like
  choosing a channel already did. Previously a DRUM pattern detour (or ARP / BASS / LEAD /
  HARM / COMP / SKANK) left the radio off after the page closed, and a `TRACK` / `TYPE` change
  dismissed the pages it had to without ever touching the radio — either way the player had to
  hunt for `M1` to get the step pads editing again. A radio that is already on keeps its
  target, so the knob that moves a track never steals a live edit session
  ([ADR 0004](docs/adr/0004-one-radio-at-a-time.md)).

### M1 closes an open M2 page — every track type

- **Pressing `M1` while an M2 page is open now closes the page on every track type**: a quick
  tap on a DRUM track with the **DRUM pattern page** up (or HARM / COMP / SKANK on POLY) drops
  the page and arms the edit radio in the same press, and arming an **F1–F4** target does the
  same. The one-radio rule ([ADR 0004](docs/adr/0004-one-radio-at-a-time.md), already promised
  by the cheat sheet) only ever ran on the MONO branch and only while the radio was off, so the
  DRUM/POLY paths could leave a page sitting under an armed radio — from there only the
  page's own `M2` press would leave it.

### SEQMODE3: KEY button releases the committed keyboard row

- **Touching the `KEYBOARD` mode button now immediately releases the SEQMODE3 bar/verb
  copy/paste latch** (`seq3KbRelease()`), so the keyboard row shows the keys again instead of
  staying on the overlay until a channel happens to be picked on KEYMODE3. LEDs refresh with
  it. Previously the latch only let go by selecting the keyboard's own track on `KEYBOARD 3`.
  Holding SEQ into SEQMODE3 itself is unaffected (the row is up for as long as the hold lasts).

### SEQMODE3: `PAD` knob on DRUM tracks (ENC3)

- **`ENC3` on a DRUM track in SEQMODE3 is now `PAD` instead of `FOLLOW`** — a drum has no
  follower job, so the slot picks what a keyboard-row press does while the keyboard sits on
  this track: **`LIVE`** (boot default = the original behavior: the press picks the drum voice
  *and* sounds it) or **`SELECT`** (the press only moves the voice cursor — no note leaves the
  port). Two-state, 4 counts = 1 state, clamped — no wrap; the header announces
  `Pad LIVE` / `Pad SELECT`. Per track, saved with SEQMODE4+REC — see
  [Compatibility](#compatibility) (the SEQ block grew 1380 → 1398 bytes; older saves load with
  PAD = `LIVE`).

### DRUM step RATCHET (F2) + accent on ENC7

- **A DRUM track in SEQMODE gains a per-voice RATCHET attribute**: **F2** switches the step-edit
  radio to the `RATCHET` target (F2 again hands the pads back to the steps; the header and the
  control legend read `RATCHET`). **ENC6** picks the armed count **2 · 3 · 4** (4 counts = 1
  step, clamped — no wrap); tapping an active step **stamps** that count onto the step's
  **selected drum part**, tapping the same part again **clears** it (header `C1 Ratchet 3`,
  then `C1 Ratchet off`). Every voice keeps its own count: only the stamped part re-triggers
  (hit 1 lands with the step, repeats spaced `step ms / count`), the kick and snare beside it
  play straight. RAM only like every step field — it rides SHIFT, copy/paste, the undo slot
  and dies at power-off; steps where the selected part rolls get the yellow attribute pulse
  and F2 blinks while the playhead reads one. M2 still opens the DRUM pattern page (F2 is the
  only new owner of that key on DRUM).
- **Accent velocity moved to `ENC7` (`ACC`) in SEQMODE 1/2/4, for every track type** — the old
  F3-hold that borrowed ENC6 is retired (one knob, one job; ENC6 keeps `VEL`). ENC7 yields to
  the POLY step-edit `FX`/`TYPE`/`EMB` targets while they are engaged and to the M2 pages that
  bind it (**BASS `TIE`, ARP `INST`, LEAD `DENS`, SKANK `TES%`**), and the DRUM pattern page /
  SEQ overlays keep their rows while open. Legend rows for SEQ 1/2/4 now read `ACC` instead of
  `--`.

### SC01 panel type: Nasalization

- **The 480x320 panel draws in Nasalization** — the OTF cannot be rendered by the panel, so it
  ships converted to LovyanGFX's compact bitmap font (1 bpp, ASCII 0x20-0x7f) and embedded in
  flash (`fonts/`), with no filesystem or SD card needed: 16 px for the header band, 10 px for
  the mode row, every cell caption and value and every legend button. The 10 px grid size is
  what the fixed furniture allows — `PROBABILITY` is 85 px at 10 px against a 104 px button.
  The built-in bitmap faces stay as the fallback if the font ever fails to load, so a bad font
  cannot blank the panel. The `.c`/`.fcfg` files in `WipidiMSite/nasalization/` are LVGL output
  and are not used here.

### `PREV` / `NEXT` LEDs

- **`PREV` and `NEXT` now light a dim yellow-green in every mode** instead of sitting dark, so the
  two page keys can be found by position without reading the screen. KEYMODE2 keeps the dim
  green `NEXT` it already had from the chord row (`reference/leds.md`).

### SEQMODE3 channel picker

- **Only `LENGTH` and `SPEED` take the step pads back from the channel selector** — those two
  change what the step row shows, so the pads return to the sequencer as before. Dialling
  `OCT`, `FOLLOW`, `INPUT CHANNEL`, `TRACK`, `TYPE` or `TEMPO` now leaves the yellow picker up,
  so several channels can be picked in one hold (`modes/seqmode.md`).

### Ableton Live bridge

- **A clip press with no link now says `Link Down Check MIDI`** instead of repeating
  `Live Link Off`, which read like the overlay closing; the overlay's own strings are
  `Live Mode On` / `Live Mode Off`. `modes/link.md` now separates the two pairs and names the
  surface's missing **Output** port as the usual reason a loaded script never answers.

- **`ENCABLETONMODE` — tap `NEXT` in ENCMODE and the instrument becomes a Live controller** —
  a latched overlay (like an ARP page, not a fourth mode family) with a companion remote
  script in `Remote Scripts/Teensy2048/`. The pads become the selected track's 16 **clip
  slots** (bright green playing · blinking green triggered · dim green has a clip · dark blue
  empty · dim red armed): press an empty one to **create and fill** it from that channel's
  Teensy pattern, a filled one to **launch**, a playing one to **stop**, double-press to
  **re-fill**. A fill is `patLen × 0.25` beats with notes at the stored pitch **+ 12 × octave
  + transpose**, duration `0.25 × gate%`, TIE ringing through the following empty steps,
  GLIDE +0.02 beat, velocity accent-aware and PROB as the note's probability. **PREV** (hold)
  turns the pads into the 16 **tracks**, **M3** swaps **F1–F4** to `FILL · SCENE · STOP ·
  ALL`, **F1/F2** page the parameter bank and **F3/F4** step the device. The knobs auto-map to
  the selected device's eight parameters on the **new CC block 64–71** — ENCMODE's CC 17–20 /
  CC 1–36 map, its dials and its per-CC-per-channel memory stay **byte-identical**, so every
  MIDI-learn map keeps working; a track with no device shows its mixer instead. Traffic is
  SysEx only (`F0 7D 37 32 34 38 … F7`, ≤ 32 bytes, chunked pattern dumps, HELLO retried
  every 200 ms for the first 5 s and then every second, with **any** frame back — not just the
  `ACK` — counting as the link being up), so a port that also carries Ableton's clock is
  unaffected; state-only, never clock. The companion script ships as-is and is never edited
  here: the phone app loads the same files, so bridge behaviour is fixed in firmware.
  `Link.h/.cpp` (new), `Keyboard`, `Bindings`, `Modes`, `Events`, `Display`, `SeqClock`,
  `QESSEQ16.ino`, `Remote Scripts/Teensy2048/` (new), docs (`modes/link.md` new); patterns
  and overlay state are RAM only — **no EEPROM block change**.

### Sequencer

- **Layer panel: `MUTE` never has to be re-armed, and its key breathes** - the hold-`M2`
  panel opened on `MUTE` already, but tapping `C#` disarmed it and an erase cleared the arm,
  so a layer-by-layer pass kept dropping back to the report. `MUTE` is the **resting
  selection** now: `C#` only repeats `Mute layer?`, a white key mutes/unmutes and the arm
  stays, and `ERASE` hands the row back to `MUTE` after its confirm (a second `D#` also
  goes back to mute instead of nothing). The selected `MUTE` key is a **dim orange that
  breathes** - the panel was painted once when it opened, so the colour never moved; a
  30 fps repaint now runs while the row is up - and selected `ERASE` stays a static **dim
  dark red**. Muted layers themselves read dim red as before.

- **Overdub layers + the hold-`M2` layer panel** — every note a record pass writes now
  remembers **which pass wrote it**: up to **4 layers per track** (RAM only, like the
  patterns; DRUM steps stay untagged). A pass writes the **first layer that holds no notes
  anywhere**, so pre-existing content counts as layer 1, the first pass over a written
  pattern lands in layer 2, and a full set **stacks into layer 4**. **Holding `M2`** in
  SEQMODE 1/2/4 (non-DRUM edit track) opens a keyboard-row panel in the **M2 button's
  hue**: white **C D E F = layers 1–4** (bright = holds notes, dim = empty, dim red =
  muted), the black keys carry **C# = mute layer · D# = erase layer · F# = undo · G# =
  redo · A# = reset layers** — `MUTE` is armed whenever the panel opens and a white key
  confirms on that layer, `D#` arms erase for one confirm (see the note above),
  undo/redo/reset fire at once.
  **Mute** gates playback per layer (an all-muted step rests; a follower filters with the
  feeder's mask), **erase** deletes the layer's notes from every step (the rest compact,
  emptied steps lose their attributes, mirrors/HARM re-derive), **reset** flattens all
  layers back into one. Undo/redo walk **layer commands only** on an **8-deep** stack per
  direction and switch the edit channel to whatever they restore. The panel swallows its
  keys (press/release/click) so nothing leaks to the instrument, and closes on every M2
  release even across a mid-hold mode switch. `Keyboard` (`stepLay`/`layMute`/`recLay`,
  playback filter, overlay + stacks), `Events`, `Modes`; docs (`modes/seqmode.md`); no
  EEPROM change.

- **`OVERDUB` now works while `FOLLOW` is ON** - a follower re-resolves every step's
  pitches from the feeder, so notes stacked by a record pass were thrown away on the
  next lap and the knob only shaped what you heard with FOLLOW off. A step the pass
  stacked while `OVERDUB` = `ON` now **claims** itself: it plays its **own** stored
  notes exactly as it would with FOLLOW off (engine, FX, FScale, the PLAYBACK knob and
  the per-step `OCT`/`TRANS` all still apply), while every other step of the track keeps
  following the feeder. A plain record gesture (`OVERDUB` = `OFF`) never claims - it
  still gates the rhythm and the feeder still supplies its pitches, as before - and
  FREEZE plus the live HARM / SKANK refreshes lose to a claim. The flag rides in
  `stepAtt`, so a rotate, copy/paste and the undo snapshot carry it while a fresh
  gesture, a generator re-roll or erasing the step clears it; it is masked out of the
  armed-attribute LED pulse so a claimed step cannot light an FX target it does not
  carry. Patterns are RAM only, so no EEPROM change.

- **Live record gains `LISTEN` / `PLAY` / `OVERDUB` on the M1 step-edit row** (SEQMODE 1
  and 2, ENC2/3/4, per track, saved with SEQMODE4 + REC). `LISTEN` picks what the pass
  stores: `CHORD` (the gesture, as before) or `NOTE`, which writes the **live arp's own
  output** onto the step it sounds on — one note per step — instead of a single chord on
  the step where the gesture started; on a MONO track the gesture's key edges stop
  recording while `NOTE` is set. `PLAY` picks how stored steps sound: `GATE` (through the
  engine, as before) or `RECORDED`, which plays the stored notes **verbatim, all at once**
  with the engine bypassed (octave and per-step `OCT`/`TRANS` still apply; step FX, FScale,
  strum/HAND and COMP shaping are skipped). `OVERDUB` picks what a fresh gesture does:
  `OFF` replaces the step (as before), `ON` stacks notes onto it — and a MONO step that
  then holds several notes plays **all of them at once**. All three are clamped (4 counts =
  1 state, no wrap); a DRUM track shows `--`, and only the gesture you play feeds the
  recorder, never the track's own playback.

- **ENCMODE: the step pads are the channel picker in plain ENCMODE, not ENCMODE4** -
  the locked picker moved off the double-click variant, so entering ENCMODE now hands the
  16 pads to the encoder's MIDI channels (left header `CHANNEL SELECT`, bright yellow =
  the selected one, a press sets the channel and repaints the dials). **ENCMODE4 keeps the
  sequencer on the pads** - playhead, step states and triggers - so the CC dials can be
  worked while the pattern runs. Variant 3 is still the momentary hold picker, and
  ENCMODE4 + REC still saves the 36x16 CC values and channel.

- **ARP: the MODE knob now carries all nine walk orders** - `OUTIN` / `INOUT` /
  `CONV` / `DIV` existed only on the F1 `ORDER` knob, so with `ORDER = MODE` (the
  default) they were unreachable and the MODE knob stopped at `RANDOM2`. The enum
  grew past `RANDOM2` (`SEQ_ARP_OUTIN` .. `SEQ_ARP_DIV`), the knob and the value
  column follow it, and an older save's mode 0..4 keeps its exact sound. The ORDER
  knob's list is unchanged, so `RANDOM` / `RANDOM2` stay on MODE and `PLAY` still
  follows MODE for its shape.

- **SEQ 3: hold a bar pad for that bar's `OCT` / `TRANS`** - the keyboard's C D E F row
  already picks the 16-step edit window (and loops it on a second press); now the pad
  also arms an encoder row for **that bar**: `ENC1` = `OCT` (-2..+2), `ENC2` = `TRANS`
  (-12..+12 st), header `Bar 3 Transpose +5`. The stored chords are untouched - the
  shift folds into the track's own octave/`TRANS` at playback, so a `KLOCK` track
  snaps the transposed bar back into scale instead of stepping outside it. DRUM tracks
  refuse both (`Bar 2 Drum Track`): their steps are drum-map ids, not pitches. One bar
  at a time (the last pad pressed); the row drops when the last C-F pad lets go.

### Keyboard

- **KEYMODE4: the TONALITY page is four banks of eight** - `M2` opened a single
  four-knob row (OCT/SCALE/KEY/FSCALE), which is a shortcut, not tonality
  control. It now has four banks and `F1`-`F4` pick one while the page is up
  (the open bank's pad burns white, the other three drift through a slow dim
  hue cycle). Bank 1 TONAL CENTER (`KEY SCALE GRAV MOD MODTGT MODLEN FSCALE
  CADSTR`), 2 CHROMATICISM (`BORROW PREP SD MIX DIAT UNRES SURP STRICT`),
  3 VOICE LEADING (`PARAL BASS LEAP DOUBL CMNTN TOP LEAD SPREAD`), 4 STRUCTURE
  (`RATE ELIDE CADWIN CELL VAR ANTE MOTIF PHRASE`) - 26 new generator controls
  plus the six mirrors (KEY/SCALE/FSCALE/SURP/VOICE-LEAD/PHRASE), every one
  defaulting to a neutral value so the page never changes the sound until a
  knob is turned. Tonal gravity, modulation plan/target/span, cadence
  strictness, borrow budget, preparation, secondary-dominant density, modal
  mixture, diatonic bias, unresolved cost, functional strictness, parallel
  strictness, bass continuity, leap limit, doubling rule, common-tone weight,
  top-voice weight, register spread, harmonic rhythm, phrase overlap, cadence
  window, cell reuse, the variation operator, antecedent relation and motif
  length all reach the scoring, the apply pass or the variation pass.
  `Key4.cpp/.h`, `Bindings.cpp/.h` (four new sets), `Events.cpp`, `Display.cpp`,
  `Modes.cpp`.
- **KEYMODE4: M2 is a TONALITY menu, auto-advance moved to F4** - the M2 button
  carried the auto-advance toggle, which blocked the encoder-page slot the other
  modes use for their menus. `F4` **tap** now toggles auto-advance (a long press
  is still the audition-only hold), and `M2` toggles a sticky **TONALITY** page:
  `OCT / SCALE / KEY / FSCALE` on ENC1-4, the four knobs the PREV overlay otherwise
  hides behind a hold, `--` on the rest, `TONALITY` in the header's left slot. The
  M2 pad is a **slow hue cycle** - four times slower than the M3 APPLY marker, dim
  while the page is closed and brighter while it is open (KEYMODE4 now repaints at
  30 fps so both markers actually move; the M3 cycle was being sampled once per
  repaint before). The page dies with the mode, like the EMB row. `Bindings.cpp/.h`
  (`ENC_KEY4_MENU`), `Events.cpp`, `Display.cpp`, `Key4.cpp/.h`, `Modes.cpp`.

- **The keyboard on a `DRUM` track is a drum pad row** - when the keyboard channel
  points at a DRUM sequence the twelve pads stop being pitches: the scale filter, the
  KEY/SCALE colors and the `KEY 2` / `KEY 4` chord engines all stay out of it, and the
  row sits in one **dim OrangeRed**, blinking **dim green** on the pad whose note the
  playhead is sounding and reading **dim orange** on a voice muted in the ENCMODE drum
  overlay (mute wins over the blink; touch still flashes white). The keyboard **octave
  snaps to 1** on landing there - the octave the kit's own notes sit on (`C1` = 36
  through `B1` = 47) -and the octave is **per track**: every track keeps its own KEYMODE octave (default 3, a DRUM row defaulting to 1), so the snap and any knob turn on one track never move another, while the octave knob still transposes the drum row. Pressing a
  pad also **picks that drum voice** for the step edit, the direct form of hold `M1` +
  step N (`C` = part 1, `C#` = part 2 … `D#2` = part 16).

- **KEY 4 phrase templates are per-bar, so `AABB` / `ABAB` / `AABA` differ** - the
  restating templates used to copy the first half verbatim into the second, which made
  all three produce the same `AA` pattern and left only `ABAC` distinguishable. They
  are a four-letter map over bars now: a bar whose letter has already played replays
  the first bar that carried it, so `AABB` runs one cell for bars 1-2 and a repeated
  second cell for 3-4, `ABAB` alternates, `AABA` returns to the opening cell for its
  last bar, and `ABAC` repeats just bar 3 from bar 1. The replay goes through the
  normal write path, so the chain advances with it and the next new bar answers the
  repeated material; each bar's planned landing and any locked step are never
  overwritten, which keeps the cadence arc intact.

- **KEY 4: `PHRASE` promoted to the encoder row, `ERA` moved to the EMB page** - the phrase
  template decides whether the pattern has an arc at all, so it no longer sits two gestures
  deep (`NEXT` tap, then `ENC3`): it takes `ENC7`, the slot `ERA` used, and reads out by name
  (`FREE`/`AABB`/...). `ERA` keeps its value and now lives at the EMB page's `ENC3`, where a
  turn regenerates the unlocked steps immediately instead of waiting for the next row turn.
- **KEY 4 phrase templates** - `FREE` / `AABB` / `ABAB` / `ABAC` / `AABA` (EMB page
  `ENC3`) give the progression generator a **goal**: the cadence the knob selected is
  planned for the last bar, every earlier bar end is derived **backward** from it, and
  the forward pass scores those landings x8. `FREE` (the boot default) keeps the old
  causal chain. After M3/F1 the header says which layer decided the phrase end
  (`Plan V-vi PLAN|CAD|GENR`) - arc-level only, the scoring terms are not attributed.
- **Named readouts for two KEY 4 knobs** - `MOOD` reads DARK/COOL/MIXED/WARM/LIGHT and
  `CAD` its cadence pair (`V-I`/`IV-I`/`V-vi`/`ii-V`). The `CADENCE` knob is now a
  **four-band selector** (HALF `ii-V` under 25, PLAGAL `IV-I` under 50, AUTHENTIC `V-I`
  under 75, DECEPTIVE `V-vi` above): a seeded weighted roll left the type unchanged
  while the knob moved, which read as a dead knob. Its continuous value still scales the
  cadence terms.

- **KEY 3 `ENCOD` / `KBOARD` boot `locked`** — the encoder channel and the keyboard
  channel follow the SEQ edit channel (the hub) from power-up, instead of each keeping
  its own channel until you turn the link on. Turn the knob CCW to go back to `free`.
  A save written before this change holds no explicit choice, so it boots locked too;
  the first turn of the knob records yours.

### Documentation

- `README.md` split into a one-page landing page and a `docs/` tree — the old page was
  103,568 characters on 599 lines with no table of contents. Prose was moved verbatim; see
  [ADR 0008](docs/adr/0008-docs-split.md).
- New pages: [start here](docs/start-here.md), [glossary](docs/glossary.md),
  [cheat sheet](docs/cheatsheet.md), [panel map](docs/panel-map.md),
  [concepts](docs/concepts.md), [feature status](docs/status.md),
  [recipes](docs/recipes/index.md), [FAQ](docs/faq.md),
  [limitations](docs/limitations.md), [style guide](docs/style-guide.md),
  [bindings reference](docs/reference/bindings.md) and eight [ADRs](docs/adr/README.md).
- `AGENTS.md` now points at `docs/` as the reference instead of `README.md`.

No firmware behaviour changed in this entry.

## Feature timeline

The first commit whose diff mentions each surface, with the commit subject quoted as it was
written. Subjects often describe the broad change rather than the feature, so read the date
as "this is when it appeared", not as a release note.

| Date | Commit subject | Surface |
|---|---|---|
| 2026-09-25 | `first up` | 48-pad MPR121 scan, OLED, sequencer skeleton, USB-MIDI |
| 2026-09-28 | `scales update` | scale table and the chord engine (`Chords.cpp`) |
| 2026-11-01 | `Swing, pattern edit` | per-track swing style and amount |
| 2026-09-30 | `mono channel implementation` | per-channel step edit; the channel variants (`SEQ 3`/`4`, `ENC 3`/`4`) |
| 2026-10-03 | `64 steps` | 64-step patterns, bar loop, follow |
| 2026-10-06 | `chord progressions` | KEY 4 progression engine, 18 genre tables |
| 2026-10-07 | `Strumming` | strummed chords and the HAND strum zone |
| 2026-10-09 | `bassline generator` | GNR8 page (MONO/BASS) |
| 2026-10-20 | `minor bugs` | HARM harmonizer |
| 2026-10-21 | `MONO / HARM engine` | LEAD generator page |
| 2026-10-22 | `skank track engine` | SKANK walking voicings and COMP stabs |
| 2026-10-25 | `drum patterns` | 18 preset DRUM styles |
| 2026-10-26 | `more arp options` | ARP sub-pages; encoder dial grid; 21-character header lint |
| 2026-11-01 | `live input` | `EXT IN = LIVE`, `SRC = DIN/BOTH` |

## Compatibility

Saved settings are **backward-tolerant**: a block written by an older build loads, with the
fields it did not have left at their defaults. Fields are appended, never inserted. The
block size tells you which build wrote it.

| SEQ block | Added |
|---|---|
| 260 | earliest saved layout |
| 388 | GNR8 page parameters |
| 404 | LEAD contour |
| 420 | COMP `HITS` per track |
| 436 | TRANS offset |
| 532 | SKANK knobs `TES`…`SUB` |
| 564 | SKANK randomizers `TES%` / `NOT%` |
| 567 | KEY 3 `ENCOD` / `KBOARD` link flags |
| 616 | per-channel mode memory (KEY variant, F bank + page group) |
| 649 | LEAD CT blend, GD depth |
| 665 | per-track `Klock` (7-rung speed ladder) |
| 666 | 9-rung speed ladder marker |
| 923 | DRUM page state: genre, VAR, lane lines, per-lane FILL/MOT |
| 940 | DRUM kit map |
| 1262 | ARP sub-page parameters |
| 1296 | per-track swing style and amount |
| 1330 | per-track `EXT IN` and `SRC` |
| 1380 | per-track live-record options (`LISTEN` / `PLAYBACK` / `OVERDUB`) |
| 1398 | per-track PAD mode (SEQMODE3 `ENC3` on a DRUM track: `LIVE` / `SELECT`) |

`ENC 4 + REC` is the exception: an older block is **ignored** and defaults stay, because a
half-loaded CC map is worse than a clean one.

## Release-note template

```markdown
## <date> — <what a player can now do>

### Play
- The three or four things that are new or different at the panel, in player language.

### Compatibility
- SEQ block: <old> → <new> bytes. An older save loads with <defaults>.
- Any gesture that changed, and what it was before.

### Known issues
- Open items from TODO.md that a player can hit, with the workaround.
```

Lead with the behaviour, not the files. Never claim a fix that was only compiled.
