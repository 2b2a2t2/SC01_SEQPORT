#pragma once

#include <Arduino.h>

// KEYMODE4: genre-driven chord proposals (double-click the KEY button).
//
// The 8 context encoders shape WHAT the machine suggests: MOOD START / MOOD
// END are the brightness bias at the pattern's first and last step (the same
// 0..100, boot 50 knob MOOD always was - the engine ramps between them), and
// the rest (TENS/MOTION/CAD/CPX/PHRASE/SURP, 0..100, boot 50) bias the
// scoring.  GENRE picks the transition/quality/inversion tables of
// genre_data.h; it and MOOD sit on the M1 edit row (ENC5 / ENC6), because the
// genre is a set-up choice and MOOD is what the two ramp ends are made of.
// Holding PREV overlays the encoder row onto Oct/Scale/Root.
//
// The keyboard lays out the whole scored degree set: hue-mapped by key as
// originally designed (C=blue ... B=red), rank 0 (the next chord from the
// highest probability) hottest and brightness stepping down the list, so
// the colors tell how probable each degree is after the last chord;
// borrowed degrees light orange when the TENS knob opens them.  Pressing
// a proposed key auditions the chord through the chord engine and CHAINS
// the progression: the next proposals follow that chord, so the keyboard
// walks a sequence by ear even in AUDITION (nothing written).  Entering
// from KEYMODE2 seeds the walk with the chord played there; the header
// shows it all: "f3 V vi > I IV" (focus, walk, top-4 proposals) and
// "I V vi IV +8" (the written pattern) after M3/F1/undo.  With WRITE on
// the chord also lands on the FOCUSED step (lit red) and the focus
// auto-advances (M2); M1 opens the EDIT menu (and its dim red / bright red
// pad still reads the WRITE latch that now lives on that menu's ENC8).
// M3 applies the generator to every unlocked step, M3 held undoes
// the last write, F1 reseeds.  Nothing persists across a reboot (RAM
// only, by design).

// --- context encoders (main row) ------------------------------------------
void        k4GenreAdjust(int16_t counts);   // clamps at 0..GENRE_COUNT-1
uint8_t     k4Genre();
const char* k4GenreName();                   // full name (header / log)
const char* k4GenreShort();                  // <= 7 chars (OLED value column)

void    k4KnobAdjust(uint8_t idx, int16_t counts);  // 0..6 = MOOD..SURP
uint8_t k4Knob(uint8_t idx);
// MOOD END: the mood the phrase ramps TO across the pattern.  Its partner is
// the MOOD byte itself (knob 0), which the plain row shows as MOOD START and
// the edit row still shows as MOOD - one byte, so the two rows cannot
// disagree, and equal ends (the boot 50/50) are the flat knob the engine had
void    k4MoodEndAdjust(int16_t counts);   // clamps 0..100
uint8_t k4MoodEnd();
const char* k4MoodStartName();   // the ramp start's word (= k4MoodName)
const char* k4MoodEndName();     // the ramp end's word
const char* k4MoodArcName();     // "DARK > LIGHT" while the ends differ,
                                 // one word when both sit in the same band
const char* k4MoodName();        // DARK/COOL/MIXED/WARM/LIGHT (label on 0..100)
const char* k4CadencePair();     // V-I / IV-I / V-vi / ii-V  (the CADENCE band)
const char* k4CadenceName();     // AUTHENTIC / PLAGAL / DECEPTIVE / HALF

// --- embellish menu (NEXT tap: sticky row = EMB / PLACE) -------------------
// EMB shapes WHAT M3 writes: OFF = the plain generator, PASS = the odd
// steps become passing chords (one scale degree below the following main
// chord), PASS+SUB = also swaps main chords through the substitution table
// (I->iii, ii->IV, iii->I, IV->ii, V->bVII, vi->IV, bVII->V) with the SURP
// knob as the chance.  PLACE picks the passing rule: ODD = every odd step
// that qualifies, DIST = only when the bracketing main chords stand at
// least two scale degrees apart (the odd step keeps its main chord else).
void    k4EmbMenuSet(bool on);   // NEXT tap; also opens/closes the overlay
bool    k4EmbMenu();
void    k4EmbModeAdjust(int16_t counts);   // off/pass/p+s, wraps
uint8_t k4EmbMode();                      // 0 off, 1 pass, 2 pass+sub
const char* k4EmbModeName();              // "OFF" / "PASS" / "P+S"
void    k4EmbPlaceAdjust(int16_t counts); // CW = dist, CCW = odd
uint8_t k4EmbPlace();                     // 0 odd, 1 distance
const char* k4EmbPlaceName();             // "ODD" / "DIST"
// OPEN / LAND: the phrase's hard start and end, the two constraints that give
// a take a direction instead of a drift.  OPEN forces the first step's degree
// (ANY / I / V / I-vi); LAND turns the PHRASE landing from a x8 pull into a
// near-veto at every planned bar end, the last one included.  Both SCALE the
// candidates in scorePc - never zero them - so a step whose whole set would be
// blocked still speaks (soft score) rather than falling silent
// Reach, stated so the docs and the row can agree: OPEN bites in Viterbi and
// Markov (both score step 0 through pickPc); LAND bites in Viterbi only -
// Xenakis takes its pitch from the sieve and Operads never asks the chain.
// With no PHRASE template there is no bar-end plan, so HARD still governs the
// LAST step (the armed cadence's goal); LAST, the tonic landing, overwrites
// the final chord afterwards and therefore wins
void    k4OpenAdjust(int16_t counts);     // four states, wrapped
const char* k4OpenName();                 // "ANY" / "I" / "V" / "I-vi"
void    k4LandAdjust(int16_t counts);     // SOFT / HARD, wrapped
const char* k4LandName();                 // "SOFT" / "HARD"

// --- PHRASE (encoder row ENC7: phrase template + cadence goal) -------------
// The chain is causal - one weighted draw per step - so it has no goal.  A
// phrase template gives it one: the phrase-end cadence TYPE is chosen by the
// CADENCE knob in four bands (HALF ii-V under 25, PLAGAL IV-I under 50,
// AUTHENTIC V-I under 75 - the boot default, DECEPTIVE V-vi above; see
// k4CadencePair), the degree it lands on becomes the plan for the
// last bar, and every earlier bar end is walked BACKWARD from it through the
// genre transition table.  The forward pass then scores those landings
// heavily, so the chain serves the goal instead of wandering.  Restatement is
// a BAR-level letter map (AABB / ABAB / ABAC / AABA): a bar whose letter has
// already played replays the first bar that carried it, so AABB repeats a
// cell into bars 3-4 and AABA returns to the opening cell for its last bar;
// FREE is the plain chain.  A planned landing and locked steps always win.
// Clamped at both ends, RAM only - a reboot starts FREE.  The slot was the
// EMB page's ENC3
// until 2026-11-02; ERA took that menu slot in exchange.
void        k4PhraseAdjust(int16_t counts);
uint8_t     k4Phrase();                  // 0 FREE .. 4 AABA
const char* k4PhraseName();              // "FREE" / "AABB" / ... (<= 4 chars)
const char* k4PhrasePlanName();          // "V-I" / "IV-I" / "V-vi" / "ii-V"
const char* k4PhraseDiagName();          // "PLAN" / "CAD" / "GENR"
bool        k4PhrasePlanHit();           // did the phrase end reach the goal?

// --- HARM settings (POLY TYPE=HARM page: ENC1 = GENRE, ENC2 = SRC, ENC3 = HOLD)
void    k4HarmInputAdjust(int16_t counts); // CW = arp, CCW = bass
bool    k4HarmInput();                     // false = bass (A), true = arp (B)
const char* k4HarmInputName();             // "BASS" / "ARP"
void    k4HarmHoldAdjust(int16_t counts);  // CW = on, CCW = off
bool    k4HarmHold();                      // force hold on repeated bass
const char* k4HarmHoldName();              // "OFF" / "ON"

// --- SKANK substitution source (POLY TYPE=SKANK page: ENC6 = SUB) ----------
// Sample the current genre's transition row from the degree nearest the
// sounding bass (a passing chord out of the same 18-genre grammar the
// HARM page and KEYMODE4 use) and return the sampled degree's root pitch
// class + diatonic triad quality.  false = nothing coherent to offer,
// the caller keeps the voicing it had.
bool    k4BorrowSample(uint8_t bassPc, uint8_t *outPc, uint8_t *outQ);

// --- embellishment encoders (PREV hold: EN5-8) -------------------------------
void    k4EmbSubProbAdjust(int16_t counts);  // EN5: substitution probability 0..100
uint8_t k4EmbSubProb();
void    k4EmbInvBiasAdjust(int16_t counts);  // EN6: inversion bias 0..3
uint8_t k4EmbInvBias();
void    k4EmbPassAmtAdjust(int16_t counts);  // EN7: passing chord amount 0..100
uint8_t k4EmbPassAmt();
void    k4EmbColorAmtAdjust(int16_t counts); // EN8: extensions/sus/strum 0..100
uint8_t k4EmbColorAmt();

// --- edit menu (M1 tap: sticky encoder row) --------------------------------
// Eight knobs that shape the generator itself: OCT / SCALE / KEY / FSCALE /
// GENRE / MOOD / TOOL / STEP.  MOOD is the plain row's MOOD START (one
// byte), so an arc set on the row shows here as its opening mood.  M1 used to be the bare WRITE latch; the STEP
// latch now sits on ENC8 of this row (its pad reads dim red in AUDITION,
// bright red in WRITE, cyan in MANUAL, white while the row is open), so the
// menu can also
// carry the four tonal controls and the tool selector.  Opening it closes the
// EMB and TONALITY pages - one menu owns the encoder row at a time.
bool    k4EditMenuToggle();    // M1 tap
void    k4EditMenuSet(bool on); // entry: KEYMODE4 opens on this row
bool    k4EditMenu();
void    k4EditDismiss();

// TOOL (ENC7): which engine M3/F1 write with.  The readouts are the
// algorithms' own names - the SC01 no longer shows short codes.
//   0 Viterbi  - the genre chain this engine has always used
//   1 Xenakis  - pitch classes from a modulo sieve, genre qualities
//   2 Operads - the operad of multi-patterns (arXiv:2104.12432): rules
//                grafted with x o_i y, each beat's voices spelling the chord
//   3 Markov   - an MSM (Markov-switching multifractal) decides density,
//                register and the ending contour; the chain still picks the
//                chords
void        k4ToolAdjust(int16_t counts);   // clamps 0..3, never wraps
uint8_t     k4Tool();
const char* k4ToolName();                   // Viterbi / Xenakis / Operads /
                                            // Markov (the value column)
const char* k4ComposeName();                // M2 base row: COMPOSITION /
                                            // XENAKIS / OPERADS / MARKOV

// --- per-tool composition sets (Xenakis / Operads / Markov) ---------------
// Each alternate engine owns 32 parameters - four banks of eight - plus a
// base row that reads eight of them, so the base row and the banks are the
// same bytes seen twice.  While that tool's M2 page is open, F1..F4 open ITS
// banks instead of the shared TONAL/CHROMA/VOICE/ARC sets; Viterbi (tool 0)
// keeps the shared banks, and any tool without banks falls back to them.
//   Xenakis  SIEVE   REGISTER  HARMONY  FORM (+ four walk slots on its base
//            row: the DSS pitch walk, which no bank shows)
//   Operads PATTERN CELLS     COMPOSE  FORM
//   Markov   CASCADE REGISTER  HARMONY  FORM (+ one slot its base row reads
//            and no bank shows: GENRE)
// Mirrored slots (GENRE / MOOD / TENS / MOTION / CPX / ERA / SURP / KEY /
// SCALE / FSCALE) forward the turn - nothing is stored twice.
// Xenakis and Markov carry 36: four 32-byte banks plus the walk slots / GENRE
// their base rows read (ORDER / STRIDE / FENCE / DIST, GENRE).  Operads keeps
// 32 - its base row reads nothing but the banks.
#define K4_SET_SLOTS 36
bool        k4ToolBanks(uint8_t tool);   // 1..3 own four sets, 0 = shared
uint8_t     k4Set(uint8_t tool, uint8_t sl);
uint8_t     k4SetMirror(uint8_t tool, uint8_t sl);   // 0 stored, else mirror
void        k4SetAdjust(uint8_t tool, uint8_t sl, int16_t counts);
const char* k4SetName(uint8_t tool, uint8_t sl);     // long (header)
const char* k4SetLabel(uint8_t tool, uint8_t sl);    // short (value column)
// the rest DIRECTION every alternate engine now has: FORM's REST is where the
// phrase opens, a second slot is where it closes, and the gate between them is
// k4Ramp (the MOOD pair's line).  Both slots announce the pair, so a ramped
// silence reads as one arc: "Rest 0 > 40"
bool        k4IsRestSlot(uint8_t tool, uint8_t slot);  // half of the pair?
const char* k4RestArcName(uint8_t tool);     // "0 > 40", or "0" when flat
uint8_t     k4SetBaseSlot(uint8_t tool, uint8_t i);  // base row slot 0..7
const char* k4SetBankNameAt(uint8_t tool, uint8_t b);
const char* k4SetBankLongAt(uint8_t tool, uint8_t b);
const char* k4SetBankName(uint8_t tool);   // the open bank
const char* k4SetBankLong(uint8_t tool);



// --- M1 edit row ENC8: the STEP latch --------------------------------------
//   MANUAL   - a pad writes its chord silently (no audition)
//   AUDITION - a pad auditions its chord and writes nothing (the boot state)
//   WRITE    - a pad writes its chord and audits it as it lands
// It replaced the two-state WRITE latch, which could not say MANUAL.
uint8_t     k4StepMode();        // 0 MANUAL / 1 AUDITION / 2 WRITE
uint8_t     k4StepModeNext();    // ENC8: 1 -> 2 -> 0 -> 1
const char* k4StepModeName();    // the value column
bool        k4StepAudition();    // true only in AUDITION
bool        k4StepSounds();      // false in MANUAL (silent entry)
bool        k4Write();           // steps may be written (MANUAL / WRITE)
bool k4AutoToggle();       // F4 tap: focus advances after every write
bool k4Auto();
// M2 tap: the COMPOSITION page (sticky).  It opens on the CURRENT TOOL's own
// row (Viterbi = GENRE..SURP, Xenakis/Operads/Markov = their rows) and
// F1..F4 open four eight-knob banks on top of it - the shared tonality banks,
// or Xenakis' own four sets.  Dies with KEYMODE4; a fresh visit opens on the
// M1 edit row instead
bool k4TonalityToggle();
bool k4Tonality();
void k4TonalityDismiss();
// --- TONALITY page banks (M2) -----------------------------------------------
// The page's base row is the current tool's row (ENC_KEY4 = the generator
// row, ENC_KEY4_XEN/_ORP/_MRK for the three alternate engines); it carries
// four banks of eight on top, F1..F4 pick the bank (the pad reads bright
// white on the open bank, a slow dim hue cycle on the rest, and the tool's
// own row when no bank is open).
// Bank 1 TONAL CENTER (key/scale, gravity, modulation plan-target-span,
// fscale, cadence strictness), 2 CHROMATICISM (borrow budget, preparation,
// secondary dominants, modal mixture, diatonic bias, unresolved cost, Surp,
// functional strictness), 3 VOICE LEADING (parallels, bass, leaps, doubling,
// common tones, top voice, Voice-Lead, spread), 4 STRUCTURE (harmonic rate,
// phrase overlap, cadence window, cell reuse, variation operator, antecedent
// relation, motif length, Phrase).  Mirrored slots forward the turn.
uint8_t     k4Tona(uint8_t i);          // slot = bank*8 + encoder
uint8_t     k4TonaMirror(uint8_t i);    // 0 stored, else the forwarded control
const char* k4TonaName(uint8_t i);      // long name (header)
const char* k4TonaLabel(uint8_t i);     // short value (value column)
void        k4TonaAdjust(uint8_t i, int16_t counts);
void        k4TonaBankSet(uint8_t b);   // 0..3 (opens that bank)
void        k4TonaBaseSet(bool on);     // true = the composition row, no bank
bool        k4TonaBase();
uint8_t     k4TonaBank();
const char* k4TonaBankName();           // "TONAL" (header left slot)
const char* k4TonaBankLong();           // "Tonal Center"
const char* k4TonaBankNameAt(uint8_t b);  // "TONAL".."ARC" for the F legend row

bool k4LeadToggle();       // F3: inversions choose minimal bass movement
bool k4Lead();
void k4HoldSet(bool on);   // F4 held: audition only (no write, no advance)
bool k4Hold();

// --- focus and locks --------------------------------------------------------
void    k4FocusSet(uint8_t step);   // step pad press: focus + window follow
void    k4FocusStep(int8_t delta);  // PREV/NEXT: wraps inside the pattern
uint8_t k4Focus();
bool    k4Locked(uint8_t step);
bool    k4LockToggle(uint8_t step); // F2: lock/unlock a step (apply skips it)

// --- step hold (per-step encoder row) ---------------------------------------
// holding a step pad overlays ENC1..ENC4 onto OCT/DEG/INV/VOICE for THAT
// step; release restores the mode row (or the EMB menu if it was open).
// WRITE keeps the old hold behavior on top (the assign gesture)
void   k4StepSelSet(int8_t step);   // EV_HOLD sets it, EV_RELEASED clears (-1)
int8_t k4StepSelGet();
bool   k4StepLabels(uint8_t step, char *deg, size_t dcap,
                    char *inv, size_t icap);   // false = the step is empty

// chord root + quality from its tones (nearest-fit triad search): the
// header announcements use it, and the step-hold row's DEG transform and
// label read it too
uint8_t decodeChord(const uint8_t *nt, uint8_t n, uint8_t *root, uint8_t *q);

// --- gesture (Keyboard.cpp drives the pads) ---------------------------------
int  k4KeyOn(uint8_t kidx);     // press: audition the proposal (or -1)
void k4BucketFor(uint8_t kidx); // release: re-voice from that held key
void k4GestureEnd();            // last key up / mode exit
int  k4KeyCommitted();          // after press: write focus + advance
                                 // 0 = written, 1 = audition only, -1 = blocked
int  k4ApplyAll();              // F1 tap: re-write the current draw (APPLY)              // M3 tap: generate every unlocked step
int  k4Regenerate();            // GENRE/knob turn: re-generate live (burst undo)
int  k4Variation();             // M3 tap: a new draw (or VAR's transform)
int  k4Harm();                  // POLY TYPE=HARM page M3: inverse FOLLOW -
                                // harmonize the FOLLOW feeder's bassline/arp
                                // into chords baked into the HARM track
                                // (Viterbi over source-fit + genre; returns
                                // steps written, -1 refused)
int  k4HarmRebake();            // automatic re-bake after a feeder change:
                                // same inference, no undo snapshot, unchanged
                                // steps left untouched (K4 context untouched)
int  k4HarmStepChord(uint8_t step, uint8_t *notes);  // the chord HARM infers
                                // for ONE step (HARM track step activation with
                                // no held gesture): same Viterbi the bake uses;
                                // returns note count (0 = nothing to record)
uint8_t k4HarmLiveChord(uint8_t note, uint8_t harmCh, uint8_t feedCh,
                        uint8_t *out);  // LIVE follow: one
                                // feeder note that actually PLAYED (post-
                                // probability) -> the chord of its nearest
                                // scale degree in the bake register, voiced
                                // with the F2 settings; playback re-derives
                                // each active HARM step from it while FOLLOW
                                // is on (returns count)
// --- HARM F2 voicing bank (M2 page, F2 armed): fixed choices that shape
// every chord HARM builds - the bake, the auto re-bake, step activation and
// live follow all read them.  RAM-only like SRC/HOLD; 4 counts = 1 step,
// clamped, no wrap
void        k4HarmShapeAdjust(int16_t counts);  // 0 close / 1 open / 2 drop
const char* k4HarmShapeName();                  // "Close"/"Open"/"Drop"
void        k4HarmSizeAdjust(int16_t counts);   // 0 triad / 1 7th / 2 9th
const char* k4HarmSizeName();                   // "Triad"/"7th"/"9th"
void        k4HarmSpreadAdjust(int16_t counts); // 0..3 octaves above the bass
uint8_t     k4HarmSpread();
void        k4HarmInvAdjust(int16_t counts);    // 0 as-shaped / 1..3 = 3rd/
                                                // 5th/7th in the bass /
                                                // 4 = follow the feeder's
                                                // bass note
const char* k4HarmInvName();                    // "Nat"/"1st"/"2nd"/"3rd"/
                                                // "Bass"
int         k4HarmRevoice();                    // live re-voice the stored
                                // steps with the current settings (one undo
                                // slot per tweak burst; returns steps written)
int  k4Undo();                  // M3 hold: restore the last snapshot
void k4Stop();                  // leaving KEYMODE4
void k4Enter();                 // entering: seed from the engine's chord

// --- DRIFT bridge (Drift.cpp): read-only views of the same grammar -------
// The DRIFT engine derives chords from another track's stored progression,
// so it needs the KEYMODE4 framework, the transition score and the voicing
// builder.  These wrappers add no behaviour: they forward to buildFw /
// fwQuality / scorePc / chordBuildVoiced so the grammar is never copied.
// The framework is the current KEY + SCALE rooted at keyRoot(), i.e. the
// same one KEYMODE4 and HARM use.
uint8_t     k4FwDegree(uint8_t pc, bool *inKey);  // nearest degree (0..6)
uint8_t     k4FwPc(uint8_t deg);                  // pitch class of degree
uint8_t     k4FwQualityOf(uint8_t deg);           // diatonic triad quality
uint32_t    k4TransitionScore(uint8_t prevPc, uint8_t pc, uint8_t pos);
                                // genre weight of prevPc -> pc at position
int         k4VoicedChordIn(uint8_t ch, uint8_t rootPc, uint8_t q,
                            uint8_t size, uint8_t inv, uint8_t spread,
                            uint8_t shape, uint8_t *out);
                                // voice rootPc/q in sequence ch's own register
                                // (its KEYMODE octave + 24); size = triad /
                                // 7th / 9th, inv/spread/shape as chordBuildVoiced

// --- proposals (LED hook) ---------------------------------------------------
int8_t k4KeyRank(uint8_t pc);       // 0 = top pick, -1 = not proposed
bool   k4KeyBorrowed(uint8_t pc);   // proposed, but outside the scale

void k4Refresh();   // re-rank: knobs, genre, focus, scale or root changed
void k4Announce();  // header: persistent focus + top-4 proposals as "f3 I V vi IV"
void k4StepChanged();  // a held-step edit: re-anchor, re-rank, re-announce
void k4AnnouncePattern();  // header: written chords "I V vi IV +8"
