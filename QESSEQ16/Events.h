#pragma once

#include <Arduino.h>

// drain input event queues each loop.
// capped at MAX_EVENTS_PER_LOOP per call so loop() can never be starved
// (queues are also fixed-size rings, so drains are bounded anyway).
#define MAX_EVENTS_PER_LOOP 8

void handleButtonEvents();
void handleEncoderEvents();

// ENCMODE: current CC value (0..127) of encoder 0..7 on the CURRENT
// encoder channel (values are stored per channel).  ENC1..4 always map
// CC17..20; ENC5..8 follow the F1..F4 bank radio inside the active M3
// page group (off = CC1..16, on = CC21..36) - see encBank()/encM3Page()
uint8_t encCcValue(uint8_t idx);
// CC number encoder ei (0..7) sends on channel ch (1..16): the CC map resolved
// with THAT channel's remembered F bank / M3 page group (the motion lanes read
// it, since a lane plays on its own channel, not on encChannel())
uint8_t encCcNumOfCh(uint8_t ch, uint8_t ei);

// CC number encoder 0..7 currently sends - the single source of truth
// for the MIDI send, the OLED labels and the DAW-feedback mapping.  The
// numbers themselves are the editable map in CcConfig.h (defaults: ENC1..4 =
// CC17..20, ENC5..8 = the armed F bank's block, CC1..16 / CC21..36)
uint8_t encCcNum(uint8_t ei);

// ENCMODE F1..F4 radio: which CC block ENC5..ENC8 send (0..3 = F1..F4;
// RAM only, resets to F1 whenever the ENCMODE family is entered)
uint8_t encBank();
void    encBankSet(uint8_t b);
// recall the F bank + page group the current encoder channel last used
// (RAM-only per-channel memory; encBankSet/encM3PageSet store it)
void    encPageRecall();
// EEPROM accessors for the per-channel page memory (1..16)
uint8_t encBankMemOf(uint8_t ch);
void    encBankMemSet(uint8_t ch, uint8_t v);
bool    encM3MemOf(uint8_t ch);
void    encM3MemSet(uint8_t ch, bool on);

// ENCMODE M3 toggle: page group of the ENC5..8 banks (off = F1..F4 send
// CC1..16, on = CC21..36; RAM only, off again on ENCMODE entry)
bool encM3Page();
void encM3PageSet(bool on);

// ENCMODE3 CC CONFIG page (a PREV click while ENC is held): the eight knobs with
// their whole CC numbers, one cell per encoder, instead of the 4x6 caption the
// dial ring has room for.  The numbers are read from encCcNum() LIVE, so the
// page follows the F1..F4 bank and the M3 page group by itself.  Informational:
// a knob keeps sending while the page is up.  RAM only, and like every other
// page it never outlives the screen it covers
void ccCfgToggle();
void ccCfgDismiss();
bool ccCfgOpen();      // the latch PREV set
bool ccCfgActive();    // ...and drawable now: ENCMODE3, no Live overlay

// ENCMODE4 FLAVOR: how the ENC5..8 row is DRAWN - dials (as everywhere), level
// bars for volume / expression CCs, or one ADSR curve across the row (ENC5 =
// attack, ENC6 = decay, ENC7 = sustain, ENC8 = release), each value keeping its
// own tight bar.  One flavor PER TRACK TYPE (DRUM / MONO / POLY) PER F bank, so
// a drum page and a poly page can look different, the row draws the edit
// track's armed bank's, and it
// does so on ENCMODE 1, 2 and 4 (not on 3, the channel picker) - leaving
// ENCMODE4 for plain ENCMODE keeps the row, it does not fall back to dials.
// Opening the FLAVOR menu arms the bank it edits, so the flavor you set stays
// on screen and comes back with that bank after a mode round trip.  The four
// flavors are STORED (own EEPROM block, written when the F pad is released) so
// a power cycle returns the row you left; they never touch the CC numbers or
// the stored values, which keep sending exactly as before
#define ENC_FLAVOR_DIALS  0
#define ENC_FLAVOR_BARS   1
#define ENC_FLAVOR_ENV    2
// ENC5 = depth (0..100%), ENC6 = rate (0.01..10 Hz), ENC7 = shape (sine / tri /
// rise / fall / square / random), ENC8 = sync (Hz / beat / trig).  A still
// waveform, not a running one: the knobs change its shape
#define ENC_FLAVOR_LFO    3
#define ENC_FLAVOR_COUNT  4

// the edit track's own set: DRUM / MONO / POLY keep separate flavors, and so do
// the two CC page groups (default CC1..16 and the M3 page CC21..36), so the same
// F bank can be BARS on a drum track and ENVELOPE on a poly one, and F2 on the
// M3 page keeps its own drawing instead of inheriting the default F2's
uint8_t encFlavorOf(uint8_t bank);                 // 0..3, bank 0..3 = F1..F4
const char* encFlavorName(uint8_t flavor);         // DIALS / BARS / ENVELOPE / LFO
// the same four, short enough for a legend slot - the F1..F4 buttons print it:
// DIAL / LEVEL / ENV / LFO
const char* encFlavorShort(uint8_t flavor);
void encFlavorStep(uint8_t bank, int16_t counts);  // one state per turn, no wrap

// Is an F pad HELD in ENCMODE4 (0..3), 0xFF when nothing is held - what opens
// the FLAVOR menu.  The row previews that bank's numbers while it is up, so the
// change is visible under the finger
void encFlavorHold(bool on, uint8_t bank);
uint8_t encFlavorHeld();

// The flavors are persisted in their own EEPROM block (magic + 24 flavors at
// two bits each (6 bytes) + checksum = 8 bytes, 2184..2191, after the CC block
// and before the device settings; a 0xD0 record from before the M3 pages had
// their own flavors is migrated on load).
// encFlavorSave() runs when the F pad is released or with ENCMODE4 + REC - not
// on every detent, so a knob turn never waits on NVS - and encFlavorLoad() runs
// at boot next to encCcLoad().  encFlavorFlush() is the loop-time safety net
// for an edit whose release the pad handler never reported
void encFlavorSave();
void encFlavorLoad();
void encFlavorFlush();

// CC number knob ei sends when `bank` (0..3) is the armed one - what the
// FLAVOR preview prints while another bank's pad is held
uint8_t encCcNumIn(uint8_t ei, uint8_t bank);
// value of one CC on the current encoder channel (the preview's values)
uint8_t encCcAt(uint8_t cc);

// incoming CC feedback from the DAW: syncs the ENCMODE knob positions
// (channel 1..16, CC 1..36); store only, never re-sent
void encCcIncoming(uint8_t ch, uint8_t cc, uint8_t val);

// ENCMODE4 + REC: persist the 576 knob values (36 CCs x 16 channels) +
// selected channel to EEPROM; encCcLoad() restores them at boot (before
// the first draw).  Save only - nothing is ever pushed to the DAW
void encCcSave();
void encCcLoad();

// Open / flush the settings store that both EEPROM blocks share (NVS on the
// SC01, where get()/put() are inert until begin() and lost until commit();
// no-ops on the Teensy, which writes on put()).  cfgStoreBegin() runs once in
// setup before the two loaders, cfgStoreCommit() at the end of each save.
void cfgStoreBegin();
void cfgStoreCommit();

// SEQMODE step-edit radio (variants 1/2/4): is the edit on, which target
// is selected (0=STEPS, 1=TIE, 2=GLIDE, 3=ACCENT, 4=PROB; POLY adds
// 5=FX on F1 and 6=TYPE on F2, 8=RATCHET on F2 for DRUM), and whether an
// attribute target is engaged
// for the current track (MONO = 1..4, POLY = 3/4/5/6/7, DRUM = ACCENT/PROB
// /RATCHET only).  A second click on the armed target leaves the radio ON,
// on STEPS, on every track type (pads are steps again); M1 itself only ever
// lands on STEPS - no click turns the edit off (the MONO off state left the
// pads inert, and the same key was the only way back).
// The probability % itself is per track (ENC8 -> seqProbAdjust /
// seqProbPct in Keyboard.h)
bool    stepEditIsOn();
uint8_t stepEditSel();
bool    stepEditActive();
void    stepEditVoiceLand();   // a drum-voice pick lands back on STEPS (radio
                               // on, target reset) - called by drumPartSet
uint8_t stepFxSel();    // selected FX type for the FX target (StepFxType,
                        // 0..6 - which FX the pads/ENC7 edit)
const char* stepFxSelName();  // its display name (sus2 ... color)
// TYPE arm of the F2 target: which value a pad tap stamps onto the step
// (0..2 = STEP/STRUM/HAND; tap again clears back to inherit-the-track).
// ENC7 cycles it while target 6 is engaged, like ENC7 picks the FX type
void    stepTypeArmAdjust(int16_t counts);
uint8_t stepTypeArm();
const char* stepTypeArmName();   // "STEP" / "STRUM" / "HAND"
// RATCHET arm of the DRUM F2 target (target 8): which count a pad tap
// stamps onto the step's SELECTED PART (2..4 repeats inside that one step;
// each voice keeps its own count, tapping a part that already carries the
// count clears it).  ENC6 moves it while target 8 is engaged, 4 counts = 1
// step, clamped, no wrap
void    stepRatArmAdjust(int16_t counts);
uint8_t stepRatArmSel();

// ACCENT velocity of the edit track in SEQMODE (variants 1 and 2): ENC7 owns
// it for every track type, as long as nothing else claims that slot - the
// POLY step-edit FX / TYPE / EMB targets and the M2 pages binding ENC7.
// SEQMODE4 has no gate/velocity knobs: its ENC6 is the NUDGE instead
// (seqNudgeEncCtx below).
bool    seqAccentEncCtx();

// SEQMODE4 ENC6 = NUDGE: the CDJ-style tempo bend
// (SeqClock seqBendAdjust).  The variant's row carries no gate/velocity, so
// the slot the default velocity holds on variants 1/2 is free; the POLY EMB
// arm and the DRUM ratchet arm still own it while engaged
bool    seqNudgeEncCtx();

// SEQMODE M2 (variants 1/2/4) on a MONO+ARP edit track: a click toggles
// the ARP encoder page - ENC2 = span, ENC3 = skip rests, ENC4 = mode,
// ENC7 = insert mode; ENC1/5/6/8 keep their knobs.  The page only reads
// active while the panel is on SEQMODE and the track still wants an arp;
// a channel switch, a TYPE change or leaving SEQMODE dismisses it
void arpPageToggle();
void arpPageDismiss();
bool arpPageActive();

// ...and F1-F4 on that page arm one encoder SUB-PAGE each: F1 = order &
// shape, F2 = motion, F3 = generative, F4 = engine options.  A sub-page
// owns the whole 8-knob row - a slot is either one of the page's own
// parameters or an inherited plain-ARP binding (OCT/SPAN/SKIP/MODE/GATE/
// VEL/INST/PROB), so nothing becomes unreachable while it is armed.  The
// armed page is UI state only: it dies with the page (toggle/dismiss clear
// it), so a reopen always starts on the plain ARP row
uint8_t arpOptionSel();                  // 0..3, 0xFF = plain row
void    arpOptionSet(uint8_t sel);       // 0xFF = back to the plain row
const char *arpOptionName(uint8_t sel);  // header: "ARP" / "ARP ORD" ...
// The sub-page slot table: ARP_P_* for a knob that page owns, -1 for one
// that keeps its plain ARP binding.  Shared by the encoder dispatch, the
// label row and the value column (see Events.cpp)
int8_t arpSlotAt(uint8_t page, uint8_t enc);

// SEQMODE M2 (variants 1/2/4) on a POLY STRUM/HAND edit track: a click
// toggles the strum ADDS row - F1 = sus4, F2 = add6, F3 = add9 (each a
// toggle), F4 clears.  Same composite rule as the arp page: the row only
// reads active while the panel is on SEQMODE and the track still strums
void strumFRowToggle();
void strumFRowDismiss();
bool strumFRowActive();

// SEQMODE M2 (variants 1/2/4) on a MONO+BASS edit track: a click toggles
// the BASS encoder page - ENC2 = fill %, ENC3 = accent %, ENC4 = glide %,
// ENC7 = tie %; the F row = radio switches for the four option sub-pages
// (F1 OPTS = TONES/RNG/LOW/ALGO on ENC1-4, F2 = STEP OCT + MAP, F3 =
// BORROW, F4 = MOD PROB - tap a step first, the armed page dials it;
// M3 tap = generate / M3 hold = undo, PREV held = ENC1 rotates the
// pattern).  Composite active check like the arp page: a mid-hold
// channel / TYPE / mode switch drops the page by itself
void genPageToggle();
void genPageDismiss();
bool genPageActive();
// armed F radio of that page (0 = F1 opts, 1 = F2 oct, 2 = F3 brw,
// 3 = F4 prob, 0xFF = none); dies with the page, so Display/Modes only
// need this one accessor
uint8_t genOptionSel();
// step armed as the F2/F3/F4 dial target (tap = select), or -1 when
// nothing valid is picked - dies with the page
int8_t genStepSelStep();

// SEQMODE non-DRUM: the step currently held for the per-step TRANS overlay
// (ENC1), or -1 when none / the panel left SEQMODE.  EV_HOLD arms it,
// EV_RELEASED clears it (the composite check drops a stale hold)
int8_t seqTrStepSelGet();

// SEQMODE M2 (variants 1/2/4) on a MONO+LEAD edit track: a click toggles
// the LEAD encoder page - ENC2 = contour (ARCH/DESC/WALK), ENC3 = LOW,
// ENC4 = RANGE, ENC7 = density %; ENC1/5/6/8 keep OCT/GATE/VEL/PROB.
// M3 tap = generate the melody / M3 hold = undo, mirroring BASS.
// Composite active check like the arp page: a mid-hold channel / TYPE /
// mode switch drops the page by itself
void leadPageToggle();
void leadPageDismiss();
bool leadPageActive();

// SEQMODE M2 (variants 1/2/4) on a POLY+HARM edit track: a click toggles
// the HARM encoder page - ENC1 = GENRE, ENC2 = FILL, ENC3 = SRC (bass/
// arp), ENC4 = HOLD.  M3 tap = bake the progression inferred from the
// FOLLOW feeder's bassline / M3 hold = undo, mirroring BASS/LEAD.
// Composite active check like the other pages: a mid-hold channel / TYPE /
// mode switch drops it by itself
void harmPageToggle();
void harmPageDismiss();
bool harmPageActive();
uint8_t harmSetSelGet();          // 0..3 = armed F set, 0xFF = base row
void harmSetSelSet(uint8_t s);

// SEQMODE M2 (variants 1/2/4) on a POLY+STEP edit track: a click toggles
// the COMP encoder page - ENC1 = HITS (chord stabs per step, Euclid in 8
// slots, 0/1 = one block chord like before).  Same radio rules as HARM:
// opening drops the M1 edit radio, a channel / TYPE / mode switch drops it
void compPageToggle();
void compPageDismiss();
bool compPageActive();

// SEQMODE M2 (variants 1/2/4) on a POLY+SKANK edit track: a click toggles
// the SKANK encoder page - ENC1 = TES, ENC2 = MOT, ENC3 = SHP, ENC4 = THN,
// ENC5 = EXT, ENC6 = SUB (the derivation knobs of Skank.h), ENC7 = LEN,
// ENC8 = SPEED.  M1's radio and the other pages stay mutually exclusive
// with it; a channel / TRACK / TYPE / mode switch drops it like the rest
void skankPageToggle();
void skankPageDismiss();
bool skankPageActive();

// SEQMODE M2 (variants 1/2/4) on a POLY+DRIFT edit track: a click toggles
// the DRIFT encoder page - F1 BASE (GENRE / FILL / HOW / ANCHOR), F2 VOICE
// (SHAPE / SIZE / VOICE / INV), F3 FIT (SPAN / READ / RHYTHM), F4 = APPLY
// (re-harmonise the steps already in use, keeping the track's rhythm).  M3 tap
// derives the progression from the FOLLOW feeder's stored chords and writes
// it into this track's steps, M3 hold undoes.  Same radio rules as HARM:
// opening it drops the M1 edit radio, a channel / TYPE / mode switch drops it
void driftPageToggle();
void driftPageDismiss();
bool driftPageActive();
uint8_t driftSetSelGet();          // 0 BASE, 1 VOICE, 2 FIT
void driftSetSelSet(uint8_t s);

// SEQMODE M2 (variants 1/2/4) on a DRUM edit track: a click toggles the DRUM
// pattern page (indigo pad).  The row is eight knobs - GENRE, VAR, FILL %,
// MOT %, then the KICK/SNARE/HAT/PERC line selectors - and the F row picks a
// knob SET that zooms the same four encoders (GROOVE / VARY / FILL% / MOT%);
// clicking the armed set again returns to the base row.  On the VARY page
// (F2) row 1 (ENC1..4) sets the per-lane Vary amount (0..3 moves per bar) and
// row 2 (ENC5..8) the per-lane Vary probability (0..100 % per loop).
// Every turn rebuilds
// the pattern live (Drum.cpp), M3 re-rolls and M3 hold undoes
void drumPageToggle();
void drumPageDismiss();
bool drumPageActive();
uint8_t drumSetSelGet();          // 0..3 = armed F set, 0xFF = base row
void drumSetSelSet(uint8_t s);

// A SEQMODE M2 page belongs to the variant it was opened in: on a mode change
// (family OR variant) every page leaves and the radio lands back on STEPS, the
// same exit a channel / TRACK / TYPE switch takes (ADR 0004).  Called from
// modeOnEvent(); SEQMODE4 in particular is the tempo / SAVE row and must not
// inherit the page's knobs and header
void seqPageDismissAll();

// BASS TIE span fill (MONO+BASS, TIE target only): HOLD a step to arm the
// span start, the next tap on another step stamps TIE across the span
// (called on target / mode / channel / track switches so a stale arm can
// never land on a later edit)
void stepChainDisarm();
bool stepChainArmed();
