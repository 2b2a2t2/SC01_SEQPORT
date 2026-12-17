# SC01 SEQPORT — Backlog

Single source of truth for bugs, tuning work and feature ideas in this checkout
(`SC01_SEQPORT/QESSEQ16` — the Teensy2048 firmware plus the SC01 panel port).

- Rules of engagement: `AGENTS.md` in the sketch folder (recovered 2026-12-03), plus
  [`style-guide.md`](style-guide.md) for anything written into `docs/`.
- What has shipped, and how finished it is: [`status.md`](status.md). A feature with an
  open item here is **Beta** there by definition.
- **Recovered 2026-12-03** from the pre-port `~/Desktop/Teensy2048` checkout and
  reconciled against this repository (`git log`, `docs/status.md`, `CHANGELOG.md`):
  items that shipped were ticked into *Done*, the still-open ones kept, and the task
  this checkout still cannot do (`Remote Scripts/`) called out in *Active*.

## 🔧 Active — tuning & bug hunt

Current phase: tuning + bug hunting on the hardware. **No feature work
from the Backlog while this section has open items** (unless overridden).

The toolchain is on this machine (`arduino-cli` from the Arduino IDE bundle, `teensy:avr`
1.62.0, `esp32:esp32` 3.3.11, plus `tools/header_lint.py` and `tools/genre_data/`),
so everything below can be compiled and linted here; no board is attached, so the audition
rows need one. The build commands are in [Build & flash](build.md) (`tools/fw.sh` was
removed as confusing — the raw `arduino-cli` command is the supported path).

- [ ] **Low-risk stability fixes: static save buffers, EXT clock-loss timeout, USB unplug all-notes-off, touch I2C guards, fixed Serial buffer** (asked 2026-12-17): (1) `seqCfgSave`/`seqCfgLoad` (`Keyboard.cpp`) and `encCcSave`/`encCcLoad` (`Events.cpp`) use static blocks (`seqCfgBlock[1440]`, `ccEeBlock[579]`) instead of 1440 B / 579 B locals on `loop()`'s 8 KB stack (static RAM +2 024 B → 216 580 B / 66 %); reached by array reference (`uint8_t (&b)[…]`) because `EEPROM.get()`/`put()` take the size from the array type - a pointer made them move 4 bytes and clobber `b` (first upload panicked at `seqCfgLoad`, Keyboard.cpp:5943). (2) EXT sync: `midiClock()` stamps `lastInClockUs`; `pollSeqClock()` treats a gap over 300 ms (`EXT_CLK_LOSS_US`) as Stop via `uClock.stop()` → `pendingStop` → notes released, prints `CLK LOST` once; reset on Start/Stop/Continue and on sync switch. (3) USB mount/unmount: `UsbMidiShim` listens to the core's `ARDUINO_USB_STARTED_EVENT` / `ARDUINO_USB_STOPPED_EVENT` and sets a flag; `pollSeqClock()` (`takeLinkChange()`) drops the stale RX ring, calls `seqStepStop()` and sends CC 120 + CC 123 on channels 1–16, prints `USB link reset`. (4) Touch I2C: `Wire.setTimeOut(20)` → `5` ms in `initTouchChips()`; `scrTapHeader()` (`ScreenPanel.cpp`) turns the FT5x06 header tap off after 3 reads slower than 10 ms (LovyanGFX bounds its own waits, but a stuck controller would pay the timeout every 30 ms). (5) `QESSEQ16.ino` Serial command buffer is a `static char[16]` with manual trim, not a `String`. `Keyboard.cpp`, `Events.cpp`, `SeqClock.cpp`, `UsbMidiShim.cpp/.h`, `ScreenPanel.cpp`, `TouchChips.cpp`, `QESSEQ16.ino`, `docs/build.md`, `docs/reference/midi-io.md`, `CHANGELOG.md`; compiled (817 967 B flash / 62 %, RAM 216 772 B / 66 %, 110 908 B free), `header_lint.py` clean; booted on the board (boot log, touch pads, PLAY, clock 0xF8 out OK), rest not auditioned - check: save/load SEQ + ENC CC + flavors still survive a reboot; in EXT sync pull the USB cable / stop the DAW clock and confirm the notes release and `CLK LOST` appears; unplug and replug the cable and confirm no stuck notes on the host and `USB link reset`; type `recal` + Enter and `diag` + Enter on Serial; header tap still opens/closes the settings page.

- [ ] **Clock / step timing: measure the step lateness and the 0xF8 jitter, then remove the waits** (user 2026-12-17: *"my first concern is that the clock and sequencing are really tight and precise"*; board `DIAG` at 120 BPM: `pump` 1.2–3.1 ms with 23–24 ms spikes twice in 20 s, `in` 4.0 ms every pass, `dsp` 3.0 ms, `clk` 48/s, `drop=0`, `stk=4688`): the clock byte (0xF8) already leaves from uClock's task; the step notes are queued by the timer ISR and sent from `loop()`, so they wait for the rest of the pass. **Step 1 (done):** `seqDiagNote()` stores the worst per section and `seqDiagTick()` prints the 1 Hz line at the end of `loop()`, outside every timed section; new columns `lat=` (µs from the step edge in `onStepCallback`/`onClockStartCb` to `seqStepBreath()`), `jit=` (worst 0xF8 spacing error vs the nominal 24 ppqn period in `onSync24Callback`), `mid=` (`seqPumpMidi`), `stp=` (`seqStepBreath`), `p2=` (second `pollSeqClock`), `rbk=` (`harmRebakePoll`/`driftPoll`/`drumVaryPoll`); `pump=`/`dsp=` are the rest of the first `pollSeqClock` / `displayUpdate` only. The line prints every second (under 1 ms too, so `lat=`/`jit=` stay visible); it is built in a static `diagLine[192]` and fed to `Serial` in chunks as `availableForWrite()` reports room - the CDC TX FIFO is only 64 bytes (`CONFIG_TINYUSB_CDC_TX_BUFSIZE`), a one-shot `>176` guard blocked every line. `SeqClock.cpp/.h`, `QESSEQ16.ino`, `docs/architecture.md`, `CHANGELOG.md`; compiled (817 967 B flash / 62 %, RAM 216 772 B / 66 %, 110 908 B free), `header_lint.py` clean; **not flashed** (no board). **Board `DIAG` (2026-12-17, 120 BPM, new line):** `jit=` 16–66 µs, `drop=0`, `stk=5980` (clock output is tight); steady play `lat=` 1.0–4.2 ms, `stp=` 870–990 µs, `pump=` 0.6–1.5 ms, `mid=` 0.34–0.49 ms, `in=` 3.9–4.4 ms, `p2=` 1.3–1.6 ms, `dsp=` 1.3–1.5 ms; the 24 ms `pump` spike of the old log did not reappear. During edits `lat=` 2.5–5.6 ms with `dsp=` 20–25 ms per step; full repaints (mode / channel switch) `dsp=` 68–92 ms and `lat=` up to 17.4 ms (the largest single paint region); `rbk=` once 4.4 ms (Lead generator rebake). **Step 2a (done):** `pollEncoders()` reads 4 knobs per pass (alternating halves, knob update ~2 passes / ~20 ms) and calls `seqStepBreath()` before each read; `pollTouchChips()` calls it between chips; `loop()` calls it before `ledsFlush()`. `Encoders.cpp`, `TouchChips.cpp`, `QESSEQ16.ino`, `CHANGELOG.md`; compiled (818 015 B flash / 62 %, RAM 216 780 B / 66 %, 110 900 B free), `header_lint.py` clean; **not flashed** (no board) - re-read `lat=` and `in=`: expect `in=` ~2 ms and `lat=` ~1 ms or less. **Step 2b (done):** the largest single paint region was `drawLegendBand()` (`ScreenPanel.cpp`, 480 x 84 px fill + 11 chips in 3 rows, ~17-23 ms of SPI, matching the 17.4 ms `lat=` spike on mode changes). It now fills each row in two halves and draws each chip as its own piece with `seqStepBreath()` between pieces; `drawKeyLegend()` and the 6 px tail strip get a breath around them. The `mainDirty` card fill (`fillRoundRect`, 480 x 130 px, ~15 ms, no breath) is removed because `COL_GRIDBG` equals `COL_BG` (both black), so it was invisible; a `seqStepBreath()` stays at the end of that block. Same pixels and same single pass. `ScreenPanel.cpp`, `CHANGELOG.md`, `docs/build.md`; compiled (818 079 B flash / 62 %, RAM 216 780 B / 66 %, 110 900 B free), `header_lint.py` clean; **not flashed** (no board) - re-read `lat=` and `dsp=` during a mode / channel switch: expect `lat=` to drop from ~17 ms to a few ms or less and `dsp=` ~15 ms lower. **Next candidates if `lat=` is still above 1 ms:** help row (~9 ms, two same-colour fills), header (~4 ms), one cell (~3-5 ms). **Step 3:** own high-priority step task only if `lat=` stays ms-scale after 2a + 2b.

- [ ] **Low RAM: layer undo/redo depth cut from 8 to 4 per direction** (asked 2026-12-17: the build reported 246 308 B static RAM, 75 % of the usable 327 680 B, and the "Low memory available" warning): the 16 `LaySnap` snapshots (`layStack[2][8]`, ~63 KB) were the largest single RAM block. `LAY_UNDO_N` in `Keyboard.cpp` is now 4, so the layer overlay (hold M2: mute / erase / flatten) keeps 4 undo and 4 redo steps instead of 8; all other behavior is unchanged. `Keyboard.cpp` (`LAY_UNDO_N` + comments), `Keyboard.h`, docs (`modes/seqmode.md`, `build.md`), `CHANGELOG.md`; compiled (817 547 B flash / 62 %, RAM 214 516 B / 65 %, 113 164 B free, down from 246 004 B / 75 %), `header_lint.py` clean; **not auditioned** (no board) - check that layer mute / erase / flatten undo and redo still work for up to 4 steps and report `Nothing to undo` after that.

- [ ] **ARP track on LIVE + octave change sent two arp notes (live note + transposed octave)** (user report 2026-12-16: *"if i change the octave when the arp track is set on LIVE the arp output=live played note+transposed octave"*):
  the live keyboard arp voice (`seqAdvanceOnce` tail, MONO+ARP on the keyboard channel) ran beside the track's own `EXT IN = LIVE` pass. The track pass applied the track transpose (octave / bar / TRANS / Klock), the keyboard voice did not, and when the keyboard channel is locked to the edit track (default) both sent an arp note per step — changing the octave split them into the untransposed live note and a transposed copy. Fixed: the keyboard arp voice now applies the same playback transpose (`seqOct`, bar OCT/TRANS, `seqTransM`, `shNoteK`) AND is skipped when the keyboard channel's track is `EXT IN = LIVE` (that track's engine owns the incoming gesture, its steps gate it and HOLD latches it; the LISTEN = NOTE capture also comes from that pass). `Keyboard.cpp` (`seqAdvanceOnce` live keyboard arp block), docs (`modes/timing.md`, `generators/arp.md`), `CHANGELOG.md`; compiled (817 263 B flash / 62 %, RAM 246 004 B / 75 %), `header_lint.py` 0 findings; **not auditioned** (no board) - check an ARP track on `LIVE` with the octave changed now sends one transposed note per step, and the non-LIVE live keyboard arp follows the track octave.

- [ ] **ARP track: SEQMODE3 ENC1 = HOLD, and live-gate steps when the feeder is empty** (user request 2026-12-16: *"for an ARP track we should replace SEQMODE3 ENC1 \"octave\" by a \"HOLD\" function : incoming chord is held or not, anyway i should be able to activate steps to make an arp pattern even when the feeder is empty (for example if i set the input on \"Live\", i cannot set the arp pattern)"*):
  (1) **HOLD** — SEQMODE3 ENC1 on a MONO+ARP track now toggles `seqArpHold` (`ON` / `OFF`, CW/CCW, label `HOLD` in `Display.cpp`, header `Arp Hold on/off`) instead of the octave shift (the ARP page's ENC1 = OCT stays in SEQMODE 1/2/4). `ON` keeps the incoming live chord latched after release: `seqAdvanceOnce`'s EXT IN = LIVE injection accepts `seqArpHoldOf(c)` in place of `liveGestureHeld`, `updatePending()` preserves the pending chord on release when HOLD is on, and the live keyboard arp voice falls back to the latched pending chord. Packed into bit 1 of the per-track `PAD` byte (`b[1380+i]`), so the SEQ EEPROM block stays 1440 bytes and older saves load HOLD = OFF.
  (2) **Live-gate steps** — pressing an empty step on a MONO+ARP track when the feeder is empty (`n == 0`) or `EXT IN = LIVE` now marks the step in a new per-track `stepLive` table (`return 2`) instead of refusing with `Feeder track empty` / `No notes to record` or storing a chord. `stepIsActive` counts it, clicking disables it, and the flag travels with rotate / copy / paste / repeat / undo and clears when a chord is written. In `seqAdvanceOnce` a live-gate step is an active step (`own`) for FOLLOW and plays the live pending chord in `LIVE`; once any gate exists only the active gates play in `LIVE` (empty tracks still play the chord on every empty step as before). `SeqClock.h/cpp` (`seqArpHold*`), `Keyboard.cpp/h`, `Events.cpp`, `Display.cpp`, docs (`modes/seqmode.md`, `modes/timing.md`, `generators/arp.md`, `recipes/live-arp-from-daw.md`, `glossary.md`, `status.md`), `CHANGELOG.md`; compiled (817 235 B flash / 62 %, RAM 246 004 B / 75 %), `header_lint.py` 0 findings; **not auditioned** (no board) - check ENC1 = HOLD on an ARP track, EXT IN = LIVE with HOLD on/off, and pressing empty steps on an ARP track with an empty feeder / `LIVE` to build an arp rhythm.

- [ ] **External MIDI in cannot be live-recorded on a track (EXT IN LIVE/THRU)** (user report 2026-12-16: *"i set track 5 to MONO ARP, and in SEQMODE4 i set EXT INPUT to live or thru = i cannot record incoming channel5 chord or arpeggiated notes"*):
  three causes. (1) `extNoteOn()` fed the pending chord and history but never called the live
  recorder, so incoming notes wrote nothing during a REC pass in any EXT IN mode (only the
  `LIVE` + `LISTEN = NOTE` arp hook existed). It now records incoming notes like a keyboard
  gesture: a held chord lands on the step under the playhead and each released note starts a
  fresh one (`recStarted` resets when the track's external notes are all released); `LIVE` +
  MONO + `LISTEN = NOTE` still lets the per-step arp capture write the arp output instead.
  (2) `LIVE` + `LISTEN = NOTE`: the injected-pass arp capture called `liveRecAppend`, whose
  keyboard-channel guard rejected it whenever the keyboard sat on another track; that hook is
  now marked as external input. (3) Arming and keeping a pass was tied to the keyboard
  channel: `seqRecToggle()` refused with `Keyboard Ch Mismatch` and `keySetChannel()`
  disarmed when the keyboard left the track, so an external take could not even start
  without moving the keyboard there. A track with `EXT IN` ≠ `OFF` now arms and stays armed
  without the keyboard on it (`EXT IN = OFF` keeps the old refusal); keyboard gestures still
  need the keyboard on the record track. `Keyboard.cpp` (`seqRecToggle`, `liveRecAppend`
  `fromExt`, `extNoteOn` / `extNoteOff`, `keySetChannel`, `keyPadRelease`), `Keyboard.h`
  comments, docs (`modes/seqmode.md`, `modes/timing.md`, `recipes/live-arp-from-daw.md`,
  `reference/midi-io.md`, `glossary.md`, `status.md`), `CHANGELOG.md`; compiled (816 255 B flash /
  62 %, RAM 244 836 B / 74 %); **not auditioned** (no board) - check that REC + EXT IN
  `LIVE` or `THRU` records a DAW chord on
  the playhead step with `LISTEN = CHORD`, records the arp line with `LIVE` + `LISTEN =
  NOTE`, and records a DAW arpeggio with `THRU` (each released note on its step).

- [ ] **Clock stability: the stalls outside the two saves** (asked 2026-12-14, fixed that day):
  *"are there some events or functions (except CC save and SEQ save) that could block or disturb the
  clock consistency or make it unstable?"* The tempo itself was never at risk - uClock's own hardware
  timer makes the tick - but the **step dispatch**, the **0xF8 bytes** and the **EXT phase lock** all
  ride `loop()`. Fixed: the touch log is dropped, never blocks (`TouchChips.cpp`, no
  `availableForWrite()` guard before); a brightness sweep commits **once** (300 ms quiet, page close
  or mode change) instead of once per detent (`Settings.cpp`); the strip is written **once per loop
  pass** (`ledsShowDeferred` / `ledsFlush`, `Buttons.cpp`, called from `loop()`); the 0xF8 still
  leaves from uClock's tick, but the new real-time path (`emitRealtime`, `UsbMidiShim.cpp`) waits at
  most ~250 us for the USB TX lock and then drops the byte (`drop=` in `DIAG`) instead of holding
  uClock's task, so the spacing follows the clock and not the length of a `loop()` pass;
  `seqPumpMidi()` drains 128 per call, not 64; and `seqDiagNote()` now reports from **1 ms**
  with a fifth section `sav=` that times `EEPROM.commit()` itself. Compiled (809 283 B flash / 61 %,
  RAM 235 940 B / 72 %); **not auditioned** (no board) - check that a dense pattern holds steady
  tempo, that a brightness sweep makes no audible glitch, that the strip still follows the playhead
  with no visible latency, and read the `DIAG` line: `sav=` should stay under ~10 ms per save,
  `pump=` under 1 ms, `drop=` at 0.

- [ ] **SEQMODE4 `PREV` = the MUTE page** (requested 2026-12-13, added that day): *"in SEQMODE4,
  the PREV button should be a MUTE toggle : when active we can mute channels on the step buttons and
  mute drums on the keyboard"*. `PREV` had only the `SHIFT` / `TRANS` hold there, so a **tap now
  latches a mute page** (`seq4MuteSet` / `seq4MutePage` in `Keyboard.cpp`, RAM only, cleared by a
  mode or variant change) and the hold is gone from this variant. While it is up the step pads gate
  the 16 output channels (`seqMuteToggle`, through a widened `encMuteActive()`) and the twelve
  keyboard keys gate the drum voices — each key the note it would play (`keyDrumNoteOf`, so the
  keyboard octave reaches the upper kit), with the pressed keys swallowed so nothing sounds. The
  strip labels the key **`MUTE`** and fills it while the page is up; the pads keep the ENCMODE mute
  colours (bright = muted, flash = traffic) and the keys read dim orange-red = on, orange = muted.
  The SC01 build compiles; **not auditioned** — check that a channel mute cuts that track at once
  and comes back on the next step, that a key mutes its voice on every drum track, and that leaving
  `SEQ 4` closes the page.
  **Rev (same day, user report: *"i don't see the midi traffic on the drum voices on the keyboard when
  mute is toggled on in SEQMODE4"*)**: the keys had no traffic because the only drum flash was the
  DRUM-track row's own (`kbDrumPlays` on the keyboard channel, inside the `drum` branch the mute
  page returns before). The page now collects its own hits - `drumTraffic`, bit n = voice 36+n
  sounding on **any** drum track, read at a step edge and cleared after `BLINK_FLASH_MS` - and paints
  them **dim green** on the keys before the mute colour, so the row doubles as the kit's meter (a
  muted voice makes no note, so it cannot flash).
  **Rev 2 (user: *"i have to put the selected channel track keyboard in octave 1 from KEYMODE to
  actually see the traffic... toggling MUTE mode ON should automatically show octave 1 ... exiting mute
  mode should set the keyboard back to the selected track keyboard octave"*)**: `seq4MuteSet` saves the
  live octave and snaps to `KEY_DRUM_OCT` (1) on entering, and restores it on leaving, and
  `keyOctTrackPoll()` is skipped while the page is up — otherwise the per-track octave would pin the
  row back and the page's own knob turns would overwrite the track's octave. The `OCTAVE` knob still
  walks up on the page to reach voices 48–51.

- [ ] **TAP TEMPO on SEQMODE4 `NEXT`** (requested 2026-12-13, added that day): *"would be nice to put
  a TAP TEMPO function on NEXT button when in SEQMODE4"*. `NEXT` had no job on the timing screen, so a
  press is now one beat of the tempo: `seqTapTempo()` (`SeqClock.cpp`) averages the **last four gaps**
  (bounce under 120 ms ignored, a pause over 2 s starts a new series, the first press only arms it) and
  sets the whole BPM **and its hundredths**, clamped 40–240 — so a steady tap at 123,4 lands on
  `BPM 123` / `DEC 40`, and one sloppy gap cannot throw the number. The press, not the click, is the
  beat. The header reads `Tap Tempo` while the series arms and `Tap 120,00` after a set tap, and the
  cells repaint; the strip labels the key **`TAP`** on this variant, and `NEXT` no longer sets the
  inherited KEYMODE2 `Sus` chord quality there. RAM only, like the tempo.
  **Fixed the same day** (reported: *"tapping tempo does not actually change the tempo, the
  information stripe says tap tempo but the tempo stays on 120"*): the series' "not armed" test was
  `tapGapN == 0`, and the arming press itself leaves that count at zero — so every press took the
  arming branch again and no gap was ever read. `seqTapTempo` now keeps a separate `tapArmed` flag.
  The arithmetic is checked on the host (120 / 90 / 160 BPM taps land, a 60 ms bounce is ignored, a
  pause over two seconds re-arms); the SC01 build compiles (787 543 B flash / 60 %, RAM 235 900 B /
  71 %). **Still not auditioned** — check that a slow 90 and a fast 160 both land, that the first tap
  only arms, and that a pause over two seconds starts over.

- [ ] **SEQMODE4 `NUDGE` was too sensitive** (reported 2026-12-13, fixed that day): *"the nudge knob
  in SEQMODE4 is a little too sensitive"*. Cause: the bend took **2 counts per BPM**, so on the
  panel's detentless `AS5600` knobs a light touch already crossed a whole BPM and a real turn pinned
  the `±12 BPM` clamp. Fix (`SeqClock.cpp`, `seqBendAdjust`): the rate is **4 counts = 1 BPM** — one
  detent is one BPM, and the leftover counts still carry in `bendRes`, so a slow nudge lands. The
  clamp, the hold and the spring-back are unchanged. The SC01 build compiles; **not auditioned** —
  check that a detent on `ENC6` in `SEQ 4` moves one BPM and that a slow push still adds up.

 (reported 2026-12-12, fixed that day): *"in CC mode, when
  recording a CC lane with smooth ON, i cannot properly record an new CC lane (Smooth is disturbing the
  recording, smooth should be applied after the recording)"*. Cause: the armed channel's lane still
  played back through the `SMOOTH` ramp while the take ran — about eight sends per step — and every one
  of those sends mirrored onto the knob's stored value (`encCcIncoming`). The take reads its value
  from that store, so the next knob count added its step to a ramp value instead of the position under
  the hand, and the lane recorded jumps. Fix (`Mot.cpp`, `motPoll`): a channel with a motion take armed
  sends its lanes without the ramp and without the mirror onto the knobs, so the value the take reads
  stays put; `SMOOTH` ramps again as soon as the arm clears, and the next step boundary restarts the
  ramp from the value on the wire. The SC01 build compiles; **not auditioned** — check that a take
  recorded with `SMOOTH` on reads back as the knob's own movement, and that the lane ramps again after
  the take ends.

 (reported 2026-12-11, fixed that
  day): a lane recorded on `ENC8` of `F4` replayed as the newly selected page's `ENC8` CC after a
  switch to `F2`. A lane now stores its own CC number (`Mot.cpp`: `MotLane::cc`, set when `DEST` is
  assigned or when a take writes the lane, sent by playback), and a knob turn outside a take only
  feeds the lane bound to the CC that knob sends now; a running take rebinds its lane, so the new
  page can still be recorded. The SC01 build compiles; **not auditioned** — check that the `F4` lane
  keeps sending its own CC after an `F2` switch, and that arm + turn on `F2` records `F2`'s number.

- [ ] **Halving a pattern restarted the playhead at step 1** (reported 2026-12-12, fixed that
  day): *"halving a pattern can also lead to a strange step jump behavior (the sequencer starts
  from the begining of the pattern instead of reading from where it was in the previous bar)"*.
  Cause: nothing moved the playhead when the length changed, so the next advance found it past the
  new end (`chStep >= phi`) and wrapped it to 0 — the pattern restarted, and with a loop armed on
  a bar the pattern covers, the clipped loop range (`seqPlayRange`) made that jump certain. Fix:
  new `seqPlayheadFoldToLen(ch)` (`Keyboard.cpp`, declared in `Keyboard.h`) folds `chStep` and
  `chStepShadow` into the new length when the change lands (`patLenApply` for `C#` / `D#`, a paste
  and its undo, and `seqPatLenAdjust` for the `LEN` dial), so step 13 of a 16-step pattern cut to
  8 carries on at step 5 — the same place in the bar. It also clears `advPrev`, so no TIE / GLIDE
  carries across the fold, and it leaves a looped bar that starts at or past the pattern end alone
  (those positions are legal there). The SC01 build compiles; **not auditioned** — check that
  halving while the playhead runs bar 2 carries on inside the bar instead of jumping to step 1,
  that doubling does not move it at all, and that the `LEN` dial behaves the same.

- [ ] **Halving a pattern left a bar loop playing all 16 steps** (reported 2026-12-12, fixed that
  day): `C#` set `LEN` to 8 and `SEQMODE3` echoed `Pattern 8 Steps`, but the pads still showed and
  read 16 steps. Cause: `seqPlayRange()` (`SeqClock.cpp`) returned the looped bar's full 16 steps
  whatever the length, and `headSounds()` keeps every step of a looped bar live — so with a loop
  armed on the bar under the hand the halve changed nothing on the pads and nothing in playback.
  Fix: the range is now clipped to the pattern length when the length runs through the looped bar
  (`if (l < patLen && h > patLen) h = patLen`); a bar that starts at or past the pattern end keeps
  its full 16 steps. Pads, recording pass length, swing parity and playback all read that one
  range, so they move together. The SC01 build compiles; **not auditioned** — check that halving
  16 → 8 with a loop on bar 1 darkens pads 9-16 and loops 8 steps, and that a 16-step pattern with
  a loop on bar 3 still plays all 16 of that bar.

- [ ] **A per-step OCT/TRANS was ignored on a MONO `STRUM` track** (reported 2026-12-12, fixed
  that day): the rake path in `Keyboard.cpp` built its notes from the stored chord and went through
  `shNoteK()` alone, so `stepOctM`/`stepTrM` never reached it — the only MONO type that ignored
  them. Fix: the STRUM branch now takes the ascending rake order from the stored notes, then runs
  each note through `stepPitchMod()` (step OCT gated by the modifier roll, step TRANS, `KLOCK`
  snapping the sum), the same transform the other MONO types use. The SC01 build compiles; **not
  auditioned** — check that a step with OCT +1 and one with TRANS −2 change the raked chord, and
  that `KLOCK` keeps it in scale.

- [ ] **A per-step TRANS went out of scale on an ARP track with `KLOCK` ON** (reported
  2026-12-12, fixed that day): holding a step and turning `TRANS` on a MONO track (`ARP`, `LEAD`,
  `BASS`, `ROOT`) produced semitones that the scale does not have. Cause: the MONO send sites in
  `Keyboard.cpp` added `stepOctM`/`stepTrM` **after** `shNoteK()`, i.e. after `klockSnap()`, so the
  snap never saw the per-step offset; POLY folds its per-step TRANS in before the snap and was
  already right. Fix: new `stepPitchMod()` applies the step's OCT (still gated by the modifier roll)
  and TRANS, then snaps the sum at both MONO sites — the single-note engine and the
  OVERDUB/RECORDED stack. The SC01 build compiles; **not auditioned** — check that a transposed
  step of an arp line lands on an in-scale pitch with `KLOCK` on and stays raw with it off.

- [ ] **Activating a bar loop cut the sounding bar** (reported 2026-12-12, fixed that day): turning
  a loop on jumped the playhead to the looped bar's first step, so the bar under the hand was heard
  cut in the middle. Cause: `seqAdvanceOnce()` (`Keyboard.cpp`) teleported `chStep[]` to `lo[]` on
  the loop-on edge (`!loopWasOn && lp`), and a loop on a bar past the pattern length was jumped into
  from inside the pattern. Fix: activation only changes the play range — the head keeps walking,
  enters the bar when it gets there, and a far bar is entered at the next pattern wrap; the loop-on
  edge is gone (`loopWasOn` now detects the disable edge only). Disabling still resumes at the
  shadow position. The SC01 build compiles; **not auditioned** — check that a loop turned on during
  a bar stops on that bar's next pass with no jump, and that a loop on bar 2–4 of a 16-step pattern
  starts at the bar line.

- [ ] **An open M2 page made SEQMODE4 look unreachable** (reported 2026-12-12, fixed that day):
  with the `DRUM PATTERN` page open on a drum track, a double tap on `SEQ` did set the variant to 4
  but the encoder row kept the page's eight knobs and the header kept reading `DRUM PATTERN`, so the
  timing row (`NUDGE` / `BPM` / `DEC`) and the `SEQUENCER 4` label never appeared. Cause: the page
  contexts test `modeBase` and the track type only (`drumTrackCtx()` and its siblings ask
  `modeVariant != 3`), and `modeOnEvent()` dismissed the ARP / BASS / strum pages but not the other
  five or the DRUM page — a `channel / TRACK / TYPE / mode` switch was documented to close them, and
  a variant change was not. Fix: new `seqPageDismissAll()` (`Events.cpp`) closes every SEQMODE M2
  page and lands the radio back on `STEPS`, and `modeOnEvent()` calls it whenever the family **or**
  the variant changes. The SC01 build compiles; **not auditioned** — check that a double tap on `SEQ`
  from the open drum page lands on the tempo row, and that `M2` there opens the page again.

- [ ] **The unreleased working tree builds but has never been flashed or heard**
  (2026-12-03): the uncommitted
  batch — `M3`'s own four CC-page `FLAVOR` memories (24 slots, repacked to 8 bytes at
  `2184..2191`, magic `0xD1`), the latched `CC CONFIG` toggle, the `ENCMODE 4`
  flavor-hint line, `SEQMODE 3`'s tempo fraction, the `SEQMODE 4` tempo decimals, the
  halved tempo knobs and the centred grid labels — **compiles** for the shipped SC01
  target (`esp32s3:USBMode=default,CDCOnBoot=cdc`: exit 0, 744283 B flash / 234052 B
  RAM / 93628 B free for locals) and `tools/header_lint.py` reports **0 findings**
  (9 `note wide:` information lines), but none of it has been flashed or heard. Flash
  it, then audition on the panel: `F2` must keep its own flavor on `CC1..16` while the
  M3 group keeps `ENV` on `CC21..36`; `PREV` in `ENCMODE 3` must latch the page and survive releasing `ENC`;
  the info stripe must read its hint; and `120,87` must stay on screen while the clock
  runs at 120.87. On the **first boot over a board carrying an old save**, watch the
  one-time `0xD0` → `0xD1` flavor migration: the twelve old flavors must land in the
  default group and the M3 pages must start as `DIALS`.

- [ ] **Hardware audition queue — the `Beta` rows of `docs/status.md`** (each is
  compiled and documented but has never been heard): CC motion record (4 lanes per
  channel — `REC` arm on `SEQ 1/2` and on `ENC`, one pass per lane's own `LEN`,
  `SMOOTH` ramps, `ENC 7` erase/undo, lane bars on `SEQ`); the hold-`M2` overdub layer
  panel (mute/erase/undo/redo/reset, layers 1–4 picked per pass); live record
  `LISTEN = NOTE` arp capture with `PLAY = RECORDED` and `OVERDUB = ON`; the `DRIFT`
  page; `EXT IN` over 5-pin DIN (notes only); and `KEYMODE 4`'s phrase templates with
  the cadence band selector.

- [ ] **ENCABLETONMODE — the link never comes up on the bench** (reported 2026-11-05): the
  overlay opens (`Live Mode On`, pads blue) and every clip press answers `Link Down Check MIDI`,
  so nothing ever answers `HELLO` even though Live's monitor shows the frames. The firmware
  send/receive path is verified (handler installed once, `linkPump` / `linkTick` called from
  `pollSeqClock`, 200 ms for 5 s then 1 s), so the silence is on the Live side: the surface's
  **Output** port, its **Input** port (or another surface owning that port), or the script not
  loading at all (needs Live 11+). Read Live's own log before changing firmware; `Remote
  Scripts/` stays frozen.

- [ ] **ENCABLETONMODE — audition against Live** (implemented 2026-11-04, see
  `docs/modes/link.md`): install `Remote Scripts/Teensy2048/`, flash, then check handshake
  (`Live Mode On`), clip LEDs, single fill + scene fill, launch/stop/quantisation, the
  parameter pages on a device, the mixer fallback, and EXT clock still running with the
  bridge alive. Open questions from the build: whether `device.parameters[1:]` is the right
  page for a v1 (racks and Max devices may need bank scraping), and whether Live's
  `is_triggered` blink rate reads well against the 30 ms LED refresh.

  **Both items are blocked in this checkout**: `Remote Scripts/Teensy2048/` was not
  imported (`PORT_NOTES.md`), so they need either the `~/Desktop/Teensy2048` checkout
  or a restored copy of the script.

## 🚿 Hygiene (quick fixes, anytime)

- [ ] **Commit the recovered tooling.** `tools/header_lint.py` and
  `tools/genre_data/` (the corpus scripts behind the generated `genre_data.h`) are back
  in the folder but **untracked**, and several documents cite them (`build.md`,
  `status.md`, `faq.md`, `cheatsheet.md`, `limitations.md`, `style-guide.md`, and this
  file) — a fresh clone would again have the header check and the data pipeline missing.
- [ ] **`Remote Scripts/Teensy2048/` is missing** for the same reason, and it is the
  only way to close the two `ENCABLETONMODE` items above.
- [ ] **Teensy local-variable headroom is thin** — `PORT_NOTES.md` (*Build status*)
  records RAM1 with **17,984 B free for locals** on the Teensy 4.1 build, and the CC
  motion lanes took ~5.3 KB of it. Re-measure before the next RAM-hungry feature.

## 🧊 Backlog — features (frozen until Active is empty)

### SEQ editing & workflow (`Keyboard.cpp` / `Display.cpp`)

- [ ] **Euclidean sequencing** — Euclidean rhythm as a step-writing tool (dedicated pad gesture). **Partial:** GNR8 `ALGO=EUCLID`, LEAD's optional Euclid and COMP/HITS on-positions already cover the generation side; only the dedicated step-writer gesture remains. `bjorklund.h` + `Gen.cpp` provide the Bjorklund/Euclidean placement primitive to reuse.
- [ ] **Split main screen: encoder part vs button part** — divide the main screen into two zones (encoder grid, control-button grid). When an encoder is tweaked or a button is used, temporarily enlarge that part and show the encoder's full name + value, or the accessed button function, then fall back. Today: 4x4 encoder grid y16–40 + button rows y54/62 (`Display.cpp:38`), transient feedback via `headerShow()` (`Display.cpp:502`). Related: on-device legend/help overlay — big temporary legend of the current mode/variant/overlay bindings, same enlarge-then-fall-back idea.
- [ ] **Multi-level undo** — 3–4 snapshot ring buffer instead of the one-level M3-hold. **Partial:** the layer overlay already ships 8-slot undo/redo stacks (`layStack[2][8]`); only the global M3-hold ring remains.
- [ ] **Dead value encoders on open M2 pages** (parked 2026-11-01 from Active, scoped check done) — those knobs live only in the `ed != 0 && stepEditOn` branch and every M2 page turns the M1 radio off: **GNR8** loses ENC5/6/8 (GATE/VEL/PROB), and also on an armed F sub-page, whose branch sits before the generic one and swallows the row with `any = true`; **LEAD**, **HARM** and **COMP** lose only ENC8 (PROB); **SKANK** owns all eight and **DRUM**'s base row owns all eight, so neither needs work. GATE/VEL are genuinely unbound for POLY tracks (`seqGe` needs `SEQ_TRACK_MONO`, `stepEditCtx()` gates the adjust), so HARM/COMP only need the PROB path. Template is the ARP page fix: an `ei == 4 || 5 || 7` branch guarded by `arpSlotAt(...) < 0`. `Events.cpp`
- [ ] **`Config.h` — consolidate scattered constants** — (`Keyboard.h`, `Chords.h`, inline magic numbers).

### Melodic generation — shared modules (`Gen.cpp` / `SeqClock.cpp`)

- [ ] **Articulation-state engine** — 4-state machine (legato/tenuto/staccato/marcato) with transition weights; generates articulation pattern first, then fills pitch/timing. Shared by LEAD (sax/trumpet fall/doit/shake), POLY STAB/COMP (horn stabs, piano comp), BASS (walking articulation). Articulation page on M2 for applicable types.
- [ ] **Interval-transition grammar** — weighted interval table (1st/2nd order: last interval + direction → next interval + direction). Hard constraints: leap recovery (stepwise opposite), tendency-tone resolution, no same-direction leap chains. Style tables (JAZZ/BLUES/CLASSICAL) in PROGMEM (~120 bytes). INTERVAL STYLE knob morphs stepwise ↔ leap-heavy. Used by LEAD, BASS WALKING, GNR8.
- [ ] **Two-level contour** — bar-level ARCH/DESC target + step-level local walk with pull toward bar target (overshoot/enclosures). ARCH/DESC = structural tones per bar; WALK = local layer. No new knobs, structural change in Gen.cpp. Shared by LEAD, BASS WALKING, GNR8.
- [ ] **Cadence-aware phrasing** — feed Key4 cadence scores (CADENCE term, ii–V/V–I at bar ends) into rest/articulation/density generators: raise rest prob after stable-tone cadence, lower mid-phrase. PHRASE knob (0–100) scales cadence clustering. Shared by LEAD, BASS, any phrasing engine.
- [ ] **Directional memory / balance** — running up/down accumulator over sliding 4–8 steps; threshold exceeded → bias toward opposite direction. BALANCE knob (0–100) controls pull-back. Shared by LEAD, BASS WALKING, any melodic line.
- [ ] **Starting-note grammar** — phrase-open constraint: START ∈ {stable (1/3/5), tension (2/4/7), any}. One-shot at phrase boundary. Shared by LEAD, BASS.
- [ ] **Register-band** — moving pitch window (e.g., 5th wide) whose center drifts by slow LFO/rule (center up step every 4 bars, down third every 8). Notes chosen freely within band; band constrains, FOLLOW resolves. Shared by LEAD, BASS, POLY counterline.
- [ ] **Rhythm templates** — clave/tresillo families, Euclid + syncopation transform, tresillo/clave families. Shared by GNR8, ARP, BASS RIFF, POLY COMP/HITS, STRUM, COMP stabs. RHYTHM TEMPLATE selector + SYNCOPATION knob.
- [ ] **Density envelope** — shaped note-count curve over pattern (e.g., 1,3,6,2 notes/bar following a shape), not flat FILL. DENSITY as structural gesture. Shared by GNR8, LEAD, POLY COMP, any engine.
- [ ] **Approach / tendency resolution** — chromatic/scale approach into target note (chord root, next chord tone). Shared by BASS APPROACH, LEAD tendency tones, FOLLOW MAP.
- [ ] **Corpus / persistent pool** — CORPUS: embedded style transition table (style fingerprint), CORPUS selector + COHERENCE knob. POOL: persistent 64-step pitch pool, RESEED gesture, FILL/PROB/TIE shape expression. ALGO = CORPUS/POOL in GNR8.
- [ ] **Factor Oracle / motif recombination** — buffer recent input, build suffix graph, playback walks forward links (coherent) or suffix jumps (recombined). COHERENCE, LENGTH, FREEZE. Extends HAND recording.
- [ ] **Contrapunk RULES MAP** — FOLLOW MAP = RULES: score candidates against voice-leading ruleset (no parallel 5ths/8ves vs feeder, resolve tendency tones, stepwise preference). Replaces NEAR/ROOT/DEG/IVL/CT/GD when engaged.
- [ ] **SCRAMBLE hybridization** — M2 page: SRC A / SRC B (tracks/slots), BLEND (0=A, 100=B, mid=interleave), RESEED. Two-source segment recombination.
- [ ] **Call-response scheduling** — machine↔human (listen window, quote/vary input, prompt on silence) and machine↔machine (track A phrase → track B response → track A response). Short-term memory of recent input. Builds on HAND timing.
- [ ] **Silence-first / gap-fill** — generate rest pattern first (rhythmic grammar / Euclid), then fill sounding steps. SILENCE_FILLER role: detects gaps in feeder, fills with role (stab/pad/riff). UNISON_DOUBLER: mirrors feeder transposed/thickened.
- [ ] **Harmonic rhythm** — POLY track generates *when* chords change (1/bar, 2/bar, 3+1, late) not *what* they are. Acts on another track's chord timeline (HARM/KEYMODE4).

### POLY track types (extend `SeqPolyType` / ENC7)

- [ ] **STAB** — short syncopated hits, short gate, octave-doubled (horn stab, brass hit). Uses articulation-state + rhythm templates.
- [ ] **COMP + INV_CYCLE** — POLY+COMP/HITS with INV_CYCLE knob rotating voicing per hit (reuses VOICE/OCT/DEG/INV). Piano comp with moving inversions.
- [ ] **STRIDE** — LH stride (root/5th/octave) + RH comp; two sub-patterns, split point. LH pattern generator (root/5th/octave/stride/walking) + RH comp from feeder.
- [ ] **FUGUE** — subject + imitative entries (tonal answer/inv/aug/retro) at entry intervals. Four-table Markov (CountGen: phrase position × harmonic interval × prev melodic interval × current bass interval) for voice-leading. M2 page: subject source, entry interval (4th/5th/8ve), transformation depth, density/strictness.
- [ ] **COUNTERLINE** — 2nd FOLLOW voice w/ independent contour + Contrapunk RULES MAP for voice-leading. COUNTERLINE page.
- [ ] **SILENCE_FILLER** — detects gaps in feeder, fills with role (stab/pad/riff).
- [ ] **UNISON_DOUBLER** — mirrors feeder transposed/thickened (octave/fifth/section).
- [ ] **CALL_RESPONSE** — alternates phrases with feeder (two-track alternation engine).
- [ ] **HARMONIC_RHYTHM** — generates *when* chords change (1/bar, 2/bar, 3+1, late) not *what* they are. Acts on another track's chord timeline.

### MONO track types (extend `SeqMonoType` / ENC7)

- [ ] **BASS: WALKING** — quarter-note line, approach notes into chord changes (uses interval grammar + two-level contour + cadence phrasing + approach resolution).
- [ ] **BASS: APPROACH** — chromatic/scale approach to next root on beat 4.
- [ ] **BASS: PEDAL** — hold root under changing chords.
- [ ] **BASS: RIFF** — repeating rhythmic figure (Euclid + density + rhythm templates).
- [ ] **LEAD: ARTIC_STATES** — articulation-state engine (legato/tenuto/staccato/marcato + pitch-bend for fall/doit/shake/growl). M2 page: articulation params.
- [ ] **Turing Machine arpeggio** — shift-register + mutation-probability generator available as an option inside existing MONO/POLY engines (ARP, BASS, LEAD, POLY): 8–16 step loop that slowly mutates; mutation knob controls drift rate. GNR8 algo variant or generator page option.
- [ ] **L-System melody generator** — fractal rewrite rules (A→AB, B→A) mapped to pitch/velocity; self-similar structures. GNR8 algo variant or generator page.

### Generator algos (GNR8 / shared)

- [ ] **GNR8: CORPUS algo** — third ALGO alongside CLASSIC/EUCLID. Embedded small corpus transition table (style fingerprint) for "stochastic without random". CORPUS selector + COHERENCE knob (blend corpus vs. uniform).
- [ ] **GNR8: POOL algo** — persistent pitch pool (64 steps) across generate passes; RESEED gesture regenerates pool; FILL/PROB/TIE shape expression. ALGO = POOL.

### Ensemble & scheduling engines

- [ ] **Real-time harmonizer (COUNTER mode)** — POLY track listens to live keyboard (or another track's live output) and generates species counterpoint (1st–5th species + CANON toggle) in real time. Feeder = live input channel.
- [ ] **Rhythm-first engine** — generates rhythmic phrase first (clave/tresillo, Euclid + syncopation), then assigns pitches by separate rule (highest pitch on longest note, stepwise through rhythm). Pitch demoted to filler.

### Harmony & chord generation (`Key4.cpp` / `Chords.cpp`)

#### Progression editing

- [ ] **Per-chord length** — adjust how long each chord in the progression is held (individual step length, not uniform).
- [ ] **Insert chord** — insert a chord at a position within the progression, shifting the rest.

#### Modulation

- [ ] **Record scale or key change** — capture scale/key changes as they happen (automation over time). Extend with a per-bar key/scale map (16 slots): playback resolves KEY/SCALE per bar (FScale lookup in `Chords.cpp`, send path in `SeqClock.cpp`), enabling generator-driven modulation (pivot chord then re-key). Scale tables in `Chords.cpp` (`kScalePat`, `kScaleName`), KeyLock/key state in `Chords.h`/`Key4.cpp`.

#### Chord-gen scoring (`Key4.cpp`)

- [ ] **Chord-gen: tension trajectory** (a curve, not a knob bias) — replace the
  flat **TENS** bias with a positional target: **RISE** (build to bar 3–4) ·
  **ARCH** (peak mid, resolve) · **FALL** · **FLAT**; each candidate's tension
  is scored against the target *for that position* instead of against a fixed
  value. Same curve as **Energy-arc automation**, which automates TENS/MOTION/
  SURP per bar — one implementation, two surfaces
- [ ] **Chord-gen: motivic repetition** — extract the opening 2-chord cell and
  reuse it later, diatonically transposed or functionally (same degrees, other
  voicing), with probability **REPEAT**. Human progressions are cells
  (I–V | vi–IV | I–V | IV–I); a pure chain makes every chord novel and nothing
  composes. The storage half is the **Motif capture** item below
- [ ] **Chord-gen: tension metric** — *prerequisite to the trajectory below*, not
  a second item: a per-candidate **tension number** the curve can aim at (borrowed
  tones, tritone/♭9 against the key centre, bass leap, degree distance from the
  previous chord, dominant-function saturation). Today **TENS** is not a tension
  level at all — it is the gate that *opens the borrowed window* (`scorePc`:
  `t <= 33` returns 0), so there is nothing yet to compare a positional target
  against. Instrument first, then **Chord-gen: tension trajectory**
- [ ] **Chord-gen: positional SURP** — gate surprise by position: ≈0 at the
  phrase head, rising through the phrase, highest just before the cadence
  (where a deceptive move is musical), 0 on the final chord — replacing the
  uniform hashed noise **SURP** adds today (`scorePc`'s `sp` block)
- [ ] **Chord-gen: cadence spill on the weights, not on the type** — between band
  centres keep `planRollType()`'s type **deterministic** (the backward pass needs
  exactly one landing) and put the in-betweenness in the *terms*: at 62 the plan
  is AUTHENTIC while ~30% of the DECEPTIVE pair weight rides along, collapsing to
  zero at 25/50/75. Rolling the type probabilistically would make the same knob
  position land somewhere else on the next generation — the dead-knob complaint
  inverted (non-repeatable instead of inert)
- [ ] **Chord-gen: functional grammar filter** — hard rejects *before* ranking,
  not down-scores: V→IV at a cadence (retrogression), two dominant-function
  chords in a row, a predominant that never resolves, an unprepared borrowed
  chord. Today such moves are only cheaper candidates (trans matrix × voice
  leading), which is how the absurd ones still get picked
- [ ] **Chord-gen: bass-line-first generation** — second engine beside the
  chain: write the bass first (reuse the **Two-level contour** idea — ARCH/DESC
  bar target + local walk), then harmonize each bass note from the genre matrix
  restricted to the chords that contain it. Linear bass motion is the main thing
  that makes harmony read as written rather than rolled
- [ ] **Chord-gen: voice leading as a hard window** — forbid parallel
  fifths/octaves outright (today a ×0.8 dent in `scorePc`), prefer common
  tones, cap inner-voice leaps at a fifth, and track the **bass** as its own
  line (stepwise/arpeggiated, no random octave jumps) — the difference between
  a progression that sounds played and one that sounds assembled
- [ ] **Chord-gen: "why this chord" diagnostic** — a readout on the proposal
  screen naming the terms that dominated (e.g. `V→IV · SURP 80 > grammar`) so
  the weights get tuned from evidence instead of guesswork. Debug-facing, but
  it is what makes the rest tunable in one sitting rather than by ear-memory
- [ ] **Chord-gen: corpus-derived transition weights** — replace the
  hand-authored `genreTable` matrices with transition counts from a small
  corpus (MIDI chord files or roman-numeral lists, ~50 tunes per genre); the
  biggest quality jump available with no new hardware. Feeds / supersedes
  **Per-genre substitution tables** below
- [ ] **Markov order-2 chord transition** — extend Key4 genre scoring to use previous 2 chords (bigram → next) instead of unigram; captures cadential function (ii–V–I as unit). Transition tables per genre; Key4.cpp scoring.
- [ ] **Beam-search 4-bar phrase proposal** — score whole spans; "propose a phrase" long-press. **Partial:** `planBuild()` backward planning pass already shipped with the phrase templates; only the long-press gesture is missing.

#### FOLLOW & motif

- [ ] **FOLLOW approach tones** — new per-step modifier (semitone/scale approach into the next chord tone), reusing the PROB/BRW machinery (`SeqClock.cpp` FOLLOW map + per-step attributes in `Keyboard.cpp`).
- [ ] **FOLLOW variations** — inversion-aware NEAR, BASS rhythmic independence (HAND-style empty-step resolution), octave/register contour, tiered fallback (buffered feeder chord → pending → last-known), second-follower chain with recursion guard.
- [ ] **Motif capture** — (storage half of *Chord-gen: motivic repetition*) snapshot a 4-bar phrase as a motif; transpose/repeat per track with a "repeat every N bars" flag (new `Motif.h/cpp`; today: 16-step loop + one-level undo).
- [ ] **Energy-arc automation** — per-bar envelope automating the KEYMODE4 TENS/MOTION/SURP knobs over the pattern length (build/drop); the same curve as *Chord-gen: tension trajectory* — one implementation, two surfaces.
- [ ] **Per-genre substitution tables** — (see *Chord-gen: corpus-derived transition weights* for deriving instead of authoring them) replace fixed `subSw[7]` (`Key4.cpp:689`) with per-genre tables like the transition data, gated by SURP + function state; add tritone sub and modal interchange (borrow from parallel minor) as first-class substitutions.

### ENCMODE (encoder/CC mode, `Events.cpp` / `Bindings.cpp` / `Display.cpp`)

Nothing open here: **Knob motion recording** — four CC automation lanes per channel,
recorded off the knob sends and replayed with the pattern — shipped 2026-11-28
(`Mot.h/cpp`, [ADR 0010](adr/0010-cc-motion-lanes.md)). See *Done* below; its audition
is queued in *Active*.

### Testing & tooling

- [ ] **Host-side unit tests for the pure logic (chords/genre/bjorklund)** — prerequisite before any `Events.cpp` dispatch refactor. Then migrate dispatch incrementally (one binding group at a time, e.g. ENCMODE CC banks first; verify with the `logSets()` serial dump + on-hardware testing per group) instead of a big-bang BindingResolver/DSL rewrite. **Partial:** the host harness already exists (drum style checks 41/41, u8g2 dial render on host); only the chords/genre/bjorklund suites are missing.

## 💡 Parking lot (raw ideas, unsorted)

- Chord anticipation — chord changes on the "& of 4" instead of the downbeat (`SeqClock.cpp` advance path). Researched 2026-10-22: the FOLLOW mechanism reads the feeder's current playhead (`fstp = chStep[fx]`), the listener's own steps gate the rhythm — anticipation would need lookahead + a timer drain (like `gateOffAt`/`compQ`); user put it in the freezer ("not what I thought it would be")
- Optional SD-card save for patterns/progressions (Teensy 4.1 slot; RAM-only by design today)
- **Carrier PCB 1 (front panel) — designed, not built** (2026-12-08): `Hardware/top_PCB/`
  generates the 190 × 110 mm passive panel — 42 electrodes (16 steps, 16 piano
  whites + controls, 10 offset black/mode keys) on 4 × 1×12 headers, 50
  reverse-mounted SK6812MINI-E with a 100 nF cap each and one 330 Ω data resistor,
  8 × Ø4 magnet holes, display window — from
  `mech.json` and verifies it with the KiCad 9 CLI. Before any of it matters the
  1:1 sheet has to be checked against the real plate (`python3 gen_carrier.py`,
  then print `fitcheck-1to1.pdf`), and the routing/enclosure is the ProtoFlow step
  in `Hardware/top_PCB/PROTOFLOW-BRIEF.md`. Firmware is untouched until the board
  exists: `kLedForPad` is written but must not be flashed against the current panel
  (see `hardware.md`). PCB 2 (AS5600 ×8, TCA9548A, MPR121 ×4, SC01 connectors) is
  the next board and reuses the same datum; it now has a start in `Hardware/bottom_PCB/`
  (module footprints read off the product photos, the placements, the sockets for
  J1–J5 and a 1:1 sheet, DRC clean) — the module pad positions still need calipers,
  and nothing is routed, powered or connected to the Teensy yet.

## ✅ Done (ticked items; prune occasionally)

- [x] **EXT clock jitter when a button is touched** (user: "if i send a midi clock from ableton, each time i touch a button, the sequencer feels wobbly, i can clearly hear some beat jitter"). In EXT sync uClock measures the external tempo and phase lock from `micros()` inside each `clockMe()`, which on SC01 ran only when `loop()` polled `usbMIDI.read()`. A button event that repainted the panel held `loop()` for some milliseconds, so several 0xF8 ticks were read together and the external tempo jumped. `UsbMidiShim.cpp`: the TinyUSB receive hook `tud_midi_rx_cb` (high-priority USB task) now drains the endpoint into a 64-packet software ring; a 0xF8 calls the registered clock handler at arrival, other packets are read by `usbMIDI.read()` in loop as before. `UsbMidiShim.h`: `rxDrain()`. `SeqClock.cpp`: CLKGAP/CLKBURST diagnostics moved from `midiClock()` to `pollSeqClock()` (the USB task must not wait on `Serial`). Compiled; not flashed (no board); 2026-12-16
- [x] **DRUM lane OFF not saved (boots as VARY)** (user: "i set percution lane on OFF SEQMODE4 REC and ENCmode4 REC = next reboot percussion lane is still set to VARY"). The lane enum is A=0, B=1, VARY=2, OFF=3, but the EEPROM stores A=0, B=1, OFF=2, VARY=3. `seqCfgSave` only mapped VARY to 3 and left OFF (=3) as 3, so OFF and VARY both saved as code 3 and the loader read both back as VARY. `Keyboard.cpp`: the save now maps VARY to 3 and OFF to 2; load unchanged. Block length stays 1440. Compiled; not flashed (no board); 2026-12-16
- [x] **DRUM: M2 F-page labels + explicit encoder captions** (user: "where
  are the knobs that allow REPEAT/SKIP/SWAP/PUSH/ROLL/DROP ... buttons labels
  on screen for M2 F-pages are not correct, labels for encoders are not
  explicit"). The seven VARY moves are not knobs: VARY chooses them itself;
  the knobs are Vary amount (F2 VARY row 1, ENC1..4), Vary probability (F2
  row 2, ENC5..8) and the Vary 1st-half switch (F1 GROOVE row 2, ENC5..8).
  `Display.cpp`: added the missing DRUM page branch to `ctrlLegend()` (F row
  now `GROOVE / VARY / FILL % / MOTION %`; before it fell through to
  `M1/M2/ACC/PROB`), added the armed drum set to `writeLegends()` (panel fill),
  and made every DRUM encoder caption explicit: `GENRE/VAR/FILL %/MOT %`,
  base row 2 `KICK LN/SNARE LN/HAT LN/PERC LN`, F1 row 2 `KICK 1ST/SNR 1ST/
  HAT 1ST/PERC 1ST` with values `LOCKED/OPEN`, F2 row 1 `KICK AMT/SNR AMT/
  HAT AMT/PERC AMT`, F2 row 2 `KICK %/SNR %/HAT %/PERC %`, F3 row 1
  `KICK F%/SNR F%/HAT F%/PERC F%`, F3 row 2 `SNARE 2`, F4 row 1
  `KICK MOT/SNR MOT/HAT MOT/PERC MOT`; DRUM track with the page closed F row
  now `--- / RATCH / ACC / PROB` on the OLED (`--- / RATCHET / ACCENT /
  PROBABILITY` on the SC01 panel; was `M1/M2/ACC/PROB`). `ScreenPanel.cpp`
  `kFullNames` spells the tokens out on the panel; `Events.cpp` announces
  `Kick 1st Open/Locked`; `tools/screen_states_preview.html` follows.
  **Follow-up 2026-12-16** (user: "didn't we agree not to use abbreviations
  anymore?"): the panel table now gives whole words only — `VAR` =
  `VARIATION` (was `VARIANT`), `PERC` = `PERCUSSION`, `1ST` = `FIRST HALF`,
  `PROB` = `PROBABILITY` — and `ScreenPanel.cpp` wraps a caption wider than
  the 108 px column onto a second line (value dropped to `y+30`) instead of
  cutting it; `tools/screen_states_preview.html` mirrors both. The 128x64
  OLED keeps its documented short codes (`docs/glossary.md`). Docs updated
  (moves-not-knobs note + labels) in `docs/reference/drum_styles.md`,
  `docs/generators/drum-styles.md`, `docs/modes/drum.md`,
  `docs/reference/display.md`, `docs/status.md`, CHANGELOG. SC01 compile
  exit 0; lint exit 0; not flashed, not viewed. 2026-12-16

- [x] **DRUM: VARY adds snares again, clear gap, anchors hold** (user: "now
  vary adds no snares at all"). `DrumVary.h`: SNARE copy moves (REPEAT /
  PUSH / PULL) now place the copied hit on the nearest empty, anchor-free step
  in their direction with 2 clear steps around it in the whole looping line
  (`drumVarySnareSlot`, `drumVaryGapLine`, `drumVaryNear`); ROLL stays
  blocked; anchors hold; no close snare doubles; added hits survive Snare 2 at
  100 % and never push an anchor out. Counts: SNARE varies on 35/41 styles and
  adds a snare on 32/41 (JUNGLE/DNB included); 158/164 lane lines differ from
  line A, 79/131/69 fewer/more/moved hits, 41/41 styles vary, 474/492 alt
  chops differ, 151/164 lanes change steps 0..7 with switch ON. Host check
  **20739 checks, 0 failures**; SC01 compile exit 0 (815 147 B / 62 %, RAM
  244 836 / 74 %, 82 844 free locals); lint exit 0; not flashed, not heard.
  Docs updated. 2026-12-15 (supersedes the no-snare rule in the entry below)

- [x] **DRUM: VARY anchor kicks/snares hold + no VARY-added close snare +
  Snare 2 100 %** (user: "even worse : now the vary option can even cancel an
  anchor, and still have too many consecutive snares"). `DrumVary.h`: lane
  flags `DRUM_VARY_KEEP_CORE` / `DRUM_VARY_SNARE_GAP`; the lowercase core hits
  of line A on KICK / SNARE are anchors always (any amount, pass, 1st-half
  switch); steps 0..7 locked too when the switch is OFF; switch ON moves may
  change steps 0..7 except kick/snare anchors; on SNARE no written hit within
  2 steps of another hit and ROLL blocked, so VARY adds no close snare
  (JUNGLE/DNB snare stays line A; hats/perc/kick non-anchor still vary: 130 of
  164 lane lines differ, 79/99/65 with fewer/more/moved hits, 41/41 styles
  vary, 390/492 alt chops differ). `drumSnareThin` now compares kept output
  hits, `DRUM_SNARE2_DEFAULT` = 100, `SEQ_S2MARK = 2` at `b[1261]` (old marker
  1 / no marker -> 100 %), block 1440 bytes. Host test **16978 checks, 0
  failures**; SC01 compile exit 0 (814 711 B / 62 %, RAM 244 836 / 74 %, 82
  844 free locals); lint exit 0; not flashed, not heard. Docs updated. 2026-12-15

- [x] **DRUM: anchor accents + manual edits survive VARY / style changes**
  (user: "the anchor kicks and snares should always be accentuated, if i set a
  new manual step or an accent, a probability setting or even a new sequence
  for another drum voice, vary or changing the genre will erase and forget
  what changes were made"). `Drum.cpp`: every lowercase core hit of the KICK
  and SNARE lanes always accents (on a VARY line only where line A has a hit,
  so VARY-added hits stay unaccented unless MOT rolls them; uppercase ghosts
  are not auto-accented; four-floor and BREAKS/FUNK snare accent stay).
  Manual overlay RAM (`dManNoteOn/Off`, `dManAccOn/Off`, 8 KB) via
  `drumManualNote` / `drumManualAccent` (Drum.h), called from `stepDrumToggle`,
  `stepAttrToggle` and `liveRecAppend`; `drumBake` merges notes + accent over
  the style result. `Keyboard.cpp` `stepDrumWriteTo` keeps the step's
  probability gate mask and ratchet row across the bake. Genre / lane /
  FILL-MOT-VAR / VARY loop re-chop now keep manual edits (RAM only). Host
  check still **17531 checks, 0 failures**; SC01 compile exit 0 (814 391 B /
  62 %, RAM 244 836 / 74 %, 82 844 free locals); lint exit 0; not flashed, not
  heard. 2026-12-15

- [x] **DRUM: VARY moves act on all unlocked hits; Snare 2 catches close
  doubles** (user: "very regularly i still have 2 consecutive snares (vary
  snares that fall on steps 4 6, 12 or 14, this should be really rare events)
  also i still do not see REPEAT, SKIP, SWAP, PUSH, ROLL, DROP").
  `DrumVary.h`: anchors are only the locked first half (steps 0..7 while the
  1st-half switch is off), so the unlocked steps 8..15 carry all seven moves
  (REPEAT, SKIP, SWAP, PUSH, ROLL, DROP, PULL) and no dense-lane fallback is
  needed; with the switch ON there are no anchors. `drumSnareThin` now drops a
  hit that follows another within 2 steps (1 = 16th, 2 = 8th: 4 & 5, 4 & 6,
  12 & 13, 12 & 14); default 90 % (`DRUM_SNARE2_DEFAULT` in `Drum.h`,
  `Drum.cpp`), `drumSnare2Set` bad value -> 90. EEPROM `Keyboard.cpp`:
  `b[1261] = SEQ_S2MARK = 1` marks the packed Snare 2 value real; old saves
  without the marker get the default 90 %, block stays 1440 B. Host check
  rewritten rules + direct checks for all seven moves: **17531 checks, 0
  failures** (164/164 lane lines differ, 492/492 alt chops, 131 fewer / 137
  more / 116 moved hits, 161/164 lanes change in 0..7 with switch ON).
  Review sheet sample lines regenerated; docs + CHANGELOG. SC01 compile exit 0
  (813 643 B / 62 %, RAM 236 644 / 72 %); lint exit 0; not flashed, not heard.
  2026-12-15

- [x] **DRUM: Snare 2 knob (lower chance of 2 consecutive snares)** (user: "we
  should also add a knob to lower the probability of 2 consecutive snares").
  `DrumVary.h`: `drumSnareThin(in, pct, rng, out)` drops a hit that directly
  follows another hit (line loops, so step 0 follows the last step) with `pct`
  % chance. `Drum.cpp`: `dSnare2[16]` (0..100, default 0), `drumSnare2Adjust`
  (`encDrain`), `drumSnare2` / `Set` / `Of`; `drumBake` thins `lp[DRUM_SNARE]`
  before the phrase roll (works on A, B and VARY). UI: M2 F3 FILL% page row 2
  ENC5 (`Events.cpp` prm 70, header `"Snare 2 %u%%"`, `Display.cpp` label
  `SNR2`). EEPROM: 7 bits packed in genre bits 6..7 and VAR bits 2..6
  (`Keyboard.cpp` save/load masks + rebuilds; block stays 1440 B, old saves
  read 0 %). Host check adds Snare 2 rules: **18537 checks, 0 failures**. Docs +
  CHANGELOG; SC01 compile exit 0 (813 695 B / 62 %, RAM 236 644 / 72 %); lint
  exit 0; not flashed, not heard. 2026-12-15

- [x] **DRUM: VARY uses line A, F1 knob opens steps 0-7** (user: "vary has
  nothing to do with lane B we should have a knob on M2-F1 to also allow
  changes/vary on steps 0-7"). `DrumVary.h`: `drumVaryLine(a, seed, amount,
  firstHalf, out)`; base = line A (VARY 0 = line A), line B not read; anchors =
  line A hits; steps 0..7 of every bar locked while `firstHalf` is false (locked
  steps are anchors); dense lane = no empty unlocked step in line A, anchors =
  beat hits (0/4/8/12) of line A; copy moves from anchors keep the anchor and
  add a lowercase hit. `Drum.cpp`: `dVaryHalf[16][4]`, `drumLineVaryHalfAdjust`
  (`detSlow`, clamped 0/1), `drumLineVaryHalf` / `Set` / `Of`; `drumBake`
  passes line A + half flag. F1 GROOVE page row 2 `ENC5..8` = per-lane Vary
  1st-half switch (`Events.cpp` prm 60..63, header `"Kick Vary 1st ON"`,
  `Display.cpp` labels ON/OFF). EEPROM: bit7 of fill byte `b[762+i*4+l]`
  (`Keyboard.cpp` save/load, block stays 1440 B, old saves read OFF). Host check
  `tools/drum_vary_test.cpp` rewritten: **18390 checks, 0 failures** (41/41
  styles vary, 164/164 lane lines differ from A, 492/492 alt chops, 7/7 dense
  lanes change, 159/164 lanes change in 0..7 with switch ON). Docs + CHANGELOG;
  SC01 compile exit 0 (813 099 B / 62 %, RAM 236 564 / 72 %); lint exit 0; not
  flashed, not heard. 2026-12-15

- [x] **DRUM: VARY-added hits are lowercase** (user: "notes added by vary should
  not all be accentuated"). `drumVaryLower` in `DrumVary.h`: REPEAT copy, ROLL
  hits, PUSH / PULL new step, SWAP onto an empty step write the lower-case letter
  (not an upper-case optional/accent note); SWAP between two hits and all anchors
  keep the authored letter. Host check: added-step-lowercase over all styles, lanes
  and amounts + synthetic upper-case ROLL → `a` at 14/15; **9251 checks, 0
  failures**. Docs + CHANGELOG; SC01 compile exit 0 (812 843 B / 62 %, RAM 236 492
  / 72 %); lint exit 0; not flashed, not heard. 2026-12-15

- [x] **DRUM: dense VARY lanes change; M2 F2 dials slower** (user: dense lanes
  "VARY does nothing. Adjust the anchor rule for those lanes only ... add a host
  check"; "reduce sensibility of M2-F2 encodes"). `DrumVary.h`: `drumVaryDense` —
  on the 32 lanes where line A covers every hit of line B, anchors = a line B hit
  on step 0/4/8/12 of the bar, or the bar's first hit if none on a beat; other
  lanes keep line A anchors. Move-type fallback (drawn type/step, next step, other
  six types; skip only when the bar has no legal move) so ROLL-only dense lanes
  (BOSSA/SON kick) change at amount 1..3. Host check: 32 of 32 dense lanes change
  at amount 1..3, TRAP hat / FUNK snare checks, no-beat synthetic bar, all 492
  lane lines differ from B; **8102 checks, 0 failures** (41/41 styles vary).
  `Drum.cpp`: `detSlow`
  (24 counts/value SC01 = 4 values/turn, 8 quadrature) for Vary amount and Vary
  probability. Docs + CHANGELOG updated; SC01 compile exit 0 (812 683 B / 62 %,
  RAM 236 492 / 72 %); lint exit 0; not flashed, not heard. 2026-12-15

- [x] **DRUM: VARY is for all 41 styles, not only JUNGLE/DNB** (user: *"we said
  vary could be applied to any drum genres"*). Checked: no genre limit in
  `drumBake()` / `drumVaryPoll()`; a scan shows every style has 2..4 lanes whose
  VARY line differs from B (no style is inert; lanes where line A covers every hit
  of B, e.g. TRAP 16th hats, stay on B). Review sheet + generators doc + status say
  it plainly with HOUSE / ROCK anchor examples; host check adds "every style has a
  lane whose VARY differs from line B": 41 of 41, **7996 checks, 0 failures**.
  2026-12-15

- [x] **DRUM: VARY generator fills in the plan** (user question: *"where are all the
  options you mentioned earlier?"* with the plan quoted). Anchors = hits of line A
  (kick 0/10 + snare 4/12 on every JUNGLE/DNB bar, not "same hit in A and B"); ROLL
  and DROP added (seven moves: repeat, skip, swap, push, roll, drop, pull); limits in
  code (no anchor touched, no two moves overlapping or next to each other, max 3 per
  bar, no new voice, never empty, a move with no legal step skipped). Host check
  `tools/drum_vary_test.cpp` rebuilt: **7955 checks, 0 failures** (adds A vs B differ on
  every lane, no silent line, anchors exactly kick 0/10 + snare 4/12, VARY 0..3 give
  four different chops). Review sheet VARY section rewritten with moves, limits and
  seed-0 JUNGLE/DNB sample lines; generators doc updated; `header_lint.py` exit 0; SC01
  compile exit 0 (812 415 B / 61 %, RAM 236 492 / 72 %); **not flashed, not heard** (no
  board attached). 2026-12-15

- [x] **DRUM: F2 VARY page + VARY rolls each loop** (user report: *"where are vary
  option on M2-F2 page (vary amount and probability) also it seems vary is not
  actually varying each loop"*). The F2 set of the M2 DRUM page is now the **VARY**
  page: row 1 (`ENC1`..`ENC4`) = **Vary amount** per lane (0..3 moves per bar, 0 =
  pass-through), row 2 (`ENC5`..`ENC8`) = **Vary probability** per lane (0..100 % in
  eight steps). The lane selectors stay on the base row `ENC5`..`ENC8` (A / B / VARY /
  OFF). **VARY now varies each loop**: on the tick a DRUM track plays the last step of
  its pass (`seqPatPassEndTake` in `seqAdvanceOnce`), `drumVaryPoll` (called in
  `QESSEQ16.ino` beside `driftPoll`) rolls each VARY lane's probability; on a hit the
  lane takes the next chop (`drumVarySeedAlt`, pass count in the seed) and the track is
  re-stamped via a per-track `stepDrumWriteOf`, no undo snapshot (the re-stamp also
  rolls that pass's FILL/MOT). A page knob turn resets the chops to variant 0. SEQ
  EEPROM 1416 → 1440 bytes (5 bits packed per track-lane: 2 moves + 3 probability;
  1440 is the last byte before the CC block at 1600; 1416/older saves still load).
  Host test `tools/drum_vary_test.cpp`: **7513 checks, 0 failures** (adds the alt
  seeds); `header_lint.py` exit 0; SC01 compile exit 0 (811 559 B / 61 %, RAM 236 492 /
  72 %); **not flashed, not heard** (no board attached). 2026-12-15

- [x] **DRUM: VARY lane mode** (user request: *"Implement the chop generator plan not
  only for JUNGLE and DNB: seeded integer moves on the non-anchor steps, VARY option
  (after A, B, VARY, OFF) for each kick, snare hat perc as a pass-through, host checks
  for the anchors and the legal bar length, then rebuild the review sheet and update
  the docs. Parameters for Vary should be set on M2/F1-4 pages"*). The lane selector
  is now **A · B · VARY · OFF** on every lane of all 41 styles. **VARY** chops line B:
  anchors = steps where line A and line B carry the same hit (never moved); moves
  repeat / skip / swap / push / pull on the other steps only, no new voice, bar never
  emptied; seed = track + style + lane (FNV-1a + LCG); 0 = pass-through. The move count
  (0..3 per bar, per lane) is set on the M2 page's **F2 LINES** page, row 2
  (`ENC5`..`ENC8`). New `DrumVary.h`, `DrumTables.h` (tables moved out of `Drum.cpp`),
  `tools/drum_vary_test.cpp` (**4889 checks, 0 failures**: anchors, legal 16/32/64
  length, only line-B voices, pass-through, determinism, JUNGLE/DNB kick 0/10 + snare
  4/12). EEPROM 1398 → 1416 bytes (VARY moves 2 bits per lane; lines stored A0 B1
  OFF2 VARY3 so old saves keep OFF). Review sheet rebuilt + `docs/generators/drum-styles.md`,
  `docs/modes/drum.md`, `docs/build.md`, `docs/status.md`; SC01 compile exit 0
  (810 487 B / 61 %, RAM 236 276 / 72 %); **not flashed, not heard** (no board
  attached). 2026-12-15

- [x] **DRUM: the hi-hat foot needs a short voice** (user report: *"the open-hat voice on
  the perc lane rings over the bar and blurs the comping"*). The perc lane truly had no
  closed hat: its seven letters were hi / mid / low conga, open hat, hi / mid tom and
  cowbell, and the kit's closed hat (38 D1) sat only on the HAT lane. Fix: the voice map
  now has **eight letters** (`a`..`h`), and **PERC `h` = 38 closed hat** (42 GM). 'h' is
  a new slot, so no existing letter changed and all 41 styles play as before. JAZZ writes
  its foot hatch on `h`. `Drum.h`, `Drum.cpp` (voice map, ghost range `A`..`H` now follows
  `DRUM_VOICES`, JAZZ), review sheet letter rules + voice table; SC01 compile exit 0
  (786 699 B / 60 %, RAM 235 884 / 71 %); **not flashed, not heard** (no board attached).
  2026-12-12

- [x] **DRUM: JAZZ is the fast swing** (user report: *"the jazz beat is not jazzy at
  all"*, with the NMEA All-State Jazz Set D PDF). The style was a dense eighth ride and a
  groove snare, so it read as pop. Rewritten from the Set D "Fast Swing with Sticks" page
  (h = c. 132): ride = the six-note pattern 1 / 2 / "2 a" / 3 / 4 / "4 a" (steps
  0/4/7/8/12/15 per bar), hi-hat foot on 2 and 4 on the perc lane, feathered bass drum on
  the quarters, snare comping in short off-beat figures. Line B moves the comping, drops
  the bar-3 foot hat and adds the bass drum bomb. `Drum.cpp`, review sheet section 09,
  `docs/generators/drum-styles.md`, `docs/status.md`; SC01 compile exit 0 (786 687 B /
  60 %, RAM 235 884 / 71 %); **not flashed, not heard** (no board attached). 2026-12-12

- [x] **DRUM: a real B line on every lane** (user report: *"25 lanes still play the same
  bar on line A and line B, so the lane selector does nothing there"*). The 25 lanes
  were: BREAKS / FUNK snare, DRILL kick + hats, BOOMBAP kick + snare + hats, LOFI kick +
  snare, POP kick + snare + hats, RNB kick, JERSEY kick + snare + hats, AMAPIANO kick +
  snare + hats, DUBSTEP kick + snare + hats, REGGAETON kick + snare + hats. Each got a
  second line that fits the style (two-in-a-row onto the bar line, the 3-3-2 push, an
  open hat, a ghost on the `a` of 2, the five-kick variation, 16th shaker, the dembow
  without its last hit, ...). A script now confirms no lane has A == B and no lane is
  silent. `Drum.cpp` (the `kGenre` header comment too), review sheet rebuilt; SC01
  compile exit 0 (786 751 B / 60 %, RAM 235 884 / 71 %); **not flashed, not heard** (no
  board attached). 2026-12-12

- [x] **DRUM: MAMBO, MERENGUE and CUMBIA** (user request: *"Add MAMBO, MERENGUE and CUMBIA
  as new slots after SALSA, each with real lines on all four lanes and a diff'able source
  for the beat"*). Values 38..40, four authored lanes each, A and B different, every one
  written from a Rhythm Dictionary page so the beat can be checked line by line: MAMBO
  from `rhythmdictionary.com/p/mambo-bell` (the page's bell "x.xx.xx. / x.x.xx.x" on the
  eighths = steps 0/4/6/10/12 | 16/20/24/26/30, plus the conga marcha on line B,
  2-3 clave on the snare lane, shaker 8ths), MERENGUE from `/p/merengue-jaleo` (tambora
  palitos through the first half, muted slap on 3, three open tones into the downbeat,
  güira 8ths), CUMBIA from `/p/cumbia` (guacharaca "chk - chk-chk", llamador 2 and 4,
  alegre on the off-beats, kick 1 and 3, the off-beat chord stab as a clap on the snare
  lane). `DRUM_GENRES` 38 → 41, review sheet rebuilt (41 sections), counts in the docs;
  SC01 compile exit 0 (786 015 B / 59 %, RAM 235 884 / 71 %); **not flashed, not
  heard** (no board attached). 2026-12-12

- [x] **DRUM: the five study names become genres, plus SALSA** (user report: *"halftime,
  linear, drive ghost, openhat ? what kind of genres is that ? no salsa ?"*). HALFTIME →
  **HARDROCK**, DRIVE → **POPROCK**, LINEAR → **FUSION**, GHOST → **NEOSOUL**, OPENHAT →
  **BOOGIE**: those were the Lumbeat page headings, not genre names. Values 32..36 do not
  move, so a saved track keeps its beat. **SALSA** added as slot 38 (value 37): son clave
  2-3 on the rim as claves, conga tumbao on the perc lane, shaker 8ths, soft bombo on the
  ONE, two bars, line B with the cascara answer. `Drum.h/cpp`, review sheet rebuilt (38
  sections), counts in `start-here`, `status`, `modes/drum`, `recipes/four-on-the-floor`,
  `README`, `generators/drum-styles`; SC01 compile exit 0 (785 535 B / 59 %, RAM
  235 884 / 71 %); **not flashed, not heard** (no board attached). 2026-12-12

- [x] **DRUM: ten more styles from the Lumbeat reference** (user request: *"could we add
  some more beats (rhythmdictionary.com, lumbeat.com/drum-machine/patterns/latin,
  pulsegriddrums.com/pattern-library)"*). Only the Lumbeat pages carry read-able step
  grids (PulseGrid lists patterns but opens them in its own app; Rhythm Dictionary
  lists names). `DRUM_GENRES` 27 → 37 with its 16-step grids: **BOSSA, SAMBA, SON,
  RUMBA, CHACHA** (Latin), **HARDROCK, POPROCK** (rock and pop), **FUSION, NEOSOUL,
  BOOGIE** (funk and soul), values 27..36 after `REGGAE...REGGAETON` (the last five
  shipped as HALFTIME, DRIVE, LINEAR, GHOST, OPENHAT and were renamed), so saved styles
  keep their numbers. Rim / clave → SNARE `c`, shaker / guiro → HAT `c`, cowbell →
  PERC `g`, congas → PERC `a` / `d`, open hat → HAT `b`; soft hits are upper-case
  (FILL-rolled) with line B promoting them. SON and RUMBA are 32-step lines (the site
  counts the clave in eighths over two bars). BOSSA and SAMBA got conga lines on the
  PERC lane in a follow-up (user report: *"BOSSA and SAMBA both leave the perc lane
  empty ... give them real conga lines like SON and RUMBA"*): hi conga on the offbeats
  with the low conga on 2 and 4 (BOSSA), hi conga 8ths with the low conga on the last
  16th of each beat (SAMBA), line B on the mid conga. HALFTIME, DRIVE, LINEAR, GHOST
  and OPENHAT got perc lines too (user report: *"still have empty PERC lines on A and
  B"*): cowbell and a tom pickup (HALFTIME), cowbell on the offbeats (DRIVE), cowbell
  8ths over the linear kit (LINEAR), cowbell + congas on the backbeat (GHOST), cowbell
  quarters with the mid conga on the & on B (OPENHAT). The 12/8 jazz grids and the reggae page
  are not used: the engine has 16 steps per bar and no swing offset. `Drum.h/cpp`,
  `docs/reference/drum_styles.md` (37 sections), counts in `start-here`, `status`,
  `modes/drum`, `recipes/four-on-the-floor`, `README`, `generators/drum-styles`;
  SC01 compile exit 0 (785 343 B / 59 %, RAM 235 884 / 71 %); **not flashed, not
  heard** (no board attached). 2026-12-12

- [x] **DRUM: JUNGLE and DNB are the two-step again** (user report: *"the dnb and jungle
  do not really correspond to the typical beat of their genre (we lost the two step
  classic 'boom tchak, boom tchak')"*). Both slots were break transcriptions (the Amen's
  bars 3-4, the Think chop) with no steady pulse. They now sit on the **two-step**: kick
  on beat 1 and the `&` of 3 (steps 0 and 10), snare on 2 and 4 (steps 4 and 12), ride
  8ths, DNB crash on the `&` of 3 of bar 4; JUNGLE keeps the Apache bongo figure on the
  perc lane. Line B is the chopped break over 16th hats (e-of-1 kick, double kick on the
  `&`/`a` of 3, a-of-2 snare pickup; JUNGLE bar 3 the Think two-in-a-row snare), DNB
  perc B the cowbell on the `&` of 3. Style numbers unchanged, so saved tracks still
  match. `Drum.cpp`, `docs/reference/drum_styles.md` (regenerated), `CHANGELOG.md`,
  `docs/status.md`, `docs/generators/drum-styles.md`; SC01 compile exit 0 (783 247 B /
  59 %, RAM 235 884 / 71 %); **not flashed, not heard** (no board attached). 2026-12-12

- [x] **Nine drum styles from the patterns cheat sheet** (user: *"i added
  drum-patterns-cheat-sheet.pdf so you can fix the beats"*, and chose to keep the 18
  existing names/numbers and add the missing genres as new slots). `DRUM_GENRES` 18 → 27:
  the sheet's **DRILL, BOOMBAP, LOFI, POP, RNB, JERSEY, AMAPIANO, DUBSTEP, REGGAETON**
  appended after `REGGAE`, each its two bars of 16ths (32-step lines, which the engine
  already loops via `cell % len`) folded into the four lanes — Kick → KICK, Snare/Clap/Rim
  → SNARE `a`/`b`/`c`, Closed/Open/Crash/Shaker → HAT `a`/`b`/`d`/`c`; a sheet ghost is
  upper-case (FILL-rolled soft layer) with line B promoting the ghosts to hits, a 1/32 roll
  is a plain hit. PERC got its own lines in a follow-up (user report: *"the nine
  cheat-sheet styles still have empty PERC lines"*): cowbell / conga / tom per style, A
  and B different, and the VAR fill adds its snare+tom run on top of the lane. `AMAPIANO` / `REGGAETON`
  joined the four-on-the-floor accent flags. `Drum.h/cpp`, `docs/reference/drum_styles.md`
  regenerated (27), counts in `start-here`, `status`, `recipes/four-on-the-floor`,
  `generators/drum-styles`; SC01 compile exit 0 (783 591 B / 59 %, RAM 235 884 / 71 %),
  **not flashed or heard** (no board attached) — play 19..27 on the DRUM page and check bar 1
  first, then raise LEN to 32 to hear bar 2. 2026-12-06

- [x] **ENCMODE1 channel traffic + the blink's clock cost** (user requests: *"the played
  step blinking should also happen in ENCMODE1 when selecting channel or when holding M1
  or M2 (the blinking should show the channel traffic)"*, then *"the previous new blinking
  is very nice but it seems it introduced a random midi clock lag"*). Two changes.
  (1) **Traffic**: the ENC step pads flash green for a step while their channel sounds —
  in the plain-ENCMODE locked picker and in the hold-M2 channel mute (per channel; a muted
  channel is silent and stops flashing), and per drum voice while M1 is held (scan of the
  sounding notes of every `SEQ_TRACK_DRUM` channel). KEYMODE3 / SEQMODE3 pickers and the
  Ableton clip overlay untouched. (2) **Cost**: the step flashes used to call
  `refreshAllLeds()` up to four times per step (keyboard on/off, F row on/off) — ~32 full
  repaints/s at speed 1 and more with `SPEED`, which starved the USB-MIDI pump `clockMe()`
  depends on and showed as clock lag. New **`refreshLedsMasked()`** (Buttons) repaints only
  the listed LED pixels with one `ledsShow()`, and a single shared painter
  (`blinkRequest`/`blinkPoll`, `BLINK_SHOW_MS` = 30 ms budget, the page-pulse rate) now
  covers the keyboard flash, the F-row flash and the traffic; the flash itself is still
  60 ms on the step edge and clears at once on the off edge. A screen-kind guard clears
  the traffic bits when the pads change meaning (channels ↔ drum voices), and the traffic is a
  background meter rather than a highlight: the encoder channel / step-edit voice flashes
  full green, the rest dim green (`TRAFFIC_DIM` 64), and a muted channel or voice flashes
  **orange-red** (`seqIsMuted()` / `drumVoiceMuted()`) — mute is only the USB output gate, so
  the track keeps playing inside and its traffic stays real.
  `Buttons.h/cpp`,
  `Modes.cpp`, `docs/modes/encmode.md`, `docs/reference/leds.md`, `CHANGELOG.md`; SC01
  compile exit 0 (778 863 B flash / 59 %, RAM 235 796 B / 71 %); **not flashed or heard**
  (no board attached) — check the 1 Hz `seqDiagNote` line stays under 1 ms while playing.
  2026-12-06

- [x] **Blink cadence: keyboard and F1–F4 flash once per step** (user report: *"the
  blinking is too long : if i set active step for all 16 steps read at speed 1, the keyboard
  only blinks 4 times (i found out it is the same behavior/bug when setting tie/slide/
  accents/probability : F1-4 buttons are not blinking fast enough to show the actual
  recorded attributes)"*). Both drivers in `Modes.cpp pollModeLeds()` ran a **250 ms**
  on/off square wave (`BLINK_MS`), unrelated to the step clock, so a 16-step bar at speed 1
  (16 steps ≈ 2 s) fitted four flashes. They now flash for `BLINK_FLASH_MS` (60 ms) on
  every step edge — `seqHeadStep()` of the keyboard / edit channel — while notes sound /
  the step carries attributes, so the count follows the pattern at any tempo; the edge off
  still clears the green immediately. `Modes.cpp`, `docs/reference/leds.md`,
  `docs/modes/keymode.md`, `docs/modes/seqmode.md`, `CHANGELOG.md`; SC01 compile exit 0
  (776 383 B flash / 59 %, RAM 235 764 B / 71 %); **not viewed on the panel** (no board
  attached). 2026-12-06

- [x] **DRUM: step pads edit the selected voice in KEYMODE too** (user report: *"i cannot
  edit properly the step sequencer of a drum track in KEYMODE : i select a voice input
  notes, change voice when i press a step that was written in another voice, the pressed
  step will delete the previous voice and i have to press the step another time to record
  the step in the current voice. Also the red selected voice is no longer blinking green
  when a recorded step is played"*). Two causes. (1) The drum step-pad gate in `Events.cpp`
  was `modeBase == MODE_SEQ`, so in KEYMODE a press ran the generic `stepChordPress()`
  toggle, which clears a step that already holds content — the selected part came in only
  on the second press. The gate now also covers **KEYMODE 1/2** (the pads edit the EDIT
  sequence, so it follows its track type; KEYMODE3 is the channel picker and KEYMODE4 owns
  the pads), so a press toggles the selected part and keeps the other voices on the step.
  (2) The red selection check in `Modes.cpp` ran before the playback blink; the blink now
  wins and the pad returns to red between hits, with the mute's dim orange underneath.
  `Events.cpp`, `Modes.cpp`, `docs/modes/drum.md`, `docs/modes/keymode.md`,
  `docs/reference/leds.md`, `docs/status.md`, `CHANGELOG.md`; SC01 compile exit 0
  (776 279 B flash / 59 %, RAM 235 764 B / 71 %); **not viewed on the panel** (no board
  attached). 2026-12-06

- [x] **DRUM: the selected voice is red on the drum keyboard** (user request: *"in a drum
  track it would be nice if the currently selected voice (note) was lit red on the drum
  keyboard"*). The drum pad row (`keyDrumTrack()`) idles as one dim OrangeRed grid and
  only marked mute (dim orange) and playback (dim green), so the part the step edit
  toggles had no indicator. `Modes.cpp modeLedHook`'s drum branch now paints the pad
  whose note equals `drumPartNote()` **red** (`DRUM_KEY_SEL` 200), above the mute and
  blink checks so the selection stays findable; touch still flashes white. `Modes.cpp`,
  `docs/reference/leds.md`, `docs/modes/keymode.md`, `docs/status.md`, `CHANGELOG.md`;
  SC01 compile exit 0 (776 231 B flash / 59 %, RAM 235 764 B / 71 %); **not viewed on
  the panel** (no board attached). 2026-12-06

- [x] **DRUM: presets keep the track's own length — 16 steps by default** (user request:
  *"now the pre-made beats are 64 steps but i would prefer to be 16 steps by default
  (extendable when changing the pattern length to the 64 pre-made beats)"*). The bake's
  automatic 16→64 length raise is gone: a DRUM track keeps the length it has (16 at
  boot), so a preset loops its first bar. `drumProduce()` still rolls the whole
  `DRUM_PHRASE` and now **stamps every one of the 64 cells**, the steps past the length
  unplayed, so raising `LEN` (SEQMODE3 ENC2, or `D#` twice) uncovers bars 2–4 of a
  dynamic style with no second bake (a one-bar style repeats there). The bar-end VAR
  fill is gated to `cell < n`, so it ends the track's own last beat / half bar instead of
  rolling at the end of every stored bar. `Drum.cpp`, `Drum.h`,
  `docs/generators/drum-styles.md`, `docs/status.md`, `CHANGELOG.md`; host checks with
  stub headers (a 16-step bake returns 16 and leaves the length alone, all 64 cells
  written, step 16 is the phrase's bar 2, a one-bar style repeats past the length, the
  fill stays inside the length, a player-set 32/64 honoured); SC01 compile exit 0
  (776 215 B flash / 59 %, RAM 235 764 B / 71 %); **not yet auditioned** (no board
  attached). 2026-12-06

- [x] **KEYMODE4: Markov's register window, and the tool rows' legends** (user request: *"now in
  KEYMODE4, the MSM (Markov tool) is giving chords with notes up to the fifth octave which is much
  too high, also in F3 some knobs are wrong (ENC1 voices:GENRE, ENC2 DEPTH:ELECTRONIC, ENC8 DIR:C) we
  should replace them by Octave Minimum, Octave Maximum, SPAN"*). Two faults, one report. **The
  register**: the MSM's root was the track octave plus `INTENS`'s spread (±1 at boot, ±3 at the top)
  plus the `FORM` arc with no ceiling over any of it, so a strong step sat four octaves up and a `9TH`
  chord landed in the sixth — `OCT MIN` / `OCT MAX` (slots 16 / 17, a clamped window whose crossed
  ends are still a range) and `SPAN` (slot 23, the chord's reach above its root, 1–3 octaves, notes
  past it folded back inside and the unisons dropped) now sit on `HARMONY`'s `ENC1` / `ENC2` / `ENC8`
  with a boot window of 2–3 octaves and `SPAN` at 1. The law is `MarkovReg.h` (`mrkOctWindow`,
  `mrkSpanFold`), checked by `tools/markov_reg_test.cpp` (104 checks, 0 failures) the way
  `DriftPath.h` and `XenWalk.h` are. `QUAL` retired with its slot — the MSM reads qualities through
  `deriveProposal` now, so `DIAT` / `FLIP` are gone — and `GENRE`, which `HARMONY`'s `ENC2` used to
  mirror, moved to slot 32, read by the base row's `ENC5` as before (`sMrk` grew to
  `K4_SET_SLOTS`, `k4SetSlots` returns 36 for tools 1 and 3). **The legends**: `encLabels` in
  `Bindings.cpp` ordered the three tools' base rows after their sixteen bank rows while `EncSet`
  declares them before, so every bank from `ENC_XEN_S1` down printed the row above it — Markov's `F3`
  showed the Operads `PATTERN` names (`VOICES`, `DEPTH`, `ARITY` … `DIR`) over `HARMONY`'s values,
  which is exactly what the report described (`ENC1 VOICES:GENRE`, `ENC2 DEPTH:ELECTRONIC`, `ENC8
  DIR:C`). The table follows the enum again (42 rows, 0 mismatches, checked against `Bindings.h`),
  and Markov's `CASCADE` / `REGISTER` legends were brought up to their slots. `Key4.cpp/.h`,
  `Bindings.cpp`, `MarkovReg.h`, `tools/markov_reg_test.cpp`, `docs/modes/keymode.md`,
  `docs/cheatsheet.md`, `docs/status.md`; compiled for the SC01 target, **not yet auditioned** (no
  board attached); 2026-12-06

- [x] **KEYMODE4: `Xenakis` crosses its sieve stochastically** (user request: *"could we
  now refine the Xenakis tool ?"* with the Synthtopia piece on *Xenos*, `nitsudnorz/Metastasia`
  and Radna's DAFx23 paper *Dynamic Stochastic Wavetable Synthesis*). The tool had only
  half of Xenakis: the sieve (which pitch classes exist), never the stochastic process
  that crosses it. The engine now runs a **DSS pitch walk**: each new chord displaces one
  breakpoint by a draw from `DIST` (`UNIF`/`CAUCHY`/`LOGIST`/`GAUSS`), scaled by `STRIDE`
  (`OFF` keeps the old nearest-passing-class sweep, so nothing sounds different until the
  knob moves), kept first- or second-order by `ORDER` (the second order carries the last
  displacement as velocity), folded back inside `FENCE`'s **elastic barrier** (a mirror
  fold, the paper's §2.3 reflection, in 1–4 octaves around the register centre) and then
  **quantised by the sieve** — the root is the sieving class nearest the breakpoint in
  pitch space, which is the part a Scala scale plays in *Xenos*. `OCT`'s `ALT` stops
  alternating once `STRIDE` is up (a walked root already carries its breakpoint's
  register, and `UP`/`DOWN` still transpose it an octave while the `FORM` arc climbs and
  falls), and the walk's window is fitted inside `CEIL`, so `FENCE` stops at the ceiling
  instead of being folded back down an octave at a time. Every draw hashes from the
  pattern seed, so `M3` replays a walk and `F1` deals a new one. The four slots sit on the
  `M2` base row (slots 32–35, which no bank shows — every one of the 32 bank slots is
  live or mirrored, and the panel's four-bank ceiling is baked into `ENC_XEN_S1..S4`):
  `SIEVE · PHASE · STEP · GENRE · STRIDE · ORDER · FENCE · DIST` — `CPX`, `ERA` and
  `SURP` moved back to `HARMONY`, `CLASS` stayed on `SIEVE`. `Key4.cpp/.h`
  (`sXen` at 36, `xenMax`/`xenNames`/`xenBaseMap`, `k4SetSlots()` guards, the fitted
  window and the `xenLabel` guard that had left the four values reading `--`),
  `XenWalk.h` (new: the draws, the fold, the sieve read and the octave clamp, extracted
  from `Key4.cpp` so both the engine and a host check run the same code),
  `Bindings.cpp`, `docs/modes/keymode.md`, `docs/cheatsheet.md`, `CHANGELOG.md`;
  `tools/xen_walk_test.cpp` (new: 93 checks, 0 failures — reflection at both walls, every
  `DIST` law finite/bounded/centred, the sieve read returning a passing class at the
  nearest grid line with its own octave, and the octave clamps keeping the pitch class;
  it found that the read's `(int)(c + 0.5f)` mis-rounded negative pitches, now an integer
  octave); compiled (`FLASH: code:772527`, 58 %, RAM 235124 / 71 %),
  `tools/header_lint.py` 0 findings; **not yet auditioned** (no board attached);
  2026-12-04

- [x] **KEYMODE4: the plain row carries a MOOD START / MOOD END arc** (user request:
  *"In KEYMODE4 (menu edit OFF) we should replace ENC1 Genre ... by a MoodStart and
  replace ENC2 MOOD ... by a MoodEnd"*). The row's first two slots were the genre and
  the single mood bias; they are now the mood the phrase **opens** on and the one it
  **closes** on, and the bias the engine scores with is the straight line between them
  by step index (read at each step's own place, so the ranking at the focus and
  `M3`/`F1` agree). `sMoodEnd` is the new end value and `MOOD` keeps its byte, which is
  what `MOOD START` writes — one value with two labels, so the plain row and the `M1`
  edit row cannot disagree; both ends boot `50`, the flat knob the engine had, so an
  untouched arc sounds unchanged. `GENRE` (18 tables, clamped) moved to the edit row's
  `ENC5` next to `MOOD` on `ENC6`, which is where they already were — the row just stops
  showing them. The ramp feeds `scorePc`'s bright/dark term and the borrowed chord's
  quality. `Key4.cpp/.h`, `Events.cpp`, `Display.cpp`, `Bindings.cpp` (`MOODST` /
  `MOODEND`), `ScreenPanel.cpp` (`MOOD START` / `MOOD END`), `docs/modes/keymode.md`,
  `docs/cheatsheet.md`, `docs/reference/bindings.md`, `docs/glossary.md`,
  `docs/status.md`; compiled for the SC01 target, **not yet auditioned** (no board
  attached); 2026-12-06

- [x] **KEYMODE4: a direction for each alternate engine, and constraints for the phrase**
  (user request: *"now that we can set a mood start and end, we can set directions for
  our generative tools?"*, then the scoped plan review). `REST END` gives Xenakis (slot
  28, beside `REST` inside `FORM` — `CLIMAX` retired, so the arc's peak is the pattern's
  midpoint in all three engines and slot 19 went back to the `ERA` mirror), Operads (slot
  15) and Markov (slot 18, one press from the tool's own row: `CASCADE`'s `REST` is at
  `ENC8`, `REST END` is the base row's `ENC6`) the same two-ended readout the mood pair
  has — `REST` is the amount the phrase opens on, `REST END` the amount it
  closes on, and the gate is `k4Ramp()`, the linear step-index line `moodAt()` was built
  from (so a ramped silence is one arc, announced as `Rest 0 > 40` when the ends differ
  and as a single number when they do not). The bar-end plan in `planBuild` became a
  **retrograde Viterbi** (7 degrees × up to 4 bars, best path to the goal, repeated
  adjacent bar ends refused) where it was one greedy bar end at a time. The `EMB` row's
  idle `ENC4`/`ENC5` became `OPEN` (`ANY`/`I`/`V`/`I-vi`: the phrase's first degree) and
  `LAND` (`SOFT`/`HARD`: the planned landing as a near-veto); both **scale** `scorePc` and
  never zero it, so a step whose whole set is blocked keeps the soft score instead of
  falling silent; `planBuild` runs before the engine dispatch, so `OPEN`, `LAND` and the
  bar-end plan itself reach Viterbi **and Markov** (Xenakis' pitch comes from the sieve,
  Operads never asks the chain, and the letter-map restatement stays Viterbi's), and with
  the boot template `FREE` there is no bar-end plan, so `HARD` governs the last step while
  `LAST` overrides it afterwards. A table with no path to the goal now **clears** the plan
  instead of landing on the goal at every bar. Operads gained `WALK MEM` (second-order cells: a leap of three degrees
  or more turns back) and `VOICES` 1–6 (`MAX_VOICES` 4 → 6, +252 B statically, the extra
  stack rows only sounding at 5–6). `MOOD` gave up its window on Markov's `HARMONY` bank
  (the plain row's `MOOD START` / `MOOD END` are the pair now); `ERA` keeps its Xenakis
  window, and nothing else was renamed. `Operads.h`'s
  interval word was also held inside its table: it was indexed by beat count, so a rule
  longer than four beats read past it (the shipped arity of 2–4 never hit it, a host test
  now does). `Key4.cpp/.h`, `Operads.h`, `Events.cpp`, `Display.cpp`, `Bindings.cpp`,
  `ScreenPanel.cpp`, `tools/operad_test.cpp` (**86 checks**, 0 failures — the three new
  batches are the 2ND-order walk, the six-voice stack and a nine-beat rule),
  `docs/modes/keymode.md`, `docs/cheatsheet.md`, `docs/reference/bindings.md`,
  `docs/glossary.md` (new **Direction** entry), `docs/status.md`, `CHANGELOG.md`; compiled
  for the SC01 target (774 211 B flash, 59 %, RAM 235 556 B / 71 %, 92 124 B free),
  `tools/header_lint.py`;
  **not yet auditioned** (no board attached); 2026-12-06

- [x] **DRUM: BREAKS is Think + Apache, JUNGLE chops the Winstons' other bars**
  (user report: *"give JUNGLE and BREAKS the same treatment FUNK and DNB just got:
  author them from the actual breaks (Think, Apache, the Winstons' other sections)"*).
  Both rows were generic chop grids. BREAKS is now the two breaks end to end: bars 1-2
  the Think break (Lyn Collins, *Think (About It)*, Jabo Starks, 1972 — one kick on the
  ONE plus the &-of-2 skip, the backbeat entered by two-in-a-row 16th snares, the open
  hat on beat 1 of its second bar, the tambourine as maracas on the hat B line) and bars
  3-4 the Apache break (Incredible Bongo Band, 1973 — low bongo on the 1 / &1 / a2, high
  bongo answering on the e3, over the kit backbeat). JUNGLE chops the Amen's other bars
  (bar 3's snare delayed onto the 4&, bar 4's empty downbeat, e-of-1 pickup and early
  crash on the & of 3) against the Think 16th snare doubles and &-of-2 skip, with the
  Apache bongos on the perc lane. Line B holds each break's other section, so A / B /
  OFF still change the feel at FILL 0. Verified on the host with the shipped `Drum.cpp`
  and stub headers (table + both transcriptions asserted cell by cell, 16→64 raise,
  player-32 respected, OFF lane silent, one-bar repeat); SC01 compile exit 0 (772687 B
  flash / 58 %, RAM 235124 / 71 %); **not yet auditioned** (no board attached).
  `Drum.cpp`, `docs/generators/drum-styles.md`, `docs/status.md`, `CHANGELOG.md`;
  2026-12-05

- [x] **DRUM: FUNK is the real Funky Drummer, DNB is the Amen break** (user
  report: *"the funk beat is not really funky (funky drummer), the DNB pattern
  is not an AMENBREAK"*). Both rows were generic break grids. FUNK now carries
  Clyde Stubblefield's *Funky Drummer* (one-handed 16th hats, the open hats on
  the e of 2 and the e of 4 with the kick, kick on 1 / &1 / &3 / e4, snare on 2
  and 4 with the a-of-2 and a-of-3 ghost pickups) and DNB the Amen break
  (hat/ride 8ths, kick on 1 / &1 plus the double kick before beat 4, snare on 2
  and 4 with the a-of-2, e-of-3 and a-of-4 pickups, the bar-3 delay and the
  bar-4 crash). Line B is the bonus-beat reprise / the jungle chop, and the
  perc lane carries each phrase's turn (cowbell + hi/mid-tom run), so A / B /
  OFF still change what you hear at FILL 0. `Drum.cpp`,
  `docs/generators/drum-styles.md`, `CHANGELOG.md`; host checks assert the
  transcription cells; SC01 compiles. 2026-12-04

- [x] **DRUM: four-bar phrases and 64 steps by default** (user request: *"could we make
  all beats 64 steps by default, this would allow some more dynamic and rich patterns
  (especially for breaks, jungle, funk, jazz, latin, DNB, Garage and reggae)"*). The
  eight named styles are now authored as **64-step phrases** (four 16-char bars per lane
  line: core bar, a busier answer, a variation and a turnaround), while the other ten
  keep their one-bar lines and repeat inside the phrase. `drumProduce()` rolls up to
  `DRUM_PHRASE` cells, wraps a one-bar line with `cell % len`, writes up to 64 steps,
  and moves the bar-end VAR fill to the track's last beat/half bar. A factory-default
  16-step DRUM track is raised to 64 on the first bake (the burst snapshot already
  holds the old length, so M3 hold undoes length + content); a length the player set is
  left alone. `Drum.h/cpp`, `docs/generators/drum-styles.md`, `CHANGELOG.md`; host
  checks assert the 64-step phrases, the 16-step repeat, the default length raise and
  the untouched player length, plus the four-to-the-floor accents; SC01 compiles.
  2026-12-04

- [x] **DRUM: REGGAE is a steppers groove, not a one-drop** (user request: *"the reggae
  beat is a one drop boring beat, we should replace it for some real reggae stuff :
  https://onlinesequencer.net/1730623"*). The linked sequence was decoded from Online
  Sequencer's protobuf (`get_proto.php`, 77 BPM, one Drum Kit track, 4 bars of 16ths):
  kick on every beat, snare on 2 and 4, closed hats on each beat plus the 16th before
  it, claves on 0/5/12, open hat + cowbell on the 4& (step 14), shaker 8ths. The REGGAE row
  now carries that as line A (steppers) with a conga-tumbao line B, and the style joined
  `kFourFloor` so its beat kick is accented like HOUSE/TECHNO/DISCO. Host checks assert
  the new kick/snare/hat/claves/perc cells and that the four beat kicks are accented; the
  SC01 target compiles. `Drum.cpp`, `docs/generators/drum-styles.md`, `CHANGELOG.md`;
  2026-12-04

- [x] **DRUM: the four-to-the-floor kick is always accented** (user request: *"for the
  pre-made beats disco, house techno... the 4 to the floor kick should all be
  accentuated"*). The accent was a pure MOT roll (default 20 %), so the beat kick of
  the four-on-the-floor styles landed accented on about one hit in five. `Drum.cpp`
  now carries a `kFourFloor[DRUM_GENRES]` flag (**HOUSE · TECHNO · DISCO**) and, for
  those styles, stamps the kick's accent bit on every step 0/4/8/12 where the kick line
  actually played a hit — after the MOT roll, so it rides on top of it. Only the beat
  positions are forced: the off-beat kicks a line B adds still follow MOT, and an `OFF`
  kick lane stays silent. Host checks assert the beat kicks of the three styles are
  accented with MOT at 0 (where nothing else would be) and that a non-four-floor style
  and an `OFF` kick lane stay unaccented; compiled for the SC01 target.
  `Drum.cpp`, `docs/generators/drum-styles.md`, `CHANGELOG.md`; 2026-12-04

- [x] **`Operads` implements Giraudo's operad of multi-patterns** (user request:
  *"Implement Giraudo's operad of multi-patterns (arXiv:2104.12432) as the real
  Operads engine — degree and rhythm patterns, x ∘ᵢ y — instead of just documenting
  that the pad-chord engine isn't it"*). The pad-per-bar engine is gone. `Operads.h`
  holds the algebra: `d ∘ᵢ d'` inserts the rule's degrees shifted by the host's
  degree at the graft point, `r ∘ᵢ r'` puts the rule's whole word where the i-th beat
  was, `p ∘ᵢ p' = (d ∘ᵢ d', r ∘ᵢ r')` voice-wise, with `mir` and φ(α,β); the engine
  grows a phrase in `V` voices until its word covers the pattern one cell per step (so
  pattern length sets the chord count), grafts `DEPTH` extra rules into it, and writes
  each beat's degrees as that step's chord. The four `M2` banks became `PATTERN · CELLS · COMPOSE · FORM`, so
  its row carries no style knobs (`GENRE`/`MOOD`/`SURP` stay on the chain engines) and
  `KEY`/`SCALE`/`FSCALE` moved onto `COMPOSE`. `tools/operad_test.cpp` checks the
  paper's own example (`01234 ∘₂ 1̄10 = 0021234`), the unit laws, associativity
  (eq. 12), locality (eq. 13), `mir` and φ on the host: 31 checks, 0 failures.
  Compiled on the SC01 target (765 827 B, 58 %; RAM 71 %); still needs a hardware
  audition — no board attached here.
- [x] **KEYMODE4: Markov becomes an MSM (multifractal)** (user request: *"markov should be a
  multifractal (MSM) check https://fenophone.com/ for reference"*). Replaced the bit-cascade
  gate with the Calvet–Fisher Markov-switching multifractal Fenophone cites: `k` unit-mean
  multipliers (`LEVELS`), each renewed with `γᵢ = 1-(1-γ₁)^(bⁱ)` (`GAMMA`, `BARRIER`),
  values drawn from `{m0, 2-m0}` picked by `MULTIPLIERS` (`BINOM`/`WIDE`/`NARROW`),
  renewal counted per `CLOCK` (`STEP`/`BEAT`/`BAR`). The normalised product is the step's
  intensity and drives the gate (`DENS`), the register spread (`INTENS`, new), the quality
  (`QUAL FLIP`) and the ending contour (`FILL`, `MOTIF` replays/inverts bar 1). All draws
  hash from the pattern seed, so a seed replays the score. `Key4.cpp` (`sMrk` defaults,
  `mrkMax`, `mrkNames`, `mrkLabel`, `msmUnit`, engine), `Bindings.cpp` (base-row labels),
  `docs/modes/keymode.md`, `docs/cheatsheet.md`, `CHANGELOG.md`; compiled (`FLASH:
  code:764791`, 58 %, RAM 234188 / 71 %); 2026-12-04
- [x] **KEYMODE4: Operads and Markov own their four M2 sets** (user request: *"Operads and
  Markov: each Tool should own four encoder sets — build the shared bank structure
  (Bindings entries, bank count, F1–F4 routing, fallback) first, then fill Operads and
  Markov's rows"*). The Xenakis pilot's shape was generalized: `ENC_ORP_S1..S4` and
  `ENC_MRK_S1..S4` bindings, `sOrp[32]`/`sMrk[32]` beside `sXen[32]`, one base map and one
  size/mirror/name/bank table per engine, and one `k4Set*` API (`k4Set`, `k4SetMirror`,
  `k4SetAdjust`, `k4SetName`, `k4SetLabel`, `k4SetBaseSlot`, `k4SetBankName*`) used by
  `Events.cpp` (one generic handler + `k4BankSet()` routing, falling back to
  `ENC_KEY4_MENU` for Viterbi) and `Display.cpp`, replacing the old `k4Xen*`/`k4ToolRow*`
  paths. New engine work: Operads top/bass/stack, voice-leading across pads, root-walk
  limit, pad rotation, common tone, pedal, pad rate, restatement, silent pads, arc, tonic
  landing, tail, lift; Markov rate, restatement, arc, tonic landing, held bar, fill and a
  first-bar motif (its gate was the bit cascade this was later replaced by the MSM).
  `Bindings.cpp/.h`, `Events.cpp`, `Display.cpp`, `Key4.cpp/.h`, `docs/modes/keymode.md`,
  `docs/cheatsheet.md`, `CHANGELOG.md`; compiled (`FLASH: code:763807`, 58 %,
  RAM 234188 / 71 %); 2026-12-04
- [x] **KEYMODE4: Xenakis pilot for per-tool F banks** (user request: *"Give Xenakis its
  own four sets first (SIEVE, REGISTER, HARMONY, FORM) as the pilot, and leave Operads
  and Markov on the shared banks until the pattern is proven"*). The sieve never calls
  `pickPc`, so the shared banks were dead for it. Xenakis now owns `sXen[32]` (four banks,
  `ENC_XEN_S1..S4` on `F1`-`F4`) plus a base row that reads eight of the same slots
  (`xenBaseMap`), with mirrors for GENRE/CPX/ERA/SURP/KEY/SCALE/FSCALE. New engine work:
  phase advance x1-x3, residue-class count, third modulus, sieve shift, complement, phase
  reset clock, octave offset, leap-to-rest limit, spread/shape/size/inversion, octave
  ceiling, harmonic rate, bar restatement at a cell length, silence amount, register arc
  with climax quarter, tonic landing and held final bar. `Bindings.cpp/.h`, `Events.cpp`,
  `Display.cpp`, `Key4.cpp/.h`, `docs/modes/keymode.md`, `docs/cheatsheet.md`,
  `CHANGELOG.md`; compiled (`FLASH: code:759355`, 57 %, RAM 234108 / 71 %); 2026-12-04
- [x] **KEYMODE4: each TOOL owns its own M2 row** (user request: *"each Tool should get
  its own M2 encoder set and F1-4 buttons (which are all a proper encoders set)"*).
  `M2`'s base row is now the current engine's: Viterbi `GENRE/MOOD/TENS/MOTION/CAD/CPX/
  PHRASE/SURP` (`ENC_KEY4`), Xenakis `SIEVE/PHASE/OCT/QUAL` (`ENC_KEY4_XEN`), Operads
  `SPREAD/SIZE/SHAPE/INV/BARS` (`ENC_KEY4_ORP`), Markov `DEPTH/DENS/REG` (`ENC_KEY4_MRK`),
  each padded with forwarded `GENRE`/`MOOD`/`TENS`/`MOTION`/`SURP` slots (the `K4_TK_*`
  table in `Key4.cpp`). The engines read their own state (`sXen`, `sOrp`, `sMrk`, defaults
  = pre-row behaviour), every knob clamps, and `F1`-`F4` keep the four banks as eight-knob
  sets above whichever row the tool owns (`k4TonaRowSet()` = `ENC_KEY4 + k4Tool()`).
  `Bindings.cpp/.h`, `Events.cpp`, `Display.cpp`, `Key4.cpp/.h`, `docs/modes/keymode.md`,
  `docs/cheatsheet.md`, `CHANGELOG.md`; 2026-12-04
- [x] **KEYMODE4: M1 = edit menu, eight knobs + TOOL selector** (user request:
  *"M1=ENC1:octave, ENC2:Scale, ENC3:Key, ENC4:ForceScale, ENC5:Genre, ENC6:Mood,
  ENC7: Tool(values : progression=the actualKEYMODE4, Xenakis, Operads,
  multifractal) ENC8:WRITE ⇄ AUDITION latch"*) — `M1` was the bare write latch.
  It is now a sticky `ENC_KEY4_EDIT` row: the four tonal controls (forwarded to the
  same KEY/SCALE/FSCALE switches the `PREV` row and the M2 banks use), `GENRE`,
  `MOOD`, the new `TOOL` selector and `WRITE` on `ENC8`; the `M1` pad keeps its
  dim/bright red write state and reads white while the row is open, and opening it
  closes the EMB/TONALITY menus, and a fresh `KEY 4` entry now opens on it. `M2`
  became the composition menu proper: it opens on the old generator row
  (`GENRE/MOOD/TENS/MOTION/CAD/CPX/PHRASE/SURP`) and `F1`-`F4` open the four banks
  on top, the open bank's pad toggling back to the row. `TOOL` clamps (no wrap)
  and reads the engine names: `Viterbi` (the genre chain), `Xenakis` (modulo-sieve
  roots), `Operads` (the operad of multi-patterns — see the entry above) and
  `Markov` (binomial
  cascade over the bar sets density and register, `MOTION` sets the depth); the
  edit row also prints the full genre name, not the 7-char form.
  `Bindings.cpp/.h`, `Events.cpp`,
  `Display.cpp`, `Key4.cpp/.h`, `Modes.cpp`, `docs/modes/keymode.md`,
  `docs/cheatsheet.md`, `CHANGELOG.md`; compiled (`FLASH: code:752507`, 57 %);
  2026-12-04
- [x] **Knob motion recording — four CC automation lanes per channel** (the backlog
  item under `ENCMODE`; shipped 2026-11-28) — every channel carries four lanes of one
  CC value per step, up to **64 steps each**, played on each lane's **own** length and
  phase whatever the note pattern does, with `LEN` / `SPEED` / `SMOOTH` (a real ramp
  now: ~8 sends per update, never faster than 4 ms) through the destination knob's CC.
  A `REC` tap arms the record on `SEQ 1/2` (their note pass arms with it, header
  `Rec+Mot Armed`) and on every `ENCMODE` variant but the `ENC 4` save page; while
  armed the page's eight knobs send and capture instead of doing their own jobs, and
  a take is one pass over each lane's own `LEN` (the arm clears itself when the
  longest is done). The lane page is **`ENC 3`** (hold `ENC`): lane A–D · LEN ·
  SMOOTH · SPEED · destination knob · overdub, with `ENC 7` erasing the lane and its
  counter-clockwise turn undoing that erase. Lanes travel with the pattern (erase,
  rotate, `D#` doubling, `F#`/`A#` copy-paste), and `SEQ` draws them as bars per cell.
  RAM only (~5.3 KB across sixteen channels); `Mot.h/cpp`, `SeqClock.cpp`
  (`motPoll()`), `Events.cpp`, `Keyboard.cpp`, [ADR 0010](adr/0010-cc-motion-lanes.md),
  `docs/architecture.md`, `docs/limitations.md`; compiled, **not yet auditioned on
  hardware** (queued in *Active*)
- [x] **KEYMODE4 TONALITY page: four banks on F1-F4, 32 controls**
  (user request: *"when we are in KEYMODE4 tonality page, F1-4 buttons should
  toggle 4 banks (slowly dimmed cycling HUE or bright white when selected)"* plus
  the bank design) - the page was a four-knob OCT/SCALE/KEY/FSCALE shortcut.
  It is now four banks of eight, `F1`-`F4` pick the open one (white pad) while
  the others cycle hue slowly and dim, and the header's left slot names the
  bank. 26 new controls wired into `scorePc` / `deriveProposal` / the apply
  pass / `k4Variation`, six slots mirroring existing controls, all defaults
  neutral (opening the page changes nothing until a knob moves). `Key4.cpp/.h`,
  `Bindings.cpp/.h`, `Events.cpp`, `Display.cpp`, `Modes.cpp`,
  `docs/modes/keymode.md`, `docs/cheatsheet.md`, `CHANGELOG.md`; compiled
  (`FLASH: code:220560`); 2026-11-04
- [x] **KEYMODE4: auto advance -> F4, M2 = slowly hue-cycling TONALITY menu**
  (user request: *"in keymode4, we need to move auto advance to F4 so we can add a
  M2 menu (like ARP), the M2 menu button should be slowly cycling HUE"*) - `M2`
  tap toggled auto-advance, so the page slot had no room. `F4` tap = auto advance
  now (hold still = audition-only), and `M2` opens a sticky `ENC_KEY4_MENU` page:
  `OCT / SCALE / KEY / FSCALE` on ENC1-4 (`--` on 5-8), `TONALITY` in the header
  slot, dismissed with the mode like the EMB row. The M2 pad cycles hue at 4x the
  M3 marker's period (dim closed, brighter open), driven by a new 30 fps KEYMODE4
  repaint - the M3 cycle had no driver either and sat still between repaints.
  `Bindings.cpp/.h`, `Events.cpp`, `Display.cpp`, `Key4.cpp/.h`, `Modes.cpp`,
  `docs/modes/keymode.md`, `docs/cheatsheet.md`, `CHANGELOG.md`; compiled
  (`FLASH: code:216016`), `tools/header_lint.py` 0 findings; 2026-11-03
- [x] **Layer panel: mute arm never resets, MUTE breathes orange, ERASE dim dark red**
  (user report: *"layer mute should be dimmed orange and pulsing when selected (and
  selected by default, we should not have to re-arm mute each time we mute a layer),
  layer-erase should be dimmed darkred"*) - `layOvOpen()` already defaulted to `MUTE`, but
  pressing `C#` toggled the arm **off** (`Layer cmd off`) and an erase confirm cleared it,
  so mutes kept landing on the report instead. `MUTE` is now the resting selection that
  never disarms (`C#` re-selects), `D#` off and an erase confirm both fall back to `MUTE`,
  and the now unreachable `LAY_ACT_ARM_OFF` is gone. The orange was already in the LED hook
  but `pollModeLeds()` had no driver for the panel, so it was painted once and sat still: a
  30 fps repaint now runs while `layOvActive()`, making the selected mute breathe dim
  orange (~1 s) and leaving selected erase a static dim dark red. `Modes.cpp`,
  `Keyboard.cpp/.h`, `Events.cpp`, `docs/modes/seqmode.md`, `docs/cheatsheet.md`,
  `CHANGELOG.md`; compiled (`FLASH: code:215568`), `tools/header_lint.py` 0 findings;
  2026-11-03

- [x] **Overdub layers + hold-M2 layer overlay** (user request: *"holding M2 should
  show the different layers (4 max) of overdub on a dedicated keyboard overlay (same
  color as M2 button): black keys selects : mutelayer/ eraselayer/ undo/ redo/resetlayers"*,
  shipped 2026-11-04) — all design questions answered and implemented:
  - **A layer = one record pass over the whole pattern** (not per step). The pass picks
    `layPassPick()` = the **first layer with no notes anywhere** in the pattern, so
    pre-existing content counts as layer 1 (first pass over a written pattern lands in
    layer 2) and a set where all 4 are full **stacks into layer 4**; picked at pass start
    (`recState 1→2`).
  - **Tag scheme**: `stepLay[16][64][8]` = 0..3 (0 = layer 1, zero-init = base content),
    `recLay[16]` = the running pass's layer, `layMute[16]` = 4-bit per-track mute.
    DRUM steps never tagged (they gate per voice, like the OVERDUB claim). **RAM only, no
    EEPROM change.**
  - **Overlay**: opens on `EV_HOLD` of M2 in SEQMODE 1/2/4 (non-DRUM edit track; SEQMODE3
    and ENCMODE keep their own M2 jobs), closes on **every** M2 release
    (`layOvClose()` runs unconditionally, so a mode switch mid-hold cannot strand it).
    White **C D E F = layers 1–4** (report / confirm), black **C# = MUTE arm, D# = ERASE
    arm** (press again to disarm), **F# / G# / A# = undo / redo / reset**, G A B dark —
    all swallowed (press + release + click) via the `layHeld`/`layRel` masks so nothing
    leaks to the instrument. LEDs wear the **M2 pad's `seqPageColor()`**: white keys
    bright = notes / dim = empty / red = muted, black keys dim = command / bright =
    armed (`Modes.cpp modeLedHook`).
  - **Mute** = playback-only per layer (all-muted step rests; a follower filters with the
    FEEDER's mask + tag row; FREEZE/live/DRUM bypass); **erase** compacts notes+dt+tags
    per step (`stepAttClear` on emptied steps, `stepSyncFrom` after, undo pushed only if
    the layer had notes); **reset** = flatten all tags to 0 + clear `layMute` (undo only
    if non-flat).
  - **Undo/redo**: `LaySnap` (full step-table field set + `lay[64][8]` + mute mask + ch,
    no patLen/speed) × 8 slots × 2 stacks (`layStack[2][8]`, ≈55 KB RAM); `layPush()`
    clears redo and drops the oldest when full; undo and redo are one `laySwap()` that
    moves current state to the other stack then applies the top (switching edit channel
    like `stepSnapshotRestore`, then `seqOctClamp` + `stepSyncFrom`).
  - Tag lifecycle: zeroed in `stepAttClear`, written in `liveRecAppend`, rotated
    (`stepRotRow`), snapshotted (`snapLay`), mirrored (`stepSyncFrom`), copied
    (`patClip`, `seqPatRepeatInto`, `stepDrumToggle`, ext-assign fresh start).
  - `Keyboard.cpp/h` (storage, playback filter above the `plays` gate, overlay section),
    `Events.cpp` (M2 hold/release + first-in-block `layKeyHandle` dispatch with the
    header strings), `Modes.cpp` (panel LEDs); docs: `docs/modes/seqmode.md`
    (*Overdub layers — hold M2*), `CHANGELOG.md`, `docs/status.md` (Beta), `leds.md`,
    `cheatsheet.md`; `tools/header_lint.py` clean, build clean, flashed 2026-11-04;
    not yet auditioned on hardware

- [x] **ENCABLETONMODE — NEXT overlay + companion Ableton remote script** (user-approved
  plan, 2026-11-04) — a latched overlay inside ENCMODE rather than a fourth family: pads =
  the selected track's 16 Live clip slots (fill from the Teensy pattern, launch, stop,
  re-fill; empty/has-clip/playing/triggered/armed LEDs from the script), PREV (hold) = the 16
  tracks, M3 = the `FILL SCENE STOP ALL` F row, F1/F2 = parameter bank, F3/F4 = device, and
  the eight knobs auto-map to the device's parameters on a **new CC 64–71 block** so
  ENCMODE's CCs, dials and MIDI-learn maps are untouched. New `Link.h/.cpp` (framing, one
  queued message per `linkPump()`, HELLO/ACK liveness, chunked pattern streamer, param and
  clip caches), `Keyboard` per-track readers, `Bindings` `ENC_ABLETON`/`CTRL_ABLETON`/
  `STEP_ABLETON`, `Modes` overlay state + clip LED row, `Events` NEXT/PREV/M3/F/pad/encoder
  handlers, `Display` overlay screen (`LIVE <track>` header, 8 names + Live values),
  `SeqClock` pump, `.ino` init; `Remote Scripts/Teensy2048/` (ControlSurface, SysEx,
  listeners, clip writer, parameter pages, mixer fallback). Builds clean (FLASH 210 320),
  `tools/header_lint.py` 0 findings, script `py_compile` clean; Live behaviour left to
  audition (see the Active item). RAM only — no EEPROM change.
- [x] **`OVERDUB` did nothing while `FOLLOW` was ON** (user report: *"it is annoying
  when follow is ON, the overdubbed recorded notes are following sequence on the next
  loop so the overdub function is only working when follow is off"*, fixed 2026-11-04) —
  a follower throws the step's own chord away (`ch` read `stepChord[seqInCh[c]-1][fstp]`,
  and the stacked gate was `stack = !follow && …`), so notes stacked by a record pass
  were discarded on the next lap. Fix (design chosen with the user: **the step's own
  notes win, and only an `OVERDUB = ON` write earns that**): the record pass now
  **claims** a step when it stacks onto it — new `SEQ_ATT_OVDM` (bit 4 of `stepAtt`,
  which already travels with the content through rotate, copy/paste, the undo snapshot
  and `stepAttClear`), and `seqAdvanceOnce` skips the feeder resolution, the FREEZE
  latch and the live HARM / SKANK refresh for a claimed step, so it plays its own chord
  exactly as FOLLOW off would (engine pick, FX, FScale, PLAYBACK, per-step OCT/TRANS,
  HAND onsets; the `stack` gate counts it as a non-follower). Every other step keeps
  following; a plain record gesture (`OVERDUB = OFF`) never claims. `stepAttrs()` masks
  bits 4-5 before it synthesises the FX/TYPE LED pulses, so a claimed step cannot pulse
  an armed target it does not carry. Patterns are RAM only — no EEPROM change.
  `Keyboard.h`, `Keyboard.cpp`; docs `docs/modes/seqmode.md` (FOLLOW bullet + OVERDUB
  bullet), `CHANGELOG.md`; compiled (`FLASH: code:204304`), `tools/header_lint.py`
  0 findings, uploaded; **not yet auditioned on hardware**; 2026-11-04
- [x] **Live-record options on the M1 step-edit row — ENC2 LISTEN (CHORD/NOTE),
  ENC3 PLAY (GATE/RECORDED), ENC4 OVERDUB (OFF/ON)** (user report: *"when live
  recording an arp track … only a single note is recorded on one single step … we
  could set these options on ENC2-4 in the step edit (M1)"*; fixed 2026-11-04) —
  root cause was that `liveRecAppend` only ever saw keyboard **key edges**, so the
  arp you hear never fed the recorder and a fresh gesture cleared the step first.
  Shipped: **LISTEN** `CHORD` (gesture, as before) / `NOTE` — the live keyboard
  arp's output (and the EXT IN = `LIVE` injected pass) is written onto the step it
  sounds on, one note per step, with key-edge writes suppressed on a MONO track;
  capture hooks only ever see the gesture, never the track's own stored-step
  playback (no self-feeding). **PLAY** `GATE` (engine as before) / `RECORDED` —
  stored notes play verbatim, all at once, engine bypassed (octave + per-step
  `OCT`/`TRANS` still apply; step FX, FScale, strum/HAND onsets, COMP shaping and
  the BASS/LEAD fold are skipped). **OVERDUB** `OFF` (replace, as before) / `ON` —
  notes stack onto the step (duplicates skipped) and a stacked MONO step plays all
  its notes at once. Variants 1/2 only, MONO + POLY (DRUM keeps `--`), clamped
  4 counts = 1 state with no wrap, per track, EEPROM **1330 → 1380**
  (`recListen/recPlayback/recOverdub[16]` at b[1330..1377], `SEQ_RECMARK` at b[1378],
  cascade 1380→1330→1296→…, marker-validated so an older save still loads).
  `Keyboard.h`/`Keyboard.cpp` (enums, adjusters, `liveRecAppend`, hooks, playback
  gates, save/load), `Events.cpp` (dispatch in the `stepEditOn` branch), `Bindings.cpp`
  (labels), `Display.cpp` (DRUM `--` override + value column), docs: `docs/modes/seqmode.md`
  (new *Record options* subsection), `docs/reference/bindings.md`, `docs/cheatsheet.md`,
  `docs/glossary.md`, `docs/recipes/live-arp-from-daw.md`, `docs/status.md`, the EEPROM
  size lines in `timing.md`/`skank.md`/`lead.md`/`comp.md`/`drum-styles.md`/ADR 0003,
  `CHANGELOG.md`; compiled (`FLASH: code:204176`), `tools/header_lint.py` 0 findings,
  uploaded; **not yet auditioned on hardware**; 2026-11-04
- [x] **Inverted the channel picker: plain ENCMODE locks the steps, ENCMODE4 shows the sequence**
  (user request: *"we need to invert ENCMODE4 and ENCMODE select channel behavior for the
  steps : ENCMODE should have locked select channel and ENCMODE4 should still see the
  sequencer running"*) - the locked picker added the day before sat on ENCMODE4, so the
  ordinary ENCMODE left the steps on the sequencer and the double-click variant hid the
  playhead. One line of truth moved: `chSelOverlay()` now returns true for
  `MODE_ENC && modeVariant == 1` instead of `== 4`, and everything that reads it follows -
  the step-pad branch (press = `encSetChannel` + `channelLinkPropagate(1)` + `Channel N`),
  the yellow pad row with the bright yellow selected channel, and `modeHeaderLabel()`
  printing `CHANNEL SELECT`. ENCMODE4 therefore falls through to the normal step row:
  green playhead, step states, triggers, the M1 drum-voice mute and M2 channel mute
  overlays, so the dials can be worked while the pattern runs. Nothing else moved:
  variant 3 is still the momentary hold picker on all three families, ENCMODE4 + REC still
  saves the 36x16 CC values + channel, and ENCMODE4 still blinks. `Modes.cpp` (one
  condition + comments), `Events.cpp` (comment), `docs/modes/encmode.md`,
  `docs/reference/leds.md`, `docs/reference/display.md`; compiled (`FLASH: code:204176`),
  `tools/header_lint.py` 0 findings; 2026-11-03
- [x] **ARP MODE knob was missing the four pivot walk orders** (user report:
  *"some arp ORDER from ARP ORDER page M2/F1 (OUTIN, INOUT, CONV, DIV) are missing in
  the Arp Mode in M2 page"*, fixed 2026-11-03) - `OUTIN` / `INOUT` / `CONV` / `DIV`
  were reachable only from the F1 sub-page's `ORDER` knob: `arpMode` clamped at
  `SEQ_ARP_RANDOM2` and `seqArpModeName` had five entries, so the plain-page MODE knob
  stopped at `RANDOM2` and `ORDER = MODE` could never reach the pivot shapes. The enum
  now runs to `SEQ_ARP_DIV`, the clamp, the name table and the OLED value column follow,
  and modes 0..4 keep their meaning so an older save sounds identical.
  `SeqClock.h/cpp`, `Keyboard.cpp` (enum + ORDER/MODE note), `docs/generators/arp.md`,
  `CHANGELOG.md`.
- [x] **KEYMODE4 phrase templates are per-bar (AABB / ABAB / AABA now differ)**
  (bug found 2026-11-02, fixed 2026-11-03) - the restating templates copied the first
  half verbatim into the second, so AABB, ABAB and AABA all rendered `AA` halves and
  only ABAC differed. Restatement is a four-letter **bar map** now: a bar whose letter
  already played replays the first bar that carried it (AABB = cell A for bars 1-2 and
  a repeated cell B for 3-4; ABAB alternates; AABA's last bar returns to the opening
  cell; ABAC repeats only bar 3 from bar 1). The replay writes through the generation
  tick (`stepChordWrite` + `decodeChord`), so it advances the chain and the next new
  bar answers what was actually heard; a bar's planned landing and locked steps still
  win, so the cadence arc survives. Short patterns read the map from their first bars
  (32 steps: AABB/AABA repeat bar 1, ABAB/ABAC keep two new cells). `Key4.cpp`
  (`k4ApplyBody`), `Key4.h`, `docs/modes/keymode.md`, `CHANGELOG.md`
- [x] **Per-bar octave / transpose from the SEQ 3 keyboard row** (user request,
  explicit override of the freeze: *"in SEQMODE3 ... we should be able to hold a
  bar (on C D E F keys) and get the octave and transpose option for the selected
  bar"*) — holding a C-F pad arms an encoder overlay for THAT bar: ENC1 `OCT`
  (-2..+2), ENC2 `TRANS` (-12..+12 st), header `Bar 3 Transpose +5`. The shift
  folds into the track's octave/TRANS pair at playback (`shNoteK`), so KLOCK still
  snaps the transposed bar into scale and every engine path (MONO, POLY, STRUM,
  GNR8 FOLLOW) inherits it; stored chords never change, DRUM refuses both. Values
  live in `barOctM`/`barTrM` ([ch][4]), RAM only like the per-step fields.
  Hardware-verified 2026-11-03: the first cut armed the row but never
  repainted the encoder band (`headerShow()` redraws only the header), so the
  screen kept the base row; it now repaints on the pad press and on each turn.
  Compiled (FLASH 204176), `tools/header_lint.py` 0 findings, flashed and
  confirmed on the board.

- [x] **PHRASE on the encoder row, not the EMB menu** — `PHRASE` took `ENC7`
  (the row shows the template name, `FREE`…`AABA`, and turning it re-plans and
  regenerates); `ERA` moved to the EMB page's `ENC3` with its value intact and now
  regenerates on the turn instead of on the next row move. Chosen over mirroring the
  template in the header tail: the row is where the gesture happens


- [x] **KEYMODE3 `ENCOD` / `KBOARD` boot `locked`** (2026-11-02, user request): the
  link flags defaulted to free, so the encoder and keyboard channels only followed
  the SEQ edit channel after a turn. Both now boot locked; the loader tests for an
  explicit `2` (free chosen on the knob), so a save written under the old default
  (byte 0, no choice) boots locked too, and there is no EEPROM layout change.
- [x] **Documentation restructure (2026-11-02)** — the 103,568-character `README.md` (599 lines, one H1, no table of contents) split into a one-page landing plus a `docs/` tree by subject (`modes/`, `generators/`, `reference/`, `recipes/`, `adr/`); existing prose moved **verbatim**, with new pages for the glossary, cheat sheet, panel map, feature status, concepts, limitations, FAQ, style guide and bindings reference. `AGENTS.md` now points at `docs/` (ADR 0008). No firmware change.

- [x] **Chord-gen: phrase templates + cadence goal** (user design 2026-11-02 —
  highest-impact of the ten below) — generate in 2/4-bar phrases instead of
  slot-by-slot: **antecedent** ends open (V / ii / IV), **consequent** lands on
  I and often restates the antecedent's opening. New **PHRASE** control cycles
  AABB · ABAB · ABAC · AABA · FREE (today's behaviour). Code shape that decides
  the work: generation is **one causal weighted draw per step** (`k4ApplyBody`
  loop → `pickPc` → `scorePc`, `Key4.cpp:911/924`), and position only reaches
  the scorer through the cadence terms (`barEnd` = pos%16 ≥ 12 or last step,
  `phraseEnd` = last 16 steps) — the terms exist, so a phrase goal needs either
  a lookahead term in `scorePc` or a **backward planning pass from the cadence
  to the phrase head**; what is missing is *when* they fire and *what repeats*.
  Pairs with **cadence types as goals** and **motivic repetition** below

  **Built 2026-11-02 (first slice, freeze lifted by the user):** `planBuild()`
  rolls the cadence type from the CADENCE knob, sets the phrase-end degree as
  the last bar's plan and walks **backward** through `genreTable.trans` for
  every earlier bar end; `scorePc` gained a `plan` argument that multiplies a
  planned landing ×8 (and `pickPc`/`k4Refresh` thread it, so the proposals at
  a planned bar end agree with what M3 writes); the restating templates replay
  the opening half into the second half, keeping planned landings and locks
  — **revised 2026-11-03:** restatement is bar-level now (a four-letter map, so
  AABB / ABAB / AABA finally differ), see the Done entry above.
  Control: **EMB page ENC3 = PHRASE** (`ENC_KEY4_EMB`, no new page), clamped,
  RAM only. Header after M3/F1: `Plan V-I PLAN|CAD|GENR` — the arc-level
  diagnostic, **not** the full per-term attribution (that stays open in §9).

  **Readout follow-up (2026-11-02, from the user):** the CADENCE knob was a
  seeded weighted roll, so it left the type unchanged while the knob moved and
  only ever showed a number - it is now a **band selector** (HALF `ii-V` under
  25, PLAGAL `IV-I` under 50, AUTHENTIC `V-I` under 75, DECEPTIVE `V-vi`
  above; the continuous value still scales the cadence terms). The ENC row
  reads **MOOD** out as DARK/COOL/MIXED/WARM/LIGHT and **CAD** as the pair
  (`V-vi`); turning either knob announces the word in the header last (after
  the proposals line), and with PHRASE=FREE the header shows `Cadence V-vi`
  instead of `Plan --`.

- [x] **Chord-gen: cadence types as goals** — expose the target: **AUTHENTIC**
  (V–I) · **PLAGAL** (IV–I) · **DECEPTIVE** (V–vi) · **HALF** (end on V) ·
  **MIXED**, and plan **backward** from it so the ending is guaranteed strong.
  The detector already exists (`barEnd`/`phraseEnd` pair terms in `scorePc`);
  this turns it from a nudge into a destination

  **Built with §1 (2026-11-02):** the four cadence types are the plan's goal
  rollers (`AUTHENTIC` V–I default, `PLAGAL` IV–I, `DECEPTIVE` V–vi, `HALF`
  ii–V), weighted by the CADENCE knob; the backward pass is what makes the
  landing a destination rather than a nudge. `MIXED` needs no extra code — it
  is what the knob-weighted roll already does.

- [x] **ENCMODE4 = locked channel picker** (user request: *"we should make
  the encoder select channel overlay locked in ENCMODE4 (enter
  ENCMODE4=always select channel on steps)"*) — the variant-3 channel
  overlay was momentary only (hold ENC → ENC3), so picking the CC channel
  meant holding the mode button with one hand. **ENCMODE4 now owns the step
  pads as the channel picker for the whole variant**: double-click ENC and
  the 16 pads are the encoder's 16 MIDI channels (pad N = `Channel N`, press
  calls `encSetChannel(sidx + 1)` + `channelLinkPropagate(1)` and repaints
  the CC dials, since they belong to the new channel). The four places that
  each carried their own copy of the variant-3 test now call one predicate,
  **`chSelOverlay()`** in `Modes.cpp/.h` (press handler `Events.cpp`, LED row
  `Modes.cpp`, playhead `SeqClock.cpp`, header label `Modes.cpp`), so the
  pads and the label cannot disagree: ENC4's left header reads
  `CHANNEL SELECT` and the sticky pad is bright yellow. The M1/M2 mute
  overlays still outrank it while held (they are momentary and take the row
  back on release), and leaving the variant (click = ENC1) hands the pads
  back to the sequencer immediately. `Modes.h/cpp`, `Events.cpp`,
  `SeqClock.cpp`, README (mode table, variant note, ENC-screen bullet, header
  and step-pad legend); 2026-11-02 **— flashed and confirmed on the board by
  the user (*"works nicely"*)**

- [x] **Keyboard on a DRUM track = one dim OrangeRed pad grid, no KEY/SCALE** (user request: *"when the Keyboard is set on a drum track, it should be all dimmed OrangeRed and not be affected by the scale or key (it's a drum track)"*) — new `keyDrumTrack()` (`Keyboard.cpp/h`: `seqTrackOf(keyChannel() - 1) == SEQ_TRACK_DRUM`) gates three paths. `Modes.cpp modeLedHook`: the keyboard row is drum-aware — **idle dim OrangeRed** (`DRUM_KEY_IDLE` 40, dimmer than the `KEY_DIM` 128 first shipped on the user's "should be dimmer" follow-up), a pad whose note the playhead is sounding **blinks dim green** (`kbDrumPlays()` matches the exact note the pad sends, `12*oct + 24 + k`, not a pitch class), and a voice muted in the ENCMODE drum-voice overlay reads **dim orange** (`drumVoiceMuted()`, checked first so the blink never lights a silent voice). The scale dead-key black, the KEYMODE2 chord tint, the KEYMODE4 proposal rainbow and the out-of-scale red flash are all skipped on a drum track (`!drum`); touch still flashes white. **Drum octave + voice pick (same day, user request: *"by default the Keyboard should be set to Octave 0 for a drum track, pressing a note on the keyboard when set on a drum track should also select the corresponding voice sequencer (same as holding M1 and pressing a pad but the direct way: pressing C# = hold M1 and press step2)"*)**: the octave **snaps to `KEY_DRUM_OCT` = 1** on landing on a drum track — the kit's C1 = 36 (note math `12*oct + 24 + k`), so C1–B1 sits under the pads; the user's "octave 0" would have sent 24–35, an octave below the whole map, so it was confirmed as octave 1, and the snap is **edge-triggered** (`keyDrumOctPoll()` in `Keyboard.cpp`, called from `SeqClock.cpp` beside `keyMonoPoll()`) so the octave knob still transposes the row afterwards. A pad press on a drum track also **picks that drum voice** for the step edit (`drumPartSet(note - 36)` in `keyPadPress`, the direct form of hold M1 + step N: C = part 1, C# = part 2), so the voice under the finger is the voice the steps toggle. **Follow-up fix (user: *"if i go to a drum track it automatically changes the keyboard for other tracks to octave 1 but it should not change the other tracks octave setting"*)** — the snap is now local: `keyDrumOctPoll()` holds the other tracks' octave aside on entry (`octBeforeDrum` / `octHeld`) and restores it on the way out, so the boot/other-track octave (`KEY_OCT_DEF` = 3) is untouched and only a live drum track reads 1. **Per-track octave (user: *"i'd like each track to keep its own keyboard octave setting in KEYMODE (all variants) so that changing a keyboard octave in a track does not affect other tracks channel (should be 3 by default for all tracks except drum tracks that have their special behavior)"*)** — `keyDrumOctPoll()` became `keyOctTrackPoll()`: two 16-slot tables (`octPitch`/`octDrum` plus seen flags, RAM only like the octave itself) hold each track's KEYMODE octave, and the poll uses (track, drum-ness) as the key — stash the live octave into the outgoing slot, load the incoming one — so defaults are 3 for pitched rows and 1 for a DRUM row and no track shares another's setting. The knob still writes the live value, so every KEYMODE variant (ENC1 and the KEYMODE4 PREV overlay) is covered without touching `keyOctaveAdjust`. `Keyboard.cpp keyPadPress`: the scale filter no longer silences pads and the KEYMODE2/KEYMODE4 chord engines are bypassed on a drum track (no chord is snapped to KEY + SCALE) — every pad sends its own chromatic note C–B into the pending chord / live record. `updatePending()` and `liveHeldChord()` follow the same rule so the pending chord and any follower see the held drum notes instead of a chord-engine snapshot. README (*Keyboard Playing*); 2026-11-01

- [x] **EXT IN = LIVE — live external arpeggiator (ARP track got its chord back instead of an arpeggio)** (user report: *"i set a track as an external instrument in ableton to send on midi channel 5, on my device i set track 5 to be a mono/ARP track, i send a chord from my DAW on channel 5, the received signal in my DAW on channel 5 is a chord and not arpeggiated notes"* — diagnosed as two stacked behaviors: EXT IN = THRU was forwarding the chord **verbatim** by design, and underneath, **the ARP engine never played the incoming chord live**: external notes only fed the **pending chord** (the record buffer) while the playhead reads **stored** steps only (`stepChordLen[c][stp] > 0`; empty = rest) and the keyboard's live mono/arp voice is KEYMODE-key-driven only, so an empty pattern played nothing and THRU echoed the raw chord) — user chose to **build the live path**: new fourth EXT IN mode **LIVE** (`SEQ_EXTIN_LIVE`, ENC3 cycles OFF/ON/THRU/LIVE, clamped no wrap, header `Ext In LIVE`, name table gains `LIVE`), for **MONO + POLY** tracks (user's scope choice; DRUM excluded — its steps carry part ids, not chords). **Semantics**: while the transport runs, an **empty own step** (unassigned *or* disabled — both are stored as len 0, documented) plays the track's **pending chord** through the normal engine — a MONO/ARP track walks it (arpIdx advances per step: chord in from the DAW → arpeggio out, no recording), a POLY track replays it (chord repeater) — **only while the gesture is HELD**: new `liveGestureHeld(s)` helper (external `extHeldLen[s] > 0`, or the keyboard engine sounding on a channel the sequence listens to — the same gate `updatePending()` feeds; pending itself survives release by design, so held-ness is checked separately) → release rests those steps again. Injection point in `seqAdvanceOnce` **before** `plays = len > 0`: `liveIn` fills `len` from `pendingLen[c]` and the `ch` pointer picks `pending[c]`; **stored steps keep their chords**, FOLLOW listeners keep reading their feeder (`!follow` guard), the HARM live-derive/SKANK blocks still override when they apply, mute/prob/gate/FX paths unchanged. `Keyboard.h` (enum + docs), `Keyboard.cpp` (clamp bound → LIVE, name table, `liveGestureHeld`, injection + `ch` ternary); README (EXT IN bullet: LIVE semantics, held-gate, empty=disabled note, transport lock); compiled (FLASH 197648), `tools/header_lint.py` **0 findings**, flashed (`usb:1100000`); 2026-11-01

- [x] **EXT IN + SRC on SEQMODE4 ENC3/ENC4 (per-track external MIDI in)** (user request: *"in this SEQMODE4 we should add EXT IN on ENC3 (ON/OFF/THRU, not wrapping) to set if the track is listening to external incomming MIDI. ENC4 should be source (USB/DIN/BOTH)"*) — SEQMODE 4's input row: **ENC3 = EXT IN** (`OFF` / `ON` / `THRU`, clamped, no wrap; header `Ext In THRU`) is the per-track gate on the external-note path, **ENC4 = SRC** (`USB` / `DIN` / `BOTH`, clamped, no wrap; header `Ext Source USB`). **OFF** ignores external notes, **ON** = the behavior every track always had (notes whose channel matches the track's input channel feed its pending chord / record / assign), **THRU** = listen **and forward** those input-channel-filtered notes out on the track's **output channel** over USB (a per-track thru box; velocity verbatim) — THRU release edge cases covered: leaving THRU (or the port that carried its notes) sends note-offs for everything it forwarded first, so nothing hangs at the host, and a mode/source change clears the track's held-note bookkeeping so a release arriving after the change (or from a now-excluded port) cannot leave a stale note. **New hardware: 5-pin DIN MIDI input on Serial2 (pin 7 RX / pin 8 TX)** — the firmware had none; `MIDI_CREATE_INSTANCE(HardwareSerial, Serial2, DIN_MIDI)` from the Teensyduino-bundled FortySevenEffects lib, pumped in `seqPumpMidi()` alongside `usbMIDI` (same 64-message bound). **Notes only** on DIN (user decision): no clock/transport handlers, so two clock sources can never double-advance uClock; SYNC=EXT stays USB. Gating: `extNoteOn/extNoteOff` gained `port` (`EXT_PORT_USB`/`EXT_PORT_DIN`) + velocity args and check per sequence `extSrcAllows(s, port)`; a note-off only releases tracks whose SRC allows its port. **EEPROM** grew **1296 → 1330 bytes** (`extInMode[16]` at b[1296..1311], `extInSrc[16]` at b[1312..1327], `SEQ_EXTIN_MARK` at b[1328]; backward-tolerant cascade 1330→1296→1262→…, marker-validated like the others); older saves boot **ON + USB** (the behavior every build had before). `Keyboard.h/cpp` (state, adjusters, gated ext-note path), `SeqClock.cpp` (DIN handlers/pump/init), `Events.cpp` (dispatch, page-ownership guards mirror the swing row), `Bindings.cpp` (`ENC_SEQ4` = SWING/AMT/EXT IN/SRC), `Display.cpp`, README (SEQMODE 4 section retitled *Swing + External In*, MIDI I/O + libraries); compiled (FLASH 197200), `tools/header_lint.py` **0 findings**, flashed (`usb:1100000`); 2026-11-01

- [x] **SEQMODE3 track verbs: pattern copy/paste + length keys + bar follow** (user request: *"SEQMODE3 : C# = pattern /2, D#= pattern*2, F# = copy, A# = paste, G# = follow (the bar moves with the green dot)"* — closes the Backlog's **Pattern copy/paste**) — the five **black keys** of the bar octave (pads 37–41 of `groupKeyboard`: C 25 · C# 37 · D 26 · D# 38 · E 27 · F 28 · F# 39 · G 29 · G# 40 · A 30 · A# 41 · B 31) carry the track verbs beside the C–F bar buttons, intercepted in the same `kidx` block and swallowed through the same `barHeld` mask, so a press leaks no MIDI note. **C#/D#** halve/double the edit track's length through one shared `patLenApply` (0..64 clamp like ENC2, window page pulled back onto a bar that still exists, `harmFeederChanged` mark); **F#/A#** copy and paste the whole step table through a new one-slot RAM clipboard (`patClip` in `Keyboard.cpp`: chord+len, attribute byte, FX, EMB params, per-step OCT/BRW/PROB/TRANS, HAND strum onsets, DRUM per-voice accent/prob masks, SKANK locks, all 64 steps) — paste claims the one-level undo slot first, cuts the sounding notes (`seqEraseNotes`), clears the step history, then `seqOctClamp` + `stepSyncFrom` so followers and HARM tracks re-derive, and the destination keeps its own track settings; **G#** toggles bar follow (`viewChase[16]` + `seqStepViewChaseSync` from the playhead advance), so the edit window chases the green dot and jumps onto the sounding bar when switched on. The **undo snapshot grew the SKANK locks** (`snapSkankB`) — without them M3 hold could not undo a paste on a SKANK track. Headers: `Pattern N Steps`, `Copied N Steps`, `Pasted N Steps`, `Nothing to Copy`, `Clipboard Empty`, `Bar Follow On/Off`. `SeqClock.h/cpp`, `Keyboard.h/cpp`, `Events.cpp`, README (new SEQMODE3 *Track Verbs*); 2026-11-01  **Rev: D# doubling also repeats the old pattern into the added steps** (user: *"4 chords on steps 1-4, press pattern*2 - those 4 chords should be set to the next 4 steps"*), via `seqPatRepeatInto`.  **Rev 2: clipboard carries the track, and the row latches** (user: *"copy/paste should also apply the track length and speed"* + *"once an element from the keyboard of SEQMODE3 is touched (copy paste or bar select or bar follow), the Keyboard should keep the SEQMODE3 overlay for this track until keyboard is selected again for this track (using KEYMODE3+selecting the track)"*) — the clipboard gained `patLen`/`spdIdx` (captured in `seqPatCopy`, written by `seqPatPaste` through the new `seqPatLenApplyOf` so it gets the same 0..64 clamp, edit-window fix-up and `harmFeederChanged` mark as the C#/D# keys, plus `seqSpeedSetOf` for the speed rung); the one-level undo slot snapshots both, so **M3 hold** restores the old length and speed as well. New keyboard latch in `Modes.cpp` - `seq3KbRole()` (SEQ3 held **or** a track latched), `seq3KbLatch(ch)`, `seq3KbRelease()` - so any C-F bar press or black-key verb press commits the pads to that track's SEQ3 row **in every mode**, until KEYMODE3 picks the keyboard's channel (`Channel N`): the Events gate for both rows and the LED branch + the 30 fps bar pulse in `Modes.cpp` follow it, and the pads stay swallowed while latched (no stray notes). `Keyboard.cpp/.h`, `SeqClock.cpp/.h`, `Modes.cpp/.h`, `Events.cpp`, README (*Track Verbs*); 2026-11-02

- [x] **Per-track swing (SEQMODE 4 = timing screen)** (user request, explicit override of the freeze: *"we need to add swing independently per track, should be done within SEQMODE4 using ENC1 and ENC2, ENC1 should be used to select different kinds of swings (emulations from existing machines) and ENC2 will control the amount"*) — each of the **16 tracks** now carries its own **swing STYLE + AMT**, edited on the SEQ edit channel. **SEQMODE variant 4** becomes the timing screen: **ENC1 = SWING** (style selector), **ENC2 = AMT** (0 = straight .. 100 = the machine's full shove, 1 count = 1%); variants 1/2 keep **ENC1 = OCT** / ENC2 idle, and an open page (GNR8/ARP/LEAD/HARM/COMP/SKANK/DRUM, or a step-edit sub-page owning the slot) keeps its knob — the swing row only lives on the plain track view. **Styles** (each pairs the off-beats of a 16th/8th grid and caps the shove): OFF · MPC60 (16th, ≤75%) · MPC3K (70%) · SP1200 (72%) · LINN (62%) · TR808 (66%) · TR909 (64%) · SHUFFLE (8th pairs, ≤75%) · TRIPLET (8th pairs, ≤67%); **effective ratio** = 50% + (AMT/100)×(max−50), ENC1 header `Swing <STYLE>` / ENC2 header the effective ratio, both clamped no-wrap. **Scheduling** (`SeqClock.cpp` `seqSwingPoll()` + `Keyboard.cpp` a 16-slot `swingQ` FIFO): the off-steps of a swung track are **deferred** by the swing depth (on-steps stay on the grid), a full queue falls back to straight (never loses a step), and the queue is cleared on transport start/stop so no stray step leaks into a fresh run. **EEPROM** grew **1262 → 1296 bytes** (style[16] + amt[16] + `SEQ_SWING_MARK`, backward-tolerant cascade 1296→1262→…; older saves boot style = OFF, AMT = 50). `SeqClock.h/cpp`, `Keyboard.h/cpp`, `Events.cpp`, `Bindings.cpp` (`ENC_SEQ4` = SWING/AMT), `Display.cpp`, README (new *Swing* section); compiled (FLASH 189132), `tools/header_lint.py` **0 findings**, compiled + flashed (`usb:1100000`); 2026-11-01

- [x] **Maqam rows: Rast / Bayati / Hijaz (51 → 54 scales)** — the maqam list rendered in 12-TET, which is all a 12-note table can do with the jins half-flats (the ¾ steps are rounded to the nearest semitone): **Rast** `0x6AD` {0,2,3,5,7,9,10} (Noble) — jins Rast reaches C‑D‑E♭‑F‑G‑A‑B♭, i.e. the **Dorian** set, kept as a named row so the maqam name is findable on the knob; **Bayati** `0x6AB` {0,1,3,5,7,9,10} (Intimate) — jins Bayati 1.5‑1.5‑2 semitones off the second, a ♭2 with a **natural 6**, so genuinely new (distinct from **Phryg**, which has the ♭6); **Hijaz** `0x5B3` {0,1,4,5,7,8,10} (Yearning) — jins Hijaz, same set as **PhrDom** and likewise a named alias. **Saba** was already added in the previous batch; its mood is now `Mourning` (was `Wailing`) to match “deep grief / sorrow”. Appended at the end of all three arrays so indices 0–50 are unchanged; `KEY_SCALE_COUNT` 51 → 54 (RAM only, never saved), names ≤ 7 and moods ≤ 9 chars; `Chords.h`, `Chords.cpp`, README; 2026-11-01

- [x] **KEYMODE scale moods made explicit** — the one-word mood the header flashes when a scale is picked (ENC2 in KEYMODE) was vague or misleading on the idiom scales: **Span8** `Moorish` → `Spanish`, **PhrDom** `Fiery` → `Flamenco`, **HunMin** `Wild` → `Gypsy`, and the same class of vague words fixed elsewhere: **DbHarm** `Majestic` → `Arabic` (double harmonic / Byzantine), **Mishbrk** `Lively` → `Klezmer`. Only `kScaleMood[]` in `Chords.cpp` changed — names, patterns and `KEY_SCALE_COUNT` are untouched, all moods stay ≤ 9 chars for the 6x12 header font; 2026-11-01

- [x] **KEYMODE scale table: 39 → 51 scales (+ Mishbrk fix)** — the KEYMODE **ENC2** scale list gains the scales Ableton ships that were still missing, **appended at the end of all three tables** so no existing scale index moves: **HarmMaj** (harmonic major, Grand), the five **Messiaen modes of limited transposition** — **Mesia3** (9-note 2-1-1 ×3, Hypnotic), **Mesia4** (Alien), **Mesia5** (6-note, Ritual), **Mesia6** (Spectral), **Mesia7** (10-note, Cluster) — plus **Span8** (8-tone Spanish), **Saba** (maqam Saba in 12-TET, Wailing), **Iwato** (Bleak), **Kumoi** (Koto), **PelogS** (Pelog Selisir, Gamelan), **PelogT** (Pelog Tembung, Bronze). Sets cross-checked against Wikipedia / Ian Ring / Op de Coul; names kept ≤ 7 chars for the 32-px OLED value column. Skipped as duplicates of existing rows: Bhairav/DbHarm, Hungarian minor/HunMin (Nawa Athar), Phrygian dominant/Hijaz, Algerian (= HunMin or DbHarm), Dyad/Rast (Mixoly/Dorian). **`Mishbrk` was mis-patterned** — `0x6F1` = {0,4,5,6,7,9,10} matched no Misheberakh; corrected to the klezmer/Ukrainian-Dorian set {0,2,3,6,7,8,10} = `0x5CD` (4th mode of harmonic minor). `KEY_SCALE_COUNT` 39 → 51 (RAM only, never saved), `Chords.h`, `Chords.cpp` (`kScaleName`/`kScaleMood`/`kScalePat`), README; 2026-10-31. **Also fixed (found while verifying — six pre-existing rows whose mask disagreed with its own comment set):** `MelMin` `0xABD`→`0xAAD` (sounded a natural 4th), `Lydian` `0xAE5`→`0xAD5` (had F♮ and no E), `DbHarm` `0xB13`→`0x9B3` (only 6 notes — no 4th, no 5th), `HunMin` `0xB2D`→`0x9CD` (natural 4 + ♭6), `Lyd#2` `0xAE9`→`0xAD9` (natural 4 instead of the 3rd), `NeaMaj` `0xABB`→`0xAAB` (8 notes, spurious natural 4)

- [x] **ENCMODE main screen: eight 270° CC dials, no button legend** (user request: *"in ENCMODE remove buttons labels in the bottom and draw 270° dials for the CC values, this will make a grid of 4*4 : row 1 DIALS (CC value inside the DIAL) CC# underneath the dial, 3rd row is the second row of dial with their value inside and their CC# on the bottom row"* — ENCMODE3 explicitly untouched) — new **`drawCcDial(cx, cy, val)`** in `Display.cpp`: a 270° ring (radius **8**, 16 px tall = the largest that leaves room for two dial rows *and* their CC numbers in the 48 px band), **90° gap centred at 6 o'clock** (0 at the lower-left end, 127 at the lower-right), sampled every 5° with `sinf`/`cosf` and drawn as a polyline rather than `u8g2.drawArc` (whose angles are 0–255 counter-clockwise and whose 8-section code needs the wrap handled by hand), plus a **2-px value tick** at `225° + 270·val/127` and the value itself centred inside the ring via `getStrWidth`/`getAscent`/`getDescent`. `refreshMainScreen()` gets an early block for `modeBase == MODE_ENC && modeVariant != 3` that draws the **4×4 grid** — dial (`encCcValue`), `CC%u` (`encCcNum`) centred at baseline 38, dial, `CC%u` at baseline 62 — then returns **before** the label/value loops and the `ctrlLegend` loop, so the bottom button legend disappears exactly where the dials take over. Row 2's CC numbers follow the F bank / M3 page group, so the bank is still on screen. **ENCMODE3 is byte-identical** (its branch never reaches the new code). Verification: rendered the *extracted* `drawCcDial` + grid block through the real u8g2 C core on the host (ssd1306 128×64 framebuffer) — rows **16–61** used, rings 16–30 / 40–54, CC text 33–37 / 57–61, no overlap or clipping, 3-digit `127` clears the ring by 1 px each side after the tick was shortened to r−2; the value box sits dead centre on the ring's mid-line (that check caught the first version sitting 1 px high). Compiled (FLASH **185 612**, RAM1 104 096 — +3 008 B of flash for the float trig) and **flashed** (`usb:1100000`); `header_lint.py` still **0 findings**. `Display.cpp`, README (ENCMODE + Main screen); 2026-10-26
  - **Refinement (same day, user: *"the font for the CC# should be smaller, the outline of the dial could be thinner and the indicator (value tick) could be bigger (maybe even 1 pixel outside the dial)"*)**: (1) the ring is now **`u8g2.drawArc(cx, cy, 8, 224, 160)`** — u8g2's Andres rasteriser, angles 0..255 with 0 at 3 o'clock, so 160..224 is the bottom quarter and its complement is the 270° wanted. Measured on the host: **37 px of ink for the 270° arc and 44 for the full circle, against 49 for the 5° polyline** it replaced — that extra 12 px was the lumpy weight being read as a thick outline. (2) the pointer is **4 px, from r−2 to r+1**, so one pixel sits *outside* the rim; the dial is now 19 px tall, which is why (3) the CC number moved to **`u8g2_font_3x3basic_tr`** (3 rows tall, 13 px for `CC17` against 15) — the freed rows are what keep the outward pixel off the caption. Geometry re-rendered on the host after the change: dials at **cy 25 / 49**, captions at baselines **39 / 63**, ink rows 16–31 / 36–38 / 41–56 / 60–62, one empty row between every element, nothing in the header band (16) or on the last scan line (63). Compiled (**FLASH 187 404**, RAM1 105 120 — the Andres arc and the third font cost more than the polyline it replaced) and **flashed**; `header_lint.py` still **0 findings**.
  - **Refinement (2026-10-27, user: *"the font for the CC# is too small, maybe the dial should be bigger so the CC# can fit between the dial beginning and end"*)**: 3×3 was unreadable, so the ring went **r 8 → r 9 (19 px wide, 21 px tall with the outward pointer pixel)** to make room for a real caption. 5×7 (`CC17` = 19×6 px) fit exactly edge to edge and was built and rendered first, but the user came back with *"5x7_tf is big"* — so the caption is the step in between: **`u8g2_font_micro_tr`**, a 4×6 font at **15×5 px** (`CC17`), centred under its ring with 2 px of inset each side. Fonts measured on the host for `CC17`: 3×3basic 13×3, **micro_tr / tom_thumb_4x6 / 4x6_tr 15×5**, 5×7 19×6, 6×10 23×7 — the 15 px group is the only "in between"; micro_tr was picked over 4x6_tr (whose `C` is a 3-px diamond) and tom_thumb (2-px `C`) because its caps are full 3-px strokes and it matches the value font’s height, so value and caption now read as one size. Stack: dials at **cy 26 / 50**, captions at baselines **39 / 63** — ink rows 34–38 / 58–62, i.e. **1 px** under the ring’s ends (33 / 57), **2 px** above the next rim (41), and scan line 63 left free. Verified by rendering the *extracted* `drawCcDial` + grid block through the real u8g2 C core, once with the dials suppressed and once with the captions suppressed: **0 shared pixels**, ink rows **16–62**, nothing in the header band, caption span **15 px inside a 19 px ring** in every column (`9..23` in `7..25`, `41..55` in `39..57`, `73..87` in `71..89`, `105..119` in `103..122`). The value **inside** the ring stays 4×6 (5×7 measured 0 shared pixels too, but only the CC# was reported). Compiled clean for `teensy41:usb=midi`: **FLASH 187 404**, RAM1 105 120 (5×7 is no longer linked at all — `u8g2_font_micro_tr` is in the ELF, `u8g2_font_5x7` is gone); **not flashed — the Teensy was off the bus** both times (`arduino-cli board list` showed only Bluetooth/JBL serial ports), run `./tools/fw.sh upload` with it plugged in. `Display.cpp`, README (ENCMODE *Screen* bullet); 2026-10-27
  - **Refinement (2026-10-27, user: *"could the indicator be one pixel wider ?"*)**: the value tick is now **2 px wide** — a second `drawLine` pass **one pixel across** (the radial direction turned 90°, `(cos av, sin av)`, rounded), with the offset flipped whenever `py > 0` so the added pixel always lands on the **upper** side and can never grow down into the CC caption in the ring's bottom notch at either end of the travel. Measured on the host with the extracted `drawCcDial` through the real u8g2 core: **2.6 px of ink per dial** more than the 1-px tick (9 469 vs 9 137 summed over all 128 values in both rows; 2 / 3 / 3 px on the sample values), while the dial's bounding box, ink rows **16–62**, `clash=0` against the CC captions and `header-band ink=0` are all **unchanged**; no value in either row reaches its caption band (lowest dial row 33 / 57 against captions starting 34 / 58), and a zoom render at the top of the travel shows the tick as `##`. Compiled (**FLASH 187 468**, +64 B) and **flashed** this time (`usb:1100000`, hex 12:15:37, after the 12:13:37 edit) — so the r9/micro_tr dial layout above, built but never flashed at 09:51, went onto the board with it; the shipped `drawCcDial` in the build's `.lst` carries **two `bl u8g2_DrawLine`** sites. `Display.cpp`, README (ENCMODE *Screen* bullet); 2026-10-27

- [x] **Scale change announces the mood only, not the scale name** (user report: *"when changing a scale the header should just give the scale mood 'HAPPY' 'SAD'... and not complete name (the name is in the label of the knob)"*) — the KEYMODE scale branch built `Scale <full name> (<mood>)` with a length dance (`Scale Harmonic Minor (Dramatic)` = 33 chars, so the tail was cut by the 21-char band and the mood — the part that tells you how it sounds — was the first thing lost). The knob's own value line already prints `keyScaleName()` (`HarmMin`), so the strip now goes through `headerAnnounce("Scale", keyScaleMood())`: **`Scale Happy`**, **`Scale Sad`**, `Scale All Notes` — 9–15 chars, never clipped. The 39-entry `kScaleFull` table and `keyScaleFullName()` had no other caller and are **removed** (`Chords.cpp/h`); the explicit `strlen`/`snprintf` width juggling in `Events.cpp` is gone with them. Compiled (FLASH 182604 −128 B, RAM1 104096 −1024 B) and **flashed** (`usb:1100000`); `Harmonic Minor` no longer appears in the ELF, `Scale` does; `tools/header_lint.py` **0 findings**. `Events.cpp`, `Chords.h/cpp`, README (Header); 2026-10-26

- [x] **Refused step press on a follower is silent — header now names the empty feeder** (user report: *"when trying to activate a step on a following track and the feeder is not playing anything, the step cannot be activated, the header should warn the user the feeder is empty"*) — `stepChordPress` returns **0** when it finds nothing to copy, and the SEQMODE step handler only logged `n > 0`, so a follower whose **input track (ENC5)** had no steps left the pad dark with no header and no LED change — indistinguishable from a dead pad. New **`stepRecordWarn()`** (`Keyboard.h/cpp`): the refusal stores a full-word reason in a module-level pointer, set to **`Feeder track empty`** when the input track differs from the edit track and the new **`trackHasNotes(x)`** finds no note in its pattern (the exact case `srcStepBack` fails on), else **`No notes to record`**. `Events.cpp` shows it via `headerShow` (plus the Serial line) on `n == 0`. A POLY **HARM** track only reads the feeder while **FOLLOW** is on, so with FOLLOW off it reports `No notes to record` instead of blaming an input track it never looks at. Both messages are 17/18 chars — inside the 21-char band — and pass `tools/header_lint.py` (**0 findings**). Compiled (FLASH 182732, RAM1 105120) and **flashed** (`usb:1100000`); both literals confirmed in the flashed ELF. `Keyboard.h/cpp`, `Events.cpp`, README (Step Recording + FOLLOW bullet); 2026-10-26

- [x] **OLED header: full parameter names, Channel Select, ARP page names** (user report: *"the temporary zone are incorrect, some are not even displayed… ENCMODE3, SEQMODE3 or KEYMODE3 should display 'Channel Select', pressing a step should then display the Selected Channel#, selecting F1 in ARP should display the full menu name (ARP ORDER)… avoid short names in the temporary header"*) — four separate causes. (1) **The left slot printed internal codes** (`modeName()` → `ENC3`/`SEQ1`/`KEY2`); it now uses the new **`modeHeaderLabel()`**: `ENCODER 1`, `SEQUENCER 3`, `KEYBOARD 2`, and **`CHANNEL SELECT`** for variant 3 (SEQMODE3 only while its pad overlay is up — an encoder turn hands the pads back and the label returns to `SEQUENCER 3`). (2) **Variant 3 announced nothing**: the hold now flashes `Channel Select`, and a step press in the channel overlay shows **`Channel 7`** (it used to leave the pad's own `Step 7` label up, i.e. the wrong information). (3) **Most knobs were silent** — every encoder branch that only logged to Serial now announces: SEQ octave/gate/velocity/probability/accent velocity, all of SEQMODE3 (pattern length, follow, speed, input channel, track type, mono/poly type, tempo), the GNR8 dials and option pages, the ARP page dials **and the new ARP sub-pages** (`Arp Order Up`, `Arp Weight 40%`), LEAD, HARM, COMP, SKANK, DRUM, KEY octave/scale/root, KEYMODE2 chord params, the KEYMODE4 genre row + PREV row + held-step row, and the ENC CCs (`CC 21 = 64`). (4) **Existing messages were codes** (`GNR8`, `klock ON`, `ENCOD locked`, `map GM`, `rot N`, `trans +k`, `comp N`, `pick step`, `step 5 oct +1`, `chain from N`, `N steps tie`, `ADDS`, `EXT`, `ACC`, `PROB`, drum `var`/`mot`, strum `GTR2`/`SUSCOM`, `rec armed`, `kbd ch mismatch`, `clock INT`, …) — all rewritten in whole words, including a **new full scale-name table** (`keyScaleFullName()`: `HarmMin` → `Harmonic Minor`, 39 entries) with the mood appended in parentheses when the line still fits. New **`headerAnnounce(name, value)` / `headerAnnounceInt(name, value, suffix)`** in `Display.cpp` is the one path every message takes; **`headerText` 24 → 40 bytes**, `HEADER_MS` 2000 → **2500 ms**, and a message wider than the band is **pinned to the left edge** instead of running off-screen (the left label starts at x=0 and yields first, so `KEYBOARD 4` still fits beside the KEYMODE4 progression). New **`tools/header_lint.py`** fails the build check on over-wide literals and on the banned shorthand. Verified: lint **0 findings** (32 exact messages, 44 format-built), compiled clean for `teensy41:usb=midi` (**FLASH 182540, RAM1 105120**, together with the OFF-lane drum length guard already in the tree) and **flashed** (`usb:1100000`), new strings confirmed in the flashed ELF (`Channel Select`, `ARP OPTIONS`, `Pattern Length`, `Harmonic Minor`, `Encoder Link locked`, `Kit Map`, `Accent Velocity`, `Sustain Common`). `Display.h/cpp`, `Modes.h/cpp`, `Events.cpp`, `Chords.h/cpp`, `Keyboard.cpp`, `Key4.cpp`, `tools/header_lint.py`, README (*Header*, ARP/GNR8/LEAD/HARM/COMP/SKANK/DRUM bullets, build section); 2026-10-26

- [x] **FOLLOW: knob wrapped, and FREEZE held a stale chord** (user report: *"the follow knob should not be wrapping either, also setting it to freeze should freeze the current cord or note (it seems the freeze gets the first chord of the feeder and not the currently fed chord)"*) — two causes. (1) The ENC3 handler wrapped the three states (`m = ((m % 3) + 3) % 3`), so a turn past FREEZE dropped straight back to OFF; it now clamps 0..2 like every other SEQMODE dial, and only writes when the state actually changes. (2) FREEZE latched lazily on the follower's **first frozen active step** and the latch was cleared only on the `!follow` path — turning **ON** kept the old snapshot, so a second freeze replayed the chord captured the first time ever (the "first chord of the feeder" in the report). Now `seqFollowModeSet` calls the new **`seqFollowFreezeCapture(ch)`** (Keyboard.cpp) the instant FREEZE is selected: it reads the feeder's **current** step (`chStep[fx]`, same backward scan for an empty step) and latches that chord/note, and any other mode calls `seqFollowFreezeClear` so each entry recaptures. The lazy capture stays as the fallback (feeder silent at that instant, restored FREEZE tracks at boot). `Events.cpp`, `SeqClock.cpp` (`seqFollowModeSet`, `seqFollowModeSetOf`), `Keyboard.h/cpp`, README (FOLLOW bullet); compiled + flashed (`usb:1100000`, hex 10:57:06); 2026-10-26

- [x] **0–100% knobs were slow — now accelerated like CC knobs** (user request: *"all knobs managing 0-100% values should behave like CC knobs (be a little faster or respond to acceleration)"*) — every wide-range dial drained at a flat **4 counts = 1 unit**, so PROB (0–100) took 400 clicks and the ARP percentages a full wrist rotation per sweep. Added **`encDrain(counts, res)`** in `Encoders.cpp` (declared in `Encoders.h`): **1 count = 1 unit**, the ENCMODE CC knob rate, so **one detent (4 counts) = 4% and a full sweep is about one turn**; a spin, which the library batches into a larger delta per poll, is worth up to **4×** that (2× at two detents per poll, 3×, 4× on a flick). *First attempt kept the old 4-counts base under a speed heuristic and the user reported it still took two turns — the polls arrive far faster than a detent, so the heuristic never saw more than one count and could not fire; the base rate had to go to 1:1.* GATE now steps **1%** per unit (was 5%, which at the new rate would have been 20% a detent). Wired into every 0–100% knob: **GNR8 FILL/ACC/GLIDE/TIE + LEAD CT** (`genAdjust`), the **ARP** sub-page percentages (`seqArpPAdjust`, enums keep 1 per detent), **GATE**, **PROB**, the **eight SKANK** knobs, and **DRUM FILL/MOT + per-lane FILL/MOT** (the non-percentage drum selectors keep plain `det()`). CC knobs (1 count = 1) and the KEYMODE4 0–100 knobs (already 1 count = 1) untouched. Math checked on the host (drain extracted from the shipped source: slow 40 counts → 10 units, 8-per-poll → 20, one 16-count poll → 12, flick → 40, direction and residual carry correct). `Encoders.h/cpp`, `Gen.cpp`, `SeqClock.cpp`, `Keyboard.cpp`, `Drum.cpp`, README (*Encoder feel*); compiled + flashed (`usb:1100000`, FLASH 181004); 2026-10-26

- [x] **ARP sub-pages: ENC1 knobs dead, the rest wrapping, then GATE/VEL/PROB dead** (user reports) — (1) the generic **octave** branch in the SEQMODE chain only excluded HARM/COMP/SKANK/DRUM, so on F1 **ORDER**, F2 **MUTATE** and F4 **OPT1** the turn moved the octave while the display printed the untouched parameter; it now also requires `arpSlotAt(arpOptionSel(), 0) < 0`. (2) `seqArpPAdjust` wrapped small enums (`mx <= 8`), so one click at the top dropped ORDER 8 → MODE; it clamps at both ends now, which covers ORDER · STEP · PIVOT · INSERT · CYCLE · ENGINE · BIAS · TARGET · CLOCK. (3) **GATE / VEL / PROB** are gated on the step-edit radio, which an open page always turns off — the page now carries its own ENC5/6/8 path for the slots it does not own (every ARP page; F3 keeps MEM/BIAS). Also wired the labelled-but-dead **MARKOV JUMP** (widens the depth-derived leap range). `Events.cpp`, `SeqClock.cpp`, `Keyboard.cpp`, README (ARP sub-page table); compiled + flashed (`usb:1100000`); 2026-10-26


- [x] **F3 accent-velocity hold dead in SEQMODE 1/2/4, ACC leaking into SEQMODE3** — holding **F3** (the documented gesture: ENC6 rebinds **VEL → ACC** and edits the edit track's accent velocity) did nothing on the SEQMODE 1/2/4 screens: the knob stayed inert and neither the `ACC` label nor the value appeared, while a **SEQMODE3** visit then painted `ACC` over that row's **TRACK** knob. Cause: `f3AccentActive()` gated on `modeVariant == 3` instead of `!= 3` (its own comment says "variants 1/2/4", where the hold is offered and where SEQMODE3 is the one variant that must keep ENC6 = TRACK) — so the flag the PRESSED handler set was never honoured in 1/2/4, was never cleared by its `EV_RELEASED` branch (that branch asked the same false gate), and the stale flag made the Display/encoder overrides fire in SEQMODE3 instead. Fix: gate flipped to `modeVariant != 3`, the release branch now clears on the raw `f3AccentSel` flag, and `modeOnEvent` dismisses the rebind with the other momentary overlays (`f3AccentHold(false)`) so it can never outlive a mode/variant change. `Events.cpp` (`f3AccentActive`, F3 hold block), `Modes.cpp`; 2026-10-25

- [x] **KLOCK no-wrap switch** — the SHIFT/TRANS overlay's **ENC3** (`KLOCK`, PREV held in SEQMODE) was a **per-count toggle**: any movement flipped the per-track scale-lock, so a continuous turn rattled ON↔OFF. It is now the same **two-state, no-wrap** switch as the KEYMODE3 `ENCOD`/`KBOARD` links — **CW = `klock ON`**, **CCW = `klock OFF`**, saturating at either end, and header/OLED only repaint on an actual change (`seqKlockSetDir()` replaces `seqKlockToggle()`, still refusing **DRUM** tracks; returns whether the flag changed). Snap behaviour itself is untouched, as is the held-step TRANS row (already clamped −12…+12, no wrap). `Keyboard.cpp/h`, `Events.cpp`, README; 2026-10-25
- [x] **DRUM pattern page (indigo M2)** — new `Drum.h/cpp`: 12 authored one-bar drum styles (**HOUSE TECHNO BREAKS HIPHOP TRAP JUNGLE FUNK ROCK JAZZ LATIN AFRO ELECTRO**), **independent of the KEYMODE4 progression genre** (its own list). Each style ships four lanes (KICK/SNARE/HAT/PERC) × two authored 16-step lines, written as char strings (`-` rest, `a`..`e` core voice, `A`..`E` fill-rolled ghost). **M2 on a DRUM track** opens the page (indigo, breathing; `pageOwns`/dismiss web like COMP/SKANK — M1 radio, F targets, channel/TRACK/mode switches all close it): base row **ENC1 GENRE, ENC2 VAR (`off`/`fill4`/`fill8` bar-end rolled snare+tom run), ENC3 FILL% (ghost density), ENC4 MOT% (per-hit accent chance), ENC5–8 KICK/SNARE/HAT/PERC line selectors (`A`/`B`/`OFF`)**; **F1–F4 = knob sets** (GROOVE / LINES / FILL% / MOT%, re-click = base row), the master FILL/MOT knobs fan out to the four lanes. Every turn **rebuilds live** (`drumProduce()` — one undo snapshot per 600 ms burst), **M3 tap = re-roll / M3 hold = undo**; the 16-step cell is rolled once and stamped over the track's own pattern length, bar-end fill skipped for OFF lanes. New `stepDrumWrite()` (Keyboard) replaces a step's parts and stamps the accent mask. **Drum accent/probability masks widened `uint8_t → uint16_t`** — they were 8-bit, so voices above note 43 (open hat, pedal, ride, all toms/perc) could never be accented or prob-gated; now the full 36..51 range works for ACCENT/PROB and the page's MOT. Params persist per track in the extended **(923-byte, backward-tolerant)** SEQ EEPROM block (cascade 923→666→665→649→616→567→564→532→436→420→404→388→260; loader marker check pinned to b[664]). `Drum.h/cpp`, `Keyboard.h/cpp`, `Events.h/cpp`, `Display.cpp`, `Modes.cpp`, README; 2026-10-25. **Kit remap (same day, user bug report: "my drum do not correspond")**: the lane tables had been voiced against the General MIDI drum map, which this kit is not — the lanes are now mapped to the actual parts (**C1** bass drum, **C#1** hand clap, **D1** closed hat, **D#1** open hat, **E1** snare, **F1/F#1/G1** congas, **G#1/A1/A#1** toms, **C2** cow bell, **C#2** claves, **D2** maracas, **D#2** cymbal): KICK a=36, SNARE a=40 b=37 c=49, HAT a=38 b=39 c=50 d=51, PERC a=43 b=46 c=51 d=45 e=41, and the VAR bar-end fill writes E1 (40) plus A#1→G#1 toms (46→44). Host checks re-run against the new map (22/22). **Kit MAPPING knob (same day, user request)**: a DRUM track's kit is now switchable on **SEQMODE ENC5 = `MAP`** (variants 1/2/4, radio on or off; the GATE slot is meaningless for drums) — `CUSTOM` (this kit, boot default) or `GM` (General MIDI percussion: 38 snare, 39 clap, 37 rim, 40 e.snare, 41/43 floor toms, 42/44/46 hats, 45/47/48/50 toms, 49 crash, 51 ride). Two-state **no wrap** like KLOCK (`drumMapSetDir`, CW = GM, CCW = CUSTOM), header `map CUSTOM`/`map GM`, OLED `MAP`/value; a switch **re-bakes the pattern** onto the new map so preset patterns play the right sounds, and the VAR bar-end fill's snare/tom voices follow it too (`kFillSnare`/`kFillTomHi/Lo` per map). Per track in the extended **(940-byte)** SEQ block (cascade 940→923→666→665→…, `extDM` guard); `Drum.h/cpp` (second `kLaneVoice` table), `Keyboard.cpp`, `Events.cpp`, `Display.cpp`, README; host checks now 33/33
- [x] **DRUM page display pairing + no cymbal in the patterns** (user reports, same day) — the indigo DRUM page's values were written into the **row-2 (ENC5–8) pass only** and gated with a `c < 4` test that was always true there: with the page open the **genre name appeared under ENC5** while ENC1–4 fell through to the raw knob position, and with an **F set armed** (LINES / FILL% / MOT%) the lane values landed on row 2 under `---` while row 1 showed positions. Fix: each row now owns its own branch — row 1 = GENRE/VAR/FILL/MOT (base row + F1 GROOVE) or the four lane values (F2/F3/F4), row 2 = the four lane selectors on the base row only and `---` under every F set (its knobs are all on row 1), so every value sits under its own label. Also: the **bar-start `c` accent was the D#2 cymbal on every style**, which on this kit rings over the whole bar — PERC `c` is now **D#1 open hat** (36..51 map, `CUSTOM`) and **46 open hat** on `GM` (was 49 crash). `Display.cpp`, `Drum.cpp`, README; host checks 34/34, compiled + flashed; 2026-10-25
- [x] **JAZZ style was not jazzy** (user report, same day) — the row was authored as a pop backbeat: snare on 2 and 4, offbeat open hats squatting on the HAT lane, ride nowhere. Rewritten as a **swing ride**: HAT line A = quarters plus the **skip note on the last 16th of beats 2 and 4** (steps 7/15 — reads as the swung "a" on the straight 16th grid), line B = the same with an 8th-note pulse; SNARE comps on 1&/3& and 6/10/14 instead of a backbeat, with rolled ghost hits; KICK stays sparse (feathering, not four-on-the-floor). `Drum.cpp`, README; host checks 39/39 (five new JAZZ assertions), compiled + flashed; 2026-10-25
- [x] **More drum styles + the perc lane was nearly empty** (user report, same day) — the style list was 12 entries and **DNB / GARAGE / PUNK / SKA / DISCO / REGGAE** are now appended (18 total, indices 0–11 unchanged so saved tracks keep their style). The real complaint underneath — *"i don't hear much percussion for many styles (A B OFF does not make a difference)"* — was authoring: the PERC lane carried only the bar-start accent on line A and one rolled ghost on line B, so `A`/`B` were nearly identical and `OFF` removed a single hit. Every style now has **two genuinely different prop lines** (congas / toms / cowbell / clave), 3+ hits on each, and the lane voice map grew from **5 to 7 letters** (`a`..`g`, ghosts `A`..`G`) to reach the kit's **F#1 mid conga** and **C2 cow bell** in the perc lane (GM: low-mid tom + ride). Song forms are idiomatic rather than grid swaps: DNB two-step (kick 1 + 3&, snare 2 + 4, tom chops), GARAGE swung 8ths, PUNK straight 8ths, SKA up-beat skank + cowbell, DISCO claps + congas, REGGAE one-drop. `Drum.h/cpp` (`DRUM_VOICES 7`, length-guarded line reads), README; host checks **41/41** (new: every line a legal 16-step bar, `OFF` plays nothing, A vs B differ on **every lane of every genre**, perc ≥3 hits on both lines); compiled + flashed; 2026-10-25

- [x] **M2 page-pad colors collided** *(palette superseded by the next entry: red/orange/yellow had to go)* (user report: *"DRUM M2 should be indigo — seems the same color as BASS or ARP, each track type should have a different color"*) — the page pads were **purple** for ARP **and** BASS **and** STRUM/HAND and **teal** for HARM **and** COMP, i.e. four of the eight were literally the same RGB at the same brightness, and the drum page's `CRGB::Indigo` sat only ≈9 ΔE from that purple at the 48/255 idle level (indigo and purple are 25 hue steps apart), so DRUM/BASS/ARP read as one color. Fix: the seven duplicated per-type M2 blocks in `Modes.cpp` collapse into one palette (`seqPageColor()` + `seqPagePadHas()` + `seqPagePadOpen()`), one hue per track type — **DRUM indigo (120,0,255) · ARP pink-violet (255,0,140) · BASS blue (0,80,200) · LEAD sea green · STRUM/HAND red · HARM aqua (0,200,215) · COMP yellow (255,210,0) · SKANK deep orange (255,110,0)** — and the idle level rises 48 → **64/255** (breathing 64→200) so the hues stay legible. POLY+STEP keeps its conditional pad (only lit while the COMP page is open) and the M3 generator hue cycle is preserved as one shared BASS/LEAD/HARM branch. The DRUM page's **F row** uses the same indigo. Pairwise CIELAB ΔE at idle: worst pair 13.9 (sea green vs aqua), previously **0.0** for the duplicates and 8.9 for indigo vs blue. `Modes.cpp`, README (new *Encoder page pad colors* table); 2026-10-26

- [x] **Track palette could not use red / orange / yellow, F rows did not match their M2 pad** (user report: *"we cannot use orange or yellow (they are used for MUTE) or red (used for recordings), F pages have to match the color of the M2 of the track"*) — the palette above spent three of its eight slots on colors that were already spoken for: **red** = REC transport / KEYMODE4 WRITE, **orange/orange-red** = the drum part-select and the M1/M2 mute overlays, **yellow** = the variant-3 channel selector and the armed-attribute step pulse. Those three hues are now **reserved and gone from the track palette**; every track hue lives in the cool arc, and two slots use **pale tints** so lightness separates them where hue is crowded. New palette: **DRUM indigo (120,0,255) · ARP pink (255,0,170) · BASS blue (0,70,200) · LEAD sea green (46,120,80) · STRUM/HAND lavender (205,135,255) · HARM aqua (0,215,215) · COMP pale sky (135,195,255) · SKANK spring green (0,205,125)**. The **F row now wears the hue of the pad that opened it** instead of a fixed violet: the ARP sub-page radio, the GNR8 option radio and the strum ADDS row all call `seqPageColor()` (dim = idle/unarmed, bright = armed), and the DRUM knob-set row's hard-coded indigo is the same call — so every page's F row matches its M2 pad. The **step-edit attribute row keeps its blue** (TIE / GLIDE / ACCENT / PROB, dim dark blue idle + white armed) untouched. Palette chosen by measurement, not eyeballing: 8 hues in the allowed arc, min pairwise CIELAB ΔE at the 64/255 idle level **14.4** (HARM aqua vs SKANK spring green; 2nd 14.8, 3rd 14.9). `Modes.cpp` (`seqPageColor`, the four F-row branches), README (*page pad colors* table + the SKANK/COMP/ADDS generator bullets); 2026-10-26

- [x] **Local build/flash workflow** — `tools/fw.sh build|upload` wraps arduino-cli for the local GitHub Desktop checkout (`~/Desktop/Teensy2048`): finds the CLI (PATH → Arduino IDE bundle → `$ARDUINO_CLI`), gathers the library roots that actually provide the five required libs (sketchbook + any `$SKETCHBOOK/*/libraries` with FastLED/Encoder — here `Documents/Arduino/Arduino maison/libraries`), builds into `${TMPDIR:-/tmp}/t2048build`, and flashes the **Teensy port** from `board list` (MIDI-only USB has no serial tty, so the old `/dev/ttyUSB0` placeholder never worked). Verified end to end on the attached Teensy 4.1 (compile 171724 B flash, upload via `usb:1100000`). AGENTS.md + README build sections rewritten to match, stale `/var/folders/.../t2048libs` recipe dropped; 2026-10-25

- [x] **SEQMODE3 SPEED: 1/32 + 1/64 rungs** — the per-track pattern-speed ladder (SEQMODE3 **ENC4**) grows from 7 to 9 rungs at the slow end: **1/64 · 1/32 · 1/16 · 1/8 · 1/4 · 1/2 · 1 · 2 · 4**, index **6** = normal (one step per 16th note, boot default) — the two new rungs are one step per **32 / 64** master ticks, so a step spans two / four bars. Same no-wrap clamp and 4 counts = 1 rung, OLED value column reads the new names (`1/64`, `1/32`), and `spdNum`/`spdDen` grow to 9 entries so the per-track sub-step accumulator, gate scaling and FOLLOW/FOLLOW-resolved playback need no change. **EEPROM**: extending the bottom of the ladder renumbers every rung, so a saved index would have replayed two rungs slow — the SEQ block grew **665 → 666 bytes** (b[664] = ladder revision `SEQ_SPD_MARK` = 2, checksum b[665]; cascade 666→665→649→616→567→564→532→436→420→404→388→260) and `seqCfgLoad` lifts pre-extension values by two (`extSp` guard), so a track saved at 1/16 still boots at 1/16. `SeqClock.cpp/h`, `Keyboard.cpp` (EEPROM), `Events.cpp` (comments), README; 2026-10-25

- [x] **POLY TYPE = SKANK (walking voicings)** — new fifth POLY type (`SEQ_POLY_SKANK = 5`, value 4 reserved because the type byte is shared with MONO LEAD — stale MONO/LEAD bytes read as STEP, adjust skips 4): the track gates its rhythm from its stored steps but **derives each step's voicing live at send** (`deriveSkankChord()` in new `Skank.h/cpp`) from the FOLLOW feeder's sounding chord (or its own stored step when FOLLOW OFF / feeder quiet) — TES anchor inversion × MOT motion × LIN/PP/RND shape × THN thinning × EXT in-scale color roll × SUB bar-end substitution sampled from the KEYMODE4 genre matrix (`k4BorrowSample()` in `Key4.cpp`) × **TES%** (per hit, chance the inversion rolls fully random instead of the anchored walk) × **NOT%** (per hit, chance one voicing tone mutates to a random in-scale note, `skankMutate`); derived chord rides the normal pipeline (FX/FScale/OCT/TRANS/COMP/mute), stored steps never rewritten, comp stabs (HITS) include SKANK. New **M2 SKANK page** (orange breathing M2; ENC1–8 = the eight knobs, 4 counts = 1; radio web like HARM/COMP — M1/F-target/channel/TRACK/TYPE dismiss it, ENC1 octshift guard `!skankPageActive()`); **hold a step = per-step LOCK row** (`ENC_SEQ_SKANK_STEP` overlay: ENC1–7 override that step's knob incl. TES% — `inherit` default, turn-from-inherit grabs the page value, under 0 clears, 0 stays legal distinct via raw+1 encoding; NOT% page-level only; TES lock parks MOT at 50; ENC8 = shared TRANS; violet pulse on the held step; locks rotate with the pattern and clear in `stepAttClear`, RAM only). Eight page knobs × 16 tracks persist in the extended **(564-byte, backward-tolerant)** SEQ EEPROM block (cascade 564→532→436→420→404→388→260; a 532-byte save loads its six knobs stride-6, randomizers default; corrupt byte → default); **live feed fix (same day)**: any MONO/POLY follower (arp/bass/lead/strum included) with FOLLOW ON pointing at a SKANK feeder now plays the feeder's **sounding walked notes** instead of its stored steps (the walk is send-time only — stored-step follow was blind to it; scoped to POLY+SKANK feeders, quiet feeder falls back to the stored step, pass-2 membership for freshness); `Skank.h/cpp`, `Key4` (`k4BorrowSample`), `SeqClock`, `Keyboard`, `Events`, `Bindings`, `Display`, `Modes`, README; 2026-10-22 (page revised same day: ENC7/8 swapped LEN/SPD → TES%/NOT%, lock row widened to ENC1–7)

- [x] **Shift / transpose pattern** — **PREV (hold)** in SEQMODE opens a shared **SHIFT/TRANS row** on any variant (the GNR8-only rotate row moved here): **ENC1 = SHIFT** rotates the pattern (existing `seqGenShiftAdjust`/`stepShiftPattern`, 4 counts = 1 step, one undo burst, all track types incl. DRUM; now also moves the new per-step TRANS) and **ENC2 = TRANS** = the edit track's **semitone transpose of playback** (new `seqTransM[16]`, 1 count = 1 st, clamped −12…+12, DRUM refuses, **non-destructive** — `shNote()` gained a `tr` term applied after the fold/octave shaping at the four send sites + follow re-resolve + comp stabs/HARM live pick it up; generators bake raw). **Hold a step** (non-DRUM) swaps **ENC1** to that step's TRANS (new `stepTrM[16][64]`, -12..+12, RAM, playback-only like OCT but never prob-rolled; merge into the poly/mono `stepOctM` blocks, rotates/snapshots/`stepAttClear` with its siblings; assign mode keeps working during the hold). New `ENC_SEQ_ROT_OV`/`ENC_SEQ_STEPOV` overlay sets (GNR8's `ENC_SEQ_GNR8_OV` removed — both PREV rows and Display key off ROT_OV); PREV SEQMODE branch claims the hold **before** the KEYMODE2 quality row (that row now loses PREV in SEQMODE only); TRANS persists in the extended **(436-byte, backward-tolerant)** SEQ EEPROM block; `Keyboard`, `Gen` (reused), `Bindings`, `Events`, `Display`, README; 2026-10-22

- [x] **POLY comping rhythm (HITS)** — a POLY+STEP track's chord can re-strike per step on the **Euclid on-positions of 8 slots** (per-track HITS 0..8; 0/1 = old block chord): new `compQ` stab scheduler in `Keyboard.cpp` (`compEnqueue`/`compPoll` beside the strum queue, drained from `SeqClock.cpp` next to `seqStrumPoll`; each stab cuts the previous via the mute-gated `seqOutOn/Off`, the last rings to the step boundary, `releaseCh` cancels the tail on rest/length/stop); step-on staging in `seqAdvanceOnce` (`compOn` = POLY + effective type STEP + HITS≥2, DRUM excluded, FOLLOW-resolved chords comp too); new **M2 COMP page** (ENC1 = HITS, 4 counts = 1, header `comp N`/`comp off`, teal breathing M2 LED; radio web like HARM — M1 / F-target / channel / TRACK / TYPE dismiss it; ENC1 octshift guard `!compPageActive()`); HITS persists in the extended **(420-byte)** SEQ EEPROM block (backward-tolerant: older 404/388/260 saves load with HITS = off); `Keyboard.h/cpp`, `SeqClock.cpp`, `Events.cpp/h`, `Display.cpp`, `Modes.cpp`, README; 2026-10-21

- [x] **HARM live follow (user bug report: "HARM always plays the same chord whether FOLLOW is ON or OFF — prob-rolled feeder notes should feed it")** — the inference read only the feeder's **stored** content (`harmInferPath`/`stepChordAtCh`), and prob rolls at playback never touch stored content; FOLLOW OFF re-harmonized the same baked triads — identical output either way. **FOLLOW ON now re-derives each active HARM step's chord at playback** from the feeder's actually-sounding note (`k4HarmLiveChord()` in `Key4.cpp`: nearest degree → the bake's plain root-position triad; note source = the feeder's `seqNotes` after all other channels fired — post-prob, post-fold/arp-walk, lowest note if the feeder is POLY), with the previous chord **carried** through feeder misses/rests/mutes and a cold-start fallback to the baked step; the note-on section of `seqAdvanceOnce` runs in **two passes** (all tracks, then HARM followers) so followers read the fresh note regardless of channel order. **FOLLOW OFF = stored playback, unchanged** (user constraint); own-step gate/prob/vel/FScale/FX still apply to the live chord; carry cleared in `seqStepStop`. **Muted-feeder follow (2026-10-21, three rounds, user's key insight: "maybe muting a track should not affect the internal midi communication but just affect the USB output")**: mute silenced the feeder (`releaseCh` → `seqLen == 0`), freezing the HARM carry — worse when the feeder is itself a follower (its real line lives at playback, not in stored content, so every stored-content fallback replayed stale chords). **Final architecture: mute = USB output gate only.** New `seqOutOn`/`seqOutOff` helpers (`Keyboard.cpp`) wrap every sequencer send (step-on, strum queue drain, gate/boundary release, GLIDE, HAND ring swap, erase); `plays` no longer checks mute, so a muted track keeps playing internally — follow chains advance, arp walks, `seqNotes` fills — and the HARM live follow reads it unchanged; `seqMuteToggle` still cuts ringing notes at mute time (no stuck notes). Muted feeder = same chords as unmuted, silent on the wire; 2026-10-21
- [x] **KEYMODE3 channel-switch cut (user bug report: "switching keyboard channel cuts the leaving channel's playing note/chord")** — `keySetChannel()` (`Keyboard.cpp`) called `releaseCh(old channel)` on switch, which note-offs **all** of `seqNotes[]` — the sequencer's playback list, not just strum strings (strum-era leftover from `db692d0`) — truncating the recorded step mid-gate. Playback notes on the leaving channel are playhead-owned (gate timer / step boundary / SUS chord-change / stop release them) and now keep sounding; the live keyboard voice still cuts cleanly (`monoVoiceOff`, `keySounding[]`, `chordCut`); 2026-10-21
- [x] **HARM: bass/arp → chord progression (inverse FOLLOW)** — now a **POLY track TYPE** (SEQ_POLY_HARM, ENC7; like BASS is a MONO type), not a KEYMODE4 gesture. A POLY+HARM track plays its stored chords like STEP, but its **M2 HARM page** (M3) bakes a chord progression inferred from the **FOLLOW feeder's bassline/arp** into its steps (`k4Harm()` in `Key4.cpp` reads the feeder via new `seqFeederChannel()`/`stepChordAtCh()` in `Keyboard.cpp`). Viterbi over the 7 scale degrees: emission = source fit (Mode A **bass** = root>5th>3rd bass-consonance; Mode B **ARP** = any chord tone fit, averaged; non-chord tones fall off with distance), transition = the existing `scorePc` genre grammar; root-position triads baked into the HARM track (feeder only read), rest carries previous chord. **HARM page**: ENC1 = GENRE, ENC2 = SRC (bass/arp), ENC3 = HOLD (force hold on repeated bass); M3 bake / M3-hold undo, `harm N steps` header; teal M2 + hue-cycle M3 LEDs. Removed the old KEYMODE4 F1-hold HARM + EMB ENC3/ENC4. Pairs with FOLLOW/LEAD: bass → HARM → chords → FOLLOW → LEAD. **Follow-isolation fix (2026-10-21)**: the HARM track's input channel is the *generation* source only — it must never be treated as a follow/mirror relationship, else a bass feeder's raw single notes clobber the baked triads. Excluded POLY+HARM from the two mirror paths in `Keyboard.cpp`: **playback** (`follow`, ~L2306 — otherwise a follow-on HARM track replays the bass's single notes) and **`stepSyncFrom`** (~L264 — otherwise a later write to the bass re-derives the HARM steps into single notes). **FOLLOW now gates the SOURCE (user's choice 2026-10-21)**: `harmInferPath` (Key4.cpp) picks the feeder as `seqFollow() ? input channel : self`, so **FOLLOW ON = M3 bake + step activation read the input channel (bass/arp)**; **FOLLOW OFF = HARM ignores the input** (activation falls back to the pending chord; bake re-harmonizes its own notes). Step activation with no held gesture records the per-step inferred chord via new `k4HarmStepChord()` (same Viterbi as the bake, Key4.cpp + Key4.h), only when FOLLOW is on — never the feeder's raw single note. **Dynamic auto re-bake (2026-10-21, user's A → B → HARM chain)**: all content writes funnel through `stepSyncFrom`, which now *marks* — via new `harmFeederChanged()` — every POLY+HARM track feeding from the changed channel (FOLLOW on; never through the track's own channel, so manual step edits and M3 bakes stand), with a **cascade mark** after a mirrored listener copy (A writes → B mirrors → HARM feeding B marked) and a mark from `seqPatLenAdjust` when a feeder's pattern length moves; `stepChordClick()` got its missing `stepSyncFrom` (tap-off is a content change too). The main loop runs the marks via new `harmRebakePoll()` (`Teensy2048.ino`, before `displayUpdate`) → `k4HarmRebake()` (Key4.cpp, same inference, **no snapshot / no K4-context rebuild**, unchanged steps skipped via new `stepChordSame()` so attributes survive and a generate burst costs one Viterbi pass). **Rhythm preservation fix (2026-10-21, user bug report)**: the first version wrote every step `0..L-1` and re-activated disabled ones — `k4HarmBody` now skips `!stepIsActive(st)` in the automatic branch, so a feeder change refreshes **only already-active steps** (disabled steps keep their state and content; M3 stays the full-populate gesture for bootstrapping). **FILL gate + HARM page re-layout (2026-10-21, user: "why does M3 populate all steps — the bassline has rests")**: the bake had no density gate at all — M3 now rolls the HARM track's own **FILL% / ALGO** (same per-track gate as the generators, extracted shared `genSeedOnce()` in `Gen.cpp`, Bjorklund roll like `seqGenProduce`): rolled steps get chords, fails become rests (`stepGenClear`), FILL 100 = old fill-everything; the automatic re-bake never re-rolls (rhythm = last M3 roll). HARM page: **ENC2 = FILL (new), ENC3 = SRC, ENC4 = HOLD** (SRC/HOLD were ENC2/3) — Events.cpp dispatch + `Display.cpp` `hl` labels/values follow. Fixed **ENC1 GENRE**: `ei == 0` was shadowed by the SEQMODE octave-shift branch (the `else if (ei == 0 && ed != 0)` octshift sits before the page chain), added `&& !harmPageActive()` so the genre knob on the HARM page actually fires. Source-config changes (input/FOLLOW/TYPE) stay M3 gestures; erasing the feeder keeps the baked chords (existing no-empty-propagation convention); 2026-10-20
- [x] **LEAD generator** — new MONO TYPE = **LEAD** parallel to BASS: M3 tap generates a **contour melody** (`ARCH`/`DESC`/`WALK` over the in-scale ladder of the LOW..RANGE window, shared FILL% density gate + optional Euclid, `seqLeadProduce()` in `Gen.cpp`), M3 hold undoes; playback re-resolves the stored skeleton onto the feeder chord via **FOLLOW + new MAP modes** `ct` (chord tone, octave follows the contour) and `gd` (guide tone = 3rd/7th only); new **M2 LEAD page** (ENC2 contour / ENC3 LOW / ENC4 RANGE / ENC7 density, radio-exclusive with M1 like ARP/GNR8); contour persisted in the extended (404-byte, backward-tolerant) SEQ EEPROM block — `SeqClock.h/cpp`, `Gen.h/cpp`, `Keyboard.cpp`, `Events.cpp`, `Display.cpp`, `Modes.cpp`; 2026-10-20
- [x] **KEYMODE4 live regeneration** — GENRE/MOOD/TENS/MOTION/CAD/CPX/ERA/SURP turns now re-generate every unlocked step in place (`k4Regenerate()` in `Key4.cpp`), so the progression playing in the sequencer follows the knobs in real time; the first count of a tweak burst claims the undo slot (M3-hold restores the pre-tweak progression); locked steps untouched. EMB knobs (SUB/INV/PAS/COL) left as M3/F1-only — they don't re-rank the proposals; 2026-10-20
- [x] **KEYMODE4 header: drop the focus prefix** — progression now reads `V vi > I IV` (the focused step is already marked on the sequencer pads); `k4Announce()` in `Key4.cpp` + README; 2026-10-20
- [x] **Fix placeholder encoder labels** — `Bindings.cpp` `encLabels[]`: real idle legends for every set (SEQ1/2/4 = OCT/GATE/VEL/PROB with `--` for page-bound knobs, KEY1 = OCT/SCALE/KEY, KEY3 = OCT/SCALE, dead `ENC_SEQ_STEP_HELD` row = `--`); Display overrides still repaint per page/radio, and idle knobs (label `--`/`---`) now show a **blank** value instead of the raw encoder position or `---` (`Display.cpp`); `ctrlLegend()` reviewed — already covers all modes/submodes; 2026-10-20
- [x] **SEQMODE radio toggle bug** — M1 (edit) / M2 (ARP/GNR8 page) / F1–F4 (targets) are now one radio on MONO arp+bass tracks: opening an M2 page drops the edit selection (M1 dims, not white), arming an F target or M1 drops the ARP page (GNR8 already had exclusivity; the M1 white LED was the remaining bass-track bug) — `Events.cpp` M1/M2/F handlers + `Modes.cpp` M1 LED; 2026-10-20
- [x] **Key4 scoring cluster** — phrase/pair cadence terms (ii–V, V–I at bar ends + authentic/plagal landing in the pattern's last bar, CADENCE knob), voice-leading term (common tones + stepwise motion rewarded, parallel fifths dented), secondary-dominant proposal class (SURP-gated V/x roll: forced maj+m7, resolution target pulled on the next pass, chain/apply both track it) — all in `Key4.cpp`, 2026-10-20
- [x] **ENCMODE CC pages (F1–F4 banks × M3 groups)** — ENC1–4 = CC17–20 fixed; ENC5–8 = F1–F4 radio banks in two M3 page groups (CC1–16 / CC21–36); F row dim purple (g1) / dim medium sea green (g2), armed white, defaults F1+g1 on entry; M3 (PAGE) = group toggle dim MSG / purple; knob EEPROM layout v3 (36 CCs × 16 ch, older saves ignored). Was "CC pages" in Backlog.
- [x] **KEYMODE3 channel link (ENCOD/KBOARD free-locked)** — KEYMODE3 ENC3 = **ENCOD**, ENC4 = **KBOARD**, states free/locked (two-state **no wrap**: CW saturates at locked, CCW at free — a continuous turn never flips past the end; header echo `ENCOD locked`/`KBOARD free`, value column on the KEY3 row). **free** = each mode keeps its own channel as always; **locked** = that family is linked to the **SEQ edit channel hub**: any channel picked on any of the three variant-3 step-pad overlays (KEY/SEQ/ENC) moves **all locked families at once** (`channelLinkPropagate()` in `Events.cpp`, called only from the overlay gestures — EEPROM loads/internal focus swaps never propagate; SEQ landing side effects factored into `seqEditChannelLand()`). Locked families boot onto the hub channel (`keyChannelForce()` raw assign at load). Flags persist in the SEQ EEPROM block, now **567 bytes** (b[564] = encLink, b[565] = keyLink, cascade 567→564→532→436→420→404→388→260 — a 564-byte save still loads its skank stride-8 via the new `SEQ_EE_LEN_SKANK2` constant and boots both flags free); labels `ENCOD`/`KBOARD` in the Bindings KEY3 row — `Keyboard.h/cpp`, `Events.cpp`, `Bindings.cpp`, `Display.cpp`, README; 2026-10-22 (revised same day: no-wrap saturation instead of per-count flip; SEQMODE3 release now exits INTO SEQMODE like ENCMODE3 already did — hold started inside SEQ family restores that variant, from anywhere else lands on SEQMODE1; only KEYMODE3 still restores the previous base/variant, `Modes.cpp modeOnEvent`)
- [x] **Per-channel KEYMODE + encoder-page memory** — each **keyboard channel** remembers the KEY variant last latched on it (`keyModeMem[16]` in `Modes.cpp`; stored on every click **and double-click** commit in `modeOnEvent`, never the momentary hold-3; `keySetChannel()` calls `keyModeRecall()` → updates `familyMem[KEY]` so the next KEYMODE entry lands there, and live-switches `modeVariant` with the same k4Enter/k4Stop/chord housekeeping as `modeOnEvent` when KEYMODE is showing — skips while variant 3 is held; the KEY3 release lands on the CHANNEL's variant when it restores into KEYMODE). Each **encoder channel** remembers its last **F bank + M3 page group** (`encBankMem`/`encM3Mem` in `Events.cpp`; `encBankSet`/`encM3PageSet` store on every change, `encSetChannel()` + ENCMODE family entry call `encPageRecall()` — first entry still = defaults). **Persisted in the SEQ EEPROM block, now 616 bytes** (b[567..582] keyMode, b[583..598] encBank, b[599..614] encM3, cascade 616→567→564→532→…; boot re-applies via `keyModeRecall()`+`encPageRecall()` after `encCcLoad` ran with defaults). **Bug fixes shipped with it**: (1) the store never fired on double-click, so KEYMODE4 entries were never remembered (channel came back as its older variant — the reported ch2→K4→…→ch2=K2 bug); (2) the recall clamp allowed the momentary variant 3 through; (3) the live recall yanked the KEY3 hold mid-gesture. `Modes.cpp/h`, `Events.cpp/h`, `Encoders.cpp`, `Keyboard.cpp`, README; 2026-10-22
- [x] **Arp-following-skank fix: carry + third pass** — an ARP (or any follower) of a SKANK feeder was arpeggiating the wrong notes: `seqNotes` is only non-empty while the feeder chord RINGS (its gate), so when the follower fired after the gate released it fell back to the skank's stored (un-walked, often single) chord; and skank + followers shared pass 1, so a lower-numbered follower channel also read one tick stale. Fix in `Keyboard.cpp seqAdvanceOnce`: (1) **per-reader carry** `skankLive/skankLiveN` (same convention as HARM's `harmLive`) — a quiet feeder replays its last sounding notes, cold start = stored step, reset in `seqStepStop`; (2) the note-on section now runs **three passes** — everything, then SKANK tracks, then live followers (HARM listeners + SKANK followers) — so a follower of a skank reads THIS tick's walk regardless of channel order (and a skank following a HARM track likewise). README SKANK bullet updated; 2026-10-22
- [x] **LEAD: live CONTOUR flip (A/B/C per contour)** — turning ENC2 (CONTOUR) on the M2 LEAD page now **reshapes the stored sequence in place**, no M3 GEN press needed (`seqLeadContourTurn()` in `Gen.cpp`, called from the ENC2 dispatch in `Events.cpp` which refreshes LEDs/screen when steps changed). **Non-destructive per contour**: each track keeps a session-RAM cache of the last pattern each contour produced (`leadCache[16][3][64]`, `0xFF` = rest) — flipping away caches the version being left, flipping back **restores it exactly** (ARCH → DESC → ARCH returns the original melody). First visit to a contour **deterministically reshapes the existing notes** (`leadReshape()`, added same day — same pitch material reordered onto the new contour, no randomness; see the CT/GD entry below) instead of fresh-rolling. Restores stamp stored notes raw via new `stepSkeletonWrite()` (no octave re-compensation — the cache round-trips step-table values like the undo snapshot). Undo (M3 hold) = one snapshot per flip burst (600 ms gap, like the rotate knob). `Gen.cpp/h`, `Keyboard.cpp/h`, `Events.cpp`, README; 2026-10-22 (revised same day: first-visit reshaped deterministically instead of fresh-rolled)
- [x] **LEAD page CT/GD knobs + deterministic contour reshape** — ENC5/ENC6 on the M2 LEAD page (which used to keep the base GATE/VEL labels; those stay on the base SEQ row / M1 edit menu) become **CT** and **GD** knobs, extending the page to own ENC2–7. **CT = chord-tone vs scale blend** (0–100%, default 0, per-note chance in `mapBassNote`'s SEQ_MAP_CT branch — LEAD only — to keep the skeleton's own in-scale pitch instead of snapping to the feeder chord tone; 0% = pure ct which flattens the line to the triad, 100% = pure skeleton, mid values interleave scale color so the line stops locking to the chord). **GD = guide-tone set depth** (4 states `3/7`→`+9`→`+13`→`EXT`, default `3/7`; the SEQ_MAP_GD branch gains scale-snapped extensions derived from the chord root — 9th = root+14, 13th = root+21 via new `scaleSnap()` — plus the 5th at EXT; a plain triad feeder has no 7th so stock gd collapsed to the single 3rd, the extensions keep enough notes to stay melodic). Both bite only when the global MAP mode is ct / gd and are LEAD-only (gated on `seqMonoTypeOf(c) == SEQ_MONO_LEAD`). **Deterministic contour reshape (same session)**: first visit to a contour no longer fresh-rolls — `leadReshape()` (Gen.cpp) reads the pattern's active notes, sorts them, and re-assigns to the active steps via the contour's index-walk over the sorted pool (ARCH = mountain fold, DESC = descending, WALK = fixed +1/−1/+2/−2 zigzag; same pitch material, no randomness, rests kept; empty pattern → falls back to `leadEmit`). M3 GEN still fresh-rolls; per-contour cache + undo unchanged. **EEPROM extended 616 → 649 bytes** (b[616..631] CT, b[632..647] GD, checksum b[648]; cascade 649→616→567→564→532→436→420→404→388→260; `extD` guard). `Gen.cpp/h`, `Keyboard.cpp` (mapBassNote + scaleSnap + EEPROM), `Events.cpp`, `Display.cpp`, README; 2026-10-22
- [x] **TRANS scale-lock (Klock)** — per-track **Klock** toggle on the SHIFT/TRANS overlay **ENC3** (PREV held; ENC1=SHIFT/rotate, ENC2=TRANS, ENC3=KLOCK). When **ON**, the transposed playback note is **snapped back to the nearest in-scale pitch** (down first, then up, via `klockSnap()` in Keyboard.cpp using `keyIsInScale`; Chromatic = no-op), so the −12…+12 semitone TRANS knob stays **diatonic** under the current KEY + SCALE. Non-destructive (stored steps untouched; snap is a playback-time transform applied *after* the octave + TRANS offset). Routed through the new `shNoteK(c, n, sh, tr)` wrapper (Keyboard.cpp) which all five playback call sites now use — POLY, MONO, STRUM, and both `mapBassNote` FOLLOW-return paths — so it covers every playback path uniformly. **DRUM tracks never lock** (their notes are drum-map ids; `seqKlockOf` returns false, `seqKlockToggle` refuses). Turning the scale recolors the transposed line live. **EEPROM extended 649 → 665 bytes** (b[648..663] = Klock[16] bools, checksum b[664]; cascade 665→649→616→567→564→532→436→420→404→388→260; `extKL` guard). `Keyboard.cpp/h` (state, `klockSnap`/`shNoteK`, accessors `seqKlockToggle/seqKlock/seqKlockOf/seqKlockSet`, EEPROM), `Events.cpp` (ENC3 toggle), `Bindings.cpp` (KLOCK label), `Display.cpp` (ON/OFF value), README; 2026-10-22
- [x] **FOLLOW knob FREEZE (OFF/ON/FREEZE)** — SEQMODE3 **ENC3** goes from two-state to **three-state**: `OFF` (own steps play the stored line) → `ON` (notes re-resolve live from the feeder) → `FREEZE` (**keep the last incoming chord**). In FREEZE the follower still runs — its **own steps keep gating the rhythm** — but the **chord it plays is latched once** on its first frozen active step (the feeder's current chord, same backward scan as live follow) and **replayed unchanged** even as the feeder walks on. Activation still comes from the listener's own pattern (a rest/miss step stays silent; the latch is only *what* plays, not *when*). Leaving FREEZE (to OFF or ON) clears the per-channel cache `frzN`/`frzCh` (declared next to `harmLive`/`skankLive`) so re-entering FREEZE recaptures fresh. FREEZE is a form of following: `seqFollow()`/`seqFollowOf()` return true for both ON and FREEZE (mode `!= 0`) so every existing gate that checks them keeps working; only chord resolution changes. Implementation: `followOn[16]` becomes a 3-state `uint8_t` mode array (`0/1/2`) in `SeqClock.cpp` with the new mode API (`seqFollowMode()`, `seqFollowModeOf()`, `seqFollowFreezeOf()`, `seqFollowModeSet()`, `seqFollowModeSetOf()`); the `follow` block in `Keyboard.cpp seqAdvanceOnce` gains the frozen branch; `ch` points at `frzCh[c]` when frozen; the **live SKANK refresh is gated off when frozen** (`&& !frz`) so the latched chord keeps playing. **EEPROM unchanged in length** — `b[243+i]` now stores the raw mode (0/1/2) instead of a bool; old 0/1 saves still load correctly (clamped). `SeqClock.cpp/h`, `Keyboard.cpp` (freeze cache + follow block + `ch` selection + skank gate + EEPROM), `Events.cpp` (ENC3 3-state cycle, 4 counts = 1 state, wraps), `Display.cpp` (`OFF`/`ON`/`FREEZE` value), README; 2026-10-22
- [x] Untrack `.DS_Store` + add to `.gitignore` — 2026-10-12
- [x] Add MIT `LICENSE` (README promised it) — 2026-10-12
- [x] **DRIFT: `HOW = PATH` — the answer anchored at both ends**
  (user request: *"could we improve the SEQMODE drift engine? add lagrange anchors?"*). `HOW`
  gained a fourth value; `SAME`/`WALK`/`REPLY` keep their numbers and `REPLY` stays the default.
  Under `PATH` the feeder's **first** chord keeps block 0 (plain `REPLY` draws that block from the
  feeder's *last* chord, as if a cycle that had not started were already continuing) and its last
  chord keeps the final block as every policy already did; between them a **degree line** — the
  shortest way round the 7-cycle, endpoints exact — biases each drawn block through one extra
  weight term in `driftDrawReply` (`+3500 − 500 × degree distance`), so the grammar, `ANCHOR` and
  `RATE`'s rings still choose among the candidates. Falls back to `REPLY` for a derivation with
  nothing to anchor (one block, or an anchor outside the key). **No Lagrange polynomial**, and the
  docs say why: degrees are a 7-cycle (no degree 3.5) and a cubic through anchors at `0/4/0/4`
  evaluates to ≈5.3 and ≈−1.3 — the middle blocks would clamp onto one degree or spill into
  borrowed roots; a smooth curve belongs on a continuous quantity (the answer's register), which
  waits on a free encoder (`F1`–`F3` all use `ENC1-4`, `ENC5-8` keep `GATE`/`VEL`/`ACC`/`PROB`).
  `DriftPath.h` (new, pure: `driftPathDeg`) and `tools/drift_test.cpp` (new, **20 373 checks**, 0
  failures — endpoints, the wrap, `n = 1/2`, `A == B`, monotone direction, anchor band and the
  step bound across every pair and length), `Drift.cpp`/`Drift.h`, `docs/generators/drift.md`,
  `docs/status.md`, `CHANGELOG.md`; compiled for the SC01 target (774 675 B flash, 59 %, RAM
  235 620 B / 71 %, 92 060 B free), `tools/header_lint.py`; **not yet auditioned** (no board
  attached); 2026-12-06
- [x] (move finished backlog/active items here)
