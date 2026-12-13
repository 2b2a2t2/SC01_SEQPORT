<!-- section moved from the old README; edit freely -->
_Docs home: [Teensy2048](../README.md) · [Cheat sheet](../cheatsheet.md) · [Glossary](../glossary.md)_

# DRUM Part Sequencing
- 16 parts = MIDI notes 36 (C1) … 51 (D#2) — **this kit's map** (device note naming, MIDI 24 = C0):
  **C1** bass drum · **C#1** hand clap · **D1** closed hat · **D#1** open hat · **E1** snare · **F1** low conga · **F#1** mid conga · **G1** hi conga · **G#1** low tom · **A1** mid tom · **A#1** hi tom · **B1** (unused) · **C2** cow bell · **C#2** claves · **D2** maracas · **D#2** cymbal
  - **Two maps**: `CUSTOM` (above, the default) and `GM` (the General MIDI percussion map) — a DRUM track picks one on **SEQMODE3 ENC7 = `MAP`** (the TYPE slot); the drum page's lanes are voiced from the selected map, so a preset pattern plays the right sounds on either kit. Per track, saved with SEQMODE4+REC
- **Hold M1** (SEQMODE, not variant 3, DRUM track) → orange part-select overlay on steps
- **Press step in overlay** → selects part, and the pads land back on **step edit** — the radio comes back on with **`STEPS`** selected, so an `ACCENT` / `PROB` / `RATCHET` target armed for the part you were editing never carries over onto the one you just picked (picking the same part changes nothing). A keyboard pad that picks a voice does the same
- **Normal step view** → toggles the selected part on/off at that step, in **SEQMODE 1/2/4 and KEYMODE 1/2** (both edit the EDIT sequence; the keyboard row picks the voice in KEY): a press **adds** the selected part, so a step that already holds another voice keeps it instead of being cleared
- **M2** on the same track opens the [DRUM pattern page](../generators/drum-styles.md) — 41 preset styles with live FILL/MOT and per-lane line selectors (19-27 from *Drum Patterns Cheat Sheet*, 2-bar grids; 28-37 from the Lumbeat drum-machine reference, Latin / rock / funk; 38 SALSA; 39-41 MAMBO / MERENGUE / CUMBIA from Rhythm Dictionary)
