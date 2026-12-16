#include "Drum.h"
#include "Keyboard.h"     // stepSnapshotTake / stepDrumWrite, CHORD_MAX
#include "SeqClock.h"     // seqEditChannel, seqTrackOf, seqPatLenOf
#include "Gen.h"          // genSeedOnce
#include "Encoders.h"     // encDrain - accelerated FILL / MOT dials
#include "DrumVary.h"     // seeded chop generator behind the VARY lane mode

// parts written per step (the engine stores up to CHORD_MAX = 8 notes per
// step; stepDrumWrite clamps to its own limit, this keeps the page's buffer
// the same size)
#define DRUM_MAX_PARTS 8

// --- authoring tables -------------------------------------------------------
// THE KIT MAP (what this page's lanes play - the DRUM track's 16 parts are
// notes 36 (C1) .. 51 (D#2), device naming: MIDI 24 = C0):
//   36 C1  bass drum        44 G#1 low tom
//   37 C#1 hand clap        45 A1  mid tom
//   38 D1  closed hat       46 A#1 hi tom
//   39 D#1 open hat         47 B1  (unused)
//   40 E1  snare            48 C2  cow bell
//   41 F1  low conga        49 C#2 claves
//   42 F#1 mid conga        50 D2  maracas
//   43 G1  hi conga         51 D#2 cymbal
//
// Voice map per lane, indexed by the step char's letter (a=0 ... h=7).
// Only the letters a lane's lines actually use are hit; the slots exist so
// a line can reach a doubling voice (clap under a snare, claves as a click,
// open hat in place of a crash, a cowbell in the perc lane, ...).
// [0] = CUSTOM (this kit, the default), [1] = General MIDI percussion.
static const uint8_t kLaneVoice[2][DRUM_LANES][DRUM_VOICES] = {
  { // --- CUSTOM ---------------------------------------------------------
    { 36, 36, 36, 36, 36, 36, 36, 36 }, // KICK : a..h = 36 bass drum
    { 40, 37, 49, 40, 40, 40, 40, 40 }, // SNARE: a = 40 snare   b = 37 hand clap
                                        //        c = 49 claves  d = 40 snare (ghost)
                                        //        e..h = 40 snare
    { 38, 39, 50, 51, 38, 38, 38, 38 }, // HAT  : a = 38 closed  b = 39 open
                                        //        c = 50 maracas d = 51 cymbal
                                        //        e..h = 38 closed
    { 43, 42, 39, 41, 46, 45, 48, 38 }, // PERC : a = 43 hi conga  b = 42 mid conga
                                        //        c = 39 open hat  d = 41 low conga
                                        //        e = 46 hi tom    f = 45 mid tom
                                        //        g = 48 cow bell  h = 38 closed hat
                                        // 'h' is the short dry hat - the hi-hat
                                        // FOOT chick (JAZZ, beats 2 and 4).  It had
                                        // to be added: the perc lane mapped no
                                        // closed hat before, so the foot was read on
                                        // the open hat ('c') and rang over the bar.
                                        // The bar-start accent stays the OPEN hat:
                                        // the D#2 cymbal reads as a crash and rings
  },
  { // --- General MIDI percussion -----------------------------------------
    { 36, 36, 36, 36, 36, 36, 36, 36 }, // KICK : a..h = 36 bass drum
    { 38, 39, 37, 40, 38, 38, 38, 38 }, // SNARE: a = 38 snare  b = 39 hand clap
                                        //        c = 37 side stick d = 40 e.snare
                                        //        e..h = 38 snare
    { 42, 46, 44, 51, 42, 42, 42, 42 }, // HAT  : a = 42 closed b = 46 open
                                        //        c = 44 pedal  d = 51 ride
                                        //        e..h = 42 closed
    { 45, 47, 46, 48, 50, 49, 51, 42 }, // PERC : a = 45 low tom  b = 47 low-mid tom
                                        //        c = 46 open hat d = 48 hi-mid tom
                                        //        e = 50 high tom f = 49 crash
                                        //        g = 51 ride      h = 42 closed hat
  }
};

// bar-end VAR fill voices per map: snare + the tom run (high -> low)
static const uint8_t kFillSnare[2] = { 40, 38 };
static const uint8_t kFillTomHi[2] = { 46, 50 };
static const uint8_t kFillTomLo[2] = { 44, 45 };

#include "DrumTables.h"

// --- per-track parameters ---------------------------------------------------
static uint8_t dGenre[16]  = { 0 };                    // HOUSE
static uint8_t dVar[16]    = { 0 };                    // straight
static uint8_t dLine[16][DRUM_LANES] = {
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }
};
static uint8_t dVary[16][DRUM_LANES] = {               // VARY moves per bar
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }
};
// VARY probability: 8 levels (0..7), shown as a percent (0..100)
static const uint8_t kProbPct[8] = { 0, 15, 30, 45, 60, 75, 90, 100 };
static uint8_t dVaryProb[16][DRUM_LANES] = {           // chance per loop pass (index 0..7)
  { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 },
  { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 },
  { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 },
  { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 }, { 7, 7, 7, 7 }
};
// VARY 1st-half switch: 0 = steps 0..7 of every bar are locked (default),
// 1 = moves may change steps 0..7 too (M2 F1 page row 2 ENC5..8)
static uint8_t dVaryHalf[16][DRUM_LANES] = {
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }
};
static uint16_t dVaryAlt[16][DRUM_LANES];              // current chop of the lane (RAM only)
// Manual edit overlay (RAM only, like the patterns): user edits that a bake
// must keep.  One bit per drum voice (note 36..51) per step: force a note on
// or off, force an accent on or off (probability gates and ratchets stay in
// the step table itself; Keyboard.cpp keeps them across the bake).
static uint16_t dManNoteOn[16][DRUM_PHRASE];
static uint16_t dManNoteOff[16][DRUM_PHRASE];
static uint16_t dManAccOn[16][DRUM_PHRASE];
static uint16_t dManAccOff[16][DRUM_PHRASE];
// "Snare 2" knob: chance (0..100 %) to drop the second snare hit of a close
// pair (1 or 2 steps apart) at bake time.  Default 100 %: no close doubles
static uint8_t dSnare2[16] = {
  DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT,
  DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT,
  DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT,
  DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT, DRUM_SNARE2_DEFAULT
};
static uint8_t dFill[16][DRUM_LANES] = {               // ghost density
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }
};
static uint8_t dMot[16][DRUM_LANES] = {                // accent chance
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }
};
static uint8_t dMap[16]   = { 0 };                     // DRUM_MAP_CUSTOM
static uint8_t dFillM[16] = { 60, 60, 60, 60, 60, 60, 60, 60,
                              60, 60, 60, 60, 60, 60, 60, 60 };
static uint8_t dMotM[16]  = { 20, 20, 20, 20, 20, 20, 20, 20,
                              20, 20, 20, 20, 20, 20, 20, 20 };

// encoder residuals (4 counts = 1 detent)
static int16_t rGenre, rVar, rFill, rMot;
static int16_t rLine[DRUM_LANES], rVary[DRUM_LANES], rVProb[DRUM_LANES];
static int16_t rVH[DRUM_LANES];
static int16_t rS2;
static int16_t rLF[DRUM_LANES], rLM[DRUM_LANES];
static unsigned long lastBake = 0;
#define DRUM_BAKE_GAP 600                    // ms: one undo per knob burst

static uint8_t drumIdx() {
  uint8_t ch = seqEditChannel() - 1;
  return ch < 16 ? ch : 0;
}

// list knobs (genre / variation / line): one value per detent, residual
// kept.  encStep carries the panel's wider detent, so a nudge on the
// detentless knobs no longer sweeps the whole list
static int16_t det(int16_t *res, int16_t counts) {
  return encStep(counts, res);
}

// M2 F2 (Vary page) dials: twice the stepped width, so a slight touch moves
// one value only: 24 counts on the SC01 detentless knobs (4 values a turn,
// 8 on the quadrature ones = 2 detents a value).  Amount 0..3 takes 3/4 of a
// turn and the 8 probability levels two turns; at the list rate both jumped
// too fast on the F2 page.
static int16_t detSlow(int16_t *res, int16_t counts) {
#ifdef use_SC01Plus
  return encStepN(counts, res, 24);
#else
  return encStepN(counts, res, 8);
#endif
}

void drumGenreAdjust(int16_t counts) {
  int16_t s = det(&rGenre, counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dGenre[ch] + s;
  if (v < 0) v = 0;
  if (v >= DRUM_GENRES) v = DRUM_GENRES - 1;
  dGenre[ch] = (uint8_t)v;
}

void drumVarAdjust(int16_t counts) {
  int16_t s = det(&rVar, counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dVar[ch] + s;
  if (v < 0) v = 0;
  if (v > DRUM_VAR_8) v = DRUM_VAR_8;
  dVar[ch] = (uint8_t)v;
}

// the master knobs drive all four lanes (so the per-lane F sets start from
// the same place) and keep their own value for the display
void drumFillAdjust(int16_t counts) {
  int16_t s = encDrain(counts, &rFill);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dFillM[ch] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dFillM[ch] = (uint8_t)v;
  for (uint8_t l = 0; l < DRUM_LANES; l++) dFill[ch][l] = (uint8_t)v;
}

void drumLaneFillAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = encDrain(counts, &rLF[lane]);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dFill[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dFill[ch][lane] = (uint8_t)v;
}

void drumMotAdjust(int16_t counts) {
  int16_t s = encDrain(counts, &rMot);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dMotM[ch] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dMotM[ch] = (uint8_t)v;
  for (uint8_t l = 0; l < DRUM_LANES; l++) dMot[ch][l] = (uint8_t)v;
}

void drumLaneMotAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = encDrain(counts, &rLM[lane]);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dMot[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dMot[ch][lane] = (uint8_t)v;
}

void drumLineAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = det(&rLine[lane], counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dLine[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > DRUM_LINE_OFF) v = DRUM_LINE_OFF;
  dLine[ch][lane] = (uint8_t)v;
}

// VARY move count of one lane: 0 = pass-through (line A unchanged), 1..3 =
// integer moves per bar on the non-anchor steps (DrumVary.h)
void drumLineVaryAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = detSlow(&rVary[lane], counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dVary[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > DRUM_VARY_MAX) v = DRUM_VARY_MAX;
  dVary[ch][lane] = (uint8_t)v;
}

// VARY probability of one lane: the chance that the lane rolls a new chop
// when its pattern wraps (0 = never, 100 % = every loop).  Eight steps:
// 0, 15, 30, 45, 60, 75, 90, 100 %.
void drumLineVaryProbAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = detSlow(&rVProb[lane], counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dVaryProb[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > 7) v = 7;
  dVaryProb[ch][lane] = (uint8_t)v;
}

// VARY 1st-half switch of one lane: OFF locks steps 0..7 of every bar, ON
// lets the moves change steps 0..7 too (two-state, clamped 0..1, no wrap)
void drumLineVaryHalfAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = detSlow(&rVH[lane], counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dVaryHalf[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  dVaryHalf[ch][lane] = (uint8_t)v;
}

// "Snare 2" knob: 0..100 % chance to drop the second snare hit of a close
// pair (1 or 2 steps apart) at bake time (see drumSnareThin in DrumVary.h)
void drumSnare2Adjust(int16_t counts) {
  int16_t s = encDrain(counts, &rS2);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dSnare2[ch] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dSnare2[ch] = (uint8_t)v;
}

uint8_t drumGenre()        { return dGenre[drumIdx()]; }
uint8_t drumVar()          { return dVar[drumIdx()]; }
uint8_t drumFill()         { return dFillM[drumIdx()]; }
uint8_t drumLaneFill(uint8_t l) { return l < DRUM_LANES ? dFill[drumIdx()][l] : 0; }
uint8_t drumMot()          { return dMotM[drumIdx()]; }
uint8_t drumLaneMot(uint8_t l) { return l < DRUM_LANES ? dMot[drumIdx()][l] : 0; }
uint8_t drumLine(uint8_t l)    { return l < DRUM_LANES ? dLine[drumIdx()][l] : 0; }
uint8_t drumLineVary(uint8_t l) { return l < DRUM_LANES ? dVary[drumIdx()][l] : 0; }
uint8_t drumLineVaryProb(uint8_t l) {
  return l < DRUM_LANES ? kProbPct[dVaryProb[drumIdx()][l] & 7] : 0;
}
uint8_t drumLineVaryHalf(uint8_t l) {
  return l < DRUM_LANES ? (dVaryHalf[drumIdx()][l] ? 1 : 0) : 0;
}
uint8_t drumSnare2()       { return dSnare2[drumIdx()]; }

// Manual edit overlay (Keyboard.cpp calls these on user edits).  The bake
// merges the overlay on top of the style result, so a VARY re-chop or a
// style / lane change never erases a manual step or accent.
static bool drumManBit(uint8_t ch, uint8_t step, uint8_t note, uint16_t *bit) {
  if (ch >= 16 || step >= DRUM_PHRASE || note < 36 || note > 51) return false;
  *bit = (uint16_t)(1u << (note - 36));
  return true;
}

void drumManualNote(uint8_t ch, uint8_t step, uint8_t note, bool on) {
  uint16_t bit;
  if (!drumManBit(ch, step, note, &bit)) return;
  if (on) {
    dManNoteOff[ch][step] &= (uint16_t)~bit;
    dManNoteOn[ch][step] |= bit;
  } else if (dManNoteOn[ch][step] & bit) {
    // removing a note the user added clears the manual add (the style base
    // shows through again)
    dManNoteOn[ch][step] &= (uint16_t)~bit;
  } else {
    dManNoteOff[ch][step] |= bit;      // remove a style hit for good
  }
}

void drumManualAccent(uint8_t ch, uint8_t step, uint8_t note, bool on) {
  uint16_t bit;
  if (!drumManBit(ch, step, note, &bit)) return;
  if (on) {
    dManAccOff[ch][step] &= (uint16_t)~bit;
    dManAccOn[ch][step] |= bit;
  } else {
    dManAccOn[ch][step] &= (uint16_t)~bit;
    dManAccOff[ch][step] |= bit;
  }
}


// two-state, NO wrap: CW = GM, CCW = CUSTOM; true when the flag moved
bool drumMapSetDir(int16_t dir) {
  uint8_t ch = drumIdx();
  uint8_t want = (dir > 0) ? DRUM_MAP_GM : DRUM_MAP_CUSTOM;
  if (dMap[ch] == want) return false;
  dMap[ch] = want;
  return true;
}
uint8_t drumMap() { return dMap[drumIdx()]; }
const char* drumMapName(uint8_t v) {
  return (v == DRUM_MAP_GM) ? "GM" : "CUSTOM";
}

const char* drumGenreName(uint8_t v) {
  return v < DRUM_GENRES ? kGenreName[v] : kGenreName[0];
}

const char* drumVarName(uint8_t v) {
  static const char *const n[3] = { "off", "fill4", "fill8" };
  return v <= DRUM_VAR_8 ? n[v] : n[0];
}

const char* drumLineName(uint8_t v) {
  static const char *const n[4] = { "A", "B", "VARY", "OFF" };
  return v <= DRUM_LINE_OFF ? n[v] : n[0];
}

// --- persistence ------------------------------------------------------------
void drumGenreSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dGenre[ch] = (v < DRUM_GENRES) ? v : 0;
}
void drumVarSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dVar[ch] = (v <= DRUM_VAR_8) ? v : 0;
}
void drumFillSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dFillM[ch] = (v <= 100) ? v : 60;
}
void drumLaneFillSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dFill[ch][lane] = (v <= 100) ? v : 60;
}
void drumMotSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dMotM[ch] = (v <= 100) ? v : 20;
}
void drumLaneMotSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dMot[ch][lane] = (v <= 100) ? v : 20;
}
void drumLineSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dLine[ch][lane] = (v <= DRUM_LINE_OFF) ? v : 0;
}
void drumLineVarySet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dVary[ch][lane] = (v <= DRUM_VARY_MAX) ? v : 0;
}
void drumLineVaryProbIdxSet(uint8_t ch, uint8_t lane, uint8_t idx) {
  if (ch < 16 && lane < DRUM_LANES) dVaryProb[ch][lane] = (idx <= 7) ? idx : 7;
}
uint8_t drumLineVaryProbIdxOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? (dVaryProb[ch][l] & 7) : 7;
}
void drumLineVaryHalfSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dVaryHalf[ch][lane] = v ? 1 : 0;
}
void drumSnare2Set(uint8_t ch, uint8_t v) {
  if (ch < 16) dSnare2[ch] = (v <= 100) ? v : DRUM_SNARE2_DEFAULT;
}
uint8_t drumSnare2Of(uint8_t ch) { return ch < 16 ? dSnare2[ch] : 0; }
uint8_t drumLineVaryHalfOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? (dVaryHalf[ch][l] ? 1 : 0) : 0;
}
void drumMapSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dMap[ch] = (v <= DRUM_MAP_GM) ? v : DRUM_MAP_CUSTOM;
}
uint8_t drumMapOf(uint8_t ch) { return ch < 16 ? dMap[ch] : 0; }
uint8_t drumGenreOf(uint8_t ch)      { return ch < 16 ? dGenre[ch] : 0; }
uint8_t drumVarOf(uint8_t ch)        { return ch < 16 ? dVar[ch] : 0; }
uint8_t drumFillOf(uint8_t ch)       { return ch < 16 ? dFillM[ch] : 0; }
uint8_t drumLaneFillOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dFill[ch][l] : 0;
}
uint8_t drumMotOf(uint8_t ch)        { return ch < 16 ? dMotM[ch] : 0; }
uint8_t drumLaneMotOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dMot[ch][l] : 0;
}
uint8_t drumLineOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dLine[ch][l] : 0;
}
uint8_t drumLineVaryOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dVary[ch][l] : 0;
}

// --- bake -------------------------------------------------------------------
static bool drumAdd(uint8_t *notes, uint8_t *n, uint8_t voice) {
  for (uint8_t i = 0; i < *n; i++)
    if (notes[i] == voice) return false;        // already in this step
  if (*n >= DRUM_MAX_PARTS) return false;
  notes[(*n)++] = voice;
  return true;
}

// Bake one DRUM track from its saved page settings (track index ch).  No undo
// snapshot here: drumProduce() takes it for the page's knob bursts, the
// per-loop VARY refresh (drumVaryPoll) must not.
static int drumBake(uint8_t ch) {
  if (ch >= 16 || seqTrackOf(ch) != SEQ_TRACK_DRUM) return -1;
  uint16_t n = seqPatLenOf(ch);
  if (n == 0) return -1;
  if (n > 64) n = 64;
  genSeedOnce();

  // The bake leaves the pattern length alone: a DRUM track boots at 16 steps
  // and the preset loops its first bar.  The whole four-bar phrase is still
  // rolled and stamped below - the steps past the length are not played, so
  // raising LEN (SEQMODE3 ENC2, or D# twice) uncovers bars 2-4 of a dynamic
  // style with no second bake, and a one-bar style repeats there.

  uint8_t genre = dGenre[ch] < DRUM_GENRES ? dGenre[ch] : 0;
  uint8_t var   = dVar[ch] <= DRUM_VAR_8 ? dVar[ch] : 0;
  uint8_t map   = (dMap[ch] <= DRUM_MAP_GM) ? dMap[ch] : 0;
  uint8_t fill[DRUM_LANES], mot[DRUM_LANES], line[DRUM_LANES], len[DRUM_LANES];
  const char *lp[DRUM_LANES];               // the line each lane plays
  // VARY lines are built here: one seeded chop of line A per lane (0 = the
  // authored line A unchanged, the pass-through).  Static: 4 x 65 bytes stay
  // off the loop stack.
  static char varyBuf[DRUM_LANES][DRUM_PHRASE + 1];
  for (uint8_t l = 0; l < DRUM_LANES; l++) {
    fill[l] = dFill[ch][l];
    mot[l]  = dMot[ch][l];
    line[l] = dLine[ch][l] <= DRUM_LINE_OFF ? dLine[ch][l] : 0;
    // length guard: a short authored line must not be read past its NUL.
    // An OFF lane has no line at all - DRUM_LINE_OFF is one past the
    // A / B / VARY trio - so it must never be dereferenced: on the LAST
    // genre that slot reads past kGenre into whatever the linker put next
    // (kTriad, whose bytes make a bogus pointer) and the strlen() faults,
    // rebooting the device.  It is also why lanes 0..2 got a neighbour's
    // line length instead of their own.  lp[] is always a valid string.
    lp[l] = "";
    len[l] = 0;
    if (line[l] == DRUM_LINE_VARY) {
      uint8_t amt = dVary[ch][l] <= DRUM_VARY_MAX ? dVary[ch][l] : 0;
      // anchors: core kicks and snares always hold; added snare hits keep
      // 3 clear steps (line loops) so VARY can add snares without close
      // doubles, and Snare 2 at 100 % keeps them
      uint8_t vflags = ((l == DRUM_KICK || l == DRUM_SNARE)
                        ? DRUM_VARY_KEEP_CORE : 0) |
                       ((l == DRUM_SNARE) ? DRUM_VARY_SNARE_GAP : 0);
      drumVaryLine(kGenre[genre][l][DRUM_LINE_A],
                   drumVarySeedAlt(drumVarySeed(ch, genre, l), dVaryAlt[ch][l]),
                   amt, dVaryHalf[ch][l] != 0, vflags, varyBuf[l]);
      lp[l] = varyBuf[l];
      len[l] = (uint8_t)strlen(lp[l]);
    } else if (line[l] < DRUM_LINE_OFF) {
      lp[l] = kGenre[genre][l][line[l]];
      len[l] = (uint8_t)strlen(lp[l]);
    }
  }

  // "Snare 2" filter: lower the chance of two close snare hits.  The chosen
  // snare line (authored A / B or VARY) is thinned before the phrase roll; a
  // hit that follows another hit within 2 steps is dropped with the knob's
  // percent chance.  Static: stays off the loop stack.
  static char snare2Buf[DRUM_PHRASE + 1];
  if (dSnare2[ch] > 0 && line[DRUM_SNARE] < DRUM_LINE_OFF &&
      len[DRUM_SNARE] > 0) {
    uint32_t s2 = (uint32_t)random(0x7FFFFFFF) ^
                  drumVarySeed(ch, genre, DRUM_SNARE);
    drumSnareThin(lp[DRUM_SNARE], dSnare2[ch], &s2, snare2Buf);
    lp[DRUM_SNARE] = snare2Buf;
    len[DRUM_SNARE] = (uint8_t)strlen(snare2Buf);
  }

  // bar-end fill zone: the last beat or the last half bar OF THE TRACK -
  // a 64-step phrase fills its fourth bar, a 16-step one its only bar
  uint8_t vStart = (var == DRUM_VAR_8) ? (uint8_t)(n > 8 ? n - 8 : 0)
                 : (var == DRUM_VAR_4) ? (uint8_t)(n > 4 ? n - 4 : 0)
                 : (uint8_t)DRUM_PHRASE;

  // roll the whole phrase ONCE, then stamp it over the track's length - a
  // longer pattern plays the authored four bars instead of re-rolling (and
  // the FILL/MOT rolls stay identical across repeats)
  uint8_t cellNotes[DRUM_PHRASE][DRUM_MAX_PARTS];
  uint8_t cellCnt[DRUM_PHRASE];
  uint16_t cellAcc[DRUM_PHRASE];

  for (uint8_t cell = 0; cell < DRUM_PHRASE; cell++) {
    uint8_t *notes = cellNotes[cell];
    uint8_t cnt = 0;
    uint16_t acc = 0;

    for (uint8_t l = 0; l < DRUM_LANES; l++) {
      if (line[l] >= DRUM_LINE_OFF) continue;              // lane off
      if (len[l] == 0) continue;
      // a one-bar line repeats inside the four-bar phrase
      size_t idx = (size_t)cell % len[l];
      char c = lp[l][idx];
      if (c == '-' || c == 0) continue;
      bool upper = (c >= 'A' && c <= 'A' + DRUM_VOICES - 1);
      // In BREAKS and FUNK, uppercase snare symbols are deliberate accents,
      // not optional FILL-probability ghost hits. Keep the legacy optional-hit
      // meaning of uppercase symbols for every other genre/lane.
      bool snareAccent = upper && l == DRUM_SNARE &&
                         (genre == 2 || genre == 6);
      bool opt = upper && !snareAccent;
      uint8_t vx = upper ? (uint8_t)(c - 'A') : (uint8_t)(c - 'a');
      if (vx >= DRUM_VOICES) continue;
      if (opt && (uint8_t)random(100) >= fill[l]) continue; // optional hit
      uint8_t voice = kLaneVoice[map][l][vx];
      drumAdd(notes, &cnt, voice);
      // anchor (core) kicks and snares always accent: a lowercase hit of the
      // KICK / SNARE lane; on a VARY line only where line A has a hit at the
      // same step, so VARY-added hits stay unaccented unless MOT rolls them
      bool coreAccent = false;
      if (!upper && (l == DRUM_KICK || l == DRUM_SNARE)) {
        const char *auth = (line[l] == DRUM_LINE_VARY)
                           ? kGenre[genre][l][DRUM_LINE_A]
                           : kGenre[genre][l][line[l]];
        if (auth) {
          size_t al = strlen(auth);
          if (al > 0 && auth[idx % al] != '-') coreAccent = true;
        }
      }
      bool hitAcc = snareAccent || coreAccent;
      if (!hitAcc && (uint8_t)random(100) < mot[l]) hitAcc = true;
      if (hitAcc)
        acc |= (uint16_t)1 << (voice - 36);                 // accent this hit
    }

    // four-to-the-floor: stamp the accent on the beat kick the line played
    // (MOT already had its say above - this is on top of it)
    if (kFourFloor[genre] && (cell & 3) == 0) {
      uint8_t kv = kLaneVoice[map][DRUM_KICK][0];
      for (uint8_t i = 0; i < cnt; i++)
        if (notes[i] == kv) {
          acc |= (uint16_t)1 << (kv - 36);
          break;
        }
    }

    // bar-end fill: a rolled snare/tom run through the zone, but only for
    // the lanes that are actually on (an OFF lane stays silent) and only
    // inside the track's own length - the fill ends the track, not every
    // stored bar of the phrase past it
    if (cell < n && cell >= vStart) {
      if (line[DRUM_SNARE] < DRUM_LINE_OFF &&
          (uint8_t)random(100) < fill[DRUM_SNARE]) {
        uint8_t sn = kFillSnare[map];
        drumAdd(notes, &cnt, sn);
        if ((uint8_t)random(100) < mot[DRUM_SNARE])
          acc |= (uint16_t)1 << (sn - 36);
      }
      if (cell + 2 >= n && cell < n && line[DRUM_PERC] < DRUM_LINE_OFF &&
          (uint8_t)random(100) < fill[DRUM_PERC]) {
        // high tom into low tom (A#1 -> G#1 on the custom kit)
        uint8_t tv = (cell == n - 2) ? kFillTomHi[map] : kFillTomLo[map];
        drumAdd(notes, &cnt, tv);
      }
    }

    cellCnt[cell] = cnt;
    cellAcc[cell] = acc;
  }

  // stamp the whole authored phrase + the manual overlay (manual notes,
  // accents, probability gates and ratchets): the track plays `n` steps,
  // the rest waits in its step table for a longer LEN
  for (uint8_t cell = 0; cell < DRUM_PHRASE; cell++) {
    uint16_t mOn  = dManNoteOn[ch][cell];
    uint16_t mOff = dManNoteOff[ch][cell];
    uint8_t notes[DRUM_MAX_PARTS];
    uint8_t cnt = 0;
    uint16_t have = 0;
    for (uint8_t i = 0; i < cellCnt[cell] && cnt < DRUM_MAX_PARTS; i++) {
      uint8_t note = cellNotes[cell][i];
      if (note < 36 || note > 51) continue;        // the page writes the kit only
      uint16_t bit = (uint16_t)(1u << (note - 36));
      if (mOff & bit) continue;                    // removed by hand
      if (have & bit) continue;
      have |= bit;
      notes[cnt++] = note;
    }
    for (uint8_t vi = 0; vi < 16 && cnt < DRUM_MAX_PARTS; vi++) {
      uint16_t bit = (uint16_t)(1u << vi);
      if (!(mOn & bit) || (have & bit)) continue;
      have |= bit;
      notes[cnt++] = (uint8_t)(36 + vi);
    }
    uint16_t acc = (uint16_t)(((cellAcc[cell] & (uint16_t)~dManAccOff[ch][cell]) |
                               dManAccOn[ch][cell]) & have);
    stepDrumWriteOf(ch, cell, notes, cnt, acc);
  }
  return (int)n;
}

int drumProduce() {
  uint8_t ch = (uint8_t)(seqEditChannel() - 1);
  if (ch >= 16 || seqTrackOf(ch) != SEQ_TRACK_DRUM) return -1;
  // one undo per knob burst (a continuous turn restores the whole gesture)
  if ((unsigned long)(millis() - lastBake) > DRUM_BAKE_GAP) stepSnapshotTake();
  lastBake = millis();
  // a page turn starts the chops again from their first variant
  for (uint8_t l = 0; l < DRUM_LANES; l++) dVaryAlt[ch][l] = 0;
  return drumBake(ch);
}

// Loop poll (QESSEQ16.ino, beside driftPoll): every DRUM track that reaches the
// last step of its pass rolls its VARY probability per lane; a hit moves the
// lane to its next chop and the track is stamped again, so the NEXT pass plays
// the new line.  The locked first half stays (DrumVary.h), and a lane whose roll misses
// keeps its chop.  Re-stamping also rolls that pass's FILL ghosts / MOT accents
// (the same rolls drumProduce makes), so it only happens when a lane moved.
void drumVaryPoll() {
  for (uint8_t c = 0; c < 16; c++) {
    bool end = seqPatPassEndTake(c);         // always take the flag
    if (!end || seqTrackOf(c) != SEQ_TRACK_DRUM) continue;
    bool any = false;
    for (uint8_t l = 0; l < DRUM_LANES; l++) {
      if (dLine[c][l] != DRUM_LINE_VARY) continue;
      uint8_t pct = kProbPct[dVaryProb[c][l] & 7];
      if (pct && (uint8_t)random(100) < pct) {
        dVaryAlt[c][l]++;
        any = true;
      }
    }
    if (any) drumBake(c);
  }
}
