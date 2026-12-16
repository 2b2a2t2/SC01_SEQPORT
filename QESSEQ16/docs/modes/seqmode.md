<!-- section moved from the old README; edit freely -->
_Docs home: [Teensy2048](../README.md) · [Cheat sheet](../cheatsheet.md) · [Glossary](../glossary.md)_

# Sequencer Overview (SEQMODE)

**Encoder feel**: one detent is **4 counts**. Knobs whose value is a wide range — every **0–100%** dial (BASS FILL/ACC/GLIDE/TIE, the LEAD CT blend, the ARP sub-page percentages, GATE, PROB, the eight SKANK knobs, DRUM FILL/MOT and the per-lane FILL/MOT) — go through `encDrain()` in `Encoders.cpp` at **1 count = 1 unit**, the same rate as the ENCMODE **CC knobs**, so **one detent = 4% and a full 0–100 sweep is about one turn**; a spin (the library hands a fast turn over as a bigger delta per poll) is worth up to **4×** that. Small enums and lists (MODE, SPAN, TRACK, SPEED, GENRE, the ARP sub-pages, FOLLOW, the three live-record knobs …) move **one value per `encStep()` step**: one detent on the quadrature knobs, and on the panel's detentless AS5600 knobs a wider **12-count** step (8 values a turn), so a nudge cannot skip half a menu. Wide stepped ranges keep their faster 4-counts-per-value rate — **PAT LEN** (0–64), **VELOCITY** / **ACCENT VEL** (1–127) and the generator's per-step `OCT` / `BRW` / `PROB` — because slowing those would turn a sweep into a chore. The CC knobs themselves stay **1 count = 1 value**.

**Playhead** advances on MIDI clock (24 PPQN external or internal master at tempo). Up to 64 steps per track (four 16-step bars, `LEN` on `SEQ 3`), 16 tracks (one per MIDI channel 1–16).

## Sequence Configuration
- **ENC1**: Playback octave shift (±5 octaves from stored notes, clamped to –2..+8 convention). On a **MONO + ARP** track in **SEQMODE3** the slot is **HOLD** instead (`ON` / `OFF`, CW = ON, CCW = OFF): `ON` keeps the incoming **live chord** latched after the keys or external notes are released, so `EXT IN = LIVE` (and the live keyboard arp) keeps arpeggiating it; `OFF` rests the live steps again on release
- **ENC2**: Pattern length of the edit sequence (**0–64** steps, boot default 16; 0 = silent track, per-track RAM only)
  - **Steps past the length go dark and inert** — no record, no toggle, no attribute edit, so a shortened pattern can't hide stale content. An armed **bar loop** still covers its own 16 steps, so those stay lit and editable
- **ENC3**: **FOLLOW** — three-state `OFF · ON · FREEZE` (4 counts = 1 state, **clamped at both ends — no wrap**). **OFF** = the track plays its own stored line. **ON** = its active steps still gate the rhythm, but the notes re-resolve live from the feeding track's current bar (the input channel on ENC5). **FREEZE** = keep the chord **that was sounding when you turned the knob**: `seqFollowModeSet` latches the feeder's current chord/note right then (`seqFollowFreezeCapture`) and **replays it unchanged** even as the feeder walks on — its own steps still gate *when* it plays, only *what* it plays is frozen. Leaving FREEZE (to ON or OFF) drops the latch, so every entry recaptures; if the feeder has nothing sounding at that instant the latch stays empty and the follower captures on its first frozen active step instead (also the boot path, since a restored FREEZE track starts unlatched). FREEZE counts as following for every gate that checks FOLLOW, so HARM/SKANK/arp-style listeners behave identically except that the resolved chord is held. A follower copies its feeder's timeline into a step, so while the **feeder is empty** a step press has nothing to copy and is refused with `Feeder track empty` in the header — feed the input track (or play a chord and press again) and the step lights. Survives SEQMODE4+REC (a 0/1/2 mode per track in the SEQ EEPROM block; older ON/OFF saves still load). **An OVERDUBBED step is the one exception to "the feeder supplies the pitches"**: a step the record pass stacked while `OVERDUB` was `ON` **claims** itself and plays its **own** stored notes, exactly as it would with FOLLOW off (engine, FX, FScale, the PLAYBACK knob and the per-step `OCT`/`TRANS` all still apply) — every other step of the track keeps re-resolving from the feeder. A plain record gesture (`OVERDUB` = `OFF`) never claims: it still gates the rhythm and the feeder still supplies its pitches, as before. FREEZE and the live HARM / SKANK refreshes lose to a claim too — the point of the knob is that what you played is what sounds. The claim is step content: it rides in `stepAtt`, so a rotate, copy/paste and the undo snapshot carry it, while a fresh gesture with `OVERDUB` off, a generator re-roll or erasing the step clears it (it is masked out of the armed-attribute LED pulse, so a claimed step never lights an FX target it does not carry)
- **ENC3 on a DRUM track**: the FOLLOW knob has no follower job there, so the slot carries **PAD** instead — what a keyboard-row press does while the keyboard sits on this track: **`LIVE`** (boot default = the original behavior: the press picks the drum voice **and** sounds it) or **`SELECT`** (the press only moves the voice cursor — no note leaves the port, so pads stay silent while you walk the kit). Two-state, **4 counts = 1 state, clamped — no wrap**, header announces `Pad LIVE` / `Pad SELECT`. Per track, **saved with SEQMODE4+REC** (the SEQ EEPROM block grew 1380 → 1398 bytes; every older save still loads and keeps `LIVE`)
- **ENC4**: Pattern **speed** of the edit sequence — step rate relative to the master clock: **1/64, 1/32, 1/16, 1/8, 1/4, 1/2, 1 (default), 2, 4** (the two slowest rungs are one step per 32 / 64 master ticks — a step can span several bars). The page's help-row pictogram is a **speedometer** (`HICON_SPEEDO`): a 200°–340° rim open at the bottom, at icon scale, graduated with nine marks and a needle on the boot rung
  - Per track (polymeter + polyrhythm): a slow track skips master ticks until its accumulator fills, a fast one plays 2–4 sub-steps inside one tick; the gate time scales with the track's own step length
  - Saved/restored with SEQMODE4+REC. Clock **SYNC** moved to **ENCMODE3+PLAY**
- **ENC5**: Input channel (1–16) — notes arriving here feed pending chord; changing backfills from that track
- **ENC6**: Track type — **DRUM** / **MONO** / **POLY**
  - Ch1 defaults DRUM, ch2–16 default POLY
  - A **DRUM** track lights **M2 indigo** in SEQMODE 1/2/4 — click it for the [DRUM pattern page](../generators/drum-styles.md). Every page track has its **own M2 hue** (DRUM indigo · ARP pink · BASS blue · LEAD sea green · STRUM/HAND lavender · HARM aqua · COMP pale sky · SKANK spring green · DRIFT violet), so the pad name needs no reading — see [page pad colors](../reference/leds.md#encoder-page-pad-colors)
- **ENC7**: MONO transform — **ROOT** (chord root), **BASS** (lowest note), **ARP** (ascending arpeggio), **STRUM** (the whole chord raked inside the step), **LEAD** (the generated melody line: its own steps gate the rhythm, the notes re-resolve onto the feeder chord via FOLLOW + MAP `ct`/`gd`)
  - Selecting **ARP** lights **M2 pink** in SEQMODE 1/2/4 — click it for the [ARP options](../generators/arp.md)
  - Selecting **BASS** lights **M2 blue** in SEQMODE 1/2/4 — click it for the [BASS generator](../generators/bass.md)
  - Selecting **LEAD** lights **M2 sea green** in SEQMODE 1/2/4 — click it for the [LEAD generator](../generators/lead.md)
  - **STRUM** sends the stored chord's notes ascending, one after another across the step (stagger ≈ 8–40 ms each, scaling with the step), every note-on cutting the one before it and the last held to the gate — a quick strum instead of one block chord. TIE, GLIDE, PROB and the gate behave as on the other types; TYPE is per track and saved with SEQMODE4+REC
- **ENC7 on a DRUM track**: a drum has no mono/poly subtype, so this slot — dead there until now — carries the kit **MAP**: `CUSTOM` (the drum engine's own kit, boot default) or `GM` (General MIDI percussion). Two-state, **no wrap** (CW = GM, CCW = CUSTOM, like KLOCK); a change re-bakes the pattern onto the new map as one undo burst. This is the only knob that sets it - the pattern row's `ENC5` is the plain gate again
- **ENC7 (POLY track)**: playback TYPE of the whole track — **STEP** (block chord per step — optionally rhythmically comped, see the [COMP page](../generators/comp.md)), **STRUM** (auto-strum: every step rakes ascending at a fixed ≈ 8–40 ms stagger scaling with the step), **HAND** (see [HAND keyboard](../generators/hand-strum.md) — steps buffer their chord silently, the keyboard strums the buffer), **HARM** (see [HARM page](../generators/harm.md) — the track is a harmonizer: M3 bakes a chord progression inferred from the FOLLOW feeder's bassline, and a step locked from KEYMODE4 (`F2`) is kept and baked around; plays like STEP), **SKANK** (see [SKANK page](../generators/skank.md) — the track derives each step's voicing live from the source chord: a walking inversion/extension/substitution engine), **DRIFT** (see [DRIFT page](../generators/drift.md) — the track reads the FOLLOW feeder's stored chords as a progression, writes a related one into its own steps on M3 and plays those; M3 hold undoes, the feeder's speed never matters; `RHYTHM` fills a block's head, its rolled steps or every step, `F4` APPLY re-harmonises the steps already in use). No wrap; value 4 is reserved and never surfaces (the MONO type byte is shared — a stale LEAD reads as STEP), per track, RAM only — a stale value normalizes to STEP at boot
- **ENC8**: Tempo 40–240 BPM (INT sync only). The cell and the header print the **hundredths too** (`120,87`) whenever `SEQMODE 4`'s `DEC` knob has landed the clock between two whole values, so the number on screen is always the tempo that plays; a whole tempo reads `120,00`.
- **Step-pad channel selector**: while SEQ is held into SEQMODE3 the 16 steps are the edit-channel selector (dim yellow, selected channel bright yellow). **Only `LENGTH` (ENC2) and `SPEED` (ENC4) dismiss it** — those two change what the step row itself shows, so the pads go back to the normal sequencer (playhead, recorded steps, pattern length) and stay that way until SEQ is held into SEQMODE3 once more. Every other knob — `OCT`, `HOLD` (ARP track), `FOLLOW`, `INPUT CHANNEL`, `TRACK`, `TYPE`, `TEMPO` — leaves the picker up, so a whole set of channels can be picked in one hold
  - **Choosing a channel always returns to step edit**: the edit radio switches back on with **M1 (STEPS)** selected on the newly selected channel, whatever attribute it had on the previous one
  - **So does leaving a page or moving the track**: closing an open M2 page with its own `M2` press, turning **`TRACK`** to another track type, or turning **`TYPE`** lands back on step edit the same way — radio on, **M1 (STEPS)** — so a DRUM pattern detour never leaves the pads without the edit radio. A radio that is already on keeps its target, so a knob that moves the track never steals a live edit session
  - **And so does picking another drum voice**: on a DRUM track, a part-select press (`M1` held) or a keyboard pad that moves to a different part resets the target to **`STEPS`** with the radio on — unlike the track-move case this resets even when the radio is already on, because the armed attribute (`ACCENT` / `PROB` / `RATCHET`) belonged to the part you were editing. Picking the part you are already on leaves the target alone

## Track Behaviors
| Track | Playback | Step Recording |
|-------|----------|----------------|
| **DRUM** | Each step holds drum parts (voices C1–D#2). Playhead sends all active parts on channel. | Press step = toggle selected part (M1 hold = part-select overlay) |
| **MONO** | One note per step: root/lowest/arp of stored chord + sequence octave shift | Records pending chord; MONO also follows **input track's timeline** (last active step at/before position) |
| **POLY** | Full chord per step + sequence octave shift + per-step FX (sus/ext/color) + **PROB gate** + **ACCENT** velocity | Records pending chord; if input≠own, prefers **held gesture** (keys/latched chord/ext notes) over timeline |

**Attribute Support by Track:**
| Attribute | MONO | DRUM | POLY |
|-----------|------|------|------|
| TIE | ✓ | — | — |
| GLIDE | ✓ | — | — |
| ACCENT | ✓ | ✓ (per-voice) | ✓ (per-step, uses track accent velocity) |
| PROB | ✓ | ✓ (per-voice mask) | ✓ (per-step, re-reads track probability live) |
| RATCHET | — | ✓ (per-voice — only the stamped part re-triggers) | — |

## Step Recording
- **Press unassigned step** → silently records current *pending chord* into that step
- **MONO ARP live gate** → on an **ARP** track, pressing an empty step when nothing can be recorded (the feeder is empty) or when **`EXT IN = LIVE`** makes the step a **live gate**: no chord is stored, the step lights green and plays the incoming live chord (in `LIVE`) or the feeder chord (in `FOLLOW`). A track with at least one live gate plays **only** its active steps in `LIVE`; until the first gate is set every empty step still plays the live chord. Click the step again to disable it. This lets a rhythm be built even with an empty feeder
- **Refused press** → when there is nothing to record the header says why instead of leaving the pad dark: **`Feeder track empty`** (the track reads its input track on ENC5 and that track has not been fed yet — the usual case on a follower) or **`No notes to record`** (nothing held/pending and no timeline to mirror)
- **Hold step** → assign mode: play keyboard keys to **replace** that step's chord
- **Click active step** → disables it
- **Pending chord sources**: keyboard (when its channel matches), external MIDI on sequence's input channel

## Live Recording
- **REC** arms one record pass over the edit track's pattern from its **next 1st bar** (or the looped bar's head when a bar loop is armed); the pass covers the whole play range and then switches itself off (`rec done`)
- **LED**: dim dark red = idle, **bright red** = armed / recording (touch = white)
- The keyboard channel must match the edit track to arm **keyboard** recording — otherwise arming is refused (`kbd ch mismatch`) and changing the keyboard channel mid-record disarms; a track with **EXT IN** ≠ `OFF` arms and keeps the pass for external notes on any keyboard channel (keyboard gestures still record only while the keyboard sits on the record track)
- **External MIDI** on the track's input channel records like a keyboard gesture when its **EXT IN** is `ON`, `THRU` or `LIVE`: a held chord lands on the step under the playhead, each released note starts a fresh one. With `LIVE` on a MONO track and `LISTEN = NOTE`, the arp output is captured one note per step instead; with `THRU` / `ON` and `LISTEN = NOTE`, the incoming line records as gestures (a DAW arpeggio of single notes lands one per step)
- Each gesture writes the step under the playhead: **POLY/MONO replace** (fresh gesture clears step + attributes, held notes build the chord), **DRUM overdubs** (notes are added, never removed, duplicates skipped)
  - **POLY gestures are anchored**: all notes of one gesture (first touch → all keys up) land on the step where it **started** — on a HAND step each pluck carries its real onset (ms since the first touch, u16), so a long strum replays exactly as performed across later steps/bars
- Press **REC again** = cancel (`rec off`); **transport stop** interrupts the pass and re-arms it for the next start
- **PLAY starts in any mode** — SEQMODE, every KEYMODE variant (including KEYMODE4) and ENCMODE 1/2/4, so the transport can be started or stopped from whatever page you are on; only ENCMODE3 gives PLAY to the clock-source toggle. Start it there (or feed an external clock) and switch pages as you like — the transport keeps running across the mode change

### Record options — `LISTEN` / `PLAY` / `OVERDUB`

Three knobs on the **M1 step-edit row** (`ENC2` / `ENC3` / `ENC4`, SEQMODE 1 and 2). They
live where the row's `GATE` / `VEL` / `PROB` live: **the step-edit radio must be armed**,
the plain track view must be showing — an open page that owns those slots (BASS, LEAD,
HARM, COMP, SKANK, DRIFT, DRUM, ARP) keeps them while it is open. Each knob is **4 counts = 1
state, clamped at both ends — no wrap**, **per track**, and saved with **SEQMODE4 + REC**
(the SEQ EEPROM block grew **1330 → 1380 bytes** when they arrived — it is
**1440 bytes** today (ARP **HOLD** packs into bit 1 of the per-track `PAD` byte, so the block size is unchanged); a save from an older build still loads
and keeps `CHORD` / `GATE` / `OFF`).
A **DRUM** track shows `--` and does not turn them; its record behaviour is the overdub it
has always had.

- **`ENC2 LISTEN` — what a record pass listens to**
  - **`CHORD`** (default): the **gesture** — key edges, the held chord, a latched chord, notes arriving on the input channel (external notes included). One write per touch, as before.
  - **`NOTE`**: the **arp's own output**. Each note the live keyboard arp sounds is written to the **step it sounds on**, one note per step, so the line you hear is the line that gets stored instead of one chord on the step where the gesture began. The `EXT IN = LIVE` pass is captured the same way on a MONO track. On a **MONO** track the gesture's key edges stop recording altogether (the arp output is the only thing written), except external notes in `ON` / `THRU`, which have no live arp output and still record as gestures; the arp output is captured only from the gesture you play — the track's own stored-step playback is never fed back into the recorder. On POLY / DRUM the knob has no arp to listen to and is inert.
- **`ENC3 PLAY` — how stored steps play back**
  - **`GATE`** (default): notes run **through the engine** as always — MONO's ROOT / BASS / ARP / STRUM / LEAD pick, POLY's per-step FX, FScale, HAND buffering, COMP shaping.
  - **`RECORDED`**: the stored notes sound **exactly as recorded**, **all at once**, with the engine bypassed. The track's playback octave and the per-step `OCT` / `TRANS` still apply; step FX, FScale, strum/HAND onsets and COMP shaping are skipped, and a MONO track's BASS/LEAD register fold is skipped too.
- **`ENC4 OVERDUB` — what a fresh gesture does to a step**
  - **`OFF`** (default): a fresh gesture **replaces** the step (and clears its attributes) — today's behaviour.
  - **`ON`**: notes **stack** onto what the step already holds, duplicates skipped — the DRUM behaviour, now on MONO and POLY. A MONO track whose step holds several notes then plays **all of them at once** (the track stops being mono for that step) instead of the engine picking one.
  - `ON` never clears: a record pass re-prints cleanly on an empty track and stacks on a filled one.
  - **A claimed step beats FOLLOW**: while the track follows, every other step still re-resolves its pitches from the feeder, but a step stacked with `ON` keeps its own notes and plays them (see [ENC3 FOLLOW](#sequence-configuration) above) — which is why overdubbing is audible with FOLLOW on and not only with it off.

The header echoes each change full-width: `Listen Chord` / `Listen Note`,
`Playback Gate` / `Playback Recorded`, `Overdub Off` / `Overdub On`.

### Overdub layers — hold `M2`

A record pass with `OVERDUB` = `ON` stacks notes onto what is already there, but until now
there was no way to take a single pass back out again. **Layers** give every note the
identity of the pass that wrote it: up to **4 layers per track**, shown and managed from a
keyboard-row overlay opened by **holding `M2`** in SEQMODE 1/2/4 (the panel wears the
**same hue as the M2 button**, i.e. the track's `seqPageColor()`; DRUM tracks have no
layers — their steps gate per voice — so the hold does nothing there, and SEQMODE 3 keeps
its own M2 jobs).

**How a layer gets picked** — a layer is **one record pass over the whole pattern**. When
the pass starts it writes the **first layer that holds no notes anywhere** in the pattern,
so pre-existing content counts as layer 1 (the first pass over a written pattern lands in
layer 2) and a set where all four layers are full **stacks into layer 4**. Every note of
the pass carries that tag (`stepLay`, RAM only — patterns are never stored, so neither are
layers); DRUM steps stay untagged.

**The panel** (while `M2` is held — release closes it):

| Key | Job |
|---|---|
| **C · D · E · F** (white) | layers **1 · 2 · 3 · 4** — a press **confirms** the selected command on that layer: `MUTE` toggles that layer's playback, `ERASE` deletes its notes |
| **C#** | **(re)select mute layer** — the resting selection, it never disarms (`Mute layer?`) |
| **D#** | arm **erase layer**; pressing it again goes back to mute (`Erase layer?`) |
| **F#** | **undo** the last layer command (`Undone` / `Nothing to undo`) |
| **G#** | **redo** it (`Redone` / `Nothing to redo`) |
| **A#** | **reset layers** — flatten the whole track back to one layer (`Layers flattened`) |
| **G · A · B** | nothing assigned (swallowed while the panel is up) |

`MUTE` is the **resting selection**: the panel opens on it, a white key mutes or unmutes
that layer and the arm **stays** — so four layers mute in four presses, no re-arming in
between, and tapping `C#` again only repeats `Mute layer?`. `ERASE` is the one command that
has to be picked: `D#` arms it (`Erase layer?`), the next white key erases that layer, and
the row **falls back to `MUTE`** (pressing `D#` again goes back to mute without erasing).
The white keys and black commands swallow their press, release and click, so nothing leaks
to the instrument even if the overlay closes mid-hold.

- **Mute layer** gates **playback only** on this track: the layer's notes drop out of every
  step (a step whose notes are all muted **rests**), and notes already sounding ring out to
  the next step boundary — same granularity as the track mute. A follower reads the
  **feeder's** mute mask and tags, because that is where its chord came from.
- **Erase layer** deletes that layer's notes from every step of the track: the remaining
  notes compact in place (strum onsets and tags travel with them), a step that empties
  loses its attributes with it, and mirrors / HARM re-derive follow. Nothing to erase = no
  change.
- **Reset layers (flatten)** sets every tag back to layer 1 and clears the mute mask, so
  the pattern reads as a single base layer again; an already-flat track reports but does
  not change.
- **Undo / redo** walk **layer commands only** (mute, erase, flatten — never ordinary step
  edits), on an **8-deep** stack per direction. Undo and redo each move the current state
  onto the other stack and apply the top of this one, switching the edit channel to
  whatever they restore.

**LEDs**: the whole keyboard row turns into the panel — the four white keys wear the
track's page hue **bright when the layer holds notes, dim when empty, dim red when
muted**; the five black keys sit dim in the same hue except the **selected** one, which
wears its own colour — `MUTE` a **dim orange that breathes** (~1 s, the only moving light
in the row), `ERASE` a static **dim dark red**; `G A B` sit dark and the gap LEDs go black.
Touch still flashes white, and the panel wins over every inherited key colour while it is
up.

Like the patterns they tag, layers and the undo stacks live in **RAM only** — no EEPROM
change, gone on power cycle.

## CC Motion Record (SEQ 3)

Every track (channel) carries **four CC automation lanes** of up to 64 values — the knobs' own motion,
recorded and replayed with the pattern. The knobs are set up on the lane page (hold `ENC`, see
[ENCMODE](encmode.md#cc-motion-lanes-the-lane-page-hold-enc)); the recording lives here.

- **`REC` tap on `SEQ 1/2` arms the motion record** for the edit channel (`Mot Armed Knobs` in the
  header, the `REC` pad lit like a note pass) — the page you are on is where the knobs are, so the arm
  needs no other screen; the same tap also arms that page's note pass and the header then reads
  `Rec+Mot Armed`. `SEQ 3` keeps `REC` for its erase-all (below) and `SEQMODE4` for its save. The arm
  belongs to the **channel**, so a take armed on `SEQ 1/2` (or an `ENC` page) keeps recording on
  `SEQ 3`, whose knobs then send the armed channel's CC. A take is **one pass over each lane's own
  `LEN`**: it starts on the step the playhead is on (step 1 when the transport is started after
  arming), every lane records exactly its own length, and the arm clears itself when the longest
  lane is done — so the `REC` pad goes dark at the end of the take: a 4-step lane on a 16-step
  pattern records 4 steps, and a 64-step lane on that same pattern records 64, four bars. Tap
  `REC` again to disarm early
- **Turn a knob while the transport runs** and every lane of that channel whose `DEST` is that knob,
  and whose stored CC is the one the knob sends now, writes the value at the head step. A lane keeps
  the CC it was recorded for, so a page switch never hands its motion to another CC; a running take
  rebinds its lane to the page it is played on. The take is played **right here**: while the arm survives, the eight
  knobs of the page you are on send their CC — on the **edit channel**, the armed one — instead of
  running their usual sequence jobs (`OCT`, `LEN`, pattern `SPEED`, input channel, `TRACK`, `TYPE`,
  `BPM`). Tap `REC` again and the knobs go back to those (they also go back by themselves once the pass
  ends). The `ENCMODE 1/2/4` screens record the same
  way (`ENC 3` sets the lanes up and shows the bars while it is held), so a take can be played from
  either family. Only knob movement writes: notes, rests, mutes and DAW CC echoes never
  do. A turn with the transport **stopped** still sends the CC but stores nothing and says `Mot: Play
  to rec`. `OVERDUB = OFF` clears the lane on the first write of a take, `ON` keeps what it does not
  touch. A take stores **one value per step**: the turn starts a lane, and from then on every step of
  that same pass writes the knob's position as well, so the lane reads back as a step-by-step line
  rather than a few turns with a hold across the gaps
- **Playback** sends one value per lane step, looping on the lane's own `LEN` **independently of the
  note pattern**: the lane has a phase of its own, advanced one entry per step of its channel and
  wrapped at `LEN`, so a 4-step lane repeats inside a 16-step pattern while a **64-step lane runs
  four bars over it** (`LEN` is 1..64 on any track length, and changing the pattern length never
  truncates a lane); `SMOOTH` turns each change into a **ramp** — the CC
  leaves the value on the wire and arrives at the step's own value over the lane's update interval in
  about eight sends, so a step boundary is a slope, not a jump; `SMOOTH` shapes playback only, so a
  take armed on that channel records the knob without it (the ramp, and its mirror onto the knobs,
  stays off until the take ends) — and `SPEED` sets how often a value goes
  out (1 = once per step = every 125 ms at 120 BPM, 1/64 = 64 times per step, floored at 4 ms per
  lane and shared out eight sends per loop pass, so a page full of armed tracks degrades in
  resolution instead of stalling the MIDI port). A muted track sends nothing and re-sends on unmute;
  a TIE span keeps sweeping
- **Erasing automation lives on the lane page**: `ENC 3` (hold `ENC`) → `ENC7` reads `EMPTY` when the
  selected lane holds nothing and `ERASE` when it does — a **clockwise** turn empties that lane
  (`Lane Erased`, destination and timing stay set) and a **counter-clockwise** turn puts back what
  that lane's last erase took (`Lane Undone`, or `Nothing To Undo`) — **every lane keeps its own
  snapshot**, so erasing lane A and then lane B still leaves A undoable. `M3` is the page group here
- **`REC` on `SEQ 3`** still erases the **complete** pattern (all 16 tracks, every step and every lane)
  on the **press** — the gesture the page has always had (a click would land on the release, after the
  `SEQ` hold that makes the page had already ended). The take's arm lives on `SEQ 1/2` instead, so one
  pad never means two things on the same page
- Each of the eight cells draws its knob's lane as a **bar along the cell's bottom** while `SEQ` is
  held (SC01 panel), so the automation can be read without leaving the sequencer
- Lanes follow the pattern: **erase** clears them, **rotate** (`PREV` held, `ENC1`) turns each lane
  row with the steps, `D#` doubling copies them, and `F#`/`A#` copy/paste carries
  `DEST`/`LEN`/`SPEED`/values with the step content
- Lanes are **RAM only**; the lane erase keeps **one snapshot per lane** (`ENC7` counter-clockwise,
  lost only by erasing that lane again) and a fresh punch-in take is the other recovery

## Bar Loop
- **Press C/D/E/F bar button** (on step pads in SEQMODE3): first press selects that 16-step edit window; **press again on the SELECTED bar toggles its loop**
- **Loop activation**: the playhead **keeps walking and the loop picks the bar up when it gets there** — a step already inside that bar keeps counting and wraps at its end, a step before it walks in, and a loop on a bar past the pattern length is entered at the next pattern wrap (the bar line). No jump, so the bar that is sounding is never cut in the middle ([ADR 0011](../adr/0011-bar-loop-enters-at-the-bar-line.md))
- **The pattern length bounds the loop**: a looped bar that the pattern covers plays only up to the pattern's end, so halving 16 steps to 8 shortens the loop and darkens the steps past it at once. A bar that starts at or past the pattern end keeps its full 16 steps — that is the only place its content can play.
- **A length change keeps the playhead's place**: `C#` / `D#`, the `LENGTH` dial, a paste and its undo fold the playhead into the new length instead of restarting it — a 16-step pattern cut to 8 while step 13 sounds carries on at step 5, the same place in the bar, so the change never throws the sequencer back to step 1. A looped bar at or past the pattern end keeps its own positions.
- **Loop disable**: playhead resumes at the global position it *would have reached* without the loop (shadow position continues advancing silently during the loop)
- Each track has independent loop state and pattern length (polymeter)
- **Hold a bar to shift it**: while a C-F pad is down the encoder row becomes
  **that bar's** playback shift - `ENC1` = `OCT` (-2..+2, the step `OCT`'s range),
  `ENC2` = `TRANS` (-12..+12 st, 4 counts = 1 st like the other TRANS knobs), the header echoing `Bar 3 Transpose +5`. The stored
  chords are never rewritten: the shift folds into the track's own octave/`TRANS` at
  playback, so a `KLOCK` track snaps the transposed bar back into the scale, and a
  DRUM track refuses both (`Bar 2 Drum Track`) because its steps are drum-map ids,
  not pitches. One bar is under the knobs at a time (the last pad pressed); the row
  goes when the last C-F pad lets go. RAM only, like the per-step fields

## Track Verbs
- The **five black keys** of the bar octave carry the per-track verbs - C# - D# - F# - G# - A# (pads 37-41). They are swallowed exactly like the C-F bar buttons, release included, so a press never leaks a MIDI note, and they work on **every track type**:  Their LEDs are a second row, not part of the keyboard: the length pair pulses light blue (**C# dim, D# brighter and faster** - one colour, two intensities; both pulses stay dim, well under a bar LED), copy / paste sit dim MediumSeaGreen, and follow is dim green that breathes brighter green while it is **ON**.
  - **C# = pattern length /2** (never below 1 step, so a press cannot silence a track; a track already at length 0 stays silent) and **D# = pattern length x2** (0 -> one bar of 16, clamped at 64). One press instead of a wrist turn on ENC2; the header echoes `Pattern 32 Steps`, the pads repaint, and the 16-step edit window is pulled back onto a bar that still exists (`harmFeederChanged` marks HARM feeders like the ENC2 dial does). The steps the doubling opens up are filled from the old pattern - 4 chords on steps 1-4 of a 4-step pattern repeat on 5-8, and a full bar becomes a two-bar loop - so a press never leaves the new steps empty (a length of 0 has nothing to copy; a length already at the 64 ceiling does not grow).  The copy is the same step table F# / A# move (notes, attributes, FX, modifiers, strum onsets, drum masks, SKANK locks), and the press claims the undo slot, so a M3 hold puts the shorter version back.
  - **F# = copy** the edit track's pattern into a **one-slot RAM clipboard** (`Copied 24 Steps`, `Nothing to Copy` when the track is empty); **A# = paste** it into the edit track (`Pasted 24 Steps`, `Clipboard Empty` when nothing has been copied yet). Copy and paste meet in the middle: switch channel with the step pads or TRACK with ENC6, then paste.
  - A paste writes the **whole step table** - notes and chord lengths, the attribute byte (TIE/GLIDE/ACCENT/PROB and the POLY step-TYPE override), the FX byte, the KEYMODE4 embellishment params, the per-step OCT/BRW/PROB/TRANS modifiers, the HAND strum onsets, the DRUM per-voice accent/probability masks, the DRUM per-voice ratchet counts and the SKANK locks - over all 64 steps, and the track's **pattern length** and **speed** with them - a pasted line loops at the length it was written for and runs at the rate it was built at. What stays is the destination's **sound** (FILL/MOT, genre, kit map, TRANS, swing, channel), so the same phrase plays on a different instrument; it claims the one-level undo slot, so **M3 hold** brings the replaced pattern back (SKANK locks, length and speed included). The clipboard lives in RAM like the patterns it holds - it does not survive power.
  - **G# = bar follow**: that track's 16-step edit window **chases the playhead** - the bar moves with the green dot instead of staying on the bar you picked, so the pads always show what is sounding; switching it on jumps the window onto the bar playing right now (`Bar Follow On` / `Bar Follow Off`). Per track, RAM only, and the C-F bar buttons still pick a bar (the playhead then re-grabs it).
  - **The row stays on duty**: the moment you pick a bar or press a verb, the keyboard **commits** to that track's row - the C-F bars and the black-key verbs keep working after SEQ is released, and in every mode, so you can walk bar to bar (and copy, paste, half, double) without re-holding SEQ each time. The pads stay swallowed while it is on (nothing sounds from them) and the row keeps its colours. It is let go either by selecting the keyboard's own track on **KEYMODE3** (`Channel N`) - the gesture that says "be an instrument again" - or by simply **touching the KEY mode button**: a touch drops the latch at once so the keyboard row shows the keys again, instead of the row staying on the copy/paste overlay until a channel happens to be picked. Holding SEQ into SEQMODE3 itself is unaffected (the bar/verb row is up for as long as the hold lasts).

## Step Edit Radio
- **M1 (edit)**: `STEPS` = pads record steps, an attribute target = pads edit that attribute on ACTIVE steps (PROB arms the gate; ENC8 sets the **track** probability that gate re-reads live every hit)
  - **MONO**: a click **lands the radio on `STEPS`** — from an armed attribute it hands the pads back to the steps, from `STEPS` it only re-announces `Step Recording`. **No click turns the edit off**: the off state left the MONO pads inert, and `M1` was the only way back, so pressing `EDIT` could strand the row with no edit mode (the armed `F` target already lands on `STEPS` for that reason). **F1–F4** pick TIE / GLIDE / ACCENT / PROB — arming one closes the BASS page if it is open (mutually exclusive with the M2 `BASS` key), and clicking the armed `F` again lands on `STEPS` the same way
  - **DRUM/POLY**: a quick `M1` tap **lands on `STEPS`** too (it never turns the edit off — re-arm the attribute with `F3` / `F4`); **F3 = ACCENT, F4 = PROB** (click selected again = back to `STEPS`), DRUM adds **F2 = RATCHET** (see below); M1 **hold** on DRUM still opens the part-select; ENC8 = track probability
  - **`GATE` (ENC5) / `VEL` (ENC6) — the MONO row's two knobs, on every track type on `SEQMODE 1/2/3`** (`SEQMODE 4` dropped both: its `ENC6` is `NUDGE`, `ENC7` = `BPM`, `ENC8` = `DEC`): the legends always read `GATE` / `VEL` and now the knobs turn on **DRUM** and **POLY** too, read from the **edit channel** — `GATE` = step gate % (10–100, 1 count = 1%, **100 = hold to the step boundary**) and `VEL` = the track's default note velocity (1–127, 4 counts = 1). Both are **audible** there now: DRUM/POLY notes leave at `VEL` (a hard-wired **100** until now — an accented hit still uses the accent velocity) and release at the `GATE` % of the step, exactly the shaping MONO always had. Both still need the **step-edit radio armed** (like everything on this row) and still **yield the slot to whatever owns it**: the **DRUM `RATCHET` target takes ENC6** for its count, the **POLY `EMB` target takes ENC5/6 as `SUB` / `INV`**, and an open M2 page keeps its own bindings. A **ratcheted, strummed or COMP-stabbed** step keeps its own release timing — those queues own the voice, and the gate timer would cut their repeats short
  - **One radio at a time** ([ADR 0004](../adr/0004-one-radio-at-a-time.md)): an open M2 page (BASS / ARP / LEAD / HARM / COMP / SKANK / DRUM PATTERN) **closes on any M1 click or F1–F4 target arm**, on every track type — opening the page drops the radio, and M1 from the page leaves it (the tap arms the edit radio in the same press). The exchange is symmetric: **leaving a page through its own M2 press — or moving `TRACK` / `TYPE` — lands back on step edit** (radio on, M1 STEPS), exactly like a channel switch
- **POLY step FX (F1 = `FX`)**: on a POLY track with the radio on, **F1** switches the target to **FX** (the control legend reads `FX`, the ENC7 slot reads `FX` and shows the current type; F1 again closes the radio). **ENC7** cycles the selected type with wrap: **sus2 · sus4 · 6 · m7 · M7 · 9 · color** — the header names every turn. Tap a step pad to toggle the selected FX on that step; the yellow attribute pulse shows only the steps carrying the **currently selected** type, and **F1 blinks while the track holds any FX**. **sus2/sus4 are mutually exclusive** (arming one clears the other); the extension types can stack with them. FX live only with the pattern (RAM, by design — patterns are never stored)
  - **Playback (POLY only — MONO/DRUM steps are never transformed)**: **sus2** replaces the chord's third with a second, **sus4** with a fourth; **6 / m7 / M7 / 9** add the extension on top of the stored triad; **color** appends a quiet ghost note a **half step below the root** (half velocity, half delay, sent raw — a chromatic color tone that bypasses the scale snap). FX are applied at send time — the stored notes stay untouched
- **POLY step TYPE (F2 = `TYPE`)**: on a POLY track with the radio on, **F2** switches the target to **TYPE** (legend `TYPE`, ENC7 slot reads `TYPE` + the armed value; F2 again closes the radio). **ENC7** cycles the armed value with wrap: **STEP · STRUM · HAND**. Tap a step pad to **stamp** that override onto the step; **tap again = clear** back to inherit-the-track (`… type inherit`). The yellow pulse shows the steps carrying an override and **F2 blinks** while any step of the track has one. The override wins over the track default (ENC7 in SEQMODE3) for that step's playback only
  - **step TYPE playback**: **STEP** = the plain block chord (as always); **STRUM** = auto-strum — that step rakes ascending at ≈ 8–40 ms stagger scaling with the step; **HAND** = the step buffers silently for the strum — an explicitly recorded gesture (stored timings) still replays as performed (see [HAND strum](../generators/hand-strum.md)), regardless of the track default
- **DRUM step RATCHET (F2 = `RATCHET`)**: on a DRUM track with the radio on, **F2** switches the target to **RATCHET** (the header reads `RATCHET`, the control legend and the F2 pad light for it; F2 again hands the pads back to the steps — the radio stays on, like every other target). **ENC6** picks the armed count: **2 · 3 · 4** repeats inside one step (**4 counts = 1 step, clamped — no wrap**, header `Ratchet 3`). Tap an active step to **stamp** that count onto the step's **selected drum part** (`C1 Ratchet 3`); tapping a part that already carries the armed count **clears** it back to a single hit (`C1 Ratchet off`) — arm 3 and tap a part still carrying 2 to rewrite it. The count is **per voice**: only the stamped part re-triggers and the other voices of the step play straight, so a rolled hat sits over a straight kick and snare. Hit 1 lands with the step and the repeats spread across the step's own duration (`step ms / count`, so a 2-count rolls on the beat and the off-beat) — each part runs its own grid, so a 4-count part fires twice as often as a 2-count part in the same step. RAM only like every step field — it clears with the step, moves with **SHIFT**, rides copy/paste and the undo slot, and is gone at power-off. M2 keeps opening the [DRUM pattern page](../generators/drum-styles.md); **F2 is the radio key**, so the two never collide. The yellow pulse marks the steps where the selected part rolls (it follows the part select, like ACCENT / PROB) and **F2 blinks while the playhead reads a ratcheted step**
- **LED**: M1 bright white while no attribute is selected, selected F-pad white (on POLY all four F-pads are radio pads: FX / TYPE / ACC / PROB — DRUM and MONO follow their own subsets), all radio pads carry a dim dark-blue background (F-pads flash green once on every attributed step the playhead reads, so a fast bar's attributes are actually shown)
- **Accent velocity (per track, boot 101, 1–127)**: an accented step sends this instead of a hard-wired 127 — applies to MONO, POLY and the DRUM step/per-voice accent alike (the other notes keep their own velocity)
  - **ENC7 = `ACC`** in SEQMODE 1/2/4, for **every** track type: the knob edits the edit track's accent velocity (header shows `Accent Velocity`, the legend and the row-2 slot read `ACC`). It yields the slot to whatever owns it: the **POLY step-edit** `FX` / `TYPE` / `EMB` targets take ENC7 while they are engaged, and the M2 pages that bind ENC7 (**BASS `TIE`, ARP `INST`, LEAD `DENS`, SKANK `TES%`**) win while open. The F3 hold that used to borrow ENC6 for this is gone — one knob, one job, and ENC6 keeps `VEL`
- **DRUM ENC7 = `MAPPING`** (SEQMODE3 on a DRUM track - the TYPE slot, which a drum has no use for): the **kit map** switch — **`CUSTOM`** (the default, see [DRUM Part Sequencing](drum.md): C1 bass drum, C#1 hand clap, D1/D#1 hats, E1 snare, F1–G1 congas, G#1–A#1 toms, C2 cow bell, C#2 claves, D2 maracas, D#2 cymbal) or **`GM`** (General MIDI percussion: 36 kick, 37 rim, 38 snare, 39 clap, 40 e.snare, 41/43 floor toms, 42/44/46 hats, 45/47/48/50 toms, 49 crash, 51 ride). Two-state, **no wrap** (CW = `GM`, CCW = `CUSTOM`, saturating like KLOCK/ENCOD); the header echoes `Kit Map CUSTOM` / `Kit Map GM` and the OLED shows `MAP` with the current value. Switching **re-bakes the track's steps onto the new map** (one undo burst), so a preset pattern lands on the right sounds of either kit. Per track, saved with SEQMODE4+REC. The map lives on SEQMODE3 only: on the pattern row a DRUM track's `ENC5` is its gate, as before
- **Probability (per track, boot 100, 0–100%)**: ENC8 edits the edit track's own playback probability. Every step carrying **PROB** re-reads it on each advance, so a turn changes the odds from the very next hit — no re-toggling the attribute. On DRUM the mask still picks *which* parts are gated, only the % is per track
  - Saved/restored with SEQMODE4+REC
  - F1–F4 in SEQMODE are radio keys only — they no longer trigger chord extensions there (DRUM/POLY with the radio off used to leak into the KEY behaviour); the extra jobs are POLY's **F1 = FX target** and **F2 = TYPE target**, and DRUM's **F2 = RATCHET target** above

## Shift / Transpose
- **PREV (hold) = SHIFT/TRANS encoder row** — on **any** SEQMODE variant (BASS, ARP, LEAD, HARM, COMP and the plain track view alike; the previous BASS-only rotate row now lives here):
  - **ENC1 = SHIFT** — rotates the whole pattern **4 counts = 1 step** (CW = content delays one step, wrapping at the pattern length — notes, attributes, FX, strum timings, drum masks **and the per-step OCT/BRW/PROB/TRANS values** all move together). The header shows the rotation position (`Pattern Start N`); a continuous turn is one undo burst (M3 hold restores the pre-rotation pattern). **SHIFT is a real data move** (inherently destructive to the pattern) and works on every track type including DRUM.
  - **ENC2 = TRANS** — the edit track's **semitone transpose** of its playback, **4 counts = 1 st** (about 24 st a turn on the detentless knobs, with the leftover counts carried between turns), clamped **−12…+12**, no wrap; header `Transpose +k` / `Transpose −k`. TRANS is **non-destructive**: the stored steps never change, the playback offset is applied after the fold/octave shaping (the same property ENC1's octave shift has). **DRUM tracks ignore it** (the turn does nothing). Generators bake *raw* notes (the offset then moves the whole result), comp stabs / HARM live-follow / FOLLOW-resolved notes pick it up at send time, and it survives SEQMODE4+REC (per-track field of the extended SEQ EEPROM block, backward-tolerant like the rest).
  - **ENC3 = KLOCK** — per-track **scale-lock** for the TRANS offset, a **two-state switch with no wrap** exactly like the KEYMODE3 `ENCOD`/`KBOARD` switches: **CW = `Scale Lock on`**, **CCW = `Scale Lock off`**, so a continuous turn saturates at the end instead of flipping back and forth on every count (the header/value column only repaint when the flag actually changes). When **ON** the transposed playback note is snapped back to the **nearest in-scale pitch** (down first, then up), so the −12…+12 semitone knob stays **diatonic** under the current KEY + SCALE. Non-destructive like TRANS (stored steps untouched; the snap is a playback-time transform), applied *after* the octave + TRANS offset on every playback path (POLY, MONO incl. STRUM, and FOLLOW-resolved notes). Chromatic (scale `Chrom`) is a no-op. **DRUM tracks never lock** (their "notes" are drum-map ids). Turning the scale recolors the transposed line live. Survives SEQMODE4+REC (per-track flag of the extended SEQ EEPROM block).
- **Hold a step pad = per-step TRANS overlay** (non-DRUM tracks): the encoder row swaps to `TRANS` on **ENC1** and the header announces `Step N Transpose +k` — **4 counts = 1 st** (about 24 st on the panel's detentless knobs, so the whole range is one turn; the leftover counts carry between turns and a newly held step starts clean), same −12…+12 clamp. It is a **playback-only modifier like the step's OCT** (the stored chord stays a clean root-shape for the generators), **never probability-rolled**, moves with **SHIFT** (rotate), resets with generate/erase, and needs no undo (release just closes the overlay; the step keeps its offset until the next step refresh). Assign mode keeps working while the step is held; release closes the overlay (a PREV pressed mid-hold keeps its own row). A step's TRANS **stays in scale when the track's `KLOCK` is ON**: the snap runs on the octave + TRANS **sum** on the MONO (`ARP`, `LEAD`, `BASS`, `ROOT`, `STRUM`) and POLY paths alike — `STRUM` rakes the shifted notes, so the rake order is taken first and the shift lands on it, so transposing one note of an arp line cannot put it out of the current KEY + SCALE. Per-step values are **RAM only** like every other step field. The one exception: on a POLY **SKANK** track with its **M2 page open**, the hold arms the page's per-step **LOCK row** instead ([SKANK page](../generators/skank.md)) — with the page closed it is this plain TRANS row like everywhere else.
- Saved/restored with SEQMODE4+REC: the per-track **TRANS** offset arrived with the 436-byte extension, **Klock** closed the 665-byte block and the per-track record options grew it to 1380 bytes; the per-track **PAD mode** (SEQMODE3 `ENC3` on DRUM) closed the block at **1398 bytes**, the DRUM VARY moves closed it at **1416 bytes** and the DRUM VARY probability closed the current block at **1440 bytes**. A save of any earlier size (1416 · 1398 · 1380 · 1330 · 1296 · 1262 · 940 · 923 · 666 · 665 · 649 · 616 · 567 · 564 · 532 · 436 · 420 · 404 · 388 · 260 bytes) still loads — TRANS = 0, Klock = off, record options and PAD keep their defaults (PAD = `LIVE`), and speed indices written before the ladder grew to nine rungs are lifted two rungs so a saved **1/16** still boots as 1/16.

## Cross-Sequence Sync
When a track's step chords are written, all MONO/POLY sequences **listening to that track's channel** re-derive their active steps from the source timeline (single-level, non-recursive). This enables "follow the leader" arrangements. A POLY track with **TYPE = HARM** never mirrors — it **re-bakes** instead (see the [HARM generative page](../generators/harm.md)).
