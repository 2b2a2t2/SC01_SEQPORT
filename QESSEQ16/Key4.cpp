#include "Key4.h"
#include "genre_data.h"   // the ONLY translation unit that includes this
#include "Chords.h"       // chord engine build path, scale/root state
#include "Keyboard.h"     // step writes, snapshots, edit sequence access
#include "SeqClock.h"     // pattern length + edit window follow
#include "Gen.h"          // FILL/ALGO gate for the bake's rhythm roll
#include "bjorklund.h"    // Euclidean placement (same as the generators)
#include "Display.h"      // headerShow: the progression announcement
#include "Encoders.h"     // encStep - one genre / phrase per detent
#include "Operads.h"      // the operad of multi-patterns (the OPERADS tool)
#include "XenWalk.h"      // the DSS pitch walk (the XENAKIS tool)
#include "MarkovReg.h"     // the MSM's register window (OCT MIN/MAX, SPAN)
#include <stdio.h>
#include <math.h>          // powf: the MSM renewal hierarchy
#include <string.h>

// the keyboard only offers this many proposals at a time - rank 0 is the
// next chord from the highest probability, the rest of the keyboard is
// dead (the engine proposes, not the scale)
#define K4_PROPOSE 4

// ORDER-2 transitions (prev2 -> prev -> next) from genre_data.h's generated
// genreOrd2 table.  Set -DK4_ORD2=0 to score with the single order-1 matrix
// only, exactly as before the table existed; 1 blends both 50/50.
#ifndef K4_ORD2
#define K4_ORD2 1
#endif

// ---------------------------------------------------------------------------
// state (RAM only - a reboot starts from the defaults below)
// ---------------------------------------------------------------------------
static uint8_t  sGenre = 0;                              // boot = genre 0
static int16_t  sGenreRes = 0;                           // leftover counts
static uint8_t  sKnob[7] = {50, 50, 50, 50, 50, 50, 50}; // MOOD..SURP
// MOOD is the mood at the pattern's FIRST step (the plain row's MOOD START)
// and sMoodEnd the mood at its LAST (MOOD END): the brightness bias ramps
// between them by step index, so a progression can open dark and end light
// (or the reverse).  Both on 50 is the flat knob the engine always had, so a
// pattern generated after the pair existed sounds unchanged until one end
// moves.  The genre left the plain row for the M1 edit row's ENC5 to make the
// room - one byte, two labels, so the edit row's MOOD and the row's MOOD
// START can never disagree.
static uint8_t  sMoodEnd = 50;                           // MOOD END

// --- TONALITY page (M2): four banks of eight ------------------------------
// Each bank is one mental model - tonic centre, chromaticism, voice leading,
// structure - and F1..F4 pick it while the page is up (M2 tap opens/closes).
// Every default below is the NEUTRAL value: the knob sits on its "no change"
// point or on the behaviour the generator already had, so opening the page
// and touching nothing sounds exactly like it did before the banks existed.
// Six slots mirror a control that already lives elsewhere (KEY / SCALE /
// FSCALE / SURP / VOICE-LEAD / PHRASE): they store nothing, the turn is
// forwarded, so the page and the PREV overlay can never disagree.
static uint8_t sTonaBank = 0;                 // 0..3
// the page's base row: the composition row (GENRE..SURP) every time M2 opens,
// the banks only while F1..F4 hold one open.  No bank = the plain row
static bool    sTonaBase = true;
// set while the borrow budget is spent: scorePc refuses every chromatic
// candidate so the re-pick below can only land inside the scale
static bool    sNoBorrow = false;
static uint8_t sTona[32] = {
  /* 1 TONAL CENTER  */ 0, 0, 50, 0, 4, 2, 0, 50,
  /* 2 CHROMATICISM  */ 0, 0, 50, 0, 0, 0, 0, 0,
  /* 3 VOICE LEADING */ 40, 50, 50, 1, 50, 50, 0, 50,
  /* 4 STRUCTURE     */ 0, 0, 0, 0, 0, 0, 2, 0
};
// max usable value per slot (enums count entries - 1, percents 100)
static const uint8_t tonaMax[32] = {
  0, 0, 100, 3, 6, 3, 0, 100,
  100, 100, 100, 100, 100, 100, 0, 100,
  100, 100, 100, 2, 100, 100, 0, 100,
  3, 100, 3, 100, 4, 3, 2, 0
};
// mirror id: 0 stored, 1 KEY, 2 SCALE, 3 FSCALE, 4 SURP, 5 VOICE-LEAD,
// 6 PHRASE (the turn is forwarded, nothing is stored)
static const uint8_t tonaMir[32] = {
  1, 2, 0, 0, 0, 0, 3, 0,
  0, 0, 0, 0, 0, 0, 4, 0,
  0, 0, 0, 0, 0, 0, 5, 0,
  0, 0, 0, 0, 0, 0, 0, 6
};
static const char* const tonaNames[32] = {
  "Key", "Scale", "Tonal Gravity", "Modulation Plan", "Mod Target",
  "Mod Span", "Force To Scale", "Cadence Strict",
  "Borrow Budget", "Preparation", "Secondary Dom", "Modal Mixture",
  "Diatonic Bias", "Unresolved", "Surprise", "Functional Strict",
  "Parallel Strict", "Bass Continuity", "Leap Limit", "Doubling Rule",
  "Common Tone", "Top Voice", "Voice Leading", "Register Spread",
  "Harmonic Rate", "Phrase Overlap", "Cadence Window", "Cell Reuse",
  "Variation Operator", "Antecedent", "Motif Length", "Phrase"
};
static const char* const tonaBankNames[4] = { "TONAL", "CHROMA", "VOICE",
                                              "ARC" };
static const char* const tonaBankLong[4] = { "Tonal Center", "Chromaticism",
                                             "Voice Leading", "Structure" };

// embellishment encoders (PREV hold: EN5-8)
static uint8_t  sEmbSubProb  = 50;  // EN5: substitution probability %
static uint8_t  sEmbInvBias  = 0;   // EN6: inversion preference 0-3
static uint8_t  sEmbPassAmt  = 50;  // EN7: passing chord density %
static uint8_t  sEmbColorAmt = 50;  // EN8: extensions/sus/strum %

static bool     sEmbMenu = false; // NEXT tap: the EMB/PLACE row is open
static uint8_t  sEmbMode = 0;     // 0 = off, 1 = pass, 2 = pass + substitute
static uint8_t  sEmbPlace = 0;    // 0 = every odd step, 1 = by bracket gap
static bool     sHarmInput = false; // EMB ENC3: false = bass (Mode A),
                                    // true = arp (Mode B) source for HARM
static bool     sHarmHold  = false; // EMB ENC4: force hold when the bass
                                    // repeats a note (independent of MOTION)
static uint8_t  sHarmShape = 0;   // F2 ENC1: 0 close, 1 open, 2 drop-2
static uint8_t  sHarmSize  = 0;   // F2 ENC2: 0 triad, 1 7th, 2 9th
static uint8_t  sHarmSprd  = 0;   // F2 ENC3: 0..3 octaves above the bass
static uint8_t  sHarmInv   = 0;   // F2 ENC4: 0 as-shaped, 1..3 = 3rd/5th/
                                 // 7th in the bass, 4 = follow the
                                 // feeder's bass note (HARM_INV_BASS)
static int16_t  sHarmRes[4];      // leftover counts for the four F2 knobs
static uint8_t   sStepMode = 1;  // M1 ENC8: 1 AUDITION (boot), 2 WRITE,
                                 // 0 MANUAL (a pad lands silently)
static bool     sAuto = false;   // F4: boots with auto-advance off
static bool     sLead = false;   // F3: minimal-bass-movement inversions
static bool     sHold = false;   // F4 held: audition only
static bool     sTonality = false; // M2: the tonality menu row is open
static bool     sEditMenu = false; // M1: the edit menu row is open
static uint8_t  sTool = 0;         // M1 ENC7: which engine applies (0..3)
static int16_t  sToolRes = 0;      // leftover counts for the tool selector
// --- M2 tool rows: the current engine's own composition row ---------------
// Neutral defaults: every value below is what the engine did before it had a
// row of its own, so opening the page and touching nothing writes the same
// pattern it wrote before the row existed.
// Xenakis' own composition sets: four banks of eight, the base row reading
// eight slots of the same table (four inside the banks, four walk slots that
// no bank shows).  Defaults reproduce the engine's pre-bank behaviour.
static uint8_t  sXen[K4_SET_SLOTS] = {
  /* 1 SIEVE    */ 0, 3, 0, 1, 0, 0, 0, 0,
  /* 2 REGISTER */ 0, 2, 0, 0, 0, 0, 0, 4,
  /* 3 HARMONY  */ 0, 0, 0, 0, 0, 0, 0, 0,
  /* 4 FORM     */ 0, 0, 0, 0, 0, 0, 0, 0,
  /* walk       */ 0, 0, 2, 0,   // ORDER 1ST, STRIDE off, FENCE 3 oct, UNIF
};
// Operads' and Markov's own composition sets: four banks of eight each, the
// base row reading eight of them (same shape as Xenakis').  Defaults are the
// engines' pre-bank behaviour.
static uint8_t  sOrp[32] = {
  /* 1 PATTERN */ 2, 3, 0, 1, 0, 1, 0, 0,   // ARITY 0 = two beats
  /* 2 CELLS   */ 0, 1, 6, 2, 1, 0, 0, 0,
  /* 3 COMPOSE */ 0, 0, 0, 0, 0, 0, 0, 0,
  /* 4 FORM    */ 0, 0, 1, 0, 0, 0, 1, 0,
};
// Markov holds Markov_SET slots for the same reason Xenakis holds 36: one
// slot GENRE lives on is read by the base row and by no bank (see mrkBaseMap),
// so the four banks stay eight-apart and every other row stays linear
static uint8_t  sMrk[K4_SET_SLOTS] = {
  /* 1 CASCADE  */ 3, 50, 9, 1, 0, 0, 0, 0,
  /* 2 REGISTER */ 2, 0, 0, 0, 0, 0, 4, 1,
  /* 3 HARMONY  */ 1, 2, 0, 0, 0, 0, 0, 0,   // OCT MIN 2, OCT MAX 3, SPAN 1 oct
  /* 4 FORM     */ 0, 0, 0, 0, 0, 0, 0, 0,
  /* base only  */ 0,                         // GENRE (a mirror: stores nothing)
  /* unused     */ 0, 0, 0
};
static uint8_t  sFocus = 0;      // write target, inside the pattern
static uint64_t sLock = 0;       // step lock bits (apply skips them)
static uint32_t sSeed = 0x9E3779B9u;
static int8_t   sStepSel = -1;   // step held: drives the OCT/DEG/INV/VOICE row
// undo slot already claimed for the current parameter-tweak burst (the
// first knob count snapshots, so M3-hold still lands on the pre-tweak
// pattern; later counts in the same burst keep that one slot)
static bool     sRegenSnap = false;

void   k4StepSelSet(int8_t step) { sStepSel = step; }
int8_t k4StepSelGet() { return sStepSel; }

// proposal cache - k4Refresh() rebuilds it; the LED hook only reads it
static int8_t   sRank[12];        // rank per pitch class, -1 = not proposed
static bool     sBorrow[12];      // proposed but outside the framework
static uint8_t  sQual[12];        // CHORD_Q_* of that proposal
static uint8_t  sExtBits[12];     // CHORD_EXT_* of that proposal
static uint8_t  sInv[12];         // bass index 0..3 (buildNotes param)
static uint8_t  sSd[12];          // secondary dominant: resolution target
                                  // degree 0..6, 255 = not an SD proposal

// framework: the 7 pcs the progression moves between - the current scale
// when it has exactly 7 notes, else major intervals from the current root
// (chromatic / pentatonic / 5-note scales still get a coherent grammar)
static uint8_t  sFw[7];

// audition chain: the proposal context follows the LAST key pressed, so the
// keyboard walks a progression by ear even when nothing is written (WRITE
// off, HOLD, locked focus).  Cleared when the focus moves or the generator
// rewrites the pattern; degrees are key-relative, so a scale/root change
// keeps the chain valid
static bool     sChain = false;
static uint8_t  sChainDeg = 0;
static uint8_t  sChainBass = 0;
static uint8_t  sChainRoot = 0;
static uint8_t  sChainQ = CHORD_Q_MAJ;
static uint8_t  sChainSd = 255;   // if the chained chord was a secondary
                                  // dominant, its resolution target degree
                                  // (0..6); 255 = the chain is not an SD
// progression history for the header: the first chord (the chord played in
// KEYMODE2 on entry, or the stored step before the focus) + every chord
// picked on the keyboard, oldest dropped past K4_HIST
#define K4_HIST 4
// the first step of a progression has no chord before it: prevContext() and
// the generators pass this instead of pretending the chord before it was the
// tonic (that made every genre open on I)
#define K4_NO_PREV 255
static uint8_t  sHistRoot[K4_HIST];
static uint8_t  sHistQ[K4_HIST];
static uint8_t  sHistN = 0;

static void histPush(uint8_t r, uint8_t q) {
  if (sHistN && sHistRoot[sHistN - 1] == r && sHistQ[sHistN - 1] == q)
    return;                           // re-press of the same chord: no new step
  if (sHistN == K4_HIST) {
    for (uint8_t i = 1; i < K4_HIST; i++) {
      sHistRoot[i - 1] = sHistRoot[i];
      sHistQ[i - 1] = sHistQ[i];
    }
    sHistN--;
  }
  sHistRoot[sHistN] = r;
  sHistQ[sHistN] = q;
  sHistN++;
}

// ---------------------------------------------------------------------------
// small helpers
// ---------------------------------------------------------------------------
static uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

// one lazy seed for every sSeed hash below - the ranking (scorePc /
// deriveProposal), the apply walk (pickPc) and the HARM Viterbi.  sSeed used
// to be a compile-time constant, so the FIRST generate of every boot drew the
// identical progression: only F1 ever reseeded it, and M3 never did.  Drawn on
// first use, which is always a user-timed moment (entering KEYMODE4, the
// first HARM bake), so the clock carries the entropy the boot cannot.  It
// then stays put for the rest of the boot: ranking and apply must keep
// deriving the SAME quality from it (deriveProposal hashes only
// seed/prev/pc, never the step), and the HARM bake must keep agreeing with
// k4HarmStepChord.  F1 still reseeds on top of it.  Same expression as
// Gen.cpp's genSeedOnce()
static void k4SeedOnce() {
  static bool seeded = false;
  if (!seeded) {
    sSeed = (uint32_t)(micros() ^ (millis() << 16));
    if (sSeed == 0) sSeed = 0x9E3779B9u;
    seeded = true;
  }
}

// weighted pick over 4 buckets (0..3)
static uint8_t pick4(const int32_t *w, uint32_t h) {
  int32_t total = w[0] + w[1] + w[2] + w[3];
  if (total <= 0) return 0;
  int32_t r = (int32_t)(h % (uint32_t)total);
  for (uint8_t i = 0; i < 4; i++) {
    if (r < w[i]) return i;
    r -= w[i];
  }
  return 3;
}

static int circDist(uint8_t a, uint8_t b) {
  int df = (int)a - (int)b;
  if (df < 0) df = -df;
  return df > 6 ? 12 - df : df;
}

static bool hasPc(const uint8_t *nt, uint8_t n, uint8_t pc) {
  for (uint8_t i = 0; i < n; i++)
    if (nt[i] % 12 == pc) return true;
  return false;
}

// ---------------------------------------------------------------------------
// framework + degree helpers (all local: no Chords.cpp exports needed)
// ---------------------------------------------------------------------------
static void buildFw() {
  uint8_t pcs[12];
  uint8_t n = 0;
  uint8_t root = (uint8_t)keyRoot();
  for (uint8_t pc = 0; pc < 12; pc++)
    if (keyIsInScale(pc)) pcs[n++] = pc;
  int ri = -1;
  for (uint8_t i = 0; i < n; i++)
    if (pcs[i] == root) { ri = (int)i; break; }
  if (n == 7 && ri >= 0) {
    for (uint8_t d = 0; d < 7; d++) sFw[d] = pcs[(ri + d) % 7];
  } else {
    static const uint8_t maj[7] = {0, 2, 4, 5, 7, 9, 11};
    for (uint8_t d = 0; d < 7; d++)
      sFw[d] = (uint8_t)((root + maj[d]) % 12);
  }
}

static bool fwHas(uint8_t pc) {
  for (uint8_t d = 0; d < 7; d++)
    if (sFw[d] == pc) return true;
  return false;
}

static uint8_t fwDeg(uint8_t pc) {
  int best = 0, bd = 99;
  for (uint8_t d = 0; d < 7; d++) {
    int df = circDist(sFw[d], pc);
    if (df < bd) { bd = df; best = d; }
  }
  return (uint8_t)best;
}

// circular distance in scale degrees (0..3): how far apart two main
// chords stand - the passing rule (PLACE = DIST) needs at least 2
static uint8_t fwDist7(uint8_t a, uint8_t b) {
  int d = (int)b - (int)a;
  if (d < 0) d += 7;
  int r = 7 - d;
  return (uint8_t)(d < r ? d : r);
}

// quality of a framework degree: from the framework's own interval sizes,
// so a Dorian/minor-flavored scale proposes the chords it actually has
static uint8_t fwQuality(uint8_t d) {
  int i3 = (int)sFw[(d + 2) % 7] - (int)sFw[d];
  int i5 = (int)sFw[(d + 4) % 7] - (int)sFw[d];
  if (i3 < 0) i3 += 12;
  if (i5 < 0) i5 += 12;
  if (i3 == 4 && i5 == 7) return CHORD_Q_MAJ;
  if (i3 == 3 && i5 == 7) return CHORD_Q_MIN;
  if (i3 == 3 && i5 == 6) return CHORD_Q_DIM;
  return CHORD_Q_MAJ;
}

// secondary-dominant target: a framework degree whose root sits a fifth
// ABOVE a non-diminished, non-tonic degree functions as V/x (V/V, V/ii,
// V/iii, V/IV, V/vi).  Returns the resolution target degree 0..6, or 255
// when this degree is not an SD root (the primary V, diminished targets,
// borrowed roots)
static uint8_t sdTargetOfPc(uint8_t rootPc) {
  if (!fwHas(rootPc)) return 255;
  uint8_t t = (uint8_t)((fwDeg(rootPc) + 3) % 7);  // a fifth below the root
  if (t == 0) return 255;                          // the primary V is not SD
  if (fwQuality(t) == CHORD_Q_DIM) return 255;
  return t;
}

// does this chord function as a secondary dominant (major triad + minor
// seventh on a qualifying root)?  Returns the resolution target degree,
// 255 = no.  Stored chords are detected from their tones
static uint8_t sdTgtOfNotes(const uint8_t *nt, uint8_t n, uint8_t rootPc) {
  if (n < 4) return 255;                       // a seventh needs 4 notes
  if (!hasPc(nt, n, (uint8_t)((rootPc + 4) % 12))) return 255;   // M3
  if (!hasPc(nt, n, (uint8_t)((rootPc + 10) % 12))) return 255;  // m7
  return sdTargetOfPc(rootPc);
}

// pitch-class set of the triad on rootPc in quality q (voice-leading uses
// the diatonic quality as an approximation - it only RANKS proposals,
// deriveProposal still picks the real quality for the built chord)
static uint8_t triadPcs(uint8_t rootPc, uint8_t q, uint8_t *out) {
  uint8_t iv3 = 4, iv5 = 7;                    // MAJ default
  if (q == CHORD_Q_MIN)      { iv3 = 3; iv5 = 7; }
  else if (q == CHORD_Q_DIM) { iv3 = 3; iv5 = 6; }
  else if (q == CHORD_Q_SUS) { iv3 = 5; iv5 = 7; }
  out[0] = rootPc;
  out[1] = (uint8_t)((rootPc + iv3) % 12);
  out[2] = (uint8_t)((rootPc + iv5) % 12);
  return 3;
}

// does this chord have a triad (or sus) on candidate root r?  Inversions
// work because every tone of the built chord is tested, not the bass
static bool rootTriadQ(const uint8_t *nt, uint8_t n, uint8_t r, uint8_t *q) {
  bool m3 = hasPc(nt, n, (uint8_t)((r + 3) % 12));
  bool M3 = hasPc(nt, n, (uint8_t)((r + 4) % 12));
  bool P5 = hasPc(nt, n, (uint8_t)((r + 7) % 12));
  bool d5 = hasPc(nt, n, (uint8_t)((r + 6) % 12));
  bool s4 = hasPc(nt, n, (uint8_t)((r + 5) % 12));
  if (M3 && P5) { *q = CHORD_Q_MAJ; return true; }
  if (m3 && d5) { *q = CHORD_Q_DIM; return true; }
  if (m3 && P5) { *q = CHORD_Q_MIN; return true; }
  if (s4 && P5) { *q = CHORD_Q_SUS; return true; }
  return false;
}

// which framework degree does a stored chord belong to?  Its triad (or
// sus) tones are all in the set - works for inversions because the root
// tone stays in the stored notes; borrowed roots (outside the framework)
// still find their quality, their degree is the nearest scale degree.
// *root/*q are optional outs; falls back to the first tone's nearest
// degree for bare dyads and singles (exported: the step-hold row's DEG
// transform reads the stored chord's root through it)
uint8_t decodeChord(const uint8_t *nt, uint8_t n,
                    uint8_t *root, uint8_t *q) {
  if (n == 0) { if (root) *root = 0; if (q) *q = CHORD_Q_MAJ; return 0; }
  uint8_t found = 0xFF;
  for (uint8_t pass = 0; pass < 2 && found == 0xFF; pass++) {
    for (uint8_t i = 0; i < n; i++) {
      uint8_t c = (uint8_t)(nt[i] % 12);
      if ((pass == 0) != fwHas(c)) continue;   // pass0: in framework, pass1: borrowed
      uint8_t qq;
      if (rootTriadQ(nt, n, c, &qq)) { found = c; if (q) *q = qq; break; }
    }
  }
  if (found != 0xFF) {
    if (root) *root = found;
    return fwDeg(found);
  }
  // dyad / single: bass's nearest degree, triad quality of that degree
  if (root) *root = (uint8_t)(nt[0] % 12);
  if (q) *q = fwQuality(fwDeg((uint8_t)(nt[0] % 12)));
  return fwDeg((uint8_t)(nt[0] % 12));
}

// SIZE -> extension mask: the diatonic 7th (M7 on maj, m7 on min/dim/sus =
// half-dim / 7sus4), the 9th keeps it and adds the 9 on top
static uint8_t harmExtOf(uint8_t q) {
  if (sHarmSize == 0) return 0;
  uint8_t e = (q == CHORD_Q_MAJ) ? CHORD_EXT_M7 : CHORD_EXT_m7;
  if (sHarmSize >= 2) e |= CHORD_EXT_9;
  return e;
}

// The register HARM builds its chords in: the HARM track's OWN channel
// octave (the per-track KEYMODE octave, default 3) plus the feeder
// sequence's playback octave shift, so shifting the bassline up carries the
// harmony with it.  Deliberately NOT the live keyboard octave: that belongs
// to whichever track the keyboard is on, and turning it must never move
// another track's HARM chords
static uint8_t harmRoot(uint8_t deg, uint8_t harmCh, uint8_t feedCh) {
  int oct = keyOctaveOf(harmCh) + seqOctaveShiftOf(feedCh);
  return (uint8_t)(12 * oct + 24 + sFw[deg]);
}

// INV's fifth state: seat the chord tone the feeder's bass note names
#define HARM_INV_BASS 4

// the rotation that puts the bass's chord tone at the bottom (the indexes
// are chordBuildVoiced's: 1 = the 3rd, 2 = the 5th).  A bass note the chord
// does not hold - a passing note the inference had to snap - leaves the
// shape's own bass alone, like NAT
static uint8_t harmInvForBassPc(uint8_t rootPc, uint8_t q, uint8_t bassPc) {
  uint8_t tri[3];
  triadPcs(rootPc, q, tri);
  if (bassPc == tri[1]) return 1;
  if (bassPc == tri[2]) return 2;
  return 0;
}

static uint8_t harmInvForBass(uint8_t deg, uint8_t q, uint8_t bassPc) {
  return harmInvForBassPc(sFw[deg], q, bassPc);
}

// LIVE follow (playback, Keyboard.cpp): one feeder note that actually
// PLAYED - post-probability, post-fold/arp-walk - becomes the chord of its
// nearest scale degree in the same register the bake writes, voiced with
// the F2 SHAPE/SIZE/VOICE/INV settings.  An out-of-scale note snaps to the
// nearest in-scale degree's chord (FScale philosophy); the diatonic quality
// is the degree's own (same voicing k4HarmBody bakes), so live chords match
// stored ones.  harmCh/feedCh are 1-based sequence channels: the octave
// comes from the HARM track's own channel and its feeder, not from the
// keyboard's current track
uint8_t k4HarmLiveChord(uint8_t note, uint8_t harmCh, uint8_t feedCh,
                        uint8_t *out) {
  buildFw();
  uint8_t rootPc = 0, q = CHORD_Q_MAJ;
  uint8_t deg = decodeChord(&note, 1, &rootPc, &q);
  uint8_t root = harmRoot(deg, harmCh, feedCh);
  uint8_t inv = sHarmInv;
  // INV = Bass seats the tone this note names: a played feeder note IS the
  // bass line in BASS mode, while an arp tone says nothing about the bass
  if (inv == HARM_INV_BASS)
    inv = sHarmInput ? 0 : harmInvForBass(deg, q, (uint8_t)(note % 12));
  return chordBuildVoiced(root, q, harmExtOf(q), inv, sHarmSprd,
                          sHarmShape, out);
}

// SKANK ENC6 (SUB): sample the current genre's transition row from the
// degree nearest the sounding bass - one draw of the same matrix that
// drives KEYMODE4 / the HARM page, so the passing chord arrives in the
// language the progression speaks.  Returns the sampled degree's root
// pitch class + diatonic triad quality for the caller to voice.
bool k4BorrowSample(uint8_t bassPc, uint8_t *outPc, uint8_t *outQ) {
  if (!outPc || !outQ) return false;
  buildFw();
  uint8_t from = fwDeg(bassPc);
  const GenreData *g = &genreTable[sGenre];
  long roll = random(100), acc = 0;
  uint8_t to = from;
  for (uint8_t d = 0; d < 7; d++) {
    acc += g->trans[from][d];
    if (roll < acc) { to = d; break; }   // rows sum to 100: always lands
  }
  *outPc = (uint8_t)(sFw[to] % 12);
  *outQ = fwQuality(to);
  return true;
}

// the chord BEFORE the focus, walked like the apply chain: locked and
// empty steps are skipped.  Degree feeds the transition matrix, bass pc
// feeds the VOICE-LEAD inversion choice; root/quality feed the header;
// *sd is the previous chord's secondary-dominant resolution target (255 =
// not an SD) so scoring can pull toward what it resolves to.
// Also records sPrev2Deg = the degree of the chord before THAT one, the
// order-2 context scorePc reads (255 = none: start of the pattern).
// Returns false when it defaulted to the tonic (no real first chord)
static uint8_t sPrev2Deg = 255;

static bool prevContext(uint8_t *deg, uint8_t *bass,
                        uint8_t *root, uint8_t *q, uint8_t *sd) {
  if (sChain) {                    // audition: follow the last chord heard
    *deg = sChainDeg;
    *bass = sChainBass;
    *root = sChainRoot;
    *q = sChainQ;
    *sd = sChainSd;
    sPrev2Deg = 255;
    return true;
  }
  bool found = false;
  sPrev2Deg = 255;
  for (int s = (int)sFocus - 1; s >= 0; s--) {
    uint8_t n = 0;
    const uint8_t *nt = stepChordAt((uint8_t)s, &n);
    if (k4Locked((uint8_t)s) || n == 0) continue;
    if (found) {                   // the chord before `prev`
      uint8_t r2 = 0, q2 = 0;
      sPrev2Deg = decodeChord(nt, n, &r2, &q2);
      break;
    }
    *bass = (uint8_t)(nt[0] % 12);
    *root = 0;
    *deg = decodeChord(nt, n, root, q);
    *sd = sdTgtOfNotes(nt, n, *root);
    found = true;
  }
  if (found) return true;
  // nothing before the focus: at the pattern's start the anchor is the chord
  // STORED in the focused step itself, so the header reads the opening chord
  // and the proposals are what may follow it.  A step that is still empty is
  // a real opener: return false and let the caller score it through
  // scorePc(K4_NO_PREV) instead of inventing the tonic as a predecessor
  {
    uint8_t n = 0;
    const uint8_t *nt = stepChordAt(sFocus, &n);
    if (n) {
      *bass = (uint8_t)(nt[0] % 12);
      *root = 0;
      *deg = decodeChord(nt, n, root, q);
      *sd = sdTgtOfNotes(nt, n, *root);
      return true;
    }
  }
  *deg = 0;
  *bass = sFw[0];
  *root = sFw[0];
  *q = fwQuality(0);
  *sd = 255;
  return false;
}

// re-anchor the header's progression on the stored context (focus moves,
// apply and undo all land here - the chain was cleared before us)
static void histRebuild() {
  sHistN = 0;
  uint8_t d, bass, r, q, sd;
  if (prevContext(&d, &bass, &r, &q, &sd)) histPush(r, q);
}

// the MOOD ramp: the plain row's two first knobs are where the phrase's mood
// STARTS and where it ENDS, and the bias the scoring sees at a step is the
// straight line between them - `pos` is that step, so ranking (the focus) and
// generation (M3) both read the arc, and a locked or held step is scored at
// its own place in it
static uint8_t k4Ramp(uint8_t pos, uint8_t a, uint8_t b) {
  int L = seqPatLen();
  if (L < 2 || a == b) return a;
  if ((int)pos >= L) pos = (uint8_t)(L - 1);
  int v = (int)a + ((int)b - (int)a) * (int)pos / (L - 1);
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  return (uint8_t)v;
}

// the MOOD pair is the ramp's first user: the plain row's two first knobs are
// where the phrase's mood STARTS and where it ENDS, and the bias the scoring
// sees at a step is the straight line between them - `pos` is that step, so
// ranking (the focus) and generation (M3) both read the arc, and a locked or
// held step is scored at its own place in it.  Xenakis, Operads and Markov
// read their FORM REST / REST END pair through the same k4Ramp, so a ramped
// parameter behaves identically in every engine
static uint8_t moodAt(uint8_t pos) {
  return k4Ramp(pos, sKnob[0], sMoodEnd);
}

// OPEN / LAND (the EMB row's two constraints, driven further down): the state
// lives up here because scorePc reads it
static uint8_t  sOpen = 0;        // 0 ANY, 1 I, 2 V, 3 I-vi
static int16_t  sOpenRes = 0;
static uint8_t  sLandHard = 0;    // 0 SOFT, 1 HARD
static int16_t  sLandRes = 0;
static const char* const openName[4] = { "ANY", "I", "V", "I-vi" };
static const char* const landName[2] = { "SOFT", "HARD" };

// ---------------------------------------------------------------------------
// scoring: trans x MOTION x MOOD x CADENCE x SURP (all knobs 0..100),
// plus phrase/pair cadence terms, a voice-leading term and the
// secondary-dominant resolution pull (all gated by the same knobs)
// ---------------------------------------------------------------------------
static bool barEnd(uint8_t pos) {
  int L = seqPatLen();
  if (L <= 0) return false;
  if ((int)pos >= L) pos = (uint8_t)(L - 1);
  return (pos % 16) >= 12 || pos == (uint8_t)(L - 1);
}

// the pattern's final bar = the phrase end: the cadence terms stack there
// so generated progressions land (single-bar patterns: barEnd covers it)
static bool phraseEnd(uint8_t pos) {
  int L = seqPatLen();
  if (L <= 16) return barEnd(pos);
  return (int)pos >= L - 16;
}

// ---------------------------------------------------------------------------
// PHRASE (design 2026-11-02): a goal for a causal chain
// ---------------------------------------------------------------------------
// scorePc ranks the locally best next chord and pickPc draws it once per
// step: nothing looks ahead, so a generated pattern has no arc and no
// ending.  This plans one.  The phrase-end cadence TYPE is rolled from the
// CADENCE knob (AUTHENTIC V-I is the default and grows with the knob,
// PLAGAL IV-I, DECEPTIVE V-vi, HALF ending on V), the degree it lands on is
// the plan for the last bar, and every earlier bar end is walked BACKWARD
// from it through the genre transition table (the degree that leads best
// into the bar after it, with the cadence approach preferred one bar out).
// The forward pass then scores those landings x8, so the chain serves the
// goal instead of wandering - and the templates decide restatement.
#define K4_PLAN_NONE 255

static uint8_t sPhrase = 0;                 // 0 FREE .. 4 AABA
static int16_t sPhraseRes = 0;              // leftover encoder counts
static uint8_t sPlanDeg[4] = { K4_PLAN_NONE, K4_PLAN_NONE, K4_PLAN_NONE,
                               K4_PLAN_NONE };   // landing per bar
static uint8_t sPlanGoal = K4_PLAN_NONE;    // the phrase end planned
static uint8_t sPlanLead = K4_PLAN_NONE;    // its approach (V / IV / ii)
static uint8_t sPlanType = 0;               // 0 auth, 1 plagal, 2 decep, 3 half
static uint8_t sDiagWho  = 0;               // 0 PLAN, 1 CAD, 2 GENR
static bool    sPlanHit  = false;           // did the landing reach the goal

static const char* const phraseNames[5] = { "FREE", "AABB", "ABAB",
                                            "ABAC", "AABA" };

// the four cadences: short form for the 4x6 value column, word for the header
static const char* const cadPair[4] = { "V-I", "IV-I", "V-vi", "ii-V" };
static const char* const cadName[4] = { "AUTHENTIC", "PLAGAL", "DECEPTIVE",
                                        "HALF" };

// PHRASE used to take one count per value - 96 values per turn over five
// entries - so it now steps like every other list knob (encStep)
void k4PhraseAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sPhraseRes);
  if (!step) return;
  int v = (int)sPhrase + (int)step;
  if (v < 0) v = 0;
  if (v > 4) v = 4;
  if ((uint8_t)v == sPhrase) return;
  sPhrase = (uint8_t)v;
  k4Refresh();
}
uint8_t     k4Phrase()        { return sPhrase; }
const char* k4PhraseName()    { return phraseNames[sPhrase]; }
bool        k4PhrasePlanHit() { return sPlanHit; }
const char* k4PhrasePlanName() {
  return (sPlanGoal == K4_PLAN_NONE) ? "--" : cadPair[sPlanType];
}
const char* k4PhraseDiagName() {
  static const char* const t[3] = { "PLAN", "CAD", "GENR" };
  return t[sDiagWho];
}

// the cadence the phrase aims at - and the one the row reports.  The knob
// is a SELECTOR in four bands, weakest pull first (half needs no resolution
// at all, then plagal, then the authentic default you boot on, then the
// deceptive delay).  Its continuous value still scales the cadence terms in
// scorePc, so one knob both aims and weights.  A seeded weighted roll was
// tried first and dropped: it left the type unchanged while the knob moved,
// which reads as a dead knob.
static uint8_t planRollType() {
  uint8_t cad = sKnob[3];
  if (cad < 25) return 3;      // HALF      ii-V
  if (cad < 50) return 1;      // PLAGAL    IV-I
  if (cad < 75) return 0;      // AUTHENTIC V-I  (boot 50 sits here)
  return 2;                    // DECEPTIVE V-vi
}

const char* k4CadencePair() { return cadPair[planRollType()]; }
const char* k4CadenceName() { return cadName[planRollType()]; }

// the cadence the knob has armed, as a degree (I, I, vi, V).  It is the plan's
// goal and, with LAND HARD, the last step's target even when no template
// plans anything - which is the template the engine boots on
static uint8_t cadenceGoal() {
  static const uint8_t goalOf[4] = { 0, 0, 5, 4 };   // I, I, vi, V
  return goalOf[planRollType() & 3];
}

// plan the phrase: the goal first (from the cadence type), then every
// earlier bar end backward from the bar after it.  255 = no plan (FREE)
static void planBuild(int L) {
  for (uint8_t i = 0; i < 4; i++) sPlanDeg[i] = K4_PLAN_NONE;
  sPlanGoal = K4_PLAN_NONE;
  sPlanType = planRollType();   // the row reports the cadence even when FREE
  if (sPhrase == 0 || L < 16) return;
  buildFw();
  static const uint8_t leadOf[4] = { 4, 3, 4, 1 };   // V, IV, V, ii
  sPlanLead = leadOf[sPlanType];
  sPlanGoal = cadenceGoal();
  int nb = L / 16;
  if (nb < 1) nb = 1;
  if (nb > 4) nb = 4;
  // backward Viterbi: the goal is fixed for the last bar, and every earlier
  // bar end is scored by the BEST PATH from it to that goal rather than by its
  // own best next step - the old greedy loop could call each bar "reasonable"
  // and still leave the progression without a line.  Weights are the genre
  // transition cells plus the approach one bar out and the tonic opening
  // preference; a degree repeated between adjacent bars is excluded outright,
  // because a repeated bar end is the one thing the table cannot hear.
  static int32_t pb[4][7];      // best score from bar b, degree d, to the goal
  static int8_t  pn[4][7];      // ...and the degree that follows it
  const int32_t NEG = -1000000;
  for (uint8_t d = 0; d < 7; d++) {
    pb[nb - 1][d] = (d == sPlanGoal) ? 0 : NEG;
    pn[nb - 1][d] = -1;
  }
  for (int b = nb - 2; b >= 0; b--) {
    for (uint8_t d = 0; d < 7; d++) {
      int32_t sc = NEG;
      int8_t pick = -1;
      for (uint8_t nx = 0; nx < 7; nx++) {
        if (nx == d) continue;                     // no repeat at a bar end
        if (pb[b + 1][nx] <= NEG / 2) continue;    // that bar leads nowhere
        int32_t cand = (int32_t)genreTable[sGenre].trans[d][nx] + pb[b + 1][nx];
        if (cand > sc) { sc = cand; pick = (int8_t)nx; }
      }
      if (b == nb - 2 && d == sPlanLead) sc += 200;  // the approach bar
      if (b == 0 && d == 0) sc += 50;                // open on the tonic
      pb[b][d] = sc;
      pn[b][d] = pick;
    }
  }
  // read the winning opening forward through the pointers.  A table with no
  // reachable goal CLEARS the plan instead of landing on the goal at every
  // bar: four identical landings are worse than the soft chain FREE runs
  int8_t cur = -1;
  int32_t top = NEG;
  for (uint8_t d = 0; d < 7; d++)
    if (pb[0][d] > top) { top = pb[0][d]; cur = (int8_t)d; }
  if (top <= NEG / 2) {                            // no path reaches the goal
    for (uint8_t i = 0; i < 4; i++) sPlanDeg[i] = K4_PLAN_NONE;
    sPlanGoal = K4_PLAN_NONE;
    return;
  }
  for (int b = 0; b < nb; b++) {
    sPlanDeg[b] = (uint8_t)cur;
    cur = pn[b][cur];
  }
}

// a degree's arrival weight: the transition table's column sum, i.e. how
// often that degree is a TARGET in the genre's corpus.  The opener of a
// progression is drawn from this - row 0 says what follows I, which is not
// the same question
static uint16_t openWeight(const GenreData *g, uint8_t d) {
  uint16_t sum = 0;
  for (uint8_t p = 0; p < 7; p++) sum += g->trans[p][d];
  return sum;
}

static uint32_t scorePc(uint8_t prev, uint8_t pc, uint8_t pos,
                        uint8_t prevRoot, uint8_t prevQ, uint8_t prevSd,
                        uint8_t plan) {
  const GenreData *g = &genreTable[sGenre];
  bool in = fwHas(pc);
  uint8_t d = fwDeg(pc);
  const bool opener = (prev == K4_NO_PREV);     // the pattern's first step
  uint32_t s = (uint32_t)(opener ? openWeight(g, d) : g->trans[prev][d]) * 1000u;
#if K4_ORD2
  // ORDER-2: the corpus row [prev2][prev] -> d, blended 50/50 with the
  // order-1 cell above, so a thin row can never outvote the table.  No
  // second chord (pattern start) = the order-1 cell alone, as before.
  if (!opener && sPrev2Deg < 7) {
    uint32_t o1 = (uint32_t)g->trans[prev][d];
    uint32_t o2 = (uint32_t)genreOrd2[sGenre][sPrev2Deg][prev][d];
    if (o1) s = s * (o1 + o2) / (2u * o1);
    else if (o2) s = o2 * 1000u;
  }
#endif
  if (in) {
    if (s == 0) s = 1000u;          // a scale degree always speaks
  } else {
    uint8_t t = sKnob[1];           // TENS: the borrowed window
    if (t <= 33) return 0;
    uint32_t bf = (uint32_t)(t - 33);
    if (t >= 67) bf += (uint32_t)(t - 67) / 2u;
    s = s * bf / 100u;
    if (s == 0) s = 1;
    if (sNoBorrow) return 0;        // BORROW BUDGET spent
    // DIATONIC BIAS (bank 2): the standing cost of any alteration - the
    // budget above says how MANY, this says how much each one hurts
    if (sTona[12]) s = s * (uint32_t)(100u - sTona[12] / 2u) / 100u;
    // UNRESOLVED PENALTY (bank 2): a chromatic chord away from a cadence
    // point has nothing to resolve it, so it costs extra
    if (!barEnd(pos) && sTona[13])
      s = s * (uint32_t)(100u - sTona[13] / 2u) / 100u;
  }

  uint8_t m = sKnob[2];             // MOTION: stay vs change around 50
  uint32_t mot = (d == prev) ? (uint32_t)(150 - m) : (uint32_t)(50 + m);
  s = s * mot / 100u;

  int32_t bias = (int32_t)moodAt(pos) - 50;   // MOOD ramp: bright vs dark
  bool majDeg = (d == 0 || d == 3 || d == 4);
  int32_t mf = 100 + (majDeg ? bias : -bias) / 2;
  s = (uint32_t)((int32_t)s * mf / 100);

  // OPEN (EMB row): the phrase's first step opens on a stable or a tense
  // degree.  A degree outside the choice is demoted to a whisper, never to
  // zero, so a step whose whole set is blocked still speaks
  if (pos == 0 && sOpen) {
    bool ok = (sOpen == 1) ? (in && d == 0)
            : (sOpen == 2) ? (in && d == 4)
                           : (in && (d == 0 || d == 5));
    if (ok) s *= 6u;
    else    s = s / 64u + 1u;
  }

  // TONAL GRAVITY (bank 1): how hard the tonic and the dominant pull.  50 =
  // the plain genre grammar; 100 nearly doubles their weight, 0 halves it
  if (in && (d == 0 || d == 4))
    s = s * (uint32_t)(50u + sTona[2]) / 100u;

  // CADENCE STRICTNESS (bank 1) scales every cadence term below: 50 is the
  // knob's own weight, 100 makes the progressions insist on a cadence, 0
  // lets them drift
  uint8_t cad = (uint8_t)((uint32_t)sKnob[3] * (50u + sTona[7]) / 100u);
  if (barEnd(pos) && (d == 0 || d == 4)) {     // cadence points: I / V
    s = s * (100u + (uint32_t)cad) / 100u;
  }
  // recognized cadence PAIRS at bar ends: ii-V and V-I are the moves a
  // cadence knob should hear (prev is the framework degree of the chord
  // before the focus)
  if (barEnd(pos)) {
    if (prev == 1 && d == 4) s = s * (100u + (uint32_t)cad) / 100u;  // ii-V
    if (prev == 4 && d == 0) s = s * (100u + (uint32_t)cad) / 100u;  // V-I
    // FUNCTIONAL STRICTNESS (bank 2): a bar end that repeats the chord it
    // just had is the one grammar break the table cannot see - at 100 the
    // repeat is vetoed outright, below that it is only dented
    if (sTona[15] && d == prev && in)
      s = s * (uint32_t)(100u - sTona[15]) / 100u;
  }
  // phrase end (last bar of the pattern): the authentic cadence V-I lands
  // with an extra layer, plagal IV-I gets a softer one - the term that
  // makes generated progressions feel shaped rather than walked
  if (phraseEnd(pos)) {
    if (prev == 4 && d == 0)
      s = s * (100u + (uint32_t)cad / 2u) / 100u;    // authentic, lands
    else if (prev == 3 && d == 0)
      s = s * (100u + (uint32_t)cad / 4u) / 100u;    // plagal, softer
  }

  // PHRASE plan: this bar end is supposed to land on `plan` - a hard pull,
  // because the goal came from the backward pass and must actually win
  if (plan != K4_PLAN_NONE) {
    if (in && d == plan)
      s = s * (uint32_t)(8u + sTona[26]);    // CADENCE WINDOW tightens it
    else if (sLandHard)
      s = s / 64u + 1u;                      // LAND HARD: the planned
  }                                          // landing becomes the only choice

  // secondary-dominant resolution: the previous chord was a V/x - its
  // target degree gets pulled (scaled by SURP, the knob that opened the
  // SD class in deriveProposal), so V/V really leads to V
  if (prevSd != 255 && d == prevSd)
    s = s * (100u + (uint32_t)sKnob[6] / 2u) / 100u;

  // voice leading: reward common tones and stepwise motion between the
  // previous chord's triad and the candidate's diatonic triad, penalize
  // parallel fifths/octaves (roots a fifth/fourth or octave apart while
  // both triads carry a perfect fifth).  Fixed conservative weight - the
  // genre transition tables stay dominant.  None of it applies to the
  // opener: there is no previous chord for a voice to lead from
  if (!opener) {
    uint8_t pt[3], ct[3];
    triadPcs(prevRoot, prevQ, pt);
    triadPcs(pc, fwQuality(d), ct);
    uint8_t common = 0;
    for (uint8_t i = 0; i < 3; i++)
      for (uint8_t j = 0; j < 3; j++)
        if (pt[i] == ct[j]) { common++; break; }
    // COMMON TONE (bank 3) sets the weight of that reward: 50 = the plain
    // +15% per held tone, 0 no reward, 100 double
    if (common)
      s = s * (100u + (uint32_t)common * 15u * sTona[20] / 50u) / 100u;
    // PREPARATION (bank 2): a borrowed chord with no common tone is a jump
    // with no thread to follow - the knob decides how much that costs
    if (!in && sTona[9] && common == 0)
      s = s * (uint32_t)(100u - sTona[9] / 2u) / 100u;
    uint8_t sum = 0;                       // stepwise motion: pair each
    for (uint8_t i = 0; i < 3; i++) {      // candidate tone to its nearest
      uint8_t best = 6;                    // previous tone (ties re-use)
      for (uint8_t j = 0; j < 3; j++) {
        uint8_t dd = (uint8_t)circDist(ct[i], pt[j]);
        if (dd < best) best = dd;
      }
      sum += best;
    }
    if (sum < 6) s = s * (100u + (uint32_t)(6 - sum) * 4u) / 100u;
    // TOP VOICE (bank 3): a melody that moves by step is what the ear
    // follows - reward a top voice that stays within a whole tone
    if (sTona[21] != 50 && (uint8_t)circDist(ct[2], pt[2]) <= 2)
      s = s * (uint32_t)(50u + sTona[21]) / 100u;
    // root motion: circDist folds 7 (P5) to 5 (P4) - roots a fifth or
    // fourth apart while both triads carry a perfect fifth = the fifths
    // travel in parallel (same root = stationary, no parallels)
    uint8_t rm = (uint8_t)circDist(prevRoot, pc);
    bool p5a = (prevQ == CHORD_Q_MAJ || prevQ == CHORD_Q_MIN);
    bool p5b = (fwQuality(d) == CHORD_Q_MAJ || fwQuality(d) == CHORD_Q_MIN);
    if (p5a && p5b && rm == 5) {
      // PARALLEL STRICTNESS (bank 3): 40 reproduces the old fixed 80%
      // dent, 100 is a veto, 0 lets the fifths travel
      uint8_t ps = sTona[16];
      if (ps >= 95) s = s / 8u;
      else s = s * (uint32_t)(100u - ps / 2u) / 100u;
    }
    // BASS CONTINUITY (bank 3): weight on a bass that walks (a second or a
    // third) instead of leaping
    if (sTona[17] != 50 && rm <= 2)
      s = s * (uint32_t)(50u + sTona[17]) / 100u;
  }

  uint8_t sp = sKnob[6];                      // SURP: seeded temperature
  if (sp) {
    int32_t nz = (int32_t)(hash32(sSeed ^ ((uint32_t)prev << 8) ^ pc ^
                                  ((uint32_t)pos << 16) ^ 0x51u) % 81u) - 40;
    int32_t f = 100 + (nz * (int32_t)sp) / 100;
    s = (uint32_t)((int32_t)s * f / 100);
  }
  if (s == 0) s = 1;
  return s;
}

// ---------------------------------------------------------------------------
// proposal derivation: quality bucket (CPX x genre table), extension,
// inversion (ERA x genre table, or VOICE-LEAD's minimal movement),
// secondary-dominant class (SURP-gated roll: forced MAJ + m7 on a V/x
// degree, *oSD = the degree it resolves to, 255 = plain proposal)
// step = 255 for global (proposals), 0..63 for per-step override (apply)
// ---------------------------------------------------------------------------
static void deriveProposal(uint8_t prev, uint8_t pc, uint8_t prevBass,
                           uint8_t *oQ, uint8_t *oExt, uint8_t *oInv,
                           uint8_t step, uint8_t *oSD) {
  const GenreData *g = &genreTable[sGenre];
  bool in = fwHas(pc);
  uint8_t d = fwDeg(pc);
  uint8_t cpx = sKnob[4], era = sKnob[5];

  // secondary dominant: one extra proposal class (V/V, V/ii, V/iii,
  // V/IV, V/vi).  The roll hashes ONLY (seed, prev, pc) - never step -
  // so ranking and apply always derive the same quality; F1 reseeds and
  // reshuffles the class.  SURP = chance: 0 = never, 100 = 30%
  uint8_t sd = 255;
  uint8_t sdTgt = in ? sdTargetOfPc(pc) : 255;
  if (sdTgt != 255) {
    uint32_t hs = hash32(sSeed ^ ((uint32_t)prev << 8) ^ ((uint32_t)pc << 16) ^
                         0x5Eu);
    // SECONDARY DOM DENSITY (bank 2) is the chance knob now: at 50 it
    // matches the Surp-gated roll this used to be, 100 is 30%, 0 never
    if ((hs % 100u) < (uint32_t)((uint16_t)sTona[10] * 30u / 100u)) sd = sdTgt;
  }
  if (oSD) *oSD = sd;

  // Per-step embellishment overrides (255 = use global)
  uint8_t colorP = (step < 64) ? stepEmbGet(step, 3) : 255;
  uint8_t invBias = (step < 64) ? stepEmbGet(step, 1) : 255;
  if (colorP == 255) colorP = k4EmbColorAmt();
  if (invBias == 255) invBias = k4EmbInvBias();

  int32_t wq[4];
  wq[0] = ((int32_t)g->qual[d][0] * cpx + 100 * (100 - cpx)) / 100;
  for (uint8_t i = 1; i < 4; i++)
    wq[i] = ((int32_t)g->qual[d][i] * cpx) / 100;
  if (sKnob[1] >= 67) wq[3] *= 2;            // TENS high: sus/alt weight
  uint32_t h = hash32(sSeed ^ (prev * 0x9E3779B9u) ^ (pc * 0x85EBCA6Bu) ^
                      0xA3u);
  uint8_t bucket = pick4(wq, h);

  uint8_t q;
  uint8_t ext = 0;
  if (sd != 255) {
    // the V/x class: a dominant seventh - major triad + minor seventh,
    // whatever the genre quality table would say for this degree
    q = CHORD_Q_MAJ;
    ext = CHORD_EXT_m7;
  } else if (bucket == 3) {
    // sus probability gated by color amount
    uint32_t hs = hash32(sSeed ^ (prev * 0x12345678u) ^ (pc * 0x9ABCDEFu) ^ 0xF1u);
    q = (hs % 100u) < (uint32_t)colorP ? CHORD_Q_SUS : fwQuality(d);
  } else if (in) q = fwQuality(d);
  else {
    // borrowed: the MOOD ramp at this step (255 = the ranking pass, which
    // scores at the focus)
    q = (moodAt(step < 64 ? step : sFocus) >= 50) ? CHORD_Q_MAJ
                                                  : CHORD_Q_MIN;
    // MODAL MIXTURE (bank 2): the chord borrowed from outside the scale can
    // come from the parallel mode instead of a colouring of the same one
    if (sTona[11]) {
      uint32_t hm = hash32(sSeed ^ (prev * 0x5BD1E995u) ^ (pc * 0x1B873593u) ^
                           0x7Au);
      if ((hm % 100u) < (uint32_t)sTona[11])
        q = (q == CHORD_Q_MAJ) ? CHORD_Q_MIN : CHORD_Q_MAJ;
    }
  }

  if (sd == 255) {
    if (bucket == 1) {
      ext = (q == CHORD_Q_MIN || q == CHORD_Q_DIM) ? CHORD_EXT_m7
                                                   : CHORD_EXT_M7;
      // 9th probability gated by color amount
      uint32_t h9 = hash32(sSeed ^ (prev * 0x11111111u) ^ (pc * 0x22222222u) ^ 0x33u);
      if ((h9 % 100u) < (uint32_t)colorP) ext |= CHORD_EXT_9;
    } else if (bucket == 2) {
      ext = (q == CHORD_Q_DIM) ? (CHORD_EXT_m7 | CHORD_EXT_9) : CHORD_EXT_9;
      // 11th/13th probability gated by color amount
      uint32_t h11 = hash32(sSeed ^ (prev * 0x44444444u) ^ (pc * 0x55555555u) ^ 0x66u);
      if ((h11 % 100u) < (uint32_t)colorP) ext |= CHORD_EXT_11;
      uint32_t h13 = hash32(sSeed ^ (prev * 0x77777777u) ^ (pc * 0x88888888u) ^ 0x99u);
      if ((h13 % 100u) < (uint32_t)colorP) ext |= CHORD_EXT_13;
    }
  }

  uint8_t inv;
  if (sLead) {
    // minimal bass movement from the previous chord's bass
    // with inversion bias preference
    static const uint8_t ivM[4][5] = {
      {0, 4, 7, 11, 14},   // Maj
      {0, 3, 7, 10, 14},   // Min
      {0, 3, 6, 10, 14},   // Dim
      {0, 5, 7, 11, 14}    // Sus
    };
    uint8_t row = (q == CHORD_Q_MAJ) ? 0 : (q == CHORD_Q_MIN) ? 1
               : (q == CHORD_Q_DIM) ? 2 : 3;
    uint8_t tones = (sd != 255) ? 4          // SD is always a 7th chord
                   : (bucket == 2) ? 5 : (bucket == 1) ? 4 : 3;
    int bestD = 99;
    inv = 0;
    for (uint8_t k = 0; k < 4 && k < tones; k++) {
      uint8_t bassPc = (uint8_t)((pc + ivM[row][k]) % 12);
      int df = circDist(bassPc, prevBass);
      // apply inversion bias: prefer the biased inversion
      if (k == invBias) df = df * 50 / 100;  // halve distance for preferred inv
      if (df < bestD) { bestD = df; inv = k; }
    }
  } else {
    int32_t wi[4];
    wi[0] = ((int32_t)g->inv[d][0] * era + 100 * (100 - era)) / 100;
    for (uint8_t i = 1; i < 4; i++)
      wi[i] = ((int32_t)g->inv[d][i] * era) / 100;
    // apply inversion bias: boost weight of preferred inversion
    if (invBias < 4) wi[invBias] = wi[invBias] * 3 / 2;
    uint32_t hi = hash32(sSeed ^ (prev * 0x9E3779B9u) ^ (pc * 0x85EBCA6Bu) ^
                         0x57u);
    inv = pick4(wi, hi);
  }

  *oQ = q;
  *oExt = ext;
  *oInv = inv;
}

// ---------------------------------------------------------------------------
// DRIFT bridge (Drift.h / Drift.cpp)
// ---------------------------------------------------------------------------
// DRIFT derives a progression from another track's stored chords, so it has
// to read the same framework, transition grammar and voicing builder the
// KEYMODE4 proposals and the HARM bake use.  These forwarders add no
// behaviour of their own - keeping the grammar in one place is the point
uint8_t k4FwDegree(uint8_t pc, bool *inKey) {
  buildFw();
  uint8_t c = (uint8_t)(pc % 12);
  if (inKey) *inKey = fwHas(c);
  return fwDeg(c);
}

uint8_t k4FwPc(uint8_t deg) {
  buildFw();
  return sFw[deg % 7];
}

uint8_t k4FwQualityOf(uint8_t deg) {
  buildFw();
  return fwQuality((uint8_t)(deg % 7));
}

uint32_t k4TransitionScore(uint8_t prevPc, uint8_t pc, uint8_t pos) {
  buildFw();
  uint8_t pd = fwDeg((uint8_t)(prevPc % 12));
  return scorePc(pd, (uint8_t)(pc % 12), pos, sFw[pd], fwQuality(pd), 255,
                 K4_PLAN_NONE);
}

// size 0/1/2 -> no extension / diatonic 7th / 7th + 9th, the same mapping
// HARM's SIZE knob uses (harmExtOf) but with the caller's value instead of
// the HARM page state
int k4VoicedChordIn(uint8_t ch, uint8_t rootPc, uint8_t q, uint8_t size,
                    uint8_t inv, uint8_t spread, uint8_t shape, uint8_t *out) {
  uint8_t ext = 0;
  if (size) {
    ext = (q == CHORD_Q_MAJ) ? CHORD_EXT_M7 : CHORD_EXT_m7;
    if (size >= 2) ext |= CHORD_EXT_9;
  }
  // the track's OWN octave shift belongs in the register: stepChordWrite
  // stores the notes pre-compensated by -12*shift and playback adds it back,
  // so a build that ignored the shift cancelled it out - a DRIFT answer sat in
  // the KEYMODE octave whatever the OCT knob said ("it always goes back to
  // its 3-4 octave")
  int oct = keyOctaveOf(ch) + seqOctaveShiftOf(ch);
  int root = 12 * oct + 24 + (int)(rootPc % 12);
  if (root < 0) root = 0;
  if (root > 127) root = 127;
  return chordBuildVoiced((uint8_t)root, q, ext, inv, spread, shape, out);
}

// weighted pick of the next root pc during generation (0xFF = nobody)
static uint8_t pickPc(uint8_t prev, uint8_t pos, uint8_t prevRoot,
                      uint8_t prevQ, uint8_t prevSd, uint8_t plan) {
  uint32_t sc[12];
  uint32_t total = 0;
  for (uint8_t pc = 0; pc < 12; pc++) {
    sc[pc] = scorePc(prev, pc, pos, prevRoot, prevQ, prevSd, plan);
    total += sc[pc];
  }
  if (total == 0) return 0xFF;
  uint32_t h = hash32(sSeed ^ (prev * 0x27D4EB2Fu) ^ (pos * 0x165667B1u) ^
                      0x9Du);
  uint32_t r = h % total;
  for (uint8_t pc = 0; pc < 12; pc++) {
    if (r < sc[pc]) return pc;
    r -= sc[pc];
  }
  return 0xFF;
}

// ---------------------------------------------------------------------------
// refresh: rank every proposed pc for the current context + cache buckets
// ---------------------------------------------------------------------------
void k4Refresh() {
  buildFw();
  int L = seqPatLen();
  planBuild(L);        // PHRASE: the proposals agree with the landing plan
  uint8_t prev, bass, r0, q0, sd0;
  // no chord before the focus (the pattern's first slot): rank it as an
  // opener, not as "what follows the tonic"
  if (!prevContext(&prev, &bass, &r0, &q0, &sd0)) prev = K4_NO_PREV;

  // a planned bar end proposes its landing first, exactly as M3 would write it
  uint8_t fPlan = K4_PLAN_NONE;
  if (sPlanGoal != K4_PLAN_NONE &&
      ((sFocus % 16) == 15 || sFocus == (uint8_t)(L - 1))) {
    int bar = sFocus / 16;
    if (bar > 3) bar = 3;
    fPlan = sPlanDeg[bar];
  }

  uint32_t sc[12];
  uint8_t order[12];
  uint8_t n = 0;
  for (uint8_t pc = 0; pc < 12; pc++) {
    sc[pc] = scorePc(prev, pc, sFocus, r0, q0, sd0, fPlan);
    sBorrow[pc] = !fwHas(pc);
    if (sc[pc] > 0) order[n++] = pc;
  }
  for (uint8_t i = 1; i < n; i++) {     // insertion sort desc (ties keep pc)
    uint8_t key = order[i];
    int j = (int)i - 1;
    while (j >= 0 && sc[order[j]] < sc[key]) {
      order[j + 1] = order[j];
      j--;
    }
    order[j + 1] = key;
  }
  for (uint8_t pc = 0; pc < 12; pc++) { sRank[pc] = -1; sSd[pc] = 255; }
  // every scored pitch class gets its rank - the whole degree set sits on
  // the keyboard, brightness carries the probability (rank 0 hottest); the
  // header only spells out the top K4_PROPOSE
  for (uint8_t i = 0; i < n; i++) {
    uint8_t pc = order[i];
    sRank[pc] = (int8_t)i;
    deriveProposal(prev, pc, bass, &sQual[pc], &sExtBits[pc], &sInv[pc],
                   255, &sSd[pc]);
  }
}

// ---------------------------------------------------------------------------
// context encoders
// ---------------------------------------------------------------------------
void k4GenreAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sGenreRes);
  if (!step) return;
  int g = (int)sGenre + (int)step;
  if (g < 0) g = 0;                       // clamp: the genre knob does
  if (g >= GENRE_COUNT) g = GENRE_COUNT - 1;   // not wrap around
  if ((uint8_t)g != sGenre) {
    sGenre = (uint8_t)g;
    k4Refresh();
  }
}

uint8_t k4Genre() { return sGenre; }
const char* k4GenreName() { return genreNames[sGenre]; }

const char* k4GenreShort() {
  static char b[8];
  snprintf(b, sizeof(b), "%.7s", genreNames[sGenre]);
  return b;
}

void k4KnobAdjust(uint8_t idx, int16_t counts) {
  if (idx >= 7) return;
  int v = (int)sKnob[idx] + (int)counts;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  if ((uint8_t)v != sKnob[idx]) {
    sKnob[idx] = (uint8_t)v;
    k4Refresh();
  }
}

uint8_t k4Knob(uint8_t idx) { return idx < 7 ? sKnob[idx] : 0; }

// MOOD END: the mood the phrase ramps TO.  Its partner is the MOOD byte the
// edit row still writes, so the plain row's two knobs are one arc and an
// untouched pair (50/50) is exactly the flat knob the engine had before
void k4MoodEndAdjust(int16_t counts) {
  int v = (int)sMoodEnd + (int)counts;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  if ((uint8_t)v != sMoodEnd) {
    sMoodEnd = (uint8_t)v;
    k4Refresh();
  }
}

uint8_t k4MoodEnd() { return sMoodEnd; }

// --- TONALITY page accessors ----------------------------------------------
uint8_t k4Tona(uint8_t i) { return i < 32 ? sTona[i] : 0; }
uint8_t k4TonaMirror(uint8_t i) { return i < 32 ? tonaMir[i] : 0; }
const char* k4TonaName(uint8_t i) {
  return i < 32 ? tonaNames[i] : "--";
}
void k4TonaBankSet(uint8_t b) {
  if (b > 3) b = 3;
  sTonaBank = b;
  sTonaBase = false;                 // a bank is open
}
void k4TonaBaseSet(bool on) { sTonaBase = on; }
bool k4TonaBase() { return sTonaBase; }
uint8_t k4TonaBank() { return sTonaBank; }
const char* k4TonaBankName() { return tonaBankNames[sTonaBank]; }
const char* k4TonaBankLong() { return tonaBankLong[sTonaBank]; }
const char* k4TonaBankNameAt(uint8_t b) { return tonaBankNames[b & 3]; }

// one count per step; percents clamp, enums wrap (a selector should never
// stick at its end - that reads as a dead knob)
void k4TonaAdjust(uint8_t i, int16_t counts) {
  if (i >= 32 || counts == 0) return;
  if (tonaMir[i]) return;                // mirrors never store
  int v = (int)sTona[i] + (counts > 0 ? 1 : -1);
  int mx = (int)tonaMax[i];
  if (mx == 0) return;
  if (mx >= 100) {                       // percent: clamp
    if (v < 0) v = 0;
    if (v > mx) v = mx;
  } else {                               // enum: wrap
    if (v < 0) v = mx;
    if (v > mx) v = 0;
  }
  sTona[i] = (uint8_t)v;
}

const char* k4TonaLabel(uint8_t i) {
  static char buf[8];
  if (i >= 32) return "--";
  // a mirrored slot never stores the knob's own value, so read the control it
  // forwards to: the page must not show the neutral default under a knob that
  // has been moving something else (KEY C#, FSCALE ON, PHRASE AABA ...)
  switch (tonaMir[i]) {
    case 1: return keyRootName();
    case 2: return keyScaleName();
    case 3: return chordFScale() ? "ON" : "OFF";
    case 4: snprintf(buf, sizeof(buf), "%u", (unsigned)k4Knob(6));
            return buf;
    case 5: return k4Lead() ? "ON" : "OFF";
    case 6: return k4PhraseName();
    default: break;
  }
  uint8_t v = sTona[i];
  switch (i) {
    case 3: { static const char* const n[4] = { "NONE", "REL", "PAR",
                                                "DEG" };
              return n[v & 3]; }
    case 4: { static const char* const n[7] = { "1", "2", "3", "4", "5",
                                                "6", "7" };
              return n[v % 7]; }
    case 5:
    case 26: { snprintf(buf, sizeof(buf), "%uB", (unsigned)(v + 1));
               return buf; }
    case 19: { static const char* const n[3] = { "ROOT", "FREE", "STRICT" };
               return n[v % 3]; }
    case 24: { snprintf(buf, sizeof(buf), "%u", (unsigned)(v + 1));
               return buf; }
    case 28: { static const char* const n[5] = { "TRANS", "REVOI", "REORD",
                                                 "EXTND", "SUBST" };
               return n[v % 5]; }
    case 29: { static const char* const n[4] = { "FREE", "MIRR", "RESP",
                                                 "PAR" };
               return n[v & 3]; }
    case 30: { static const char* const n[3] = { "1", "2", "4" };
               return n[v % 3]; }
    default: break;
  }
  snprintf(buf, sizeof(buf), "%u", (unsigned)v);
  return buf;
}

// MOOD reads out as a word.  The knob stays a continuous bright/dark bias in
// scorePc - these bands are a LABEL on the same 0..100 value, not a selector.
// The ramp's two ends read the same way, one word each, so MOOD START WARM >
// MOOD END MIXED reads as "opens warm, closes neutral" on the row
static const char* moodWord(uint8_t m) {
  static const char* const t[5] = { "DARK", "COOL", "MIXED", "WARM", "LIGHT" };
  uint8_t b = (m >= 80) ? 4 : (m >= 60) ? 3 : (m >= 40) ? 2 : (m >= 20) ? 1 : 0;
  return t[b];
}

const char* k4MoodName()      { return moodWord(sKnob[0]); }
const char* k4MoodStartName() { return moodWord(sKnob[0]); }
const char* k4MoodEndName()   { return moodWord(sMoodEnd); }

// the ramp as ONE readout for the header: two different ends read as an arc
// ("DARK > LIGHT"), so a ramped phrase announces itself while it is being
// dialled instead of naming just the end that moved.  The ends share a word
// when they sit in the same band - a two-unit move is not an arc anyone can
// hear - so that case stays the plain single word rather than "LIGHT >
// LIGHT".  The buffer is static because the header copies the string it is
// handed (headerAnnounce builds its own message)
const char* k4MoodArcName() {
  static char b[16];                    // "LIGHT > LIGHT" = 13 + NUL
  const char* s = moodWord(sKnob[0]);
  const char* e = moodWord(sMoodEnd);
  if (strcmp(s, e) == 0) return s;
  snprintf(b, sizeof(b), "%s > %s", s, e);
  return b;
}

// ---------------------------------------------------------------------------
// EMB row (NEXT tap): OPEN / LAND - where the phrase may begin and how hard
// the planned landing is.  Both are SCALES in scorePc, never vetoes: a step
// whose whole candidate set would be blocked falls back to the soft score
// instead of falling silent, which is the one way a hard constraint can break
// a generated pattern.  The state itself is declared beside moodAt, above
// scorePc, which is what reads it
// ---------------------------------------------------------------------------
void k4OpenAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sOpenRes);
  if (!step) return;
  int v = ((int)sOpen + (int)step) & 3;      // four states, wrapped
  if ((uint8_t)v == sOpen) return;
  sOpen = (uint8_t)v;
  k4Refresh();
}
const char* k4OpenName() { return openName[sOpen & 3]; }

void k4LandAdjust(int16_t counts) {
  int16_t step = encStepN(counts, &sLandRes, 24);   // two states, wrapped
  if (!step) return;
  sLandHard = (uint8_t)((sLandHard + step) & 1);
  k4Refresh();
}
const char* k4LandName() { return landName[sLandHard & 1]; }

// ---------------------------------------------------------------------------
// embellish menu (NEXT tap opens it, the encoder row shows EMB / PLACE)
// ---------------------------------------------------------------------------
void k4EmbMenuSet(bool on) { sEmbMenu = on; }
bool k4EmbMenu()           { return sEmbMenu; }

void k4EmbModeAdjust(int16_t counts) {
  if (!counts) return;
  int m = (int)sEmbMode + (int)counts;
  m %= 3;                       // off / pass / pass + sub, wraps
  if (m < 0) m += 3;
  sEmbMode = (uint8_t)m;
}

uint8_t k4EmbMode() { return sEmbMode; }

const char* k4EmbModeName() {
  static const char* n[3] = { "OFF", "PASS", "P+S" };
  return n[sEmbMode < 3 ? sEmbMode : 0];
}

void k4EmbPlaceAdjust(int16_t counts) {
  if (counts) sEmbPlace = (counts > 0) ? 1 : 0;   // CW = dist, CCW = odd
}

uint8_t k4EmbPlace() { return sEmbPlace; }

const char* k4EmbPlaceName() {
  return sEmbPlace ? "DIST" : "ODD";
}

// ---------------------------------------------------------------------------
// HARM settings (EMB menu ENC3/ENC4)
// ---------------------------------------------------------------------------
// ENC3 picks the HARM source: BASS = treat each step's lowest note as a bass
// line (Mode A, root-weighted consonance), ARP = treat the step notes as arp
// tones (Mode B, any chord tone fits).  ENC4 forces a hold whenever the bass
// repeats a note, independent of the MOTION knob.
void k4HarmInputAdjust(int16_t counts) {
  if (counts) sHarmInput = (counts > 0);        // CW = arp, CCW = bass
}
bool k4HarmInput() { return sHarmInput; }
const char* k4HarmInputName() { return sHarmInput ? "ARP" : "BASS"; }

void k4HarmHoldAdjust(int16_t counts) {
  if (counts) sHarmHold = (counts > 0);         // CW = on, CCW = off
}
bool k4HarmHold() { return sHarmHold; }
const char* k4HarmHoldName() { return sHarmHold ? "ON" : "OFF"; }

// ---------------------------------------------------------------------------
// HARM F2 voicing bank (fixed choices; 4 counts = 1 step, clamped, no wrap)
// ---------------------------------------------------------------------------
void k4HarmShapeAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sHarmRes[0]);
  if (!step) return;
  int v = (int)sHarmShape + (int)step;
  if (v < 0) v = 0;
  if (v > 2) v = 2;
  sHarmShape = (uint8_t)v;
}
const char* k4HarmShapeName() {
  static const char* n[3] = { "Close", "Open", "Drop" };
  return n[sHarmShape % 3];
}

void k4HarmSizeAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sHarmRes[1]);
  if (!step) return;
  int v = (int)sHarmSize + (int)step;
  if (v < 0) v = 0;
  if (v > 2) v = 2;
  sHarmSize = (uint8_t)v;
}
const char* k4HarmSizeName() {
  static const char* n[3] = { "Triad", "7th", "9th" };
  return n[sHarmSize % 3];
}

void k4HarmSpreadAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sHarmRes[2]);
  if (!step) return;
  int v = (int)sHarmSprd + (int)step;
  if (v < 0) v = 0;
  if (v > 3) v = 3;
  sHarmSprd = (uint8_t)v;
}
uint8_t k4HarmSpread() { return sHarmSprd; }

void k4HarmInvAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sHarmRes[3]);
  if (!step) return;
  int v = (int)sHarmInv + (int)step;
  if (v < 0) v = 0;
  if (v > HARM_INV_BASS) v = HARM_INV_BASS;
  sHarmInv = (uint8_t)v;
}
const char* k4HarmInvName() {
  static const char* n[5] = { "Nat", "1st", "2nd", "3rd", "Bass" };
  return n[sHarmInv % 5];
}

// ---------------------------------------------------------------------------
// embellishment encoders (PREV hold: EN5-8)
// ---------------------------------------------------------------------------
void k4EmbSubProbAdjust(int16_t counts) {
  int v = (int)sEmbSubProb + (int)counts;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  if ((uint8_t)v != sEmbSubProb) {
    sEmbSubProb = (uint8_t)v;
  }
}

uint8_t k4EmbSubProb() { return sEmbSubProb; }

void k4EmbInvBiasAdjust(int16_t counts) {
  int v = (int)sEmbInvBias + (int)counts;
  if (v < 0) v = 0;
  if (v > 3) v = 3;
  if ((uint8_t)v != sEmbInvBias) {
    sEmbInvBias = (uint8_t)v;
  }
}

uint8_t k4EmbInvBias() { return sEmbInvBias; }

void k4EmbPassAmtAdjust(int16_t counts) {
  int v = (int)sEmbPassAmt + (int)counts;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  if ((uint8_t)v != sEmbPassAmt) {
    sEmbPassAmt = (uint8_t)v;
  }
}

uint8_t k4EmbPassAmt() { return sEmbPassAmt; }

void k4EmbColorAmtAdjust(int16_t counts) {
  int v = (int)sEmbColorAmt + (int)counts;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  if ((uint8_t)v != sEmbColorAmt) {
    sEmbColorAmt = (uint8_t)v;
  }
}

uint8_t k4EmbColorAmt() { return sEmbColorAmt; }

// ---------------------------------------------------------------------------
// control buttons
// ---------------------------------------------------------------------------
uint8_t k4StepMode() { return sStepMode; }
uint8_t k4StepModeNext() {
  sStepMode = (uint8_t)((sStepMode + 1) % 3);
  return sStepMode;
}
const char* k4StepModeName() {
  static const char* const n[3] = { "MANUAL", "AUDITION", "WRITE" };
  return n[sStepMode % 3];
}
bool k4StepAudition() { return sStepMode == 1; }
bool k4StepSounds()   { return sStepMode != 0; }
bool k4Write()        { return sStepMode != 1; }   // MANUAL and WRITE land
bool k4AutoToggle()  { sAuto = !sAuto; return sAuto; }
bool k4Auto()        { return sAuto; }
bool k4TonalityToggle() {
  sTonality = !sTonality;
  if (sTonality) sTonaBase = true;    // open on the composition row
  return sTonality;
}
bool k4Tonality()       { return sTonality; }
void k4TonalityDismiss() { sTonality = false; sTonaBank = 0; sTonaBase = true; }

// M1: one menu owns the encoder row, so opening this one closes the other two
bool k4EditMenuToggle() {
  k4EditMenuSet(!sEditMenu);
  return sEditMenu;
}
void k4EditMenuSet(bool on) {
  sEditMenu = on;
  if (on) {                      // one menu owns the row
    sTonality = false;
    sTonaBank = 0;
    sTonaBase = true;
    sEmbMenu = false;
  }
}
bool k4EditMenu()    { return sEditMenu; }
void k4EditDismiss() { sEditMenu = false; }

// TOOL: a selector wraps (never a dead end at either end), and every change
// re-ranks the proposals; Events calls k4Regenerate so the written pattern
// follows the new engine the way the plain row's knobs do
void k4ToolAdjust(int16_t counts) {
  int16_t step = encStep(counts, &sToolRes);
  if (!step) return;
  int v = (int)sTool + (int)step;
  if (v < 0) v = 0;                     // clamp: the tool does not wrap
  if (v > 3) v = 3;
  if ((uint8_t)v != sTool) {
    sTool = (uint8_t)v;
    k4Refresh();
  }
}

uint8_t k4Tool() { return sTool; }

const char* k4ToolName() {
  static const char* const n[4] = { "Viterbi", "Xenakis", "Operads",
                                    "Markov" };
  return n[sTool & 3];
}

const char* k4ComposeName() {
  static const char* const n[4] = { "COMPOSITION", "XENAKIS", "OPERADS",
                                    "MARKOV" };
  return n[sTool & 3];
}


// ---------------------------------------------------------------------------
// Xenakis' own composition sets (SIEVE / REGISTER / HARMONY / FORM)
// ---------------------------------------------------------------------------
// One 32-byte table, four banks of eight.  The base row reads eight of these
// slots (xenBaseMap), so the two rows are the same parameters seen twice and
// can never disagree.  DEFAULTS are the engine's pre-bank behaviour.
static const uint8_t xenMax[K4_SET_SLOTS] = {
  3, 15, 2, 2, 3, 11, 1, 2,
  3, 4, 6, 3, 2, 2, 3, 4,
  2, 0, 0, 0, 0, 0, 0, 0,
  3, 4, 3, 100, 100, 3, 1, 1,
  1, 12, 3, 3       // walk: 1ST/2ND, 0-12 semitones, 1-4 octaves, 4 laws
};
// mirror id: 0 stored, 1 KEY, 2 SCALE, 3 FSCALE, 5 GENRE, 6 CPX, 7 ERA,
// 8 SURP (the turn is forwarded, nothing is stored here)
static const uint8_t xenMir[K4_SET_SLOTS] = {
  0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0,
  0, 5, 6, 7, 8, 1, 2, 3,
  0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0
};
static const char* const xenNames[K4_SET_SLOTS] = {
  "Sieve Family", "Phase Length", "Phase Step", "Residue Classes",
  "Third Modulus", "Sieve Shift", "Complement", "Phase Reset",
  "Octave Rule", "Octave Offset", "Leap Limit", "Register Spread",
  "Voicing Shape", "Voicing Size", "Inversion", "Octave Ceiling",
  "Quality Source", "Genre", "Complexity", "Era", "Surprise", "Key",
  "Scale", "Force To Scale",
  "Harmonic Rate", "Bar Restatement", "Cell Length", "Rest Amount",
  "Rest End", "Register Arc", "Land On Tonic", "Hold Last Chord",
  "Walk Order", "Walk Step", "Elastic Barrier", "Distribution"
};
static const char* const xenBankNames[4] = { "SIEVE", "REGISTER", "HARMONY",
                                             "FORM" };
static const char* const xenBankLong[4] = { "Sieve", "Register", "Harmony",
                                            "Form" };
// the base row: four SIEVE shortcuts, GENRE (a HARMONY mirror), then the four
// DSS walk slots - the sieve says WHICH pitches, the walk says how they are
// crossed.  CPX/ERA/SURP moved off the row (they stay on the HARMONY bank),
// and CLASS/STEP stayed here because the sieve's shape is what the row edits
static const uint8_t xenBaseMap[8] = { 0, 1, 2, 17, 33, 32, 34, 35 };

static const char* xenLabel(uint8_t i) {
  static char b[8];
  switch (xenMir[i]) {                 // a mirror reads the live control
    case 1: return keyRootName();
    case 2: return keyScaleName();
    case 3: return chordFScale() ? "ON" : "OFF";
    case 5: return k4GenreName();
    case 6: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(4)); return b;
    case 7: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(5)); return b;
    case 8: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(6)); return b;
    default: break;
  }
  uint8_t v = sXen[i];
  switch (i) {
    case 0: { static const char* const n[4] = { "4&3", "4&5", "3&5", "4" };
              return n[v & 3]; }
    case 1: snprintf(b, sizeof(b), "%u", (unsigned)(v + 1)); return b;
    case 2: { static const char* const n[3] = { "x1", "x2", "x3" };
              return n[v % 3]; }
    case 3: snprintf(b, sizeof(b), "%u", (unsigned)(v + 1)); return b;
    case 4: { static const char* const n[4] = { "3", "5", "7", "11" };
              return n[v & 3]; }
    case 5: snprintf(b, sizeof(b), "%u", (unsigned)v); return b;
    case 6: return v ? "ON" : "OFF";
    case 7: { static const char* const n[3] = { "PAT", "BAR", "BEAT" };
              return n[v % 3]; }
    case 8: { static const char* const n[4] = { "ALT", "UP", "DOWN", "OFF" };
              return n[v & 3]; }
    case 9: snprintf(b, sizeof(b), "%+d", (int)v - 2); return b;
    case 10: if (v == 0) return "FREE";
             snprintf(b, sizeof(b), "%u", (unsigned)v); return b;
    case 11: snprintf(b, sizeof(b), "%uoct", (unsigned)v); return b;
    case 12: { static const char* const n[3] = { "CLOSE", "OPEN", "DROP" };
               return n[v % 3]; }
    case 13: { static const char* const n[3] = { "TRIAD", "7TH", "9TH" };
               return n[v % 3]; }
    case 14: { static const char* const n[4] = { "NAT", "1ST", "2ND", "3RD" };
               return n[v & 3]; }
    case 15: snprintf(b, sizeof(b), "%uoct", (unsigned)(4 + (v % 5))); return b;
    case 16: { static const char* const n[3] = { "GENRE", "DIAT", "FLIP" };
               return n[v % 3]; }
    case 32: { static const char* const n[2] = { "1ST", "2ND" };
               return n[v & 1]; }
    case 33: if (v == 0) return "OFF";
             snprintf(b, sizeof(b), "%u", (unsigned)v); return b;
    case 34: snprintf(b, sizeof(b), "%uoct", (unsigned)(v + 1)); return b;
    case 35: { static const char* const n[4] = { "UNIF", "CAUCHY", "LOGIST",
                                                 "GAUSS" };
               return n[v & 3]; }
    case 24: snprintf(b, sizeof(b), "%u", (unsigned)(v + 1)); return b;
    case 25: { static const char* const n[5] = { "FREE", "AABB", "ABAB",
                                                 "ABAC", "AABA" };
               return n[v % 5]; }
    case 26: snprintf(b, sizeof(b), "%uB", (unsigned)(v + 1)); return b;
    case 27: snprintf(b, sizeof(b), "%u%%", (unsigned)v); return b;
    case 28: snprintf(b, sizeof(b), "%u%%", (unsigned)v); return b;
    case 29: { static const char* const n[4] = { "FLAT", "CLIMB", "FALL",
                                                 "ARCH" };
               return n[v & 3]; }
    case 30: return v ? "TONIC" : "OFF";
    case 31: return v ? "HOLD" : "OFF";
    default: return "";
  }
}

// ---------------------------------------------------------------------------
// Operads' and Markov's own composition sets
// ---------------------------------------------------------------------------
// ARITY has three positions (2..4 beats): a one-beat rule was the same phrase
// as a two-beat one, so that position is gone.  ALGO has three (PART / FULL
// down / FULL up) - it no longer needs a second knob for the order.  CELLS' last
// two slots are idle: MOTION and TENS steer the Viterbi chain and this engine
// never asks it, so they were knobs that changed nothing.
static const uint8_t orpMax[32] = {
  5, 5, 2, 3, 1, 3, 2, 2,             // PATTERN (1..6 voices)
  3, 6, 11, 3, 3, 2, 0, 100,          // CELLS (slot 14 idle, 15 = REST END)
  0, 0, 0, 1, 1, 1, 2, 1,             // COMPOSE (KEY/SCALE/FSCALE mirror,
                                      // slot 20 = WALK MEM)
  1, 4, 3, 100, 3, 1, 4, 1            // FORM
};
static const uint8_t orpMir[32] = {
  0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0,
  1, 2, 3, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0
};
static const char* const orpNames[32] = {
  "Voices", "Graft Depth", "Rule Beats", "Rhythm Word", "Mirror Phrase",
  "Rest Stretch", "Degree Multiple", "Algorithm",
  "Cell Set", "Step Limit", "Degree Span", "Direction", "Colour Gate",
  "Voice Stack", "--", "Rest End",
  "Key", "Scale", "Force To Scale", "Mirror Rules", "Walk Memory",
  "Melody Voice", "Graft Beats", "Double Bass",
  "Harmonic Rate", "Bar Restatement", "Cell Length", "Rest Amount",
  "Register Arc", "Land On Tonic", "Final Tail", "Final Lift"
};
static const char* const orpBankNames[4] = { "PATTERN", "CELLS", "COMPOSE",
                                             "FORM" };
static const char* const orpBankLong[4] = { "Pattern", "Cells", "Compose",
                                            "Form" };
// the base row: four PATTERN shortcuts, then four CELLS ones - the operad has
// no style knobs of its own, so GENRE/MOOD/SURP stay on the chain engines
static const uint8_t orpBaseMap[8] = { 0, 1, 2, 3, 8, 9, 10, 11 };

static const uint8_t mrkMax[K4_SET_SLOTS] = {
  5, 100, 50, 4, 2, 2, 100, 100,      // CASCADE: levels, density, gamma,
                                      // barrier, multipliers, clock, ghost,
                                      // rest
  4, 6, 3, 2, 2, 3, 4, 3,             // REGISTER
  4, 4, 100, 0, 0, 0, 0, 2,           // HARMONY: OCT MIN, OCT MAX, REST END,
                                      // TENS/CPX/ERA/SURP mirrors, SPAN
                                      // (octaves 1-5: chordBuild reads 36-84)
  3, 4, 3, 3, 1, 1, 1, 2,             // FORM
  0, 0, 0, 0                          // GENRE mirror, unused
};
static const uint8_t mrkMir[K4_SET_SLOTS] = {
  0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 10, 6, 7, 8, 0,
  0, 0, 0, 0, 0, 0, 0, 0,
  5, 0, 0, 0
};
static const char* const mrkNames[K4_SET_SLOTS] = {
  "MSM Levels", "Density", "Renewal", "Barrier",
  "Multipliers", "MSM Clock", "Ghost Bias", "Rest Amount",
  "Octave Offset", "Leap Limit", "Register Spread", "Voicing Shape",
  "Voicing Size", "Inversion", "Octave Ceiling", "Intensity Spread",
  "Octave Minimum", "Octave Maximum", "Rest End", "Tension",
  "Complexity", "Era", "Surprise", "Span",
  "Harmonic Rate", "Bar Restatement", "Cell Length", "Register Arc",
  "Land On Tonic", "Hold Last Chord", "Final Fill", "Final Motif",
  "Genre", "--", "--", "--"
};
static const char* const mrkBankNames[4] = { "CASCADE", "REGISTER", "HARMONY",
                                             "FORM" };
static const char* const mrkBankLong[4] = { "Cascade", "Register", "Harmony",
                                            "Form" };
// LEVELS DENS GAMMA RATE | GENRE RESTEND TENS SURP.  GENRE sits on its own
// slot (32) now: it was HARMONY's ENC2, and that bank's ENC1 / ENC2 are the
// register window (OCT MIN / OCT MAX) instead, so the base row keeps the only
// GENRE the engine has while the bank shows the octaves
static const uint8_t mrkBaseMap[8] = { 0, 1, 2, 24, 32, 18, 19, 22 };

// mirrors: 1 KEY, 2 SCALE, 3 FSCALE, 4 MOTION, 5 GENRE, 6 CPX, 7 ERA,
// 8 SURP, 10 TENS (9 was the MOOD mirror, retired when the plain row's
// MOOD START / MOOD END took over)
bool k4ToolBanks(uint8_t tool) { return tool >= 1 && tool <= 3; }

// Xenakis holds 36 slots (its four banks plus the four DSS walk ones its base
// row reads); Operads and Markov hold 32, so their tables stay the smaller size
static uint8_t k4SetSlots(uint8_t tool) {
  return (tool == 2) ? 32 : K4_SET_SLOTS;
}

uint8_t k4Set(uint8_t tool, uint8_t i) {
  if (!k4ToolBanks(tool) || i >= k4SetSlots(tool)) return 0;
  if (tool == 1) return sXen[i];
  if (tool == 2) return sOrp[i];
  return sMrk[i];
}

uint8_t k4SetMirror(uint8_t tool, uint8_t i) {
  if (!k4ToolBanks(tool) || i >= k4SetSlots(tool)) return 0;
  if (tool == 1) return xenMir[i];
  if (tool == 2) return orpMir[i];
  return mrkMir[i];
}

// One value per STEP, not per count.  The old code stepped on the mere sign of
// the turn, and the panel's knobs are detentless AS5600s at 96 counts a turn:
// a nudge was already a couple of values and a turn crossed a three-state slot
// thirty times, so every Operads knob ran past its range before the hand had
// moved.  The step is counted per slot now, and its width makes one turn cover
// the slot's range: 24 counts for a 2-4 state enum (4 values a turn), 16 up to
// 8 states, 12 up to 16, 2 for a mid range and 1 count per unit for the 0-100
// ones, which want the same one-turn sweep as every wide dial on the panel.
static int16_t k4SetRes[3][K4_SET_SLOTS];   // leftover counts, per tool and slot

static int16_t k4SetWidth(uint8_t mx) {
  if (mx <= 3) return 24;
  if (mx <= 7) return 16;
  if (mx <= 15) return 12;
  if (mx <= 48) return 2;
  return 1;
}

void k4SetAdjust(uint8_t tool, uint8_t i, int16_t counts) {
  if (!k4ToolBanks(tool) || i >= k4SetSlots(tool) || counts == 0) return;
  if (k4SetMirror(tool, i)) return;
  uint8_t mx = (tool == 1) ? xenMax[i] : (tool == 2 ? orpMax[i] : mrkMax[i]);
  if (mx == 0) return;
  int16_t step = encStepN(counts, &k4SetRes[tool - 1][i], k4SetWidth(mx));
  if (step == 0) return;
  uint8_t *mem = (tool == 1) ? sXen : (tool == 2 ? sOrp : sMrk);
  int v = (int)mem[i] + (int)step;
  if (mx >= 100) {                        // a percentage: the ends are the ends
    if (v < 0) v = 0;
    if (v > (int)mx) v = (int)mx;
  } else {                                // a small enum: wraps round its values
    int span = (int)mx + 1;
    v %= span;
    if (v < 0) v += span;
  }
  mem[i] = (uint8_t)v;
}

const char* k4SetName(uint8_t tool, uint8_t i) {
  if (!k4ToolBanks(tool) || i >= k4SetSlots(tool)) return "--";
  if (tool == 1) return xenNames[i];
  if (tool == 2) return orpNames[i];
  return mrkNames[i];
}

uint8_t k4SetBaseSlot(uint8_t tool, uint8_t i) {
  if (!k4ToolBanks(tool) || i >= 8) return 0;
  if (tool == 1) return xenBaseMap[i];
  if (tool == 2) return orpBaseMap[i];
  return mrkBaseMap[i];
}

const char* k4SetBankNameAt(uint8_t tool, uint8_t b) {
  if (!k4ToolBanks(tool)) return k4TonaBankNameAt(b);
  b &= 3;
  if (tool == 1) return xenBankNames[b];
  if (tool == 2) return orpBankNames[b];
  return mrkBankNames[b];
}

const char* k4SetBankLongAt(uint8_t tool, uint8_t b) {
  if (!k4ToolBanks(tool)) return tonaBankLong[b & 3];
  b &= 3;
  if (tool == 1) return xenBankLong[b];
  if (tool == 2) return orpBankLong[b];
  return mrkBankLong[b];
}

const char* k4SetBankName(uint8_t tool) {
  return k4SetBankNameAt(tool, sTonaBank);
}
const char* k4SetBankLong(uint8_t tool) {
  return k4SetBankLongAt(tool, sTonaBank);
}

// --- per-tool value columns ------------------------------------------------
static const char* orpLabel(uint8_t i) {
  static char b[8];
  uint8_t v = sOrp[i];
  switch (i) {
    case 0:
    case 1:
    case 9:
    case 10:
    case 30: snprintf(b, sizeof(b), "%u", (unsigned)v); return b;
    case 2: snprintf(b, sizeof(b), "%u", (unsigned)(v + 2)); return b;  // 2..4
    case 3: { static const char* const n[4] = { "EVEN", "DOT", "SWING",
                                                 "SPARSE" };
              return n[v & 3]; }
    case 4:
    case 19:
    case 23: return v ? "ON" : "OFF";
    case 5: { static const char* const n[4] = { "NONE", "AS-IS", "x2",
                                                 "x3" };
              return n[v & 3]; }
    case 6: { static const char* const n[3] = { "x1", "x2", "x3" };
              return n[v % 3]; }
    case 7: { static const char* const n[3] = { "PART", "FULL DN",
                                                 "FULL UP" };
              return n[v % 3]; }
    case 8: { static const char* const n[4] = { "TURN", "WALK", "LEAP",
                                                 "PEDAL" };
              return n[v & 3]; }
    case 11: { static const char* const n[4] = { "UP", "DOWN", "ZIG",
                                                 "ARCH" };
               return n[v & 3]; }
    case 12: { static const char* const n[4] = { "OFF", "2ND", "TRIT",
                                                 "BOTH" };
               return n[v & 3]; }
    case 13: { static const char* const n[3] = { "CLOSE", "OPEN", "WIDE" };
               return n[v % 3]; }
    case 15: snprintf(b, sizeof(b), "%u%%", (unsigned)v); return b;
    case 20: return v ? "2ND" : "1ST";
    case 21: return v ? "TOP" : "ALL";
    case 22: { static const char* const n[3] = { "ALL", "ODD", "EVEN" };
               return n[v % 3]; }
    case 24: snprintf(b, sizeof(b), "%u", (unsigned)(v + 1)); return b;
    case 25: { static const char* const n[5] = { "FREE", "AABB", "ABAB",
                                                 "ABAC", "AABA" };
               return n[v % 5]; }
    case 26: snprintf(b, sizeof(b), "%uB", (unsigned)(v + 1)); return b;
    case 27: snprintf(b, sizeof(b), "%u%%", (unsigned)v); return b;
    case 28: { static const char* const n[4] = { "FLAT", "CLIMB", "FALL",
                                                 "ARCH" };
               return n[v & 3]; }
    case 29: return v ? "TONIC" : "OFF";
    case 31: return v ? "LIFT" : "OFF";
    default: return "--";             // an idle slot reads as idle
  }
}

static const char* mrkLabel(uint8_t i) {
  static char b[8];
  uint8_t v = sMrk[i];
  switch (i) {
    case 0: snprintf(b, sizeof(b), "%u", (unsigned)(v + 1)); return b;
    case 1:
    case 6:
    case 7: snprintf(b, sizeof(b), "%u%%", (unsigned)v); return b;
    case 2: snprintf(b, sizeof(b), "%u%%", (unsigned)(v + 1)); return b;
    case 3: { static const char* const n[5] = { "1.5", "2", "2.5", "3", "4" };
              return n[v % 5]; }
    case 4: { static const char* const n[3] = { "BINOM", "WIDE", "NARROW" };
              return n[v % 3]; }
    case 5: { static const char* const n[3] = { "STEP", "BEAT", "BAR" };
              return n[v % 3]; }
    case 8: snprintf(b, sizeof(b), "%+d", (int)v - 2); return b;
    case 9: if (v == 0) return "FREE";
            snprintf(b, sizeof(b), "%u", (unsigned)v); return b;
    case 10: snprintf(b, sizeof(b), "%uoct", (unsigned)v); return b;
    case 11: { static const char* const n[3] = { "CLOSE", "OPEN", "DROP" };
               return n[v % 3]; }
    case 12: { static const char* const n[3] = { "TRIAD", "7TH", "9TH" };
               return n[v % 3]; }
    case 13: { static const char* const n[4] = { "NAT", "1ST", "2ND", "3RD" };
               return n[v & 3]; }
    case 14: snprintf(b, sizeof(b), "%uoct", (unsigned)(4 + (v % 5))); return b;
    case 15: snprintf(b, sizeof(b), "%uoct", (unsigned)(v & 3)); return b;
    case 16:                                  // OCT MIN
    case 17: snprintf(b, sizeof(b), "%u", (unsigned)((v % 5) + 1)); return b;
    case 18: snprintf(b, sizeof(b), "%u%%", (unsigned)v); return b;
    case 23: snprintf(b, sizeof(b), "%uoct",
                      (unsigned)((v & 3) + 1)); return b;  // SPAN
    case 24: snprintf(b, sizeof(b), "%u", (unsigned)(v + 1)); return b;
    case 25: { static const char* const n[5] = { "FREE", "AABB", "ABAB",
                                                 "ABAC", "AABA" };
               return n[v % 5]; }
    case 26: snprintf(b, sizeof(b), "%uB", (unsigned)(v + 1)); return b;
    case 27: { static const char* const n[4] = { "FLAT", "CLIMB", "FALL",
                                                 "ARCH" };
               return n[v & 3]; }
    case 28: return v ? "TONIC" : "OFF";
    case 29: return v ? "HOLD" : "OFF";
    case 30: return v ? "ON" : "OFF";
    case 31: { static const char* const n[3] = { "OFF", "REPLAY", "INVERT" };
               return n[v % 3]; }
    default: return "";
  }
}

const char* k4SetLabel(uint8_t tool, uint8_t i) {
  static char b[8];
  if (!k4ToolBanks(tool) || i >= k4SetSlots(tool)) return "--";
  switch (k4SetMirror(tool, i)) {        // a mirror reads the live control
    case 1: return keyRootName();
    case 2: return keyScaleName();
    case 3: return chordFScale() ? "ON" : "OFF";
    case 4: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(2)); return b;
    case 5: return k4GenreName();
    case 6: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(4)); return b;
    case 7: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(5)); return b;
    case 8: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(6)); return b;
    case 10: snprintf(b, sizeof(b), "%u", (unsigned)k4Knob(1)); return b;
    default: break;
  }
  if (tool == 1) return xenLabel(i);
  if (tool == 2) return orpLabel(i);
  return mrkLabel(i);
}

// the three engines' rest DIRECTION: FORM's REST is where the phrase opens,
// and one more slot is where it closes - the same two-ended readout the MOOD
// pair has, so a ramped silence reads as one arc instead of two numbers
bool k4IsRestSlot(uint8_t tool, uint8_t slot) {
  if (tool == 1) return slot == 27 || slot == 28;   // FORM REST / REST END
  if (tool == 2) return slot == 27 || slot == 15;   // FORM REST / CELLS end
  if (tool == 3) return slot == 7 || slot == 18;    // CASCADE REST / HARMONY
  return false;
}
const char* k4RestArcName(uint8_t tool) {
  static char b[12];                       // "100 > 100" = 9 + NUL
  uint8_t a = 0, e = 0;
  if (tool == 1)      { a = sXen[27]; e = sXen[28]; }
  else if (tool == 2) { a = sOrp[27]; e = sOrp[15]; }
  else if (tool == 3) { a = sMrk[7];  e = sMrk[18]; }
  else return "";
  if (a == e) {
    snprintf(b, sizeof(b), "%u", (unsigned)a);
    return b;
  }
  snprintf(b, sizeof(b), "%u > %u", (unsigned)a, (unsigned)e);
  return b;
}

bool k4LeadToggle()  { sLead = !sLead; k4Refresh(); return sLead; }
bool k4Lead()        { return sLead; }
void k4HoldSet(bool on) { sHold = on; }
bool k4Hold()        { return sHold; }

// ---------------------------------------------------------------------------
// focus and locks
// ---------------------------------------------------------------------------
uint8_t k4Focus() { return sFocus; }

void k4FocusSet(uint8_t step) {
  int L = seqPatLen();
  if (L > 0 && (int)step >= L) step = (uint8_t)(L - 1);
  if (step > 63) step = 63;
  sFocus = step;
  sChain = false;              // a focus move re-anchors on the stored steps
  histRebuild();
  seqStepViewFollow(sFocus);
  k4Refresh();
  k4Announce();
}

void k4FocusStep(int8_t delta) {
  int L = seqPatLen();
  if (L <= 0) return;
  int f = (int)sFocus + (int)delta;
  f %= L;
  if (f < 0) f += L;
  sFocus = (uint8_t)f;
  sChain = false;
  histRebuild();
  seqStepViewFollow(sFocus);
  k4Refresh();
  k4Announce();
}

bool k4Locked(uint8_t step) {
  if (step >= 64) return false;
  return (sLock >> step) & 1u;
}

bool k4LockToggle(uint8_t step) {
  if (step >= 64) return false;
  sLock ^= (uint64_t)1 << step;
  k4Refresh();       // the walk skips locks: the proposals can shift
  return k4Locked(step);
}

// ---------------------------------------------------------------------------
// gesture: press sounds the proposal, commit writes the focus
// ---------------------------------------------------------------------------
int k4KeyOn(uint8_t kidx) {
  if (kidx >= 12 || sRank[kidx] < 0) return -1;
  uint8_t root = (uint8_t)(12 * keyOctave() + 24 + kidx);
  int r = chordKey4Press(kidx, root, sQual[kidx], sExtBits[kidx], sInv[kidx]);
  if (r >= 0) {
    // chain the progression: from here the proposals follow THIS chord, so
    // repeated presses walk a sequence by ear (audition, HOLD or locked)
    const uint8_t *nt = chordNotes();
    uint8_t n = chordCount();
    if (n) {
      sChainDeg = decodeChord(nt, n, &sChainRoot, &sChainQ);
      sChainBass = (uint8_t)(nt[0] % 12);
      sChainSd = sSd[kidx];       // the proposal's SD target, if it was one
      sChain = true;
      histPush(sChainRoot, sChainQ);   // the walk the header shows
    }
  }
  return r;
}

void k4BucketFor(uint8_t kidx) {
  if (kidx >= 12 || sRank[kidx] < 0) return;
  chordKey4Bucket(sQual[kidx], sExtBits[kidx], sInv[kidx]);
}

void k4GestureEnd() {
  chordKey4Clear();
  k4Refresh();      // the chain now points past the chord just heard
  k4Announce();
}

static void focusAdvance() {
  int L = seqPatLen();
  if (L <= 0) return;
  uint8_t start = sFocus;
  do {
    sFocus = (uint8_t)((sFocus + 1) % L);
  } while (k4Locked(sFocus) && sFocus != start);
  sChain = false;    // the written chord sits before the focus again
  seqStepViewFollow(sFocus);
}

int k4KeyCommitted() {
  if (k4StepAudition() || sHold) return 1;  // AUDITION only, never lands
  if (k4Locked(sFocus)) return -1;          // locked: nothing lands
  const uint8_t *nt = chordNotes();
  uint8_t n = chordCount();
  if (n == 0) return -1;
  stepSnapshotTake();                       // undo remembers this gesture
  sRegenSnap = false;                       // ...and ends any tweak burst
  if (stepChordWrite(sFocus, nt, n) < 0) return -1;
  if (sAuto) focusAdvance();
  k4Refresh();
  return 0;
}

// ---------------------------------------------------------------------------
// generation: M3 applies it, F1 reseeds + applies, M3 held undoes
// ---------------------------------------------------------------------------
// PASS+SUB substitution: one degree swapping another in the main
// progression - I->iii, ii->IV, iii->I, IV->ii, V->bVII, vi->IV,
// bVII->V (degree space; the swap lands on that degree's pitch class)
static const uint8_t subSw[7] = {2, 3, 0, 1, 6, 3, 4};

// TONALITY voicing knobs (bank 3) shape what M3 WRITES: DOUBL adds or prunes
// a doubled root, SPREAD pushes the top voice out (or pulls it in), LEAP
// clamps the widest gap between adjacent voices.  Defaults (FREE / 50 / 50)
// leave the built chord exactly as chordBuild returned it
static uint8_t k4VoiceShape(uint8_t *nt, uint8_t n) {
  if (n < 3 || n > 7) return n;
  if (sTona[19] == 0 && n < 6) {            // ROOT: double it an octave up
    if (nt[0] + 12 <= 127) nt[n++] = (uint8_t)(nt[0] + 12);
  } else if (sTona[19] == 2) {              // STRICT: one of each pitch class
    uint8_t out[8], k = 0;
    for (uint8_t i = 0; i < n; i++) {
      bool dup = false;
      for (uint8_t j = 0; j < k; j++)
        if ((out[j] % 12) == (nt[i] % 12)) { dup = true; break; }
      if (!dup) out[k++] = nt[i];
    }
    for (uint8_t i = 0; i < k; i++) nt[i] = out[i];
    n = k;
  }
  // SPREAD: 50 keeps the close voicing, high opens the top octave, low folds
  if (sTona[23] >= 70 && nt[n - 1] + 12 <= 127) nt[n - 1] += 12;
  else if (sTona[23] <= 30 && n >= 4 && nt[n - 1] - nt[0] > 12)
    nt[n - 1] -= 12;
  // LEAP: 50 leaves the built voicing alone, above it packs the voices
  // tighter (12 semitones at 51 down to 4 at 100), below it does nothing -
  // a chord the engine built is never widened by a strictness knob
  if (sTona[18] > 50) {
    uint8_t lim = (uint8_t)(12u - (uint32_t)(sTona[18] - 50u) * 8u / 50u);
    for (uint8_t i = 1; i < n; i++) {
      while (nt[i] > nt[i - 1] + lim && nt[i] >= 12) nt[i] -= 12;
    }
  }
  return n;
}

// MODULATION PLAN (bank 1): the tail of the pattern is restated in another
// key - every tone moves by the same interval, so qualities, inversions and
// the voicing the generator chose all survive.  RELATIVE moves to the
// relative minor/major (-3), DEGREE to the target degree, PARALLEL keeps the
// tonic and flips the mode colour instead (the same key, the other mode)
static void applyModulation(int L) {
  uint8_t plan = sTona[3];
  if (plan == 0 || L < 24) return;
  uint8_t span = (uint8_t)(sTona[5] + 1);        // 1..4 bars
  int from = (4 - span) * 16;
  if (from < 0) from = 0;
  if (from >= L) return;
  int off = 0;
  if (plan == 1) off = -3;                       // RELATIVE
  else if (plan == 3) {                          // DEGREE
    uint8_t tg = sTona[4] % 7;
    off = (int)sFw[tg] - (int)sFw[0];
    if (off > 6) off -= 12;
    if (off < -6) off += 12;
  }
  for (int st = from; st < L; st++) {
    uint8_t n = 0;
    const uint8_t *nt = stepChordAt((uint8_t)st, &n);
    if (!nt || n == 0 || n > 8) continue;
    uint8_t out[8];
    if (plan == 2) {                             // PARALLEL: flip the mode
      uint8_t r = 0, q = 0;
      decodeChord(nt, n, &r, &q);
      uint8_t nq = (q == CHORD_Q_MAJ) ? CHORD_Q_MIN
                 : (q == CHORD_Q_MIN) ? CHORD_Q_MAJ : q;
      if (nq == q) continue;
      uint8_t built = chordBuild((uint8_t)(12 * keyOctave() + 24 + (r % 12)),
                                 nq, 0, 0, out);
      if (built) stepChordWrite((uint8_t)st, out, built);
      continue;
    }
    if (off == 0) continue;
    for (uint8_t i = 0; i < n; i++) {
      int v = (int)nt[i] + off;
      if (v < 0) v = 0;
      if (v > 127) v = 127;
      out[i] = (uint8_t)v;
    }
    stepChordWrite((uint8_t)st, out, n);
  }
}

// ---------------------------------------------------------------------------
// TOOL (M1 menu ENC7): who writes the pattern
// ---------------------------------------------------------------------------
// PROGRESSION (0) is the genre chain in k4ApplyBody below.  The other three
// are alternate engines over the SAME framework (current KEY + SCALE) and the
// same write path, so locks, the undo slot, F1 and the M2 pages behave exactly
// as they do for the chain.  Each one owns the M2 composition row (its own
// eight knobs, ENC_KEY4_XEN/_ORP/_MRK) and keeps the four banks on F1..F4:
//   XENAKIS      pitch classes come from a modulo sieve (two residue classes
//                over the twelve) whose family, phase length, octave rule and
//                quality source sit on its row; the register jumps with the
//                sieve's phase, so the sieve shapes more than the roots
//   OPERADS      the operad of multi-patterns (Giraudo, arXiv:2104.12432):
//                DEPTH rules grafted m := m o_i r into V voices, every beat's
//                degrees spelling the chord it writes (see opdBody below)
//   MARKOV       a binomial cascade over the bar (a step's level = how many of
//                its DEPTH bits are the loud half) decides which steps sound
//                and in which octave; DENS and REG sit on its row, and the
//                chain still picks the chords

// OPERADS pad layout: SHAPE lays the stack out (0 open = the top voice an
// octave up, the shape this engine always had; 1 close = the plain stack;
// 2 drop-2 = the second voice from the top down), INV rotates the bass seat,
// SPREAD lifts everything above the bass by N octaves.  A move that would
// leave 0..127 is skipped, so a high pad keeps its voicing instead of folding.
static void noteSort(uint8_t *nt, uint8_t n) {
  for (uint8_t i = 1; i < n; i++) {
    uint8_t k = nt[i];
    int j = (int)i - 1;
    while (j >= 0 && nt[j] > k) { nt[j + 1] = nt[j]; j--; }
    nt[j + 1] = k;
  }
}

static void padShape(uint8_t *nt, uint8_t n, uint8_t shape, uint8_t inv,
                     uint8_t spread) {
  if (n < 2) return;
  if (shape == 0) {                       // open: the top voice up an octave
    if (nt[n - 1] + 12 <= 127) nt[n - 1] = (uint8_t)(nt[n - 1] + 12);
  } else if (shape == 2 && n >= 3) {      // drop-2
    if (nt[n - 2] >= 12) nt[n - 2] = (uint8_t)(nt[n - 2] - 12);
  }
  noteSort(nt, n);
  for (uint8_t v = 0; v < (uint8_t)(inv % n); v++) {   // INV: bass climbs
    uint8_t low = nt[0];
    if (low + 12 > 127) break;
    for (uint8_t i = 0; i + 1 < n; i++) nt[i] = nt[i + 1];
    nt[n - 1] = (uint8_t)(low + 12);
    noteSort(nt, n);
  }
  if (spread) {                           // SPREAD: open the stack up
    bool fits = true;
    for (uint8_t i = 1; i < n; i++)
      if (nt[i] + 12 * spread > 127) fits = false;
    if (fits)
      for (uint8_t i = 1; i < n; i++)
        nt[i] = (uint8_t)(nt[i] + 12 * spread);
    noteSort(nt, n);
  }
}

// MSM draws: a unit-interval number from the pattern seed, so the same seed
// replays the same score with no state beyond the multipliers themselves
static float msmUnit(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = hash32(a ^ (b * 0x9E3779B9u) ^ (c * 0x85EBCA6Bu));
  return (float)(h >> 8) / 16777216.0f;
}

// add one voice to a pad: kept sorted, deduped, never past CHORD_N or 127
static uint8_t padAdd(uint8_t *nt, uint8_t n, uint8_t note) {
  if (n >= 8 || note > 127) return n;
  for (uint8_t i = 0; i < n; i++) if (nt[i] == note) return n;
  nt[n++] = note;
  noteSort(nt, n);
  return n;
}

// bar restatement (the AABB/ABAB/ABAC/AABA maps the chain uses) at CELL-bar
// granularity: a bar whose letter already played replays the bar that carried
// it.  The alternate engines' FORM banks share it.
static void barRestate(uint8_t rep, uint8_t cell, int L) {
  if (!rep || L < 32) return;
  static const char *const pm[5] = { "", "AABB", "ABAB", "ABAC", "AABA" };
  const char *map = pm[rep % 5];
  int nb = L / 16;
  if (nb > 4) nb = 4;
  if (cell < 1) cell = 1;
  int nblk = nb / cell;
  if (nblk < 1) nblk = 1;
  int8_t srcBlk[4] = { -1, -1, -1, -1 };
  for (int b = 1; b < nblk; b++)
    for (int i = 0; i < b; i++)
      if (map[i & 3] == map[b & 3]) { srcBlk[b] = (int8_t)i; break; }
  for (int b = 0; b < nblk; b++) {
    if (srcBlk[b] < 0) continue;
    for (int bar = b * cell; bar < (b + 1) * cell && bar < nb; bar++) {
      int srcBar = srcBlk[b] * cell + (bar - b * cell);
      if (srcBar >= nb) break;
      for (int s = 0; s < 16; s++) {
        int dst = bar * 16 + s, src = srcBar * 16 + s;
        if (dst >= L || src >= L) break;
        if (k4Locked((uint8_t)dst)) continue;
        uint8_t n = 0;
        const uint8_t *nt = stepChordAt((uint8_t)src, &n);
        if (!nt || n == 0) continue;
        stepChordWrite((uint8_t)dst, nt, n);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// OPERADS: the operad of multi-patterns (Giraudo, arXiv:2104.12432)
// ---------------------------------------------------------------------------
// The tool is the algebra itself, not an analogy to it.  A multi-pattern is V
// voices (rows) over one rhythm word; a graft m := m o_i r draws a rule r and
// composes it into beat i, which (a) adds beat i's degree to every degree of
// the rule (the degree operad DP) and (b) puts the rule's whole word where the
// i-th beat was (the rhythm operad RP).  Each beat's V degrees then become the
// chord written to that step, so the harmony is what the composition says it
// is rather than a chord symbol chosen afterwards, and the phrase is the tree
// of rules the operad built.  Operads.h holds the law; this file draws the
// rules and reads the beats out onto the pattern.
//
// Slot map (sOrp, four banks of eight):
//   PATTERN  VOICES DEPTH ARITY RHYTHM MIRROR STRETCH DEGMULT ALGO
//   CELLS    SET STEP SPAN DIR COLOUR VOICE -- --
//   COMPOSE  [KEY] [SCALE] [FSCALE] RULEMIR -- MELODY GRAFT DOUBL
//   FORM     RATE REPEAT CELL REST ARC LAST TAIL LIFT
// Bracketed slots mirror a control that lives elsewhere and forward the turn.
// The idle slots are idle on purpose: MOTION and TENS only steer the Viterbi
// chain, which this engine never asks, and ORDER is gone - ALGO carries the
// order as its second and third state, so there is no knob for an order that
// only exists in one mode.
//
// Three knobs still only bite in one mode, and both the banks and the manual
// say which: ALGO shapes the DEPTH rounds (no rounds at DEPTH 0), MELODY and
// COLOUR need VOICES 2 or more (one voice has no row and no interval to
// choose between), and STRETCH needs rests, which EVEN's one-cell beats do not
// have.  REPEAT/CELL need a pattern of two bars or more, and TAIL needs steps
// left after the last chord, so it only bites under RATE > 1 or a REST amount.

static opd::Multi sMp;      // the phrase being built (RAM)
static opd::Multi sRule;    // the rule being grafted

// a degree's note in octave `oct`: the framework's own scale steps, so the
// phrase moves in the key's scale and never in raw semitones
static int opdNote(int deg, int oct) {
  int o = deg / 7, step = deg % 7;
  if (step < 0) { step += 7; o--; }
  int note = 12 * oct + 24 + (int)sFw[step] + 12 * o;
  while (note > 127) note -= 12;
  while (note < 0) note += 12;
  return note;
}

// one beat -> the chord its V degrees spell (unisons collapse, not double)
static uint8_t opdChord(const opd::Multi &m, uint8_t beat, int oct,
                        uint8_t *notes, bool doub) {
  uint8_t n = 0;
  for (uint8_t v = 0; v < m.voices && n < 8; v++) {
    int note = opdNote((int)m.deg[v][beat], oct);
    bool have = false;
    for (uint8_t i = 0; i < n; i++) if ((int)notes[i] == note) have = true;
    if (!have) notes[n++] = (uint8_t)note;
  }
  noteSort(notes, n);
  if (doub && n && n < 8) {                  // DOUBL: the bass an octave up
    int note = (int)notes[0] + 12;
    if (note <= 127) {
      bool have = false;
      for (uint8_t i = 0; i < n; i++) if ((int)notes[i] == note) have = true;
      if (!have) { notes[n++] = (uint8_t)note; noteSort(notes, n); }
    }
  }
  return n;
}

// the engine: compose rules into the unit, then read the beats onto the steps
static int opdBody(int L) {
  // the knobs, in the operad's terms (Operads.h holds the law)
  opd::Params p;
  p.voices  = (uint8_t)((sOrp[0] % 6) + 1);   // 1..6 stacked rows
  p.nest    = (uint8_t)(sOrp[1] % 6);
  p.arity   = (uint8_t)(sOrp[2] + 2);        // 2..4 beats
  p.fam     = sOrp[3] & 3;
  p.mirror  = (sOrp[4] & 1) != 0;
  p.beta    = sOrp[5] & 3;
  p.alpha   = (uint8_t)((sOrp[6] % 3) + 1);
  uint8_t algo = (uint8_t)(sOrp[7] % 3);   // PART / FULL down / FULL up
  p.full    = algo != 0;
  p.set     = sOrp[8] & 3;
  p.stepMax = (uint8_t)((sOrp[9] % 7) + 1);
  p.span    = (uint8_t)((sOrp[10] % 12) + 1);
  p.dir     = sOrp[11] & 3;
  p.colour  = sOrp[12] & 3;
  p.vox     = sOrp[13] % 3;
  p.ruleMir = (sOrp[19] & 1) != 0;
  p.orderUp = algo == 2;
  p.melody  = sOrp[21] & 1;
  p.graft   = sOrp[22] % 3;
  p.mem     = sOrp[20] & 1;      // WALK MEM: 1ST or 2ND order cells
  bool    doub  = (sOrp[23] & 1) != 0;
  uint8_t rate  = (uint8_t)(sOrp[24] + 1);
  uint8_t arc   = sOrp[28] & 3;
  uint8_t lastT = sOrp[29] & 1;
  uint8_t tail  = (uint8_t)(sOrp[30] % 5);
  uint8_t lift  = sOrp[31] & 1;

  // the phrase's word covers the pattern one cell per step, so the pattern's
  // length decides how many chords it carries and the rhythm family how many
  // steps each one lasts (a short phrase stretched over 64 steps was the old
  // behaviour: two chords and no movement)
  opd::build(sMp, sRule, p, (uint16_t)L, sSeed);

  int written = 0;
  int lastPos = -1, lastN = 0;
  uint8_t lastNotes[8];
  int holdN = 0;
  uint8_t holdNotes[8];
  int qtr = L / 4;
  if (qtr < 1) qtr = 1;
  for (int st = 0; st < L; st++) {
    if (k4Locked((uint8_t)st)) continue;
    if (rate > 1 && (st % rate) != 0 && holdN) {   // RATE holds the chord
      if (stepChordWrite((uint8_t)st, holdNotes, holdN) >= 0) written++;
      continue;
    }
    int cell = st;
    if (cell >= (int)sMp.cells) cell = (int)sMp.cells - 1;   // the word ended
    int beat = opd::beatOfCell(sMp, cell);
    if (beat < 0) continue;                        // the word's lead-in rest
    // REST -> REST END: the phrase's silence is a DIRECTION, read at this
    // step's own place in the pattern (k4Ramp, the mood pair's line)
    uint8_t restNow = k4Ramp((uint8_t)st, sOrp[27], sOrp[15]);
    if (restNow &&
        (hash32(sSeed ^ ((uint32_t)st << 5) ^ 0x51ED270Bu) % 100u) < restNow)
      continue;
    int oct = (int)keyOctave();
    if (arc == 1 && st >= L / 2) oct++;            // CLIMB
    else if (arc == 2 && st >= L / 2) oct--;       // FALL
    else if (arc == 3 && st >= L / 2 && st < L / 2 + qtr) oct++;  // ARCH
    uint8_t notes[8];
    uint8_t n = opdChord(sMp, (uint8_t)beat, oct, notes, doub);
    if (!n) continue;
    if (stepChordWrite((uint8_t)st, notes, n) < 0) continue;
    written++;
    holdN = n;
    for (uint8_t i = 0; i < n; i++) holdNotes[i] = notes[i];
    lastPos = st;
    lastN = n;
    for (uint8_t i = 0; i < n; i++) lastNotes[i] = notes[i];
  }
  // FORM: the bar map, the tonic landing, then the tail / lift
  barRestate(sOrp[25] % 5, (uint8_t)(sOrp[26] + 1), L);
  if (lastT && L > 0) {
    opd::Multi ton;                    // the tonic in this voicing
    opd::rule(ton, p, 1, 0);
    uint8_t out[8];
    uint8_t n = opdChord(ton, 0, (int)keyOctave(), out, doub);
    if (n && !k4Locked((uint8_t)(L - 1)))
      stepChordWrite((uint8_t)(L - 1), out, n);
  }
  if (lastPos >= 0 && lastN) {
    if (lift) {                        // LIFT: the final chord an octave up
      bool fits = true;
      for (uint8_t i = 0; i < lastN; i++)
        if (lastNotes[i] + 12 > 127) fits = false;
      if (fits)
        for (uint8_t i = 0; i < lastN; i++)
          lastNotes[i] = (uint8_t)(lastNotes[i] + 12);
    }
    int endSt = lastPos + 1 + tail * 16;          // TAIL: hold it longer
    if (endSt > L) endSt = L;
    for (int st = lastPos + 1; st < endSt; st++) {
      if (k4Locked((uint8_t)st)) continue;
      stepChordWrite((uint8_t)st, lastNotes, lastN);
    }
  }
  return written;
}

// ---------------------------------------------------------------------------
// Xenakis' stochastic half: the DSS pitch walk
// ---------------------------------------------------------------------------
// Xenakis' sieves fix the SET of pitches; his stochastic synthesis (DSS, the
// method behind GENDY3) decides how the set is crossed - a breakpoint is
// displaced every period by a random walk, scaled by a step size and folded
// back inside a pair of elastic barriers (Radna, "Dynamic Stochastic Wavetable
// Synthesis", DAFx23, section 2.3; the Xenos plug-in adds first- and
// second-order memory and a choice of laws).  Here the sieve is the quantiser
// the walk is read through - the part a Scala scale plays in Xenos.
// (the draws, the reflection and the sieve read live in XenWalk.h so
// tools/xen_walk_test.cpp can check them without a board)

static int k4ToolBody(int L) {
  int written = 0;
  buildFw();
  if (sTool == 1) {                        // XENAKIS: modulo sieve
    // its own four banks (SIEVE / REGISTER / HARMONY / FORM); the base row
    // reads eight of these slots, so both rows are the same parameters
    uint8_t fam    = sXen[0] & 3;                 // SIEVE family template
    uint8_t phaseN = (uint8_t)(sXen[1] + 1);      // steps per phase
    uint8_t pStep  = (uint8_t)(sXen[2] % 3 + 1);  // phase advance x1..x3
    uint8_t classes = (uint8_t)(sXen[3] % 3 + 1); // conditions ANDed
    static const uint8_t famM1[4] = { 4, 4, 3, 4 };
    static const uint8_t famM2[4] = { 3, 5, 5, 0 };
    static const uint8_t modN[4]  = { 3, 5, 7, 11 };
    uint8_t mod3 = modN[sXen[4] & 3];             // third condition's modulus
    uint8_t m1 = famM1[fam];
    uint8_t m2 = famM2[fam] ? famM2[fam] : mod3;  // the single sieve takes it
    uint8_t shift = (uint8_t)(sXen[5] % 12);      // rotate the whole sieve
    bool    invert = (sXen[6] & 1) != 0;          // COMPLEMENT: play the holes
    uint8_t reset = (uint8_t)(sXen[7] % 3);       // PAT / BAR / BEAT
    uint8_t octR  = sXen[8] & 3;                  // ALT / UP / DOWN / OFF
    int     octOff = (int)(sXen[9] & 7) - 2;      // -2..+2 octaves
    uint8_t leap  = (uint8_t)(sXen[10] % 7);      // 0 = free
    uint8_t spread = sXen[11] & 3;
    uint8_t shape = sXen[12] % 3;                 // CLOSE / OPEN / DROP
    uint8_t size  = sXen[13] % 3;                 // TRIAD / 7TH / 9TH
    uint8_t inv   = sXen[14] & 3;
    uint8_t ceilOct = (uint8_t)(4 + (sXen[15] % 5));
    uint8_t qsrc  = sXen[16] % 3;                 // GENRE / DIAT / FLIP
    uint8_t rate  = (uint8_t)(sXen[24] + 1);      // steps per chord
    uint8_t arc   = sXen[29] & 3;
    uint8_t psh = (shape == 0) ? 1 : (shape == 1 ? 0 : 2);  // padShape layout
    // the walk's own state: one breakpoint in semitones, its velocity (ORDER
    // 2ND), the barrier's window round the register centre, and a draw counter
    // (every draw hashes from the seed, so M3 replays the walk, F1 deals anew)
    uint8_t order  = sXen[32] & 1;                // 0 1ST, 1 2ND
    uint8_t stride = (uint8_t)(sXen[33] % 13);    // 0 = the walk is off
    uint8_t fence  = sXen[34] & 3;                // 1..4 octaves either side
    uint8_t dist   = sXen[35] & 3;                // UNIF/CAUCHY/LOGIST/GAUSS
    int   cen  = 12 * ((int)keyOctave() + octOff) + 24 + (int)sFw[0];
    int   cap  = 12 * (int)ceilOct + 24;         // the CEILING knob's top
    if (cen < 24) cen = 24;                      // keep the walk in range
    if (cen > cap) cen = cap;
    float half = 12.0f * (float)(fence + 1);     // 1..4 octaves either way
    float wlo = (float)cen - half, whi = (float)cen + half;
    if (wlo < 24.0f) wlo = 24.0f;
    if (whi > (float)cap) whi = (float)cap;
    float wpos = wlo + (whi - wlo) *             // a walk starts anywhere
                 xenw::unit(hash32(sSeed ^ 0x4B1D4B1Du));  // inside its window
    float wvel = 0.0f;
    uint32_t wd = 0;
    float step = (float)stride * 0.5f;           // half the draw's unit scale
    uint8_t prevPc = sFw[0];
    uint8_t prevDeg = 0;
    uint8_t lastN = 0, lastNotes[8];
    int qtr = L / 4;
    if (qtr < 1) qtr = 1;
    int peak = 2 * qtr;              // the midpoint, as Operads and Markov do
    for (uint8_t st = 0; st < (uint8_t)L; st++) {
      if (k4Locked(st)) {                  // a kept chord carries the chain
        uint8_t ln = 0, lr = 0, lq = 0;
        const uint8_t *lnt = stepChordAt(st, &ln);
        if (lnt && ln) {
          prevDeg = decodeChord(lnt, ln, &lr, &lq);
          prevPc = lr;
          for (uint8_t i = 0; i < ln && i < 8; i++) lastNotes[i] = lnt[i];
          lastN = ln > 8 ? 8 : ln;
        }
        continue;
      }
      // RATE: the sieve picks a new chord every N steps and the steps between
      // keep the chord already sounding - the harmony stops following the grid
      if (rate > 1 && (st % rate) != 0 && lastN) {
        if (stepChordWrite(st, lastNotes, lastN) >= 0) written++;
        continue;
      }
      // REST: the form's silence draw (seeded, so M3 and F1 differ)
      // REST -> REST END: the sieved phrase's silence ramps with the pattern
      // instead of holding one amount for all of it
      uint8_t restNow = k4Ramp((uint8_t)st, sXen[27], sXen[28]);
      if (restNow &&
          (hash32(sSeed ^ ((uint32_t)st << 8) ^ 0x5A5A5A5Au) % 100u) < restNow)
        continue;
      // the phase: RESET says where its clock starts
      uint8_t base = st;
      if (reset == 1) base = (uint8_t)(st % 16);
      else if (reset == 2) base = (uint8_t)(st % 4);
      uint8_t blk = (uint8_t)(base / phaseN);
      uint8_t ph = (uint8_t)((blk * pStep) & 3);
      uint8_t o1 = (uint8_t)(ph % m1);
      uint8_t o2 = (uint8_t)((ph + 1) % m2);
      uint8_t o3 = (uint8_t)((ph + 2) % mod3);
      uint16_t sieve = 0;                 // this phase's passing pitch classes
      for (uint8_t pc = 0; pc < 12; pc++) {
        uint8_t cpc = (uint8_t)((pc + shift) % 12);  // SHIFT: the sieve's own
        bool pass = (cpc % m1) != o1;                // transposition
        if (classes >= 2) pass = pass && (cpc % m2) != o2;
        if (classes >= 3) pass = pass && (cpc % mod3) != o3;
        if (invert) pass = !pass;
        if (pass) sieve |= (uint16_t)1u << pc;
      }
      uint8_t best = 255;
      int bd = 99;                        // leap width, in pitch classes
      bool walked = false;
      int wnote = 0;                      // the walk's snapped pitch
      if (stride && sieve) {
        // DSS: displace the breakpoint, then read it in the sieve's own scale
        float s = xenw::draw(dist, hash32(sSeed ^ ((++wd) * 0x9E3779B9u))) *
                  step;
        if (order) { wvel = wvel * 0.5f + s; wpos += wvel; }
        else       { wpos += s; }
        wpos = xenw::fold(wpos, wlo, whi);
        uint8_t wpc = 0;
        if (xenw::quantise(sieve, wpos, wpc, wnote)) {
          walked = true;
          best = wpc;
          bd = circDist(best, prevPc);
        }
      }
      if (!walked) {                  // STRIDE off, or no class passed
        if (st == 0) {
          // the pattern's first chord has no previous root to sit near, so it
          // takes the first passing class at or above the key root - the
          // "nearest the tonic" walk made step 0 the tonic every time
          for (uint8_t i = 0; i < 12; i++) {
            uint8_t c = (uint8_t)((sFw[0] + i) % 12);
            if (!(sieve & ((uint16_t)1u << c))) continue;
            if ((int)i < bd) { bd = (int)i; best = c; }
          }
        } else {
          for (uint8_t pc = 0; pc < 12; pc++) {
            if (!(sieve & ((uint16_t)1u << pc))) continue;
            int d = circDist(pc, prevPc);
            if (d < bd) { bd = d; best = pc; }
          }
        }
        if (best == 255) { best = sFw[0]; bd = circDist(best, prevPc); }
      }
      // LEAP: a root that would jump further than the limit is a rest, so the
      // sieve thins out exactly where it would leap
      if (leap && bd > (int)leap) continue;
      uint8_t q = CHORD_Q_MAJ, ext = 0, inv0 = 0, sd = 255;
      if (qsrc == 1) {                     // the framework's own triad
        q = fwQuality(fwDeg(best));
      } else if (qsrc == 2) {              // major / minor by the phase
        q = (ph & 1) ? CHORD_Q_MIN : CHORD_Q_MAJ;
      } else {
        deriveProposal(prevDeg, best, prevPc, &q, &ext, &inv0, st, &sd);
      }
      if (size == 1) ext = CHORD_EXT_m7;                    // one size for
      else if (size == 2) ext = CHORD_EXT_m7 | CHORD_EXT_9; // the whole sieve
      // OCT and the FORM arc move the root by whole octaves.  A walked root
      // already has the register the walk gave it, so ALT - the position that
      // exists to make the sweep jump - stops alternating; UP, DOWN and the
      // arc still transpose what the walk chose.
      int octD = 0;
      if (octR == 0) { if (!stride && (ph & 1)) octD = 1; }  // the sweep's jump
      else if (octR == 1) octD = 1;
      else if (octR == 2) octD = -1;
      if (arc == 1) { if ((int)st >= peak) octD++; }                // CLIMB
      else if (arc == 2) { if ((int)st >= peak) octD--; }           // FALL
      else if (arc == 3 && (int)st >= peak &&                       // ARCH
               (int)st < peak + qtr) octD++;
      int pitch = walked ? wnote
                         : 12 * ((int)keyOctave() + octOff) + 24 + (int)best;
      int root = xenw::rootOf(pitch, octD, cap);  // OCT, arc and CEILING
      uint8_t notes[8];
      uint8_t n = chordBuild((uint8_t)root, q, ext, (uint8_t)(inv ? inv : inv0),
                             notes);
      if (n == 0) continue;
      padShape(notes, n, psh, 0, spread);   // SHAPE / REGISTER SPREAD
      if (stepChordWrite(st, notes, n) < 0) continue;
      written++;
      for (uint8_t i = 0; i < n && i < 8; i++) lastNotes[i] = notes[i];
      lastN = n;
      prevPc = best;
      prevDeg = fwDeg(best);
    }
    // FORM: bar restatement at CELL-bar granularity, then the held final bar
    // and the tonic landing (LAST wins, so the cadence is what is heard)
    uint8_t rep = sXen[25] % 5;
    if (rep && L >= 32) {
      static const char *const pm[5] = { "", "AABB", "ABAB", "ABAC", "AABA" };
      const char *map = pm[rep];
      uint8_t cell = (uint8_t)(sXen[26] + 1);
      int nb = L / 16;
      if (nb > 4) nb = 4;
      int nblk = nb / cell;
      if (nblk < 1) nblk = 1;
      int8_t srcBlk[4] = { -1, -1, -1, -1 };
      for (int b = 1; b < nblk; b++)
        for (int i = 0; i < b; i++)
          if (map[i & 3] == map[b & 3]) { srcBlk[b] = (int8_t)i; break; }
      for (int b = 0; b < nblk; b++) {
        if (srcBlk[b] < 0) continue;
        for (int bar = b * cell; bar < (b + 1) * cell && bar < nb; bar++) {
          int srcBar = srcBlk[b] * cell + (bar - b * cell);
          if (srcBar >= nb) break;
          for (int s = 0; s < 16; s++) {
            int dst = bar * 16 + s, src = srcBar * 16 + s;
            if (dst >= L || src >= L) break;
            if (k4Locked((uint8_t)dst)) continue;
            uint8_t n = 0;
            const uint8_t *nt = stepChordAt((uint8_t)src, &n);
            if (!nt || n == 0) continue;
            stepChordWrite((uint8_t)dst, nt, n);
          }
        }
      }
    }
    if (sXen[31] && L > 0) {               // END: the final bar carries one
      int lb = (L - 1) / 16;
      uint8_t n = 0;
      const uint8_t *nt = stepChordAt((uint8_t)(lb * 16), &n);
      if (nt && n)
        for (int s = 0; s < 16 && lb * 16 + s < L; s++) {
          int dst = lb * 16 + s;
          if (k4Locked((uint8_t)dst)) continue;
          stepChordWrite((uint8_t)dst, nt, n);
        }
    }
    if (sXen[30] && L > 0) {               // LAST: the pattern lands on I
      uint8_t n = 0;
      const uint8_t *nt = stepChordAt((uint8_t)(L - 1), &n);
      if (nt && n) {
        uint8_t r = 0, qq = CHORD_Q_MAJ;
        decodeChord(nt, n, &r, &qq);
        int root = 12 * ((int)keyOctave() + octOff) + 24 + (int)sFw[0];
        while (root > 127) root -= 12;
        while (root < 0) root += 12;
        uint8_t out[8];
        uint8_t m = chordBuild((uint8_t)root, qq, 0, 0, out);
        if (m) {
          padShape(out, m, psh, 0, spread);
          stepChordWrite((uint8_t)(L - 1), out, m);
        }
      }
    }
    return written;
  }
  if (sTool == 2) return opdBody(L);   // OPERADS: the operad of multi-patterns
  // MARKOV: a Markov-switching multifractal (MSM, Calvet-Fisher).  k
  // multipliers each renew with gamma_i = 1-(1-gamma_1)^(b^i); their product
  // is the step's intensity, and intensity is what plays the pattern - it
  // gates which steps sound and spreads the register inside the window the
  // HARMONY bank sets, so activity clusters across time scales the way a
  // played performance does.
  // Every draw comes from the pattern seed, so a seed replays the score
  uint8_t kLv  = (uint8_t)(sMrk[0] + 1);   // 1..6 multipliers
  uint8_t dens = sMrk[1];                  // how much of the pattern sounds
  float   g1   = (float)(1 + sMrk[2]) / 100.0f;  // renewal of the fastest
  static const float mrkBar[5] = { 1.5f, 2.0f, 2.5f, 3.0f, 4.0f };
  float   bBar = mrkBar[sMrk[3] % 5];      // how much slower each level is
  static const float mrkMul[3] = { 1.5f, 1.8f, 1.2f };
  float   m0   = mrkMul[sMrk[4] % 3];      // multipliers are {m0, 2-m0}
  uint8_t clock = sMrk[5] % 3;             // STEP / BEAT / BAR renewal
  uint8_t bias = sMrk[6];                  // ghosts on a gated step
  int     offs = (int)(sMrk[8] & 7) - 2;
  uint8_t leap = (uint8_t)(sMrk[9] % 7);
  uint8_t spread = sMrk[10] & 3;
  uint8_t shape = sMrk[11] % 3;            // CLOSE / OPEN / DROP
  uint8_t size = sMrk[12] % 3;
  uint8_t inv = sMrk[13] & 3;
  uint8_t ceilO = (uint8_t)(4 + (sMrk[14] % 5));
  uint8_t ireg = sMrk[15] & 3;             // intensity -> register spread
  uint8_t octMin = (uint8_t)((sMrk[16] % 5) + 1);  // HARMONY: the window's
  uint8_t octMax = (uint8_t)((sMrk[17] % 5) + 1);  //   floor and its ceiling
  uint8_t span = (uint8_t)((sMrk[23] & 3) + 1);   // the chord's reach, 1..3 oct
  uint8_t rate = (uint8_t)(sMrk[24] + 1);
  uint8_t arc = sMrk[27] & 3;
  uint8_t lastT = sMrk[28] & 1;
  uint8_t hold = sMrk[29] & 1;
  uint8_t fill = sMrk[30] & 1;
  uint8_t motif = sMrk[31] % 3;
  uint8_t psh = (shape == 0) ? 1 : (shape == 1 ? 0 : 2);
  uint8_t prev = K4_NO_PREV, prevBass = sFw[0], prevRoot = sFw[0],   // opener
          prevPc = sFw[0];
  uint8_t prevQ = fwQuality(0);
  uint8_t lastNotes[8], lastN = 0;
  int qtr = L / 4;
  if (qtr < 1) qtr = 1;
  int peak = 2 * qtr;
  // the MSM state: k unit-mean multipliers held across the pattern, plus bar
  // 1's intensity contour so MOTIF can replay it at the end
  uint8_t tickDiv = (clock == 0) ? 1 : (clock == 1 ? 4 : 16);
  float mlo = 2.0f - m0, mhi = m0;
  // geometric bounds: the multipliers are multiplicative, so intensity is
  // normalised in the log domain and a typical step lands at 0.5 (a linear
  // normalisation would sit the mean near 0.2 and starve the density gate)
  float llo = 0.0f, lhi = 0.0f;
  for (uint8_t i = 0; i < kLv; i++) { llo += logf(mlo); lhi += logf(mhi); }
  float mult[6];
  for (uint8_t i = 0; i < kLv; i++)
    mult[i] = (msmUnit(sSeed, (uint32_t)(i + 1) * 3u, 0u) < 0.5f) ? mhi : mlo;
  float uBar1[16];
  for (uint8_t i = 0; i < 16; i++) uBar1[i] = 0.5f;
  uint32_t lastTick = 0xFFFFFFFFu;
  float u = 0.5f;                          // this step's intensity, 0..1
  for (uint8_t st = 0; st < (uint8_t)L; st++) {
    if (k4Locked(st)) continue;
    if (rate > 1 && (st % rate) != 0 && lastN) {   // RATE holds the chord
      if (stepChordWrite(st, lastNotes, lastN) >= 0) written++;
      continue;
    }
    uint32_t tick = (uint32_t)st / tickDiv;
    if (tick != lastTick) {                 // advance the MSM one tick
      lastTick = tick;
      for (uint8_t i = 0; i < kLv; i++) {
        float gi = 1.0f - powf(1.0f - g1, powf(bBar, (float)i));
        if (msmUnit(sSeed ^ 0x2545F491u, (uint32_t)(i + 1) * 5u, tick) < gi)
          mult[i] = (msmUnit(sSeed ^ 0xA5A5A5A5u, (uint32_t)(i + 1) * 11u,
                             tick) < 0.5f)
                  ? mhi : mlo;
      }
      float inten = 1.0f;
      for (uint8_t i = 0; i < kLv; i++) inten *= mult[i];
      u = (lhi > llo) ? (logf(inten) - llo) / (lhi - llo) : 0.5f;
      if (u < 0.0f) u = 0.0f;
      if (u > 1.0f) u = 1.0f;
    }
    bool lastBar = (st + 16 >= (uint8_t)L);
    if (st < 16) uBar1[st] = u;
    float uu = u;                          // the contour this bar plays
    if (motif && lastBar && L >= 32)       // MOTIF: bar 1 replayed / inverted
      uu = (motif == 2) ? 1.0f - uBar1[st % 16] : uBar1[st % 16];
    float pS = (float)dens / 100.0f * (0.2f + 1.6f * uu);
    if (pS > 1.0f) pS = 1.0f;
    if (msmUnit(sSeed ^ 0x5BD1E995u, (uint32_t)st, 0x77u) >= pS) {
      bool ghost = fill && lastBar;         // FILL: the ending stays dense
      if (!ghost &&
          (!bias || (hash32(sSeed ^ ((uint32_t)st << 6) ^ 0x3C3C3C3Cu) % 100u)
                      >= bias))
        continue;
    }
    // REST -> REST END: the cascade's silence is a direction too, so the
    // breathing MSM can thin out (or thicken) toward the phrase end
    uint8_t restNow = k4Ramp((uint8_t)st, sMrk[7], sMrk[18]);
    if (restNow &&
        (hash32(sSeed ^ ((uint32_t)st << 9) ^ 0x69696969u) % 100u) < restNow)
      continue;
    // PHRASE plan, shared with the Viterbi chain: a planned bar end pulls its
    // landing, LAND HARD turns that into a near-veto, and with no template only
    // the last step is constrained (the armed cadence's goal).  The letter-map
    // restatement is still Viterbi-only - it copies bars, which the cascade
    // does not write
    uint8_t plan = K4_PLAN_NONE;
    if (sPlanGoal != K4_PLAN_NONE &&
        ((st % 16) == 15 || st == (uint8_t)(L - 1))) {
      int bar = st / 16;
      if (bar > 3) bar = 3;
      plan = sPlanDeg[bar];
      if (sTona[25] && st != (uint8_t)(L - 1) && plan != K4_PLAN_NONE) {
        uint32_t he = hash32(sSeed ^ ((uint32_t)st << 8) ^ 0xA7u);
        if ((he % 100u) < (uint32_t)sTona[25]) plan = K4_PLAN_NONE;
      }
    }
    if (sLandHard && plan == K4_PLAN_NONE && st == (uint8_t)(L - 1))
      plan = cadenceGoal();
    uint8_t pc = pickPc(prev, st, prevRoot, prevQ, 255, plan);
    if (pc > 11) continue;
    if (leap && circDist(pc, prevPc) > leap) continue;
    // the quality comes from the genre's own tables through deriveProposal,
    // the reading a plain chain step makes (the QUAL source knob is gone - its
    // slot is the register window's floor now)
    uint8_t q = CHORD_Q_MAJ, ext = 0, inv0 = 0, sd = 255;
    deriveProposal(prev, pc, prevBass, &q, &ext, &inv0, st, &sd);
    if (size == 1) ext = CHORD_EXT_m7;
    else if (size == 2) ext = CHORD_EXT_m7 | CHORD_EXT_9;
    int oct = (int)keyOctave() + offs;
    if (ireg) {                            // intensity spreads the register
      int osh = (int)(uu * (float)(2 * ireg + 1));
      if (osh > 2 * (int)ireg) osh = 2 * ireg;
      oct += osh - (int)ireg;
    }
    if (arc == 1 && (int)st >= peak) oct++;
    else if (arc == 2 && (int)st >= peak) oct--;
    else if (arc == 3 && (int)st >= peak && (int)st < peak + qtr) oct++;
    // OCT MIN / OCT MAX: whatever INTENS and the arc asked for, the root's
    // octave stays inside the window (that spread is what used to put a
    // strong step four octaves above the track and the chord's 9th in the
    // sixth)
    oct = mrkOctWindow(oct, octMin, octMax);
    int root = 12 * oct + 24 + (int)pc;
    while (root > 12 * (int)ceilO + 24) root -= 12;
    while (root > 127) root -= 12;
    while (root < 0) root += 12;
    uint8_t notes[8];
    uint8_t n = chordBuild((uint8_t)root, q, ext, (uint8_t)(inv ? inv : inv0),
                           notes);
    if (n == 0) continue;
    padShape(notes, n, psh, 0, spread);
    n = mrkSpanFold(notes, n, root, span);   // SPAN: the chord's own reach
    if (n == 0 || stepChordWrite(st, notes, n) < 0) continue;
    written++;
    for (uint8_t i = 0; i < n && i < 8; i++) lastNotes[i] = notes[i];
    lastN = n;
    prev = fwDeg(pc);
    prevBass = (uint8_t)(notes[0] % 12);
    prevRoot = pc;
    prevPc = pc;
    prevQ = q;
  }
  // FORM: restatement, the held final bar, then the tonic landing
  barRestate(sMrk[25] % 5, (uint8_t)(sMrk[26] + 1), L);
  if (hold && L > 0) {
    int lb = (L - 1) / 16;
    uint8_t n = 0;
    const uint8_t *nt = stepChordAt((uint8_t)(lb * 16), &n);
    if (nt && n)
      for (int s = 0; s < 16 && lb * 16 + s < L; s++) {
        int dst = lb * 16 + s;
        if (k4Locked((uint8_t)dst)) continue;
        stepChordWrite((uint8_t)dst, nt, n);
      }
  }
  if (lastT && L > 0) {
    uint8_t n = 0;
    const uint8_t *nt = stepChordAt((uint8_t)(L - 1), &n);
    if (nt && n) {
      uint8_t r = 0, qq = CHORD_Q_MAJ;
      decodeChord(nt, n, &r, &qq);
      int oct = mrkOctWindow((int)keyOctave() + offs, octMin, octMax);
      int root = 12 * oct + 24 + (int)sFw[0];
      while (root > 127) root -= 12;
      while (root < 0) root += 12;
      uint8_t out[8];
      uint8_t m = chordBuild((uint8_t)root, qq, 0, 0, out);
      if (m) {
        padShape(out, m, psh, 0, spread);
        m = mrkSpanFold(out, m, root, span);   // the landing keeps the span
        if (m) stepChordWrite((uint8_t)(L - 1), out, m);
      }
    }
  }
  // a tool engine rewrote the pattern too, so the header re-anchors on the
  // stored steps exactly as the Viterbi path below does - otherwise the walk
  // and the proposals kept describing the pattern that was just replaced
  histRebuild();
  k4Refresh();
  return written;
}

static int k4ApplyBody() {
  k4SeedOnce();               // first generate of the boot draws the seed
  int L = seqPatLen();
  if (L <= 0) return 0;
  sChain = false;                         // the pattern itself is the context
  buildFw();
  // PHRASE: goal + bar-end landings.  Built BEFORE the engine dispatch: the
  // Viterbi chain used to be its only reader, but MARKOV scores through the
  // same chain (pickPc), so a planned bar end belongs there as well.  Xenakis
  // (sieve pitch) and Operads (no chain at all) ignore it and keep LAST
  planBuild(L);
  if (sTool) return k4ToolBody(L);        // M1 menu ENC7 picked another engine
  // step 0 has no chord before it: the chain starts on K4_NO_PREV, so the
  // first chord is drawn from the genre's arrival weights and never from the
  // "what follows I" row (trans[0][d] is an inside-progression row)
  uint8_t prev = K4_NO_PREV;
  uint8_t prevBass = sFw[0];              // unused until the first chord
  uint8_t prevRoot = sFw[0];              // voice-leading context
  uint8_t prevQ = fwQuality(0);
  uint8_t prevSd = 255;                   // no secondary dominant yet
  int written = 0;
  // phase A: the main progression on every unlocked step (odd steps too -
  // they keep this main chord when the passing rule declines it)
  uint8_t mDeg[64], mBass[64];            // STEP_MAX: pattern max 64
  bool mOk[64];
  // HARMONIC RATE (bank 4): a new chord every N steps - the harmony stops
  // being glued to the rhythm.  The chord is held across the N steps, so a
  // rate of 2 is a half-note progression over sixteenths
  uint8_t hrate = (uint8_t)(sTona[24] + 1);
  uint8_t holdN = 0, holdNotes[8];
  uint8_t holdDeg = 0, holdBass = 0, holdRoot = 0, holdQ = CHORD_Q_MAJ;
  bool holdOk = false;
  uint8_t borrowUsed = 0;                 // BORROW BUDGET: spent so far
  // PHRASE restatement is BAR-level, not half-level: every template is a
  // four-letter map (AABB / ABAB / ABAC / AABA) and a bar whose letter has
  // already played replays the FIRST bar that carried it.  That is the only
  // reading where the three restating templates differ: AABB keeps one cell
  // for bars 1-2 and a second, repeated cell for 3-4; ABAB alternates two
  // cells; ABAC repeats just bar 3 from bar 1; AABA returns to the opening
  // cell for its last bar.  Bar 1 and every first appearance of a cell are
  // new material, so the chain still decides them.
  int8_t srcOf[4] = { -1, -1, -1, -1 };
  if (sPhrase != 0) {
    static const char *const phraseMap[5] = { "", "AABB", "ABAB", "ABAC",
                                              "AABA" };
    const char *pm = phraseMap[sPhrase];
    int nb = (L + 15) / 16;               // bars actually present
    if (nb > 4) nb = 4;
    for (int b = 1; b < nb; b++) {
      for (int i = 0; i < b; i++) {
        if (pm[i] == pm[b]) { srcOf[b] = (int8_t)i; break; }
      }
    }
  }
  // ANTECEDENT (bank 4): with no phrase template the second half can still
  // answer the first - MIRROR restates both bars, RESPOND only bar 3 (bar 4
  // is the answer), PARALLEL restates them a fifth up
  int8_t srcA[4] = { -1, -1, -1, -1 };
  if (sPhrase == 0 && sTona[29]) {
    int nbA = (L + 15) / 16;
    if (nbA >= 3) {
      srcA[2] = 0;
      if (nbA >= 4 && sTona[29] != 2) srcA[3] = 1;
    }
  }
  for (uint8_t st = 0; st < (uint8_t)L; st++) {
    mOk[st] = false;
    if (k4Locked(st)) {
      // the kept chord still brackets a passing slot (empty lock = no)
      uint8_t n = 0;
      const uint8_t *nt = stepChordAt(st, &n);
      if (n) {
        uint8_t lr = sFw[0], lq = fwQuality(0);
        mDeg[st] = decodeChord(nt, n, &lr, &lq);
        mBass[st] = (uint8_t)(nt[0] % 12);
        mOk[st] = true;
        // a kept chord carries the chain into the next step, or a locked
        // first step would leave the step after it reading as an opener again
        prev = mDeg[st];
        prevBass = mBass[st];
        prevRoot = lr;
        prevQ = lq;
        prevSd = sdTgtOfNotes(nt, n, lr);
      }
      continue;
    }
    if (hrate > 1 && (st % hrate) != 0) {   // harmony holds through the slot
      if (holdOk && stepChordWrite(st, holdNotes, holdN) >= 0) {
        mDeg[st] = holdDeg;
        mBass[st] = holdBass;
        mOk[st] = true;
        written++;
        prev = holdDeg; prevBass = holdBass; prevRoot = holdRoot;
        prevQ = holdQ; prevSd = 255;
      }
      continue;
    }
    // PHRASE: this bar carries a letter that already played - replay that
    // bar's chord for the same in-bar position.  Going through the normal
    // write path also advances the chain (prev/prevBass/prevRoot/prevQ), so
    // the next NEW bar answers the repeated material instead of the pattern
    // it replaced.  The bar's planned landing is generated, never copied,
    // and a locked step returned above: the cadence arc always survives.  A
    // rest in the source bar is filled with new material, the same way the
    // old half-copy behaved.
    {
      uint8_t qu = (uint8_t)(st / 16);
      if (qu < 4 && srcOf[qu] < 0 && srcA[qu] >= 0) srcOf[qu] = srcA[qu];
      // CELL REUSE (bank 4): a bar that would be new material repeats the
      // bar before it instead, now and then, the way a solo quotes itself
      if (sPhrase != 0 && qu > 0 && qu < 4 && srcOf[qu] < 0 && sTona[27]) {
        uint32_t hc = hash32(sSeed ^ ((uint32_t)qu << 8) ^ 0xC9u);
        if ((hc % 100u) < (uint32_t)sTona[27])
          srcOf[qu] = (int8_t)(qu - 1);
      }
      bool barLast = ((st % 16) == 15) || (st == (uint8_t)(L - 1));
      // MOTIF LENGTH (bank 4): how much of the source bar is restated - a
      // one- or two-chord motif leaves the rest of the bar new
      uint8_t mlen = (sTona[30] == 0) ? 4 : (sTona[30] == 1) ? 8 : 16;
      if (qu < 4 && srcOf[qu] >= 0 && !barLast && (st % 16) < mlen) {
        uint8_t from = (uint8_t)((uint8_t)srcOf[qu] * 16 + (st % 16));
        uint8_t sn = 0;
        const uint8_t *snt = stepChordAt(from, &sn);
        uint8_t tr = (srcA[qu] >= 0 && sTona[29] == 3) ? 7 : 0;
        uint8_t tuned[8];
        if (snt && sn && tr) {
          for (uint8_t i = 0; i < sn && i < 8; i++)
            tuned[i] = (uint8_t)((snt[i] + tr <= 127) ? snt[i] + tr : 127);
          snt = tuned;
        }
        if (snt && sn && stepChordWrite(st, snt, sn) >= 0) {
          uint8_t rRoot = 0, rQ = 0;
          mDeg[st] = decodeChord(snt, sn, &rRoot, &rQ);
          mBass[st] = (uint8_t)(snt[0] % 12);
          mOk[st] = true;
          written++;
          prev = mDeg[st];
          prevBass = mBass[st];
          prevRoot = rRoot;
          prevQ = rQ;
          prevSd = 255;                 // a replay brings no V/x state along
          continue;
        }
      }
    }
    // PHRASE: a planned bar end pulls its landing (FREE = no plan at all)
    uint8_t plan = K4_PLAN_NONE;
    if (sPlanGoal != K4_PLAN_NONE &&
        ((st % 16) == 15 || st == (uint8_t)(L - 1))) {
      int bar = st / 16;
      if (bar > 3) bar = 3;
      plan = sPlanDeg[bar];
      // PHRASE OVERLAP (bank 4): an elided bar end goes without its landing,
      // so the next bar opens on the resolution instead (never the last bar)
      if (sTona[25] && st != (uint8_t)(L - 1)) {
        uint32_t he = hash32(sSeed ^ ((uint32_t)st << 8) ^ 0xA7u);
        if ((he % 100u) < (uint32_t)sTona[25]) plan = K4_PLAN_NONE;
      }
    }
    // LAND HARD: with no template there is no bar-end plan, so the armed
    // cadence still governs the LAST step - otherwise the knob is inert in the
    // template the engine boots on.  SOFT is untouched, and LAST (the tonic
    // landing) still overwrites the final chord after generation
    if (sLandHard && plan == K4_PLAN_NONE && st == (uint8_t)(L - 1))
      plan = cadenceGoal();
    uint8_t pPrev = prev, pRoot = prevRoot, pQ = prevQ, pSd = prevSd;
    uint8_t pc = pickPc(prev, st, prevRoot, prevQ, prevSd, plan);
    if (pc > 11) continue;
    // BORROW BUDGET (bank 2): a hard cap on non-diatonic chords per pattern,
    // so "surprising" is a budget instead of a dice roll - 0 is unlimited
    if (sTona[8] && !fwHas(pc)) {
      uint8_t cap = (uint8_t)(64u - (uint32_t)sTona[8] * 64u / 100u);
      if (borrowUsed >= cap) {
        sNoBorrow = true;
        uint8_t alt = pickPc(prev, st, prevRoot, prevQ, prevSd, plan);
        sNoBorrow = false;
        if (alt <= 11) pc = alt;
      }
    }
    if (!fwHas(pc)) borrowUsed++;
    if (sEmbMode == 2 && fwHas(pc)) {      // PASS+SUB: swap the degree,
      uint32_t h = hash32(sSeed ^ ((uint32_t)st << 8) ^     // rolled once
                          ((uint32_t)pc << 16) ^ 0xC2u);
      uint8_t subP = stepEmbGet(st, 0);
      if (subP == 255) subP = k4EmbSubProb();
      if ((h % 100u) < (uint32_t)subP) pc = sFw[subSw[fwDeg(pc)]];
    }
    uint8_t q, ext, inv, sd;
    deriveProposal(prev, pc, prevBass, &q, &ext, &inv, st, &sd);
    uint8_t root = (uint8_t)(12 * keyOctave() + 24 + pc);
    uint8_t notes[8];
    uint8_t n = chordBuild(root, q, ext, inv, notes);
    if (n == 0) continue;
    n = k4VoiceShape(notes, n);           // DOUBL / SPREAD / LEAP
    if (stepChordWrite(st, notes, n) < 0) continue;
    written++;
    holdN = n;
    for (uint8_t i = 0; i < n && i < 8; i++) holdNotes[i] = notes[i];
    holdOk = true;
    mDeg[st] = fwDeg(pc);
    mBass[st] = (uint8_t)(notes[0] % 12); // the bass the build chose
    mOk[st] = true;
    prev = mDeg[st];
    prevBass = mBass[st];
    prevRoot = pc;                        // the next step hears this chord
    prevQ = q;
    prevSd = sd;
    // diagnostic (why did the phrase end land there?): redraw the same slot
    // with the plan switched off - a different winner means the plan decided
    // it; otherwise the grammar agreed, and reaching the goal means the
    // cadence pair did the work
    if (plan != K4_PLAN_NONE && (uint8_t)(st + 1) >= (uint8_t)L) {
      uint8_t alt = pickPc(pPrev, st, pRoot, pQ, pSd, K4_PLAN_NONE);
      sPlanHit = (mDeg[st] == sPlanGoal);
      sDiagWho = (alt != pc) ? 0 : (mDeg[st] == sPlanGoal ? 1 : 2);
    }
  }
  // phase B (PASS/P+S): the odd steps become passing chords - a triad on
  // the scale degree one below the FOLLOWING main chord, quality and
  // inversion re-derived through the proposal scoring (genre + knobs +
  // voice-lead), so the passing chord belongs to the same grammar
  if (sEmbMode) {
    for (uint8_t st = 1; st < (uint8_t)L; st += 2) {
      if (k4Locked(st)) continue;
      uint8_t pr = st - 1;                     // bracketing main chords
      uint8_t nx = (st + 1 < (uint8_t)L) ? (uint8_t)(st + 1) : 0;
      if (!mOk[pr] || !mOk[nx]) continue;      // no bracket = keep main
      uint8_t passD = (uint8_t)((mDeg[nx] + 6) % 7);
      if (passD == mDeg[pr]) continue;         // the passing chord IS prev
      if (sEmbPlace == 1 && fwDist7(mDeg[pr], mDeg[nx]) < 2) continue;
      // passing chord probability gate (per-step override)
      uint8_t passP = stepEmbGet(st, 2);
      if (passP == 255) passP = k4EmbPassAmt();
      uint32_t h = hash32(sSeed ^ ((uint32_t)st << 8) ^ 0xE4u);
      if ((h % 100u) >= (uint32_t)passP) continue;
      uint8_t q, ext, inv;
      deriveProposal(mDeg[pr], sFw[passD], mBass[pr], &q, &ext, &inv, st,
                     0);
      uint8_t root = (uint8_t)(12 * keyOctave() + 24 + sFw[passD]);
      uint8_t notes[8];
      uint8_t n = chordBuild(root, q, ext, inv, notes);
      if (n == 0) continue;
      if (stepChordWrite(st, notes, n) < 0) continue;
      written++;
    }
  }
  applyModulation(L);                     // MOD PLAN / TARGET / SPAN
  if (sPhrase != 0 && sPlanGoal != K4_PLAN_NONE) {
    char pb[24];
    if (sPlanGoal == K4_PLAN_NONE)
      snprintf(pb, sizeof(pb), "Cadence %s", k4CadencePair());   // FREE
    else
      snprintf(pb, sizeof(pb), "Plan %s %s", k4PhrasePlanName(),
               k4PhraseDiagName());
    headerShow(pb);
  }
  histRebuild();      // the context is the stored pattern again
  k4Refresh();
  return written;
}

// F1 tap: re-write the current draw - the same progression the seed and the
// knobs already describe, for filling in around locked or hand-edited steps
int k4ApplyAll() {
  stepSnapshotTake();
  sRegenSnap = false;
  return k4ApplyBody();
}

// ---------------------------------------------------------------------------
// HARM: inverse FOLLOW - harmonize a feeder bassline into chords
// ---------------------------------------------------------------------------
// Reads the FOLLOW feeder track's stored notes (a MONOPHONIC BASSLINE or an
// ARP, picked by the HARM page's SRC setting) and INFERS the chord that best
// explains each step: a Viterbi pass over the 7 framework degrees where the
// emission = how well the source fits as chord tones (bass: root > 5th >
// 3rd; arp: any chord tone) and the transition = the existing scorePc term
// (genre + motion + mood + cadence + voice-leading), so the source drives
// the harmony while the genre grammar smooths the path.  The chords are
// baked into the HARM track's own steps with the F2 voicing bank's SHAPE/
// SIZE/VOICE/INV settings (the feeder is only read, never written), a REST
// in the source carries the previous chord; M3-hold
// undoes the whole gesture.  Pairs with FOLLOW/LEAD: bass -> HARM -> chords
// -> FOLLOW -> LEAD.  Driven by the POLY TYPE=HARM page (M3), reusing the
// KEYMODE4 genre/knob grammar for the transitions.

// how well a bass pitch class sits as a chord tone of rootPc in quality q
// (root strongest, then the fifth, then the third; a non-chord-tone bass
// falls off with the circular distance to the nearest chord tone)
static uint8_t harmConsonance(uint8_t bassPc, uint8_t rootPc, uint8_t q) {
  uint8_t t[3];
  triadPcs(rootPc, q, t);
  if (bassPc == t[0]) return 100;             // root position
  if (bassPc == t[2]) return 85;              // fifth in the bass
  if (bassPc == t[1]) return 70;              // third in the bass
  uint8_t best = 12;
  for (uint8_t i = 0; i < 3; i++) {
    uint8_t d = (uint8_t)circDist(bassPc, t[i]);
    if (d < best) best = d;
  }
  return (best <= 6) ? (uint8_t)(40u - 6u * best) : 0;   // non-chord tone
}

// feeder channel + length for the current HARM run (set by k4Harm before
// the Viterbi; the harmonizer reads the FOLLOW feeder's stored bassline/arp)
static uint8_t sHarmFeederCh = 0;    // 1-based (0 = none yet)
static uint8_t sHarmFeederLen = 0;   // feeder pattern length
static uint8_t sHarmThisCh = 1;      // the HARM track's own channel (1-based):
                                     // its per-track octave sets the register

// per-step emission for degree d at step t (50 = rest, flat so the
// transitions decide).  Reads the FEEDER track's stored notes: arp = Mode B
// every note is an arp tone (all chord tones fit equally); bass = Mode A
// weights the lowest note root > fifth > third.  Read-only - writes happen
// after the whole Viterbi, so re-reading is safe
static uint8_t harmEmit(uint8_t t, uint8_t d, bool arp) {
  uint8_t n = 0;
  const uint8_t *nt = (t < sHarmFeederLen)
                        ? stepChordAtCh(sHarmFeederCh, t, &n) : 0;
  if (!nt || n == 0) return 50;                       // rest / past feeder
  uint8_t rootPc = sFw[d];
  uint8_t q = fwQuality(d);
  if (!arp) {                                      // Mode A: bass
    uint8_t low = nt[0];
    for (uint8_t i = 1; i < n; i++) if (nt[i] < low) low = nt[i];
    return harmConsonance((uint8_t)(low % 12), rootPc, q);
  }
  // Mode B: arp - every note should be a chord tone; average the fit
  uint8_t tri[3];
  triadPcs(rootPc, q, tri);
  uint16_t sum = 0;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t pc = (uint8_t)(nt[i] % 12);
    if (pc == tri[0] || pc == tri[1] || pc == tri[2]) { sum += 100; continue; }
    uint8_t bestD = 12;
    for (uint8_t k = 0; k < 3; k++) {
      uint8_t dd = (uint8_t)circDist(pc, tri[k]);
      if (dd < bestD) bestD = dd;
    }
    sum += (bestD <= 6) ? (uint8_t)(40u - 6u * bestD) : 0;
  }
  return (uint8_t)(sum / n);
}

// emission scale: bass fit is the PRIMARY driver (a root-position fit must
// outweigh a genre transition), the transitions then break ties / smooth
#define HARM_EMIT_W 5000

// step-0 prior: the opening chord is drawn from the genre's arrival weights
// (openWeight's column sums - the same prior scorePc reads for K4_NO_PREV),
// on the scale of about one genre transition.  It settles a tie - a feeder
// that rests on step 1, an arp fit that fits every degree equally - and can
// never outvote a real bass fit
#define HARM_OPEN_W 200

// a locked step bans every OTHER degree at its position ("keep this
// chord"): below any legitimate path score, which is never negative (both
// emission and transitions are >= 0) and never accumulated, so no wrap
#define HARM_LOCK_BAN (-100000000L)

// the HARM feeder channel (1-based): the FOLLOW feeder while FOLLOW is on,
// the track's own channel otherwise - the source rule harmInferPath() and
// the F2 re-voice share
static uint8_t harmFeederChannelCfg() {
  uint8_t ch = seqFollow() ? seqFeederChannel() : seqEditChannel();
  if (ch < 1) ch = seqEditChannel();
  return ch;
}

// the bass pc the feeder's step actually holds (filled by harmInferPath):
// the inversion cue for INV = Bass
static uint8_t sHarmBassPc[64];

// the degree a LOCKED step pins the inference to: the stored chord's own
// degree (decodeChord matches a triad, else the bass's nearest degree), or
// 255 when the step holds nothing worth keeping.  Locks are set from
// KEYMODE4 (F2 on the step) on the same channel - SEQMODE's F pads are
// FX / TYPE / ACC / PROB - and mean "keep this chord" here exactly as they
// mean "skip this step" to the KEYMODE4 generator
static uint8_t harmLockDeg(uint8_t st) {
  if (!k4Locked(st)) return 255;
  uint8_t n = 0;
  const uint8_t *nt = stepChordAt(st, &n);
  if (!nt || n == 0) return 255;
  uint8_t d = decodeChord(nt, n, 0, 0);
  return (d < 7) ? d : 255;
}

// Infer the full chord path from the feeder: reads the input channel's stored
// bassline/arp, runs the Viterbi over the 7 framework degrees (emission = the
// Mode A bass / Mode B arp fit, transition = the KEYMODE4 scorePc grammar) and
// backtracks the best degree per step, then the hold-on-repeated-bass pass.
// Fills path[0..L-1] (degree) and has[0..L-1] (feeder had content there);
// returns the pattern length L (<=0 = nothing to infer).  Read-only: the
// caller decides what to do with the path (bake every step, or just one)
static int harmInferPath(uint8_t *path, bool *has) {
  k4SeedOnce();               // ...and the first HARM bake draws it too
  int L = seqPatLen();
  if (L <= 0 || L > 64) return -1;
  buildFw();
  // FOLLOW gates the source: ON = read the INPUT channel (the bass/arp the
  // HARM page points at), OFF = ignore it and harmonize this track's own
  // notes in place.  The input channel is only HARM's generation source
  // (never its mirror), and only while FOLLOW is on
  sHarmThisCh = seqEditChannel();
  sHarmFeederCh = harmFeederChannelCfg();
  sHarmFeederLen = seqPatLenOf((uint8_t)(sHarmFeederCh - 1));
  // read the whole feeder bassline first (lowest note pc per step; empty or
  // past the feeder's length = rest)
  uint8_t bass[64];
  for (uint8_t st = 0; st < (uint8_t)L; st++) {
    uint8_t n = 0;
    const uint8_t *nt = (st < sHarmFeederLen)
                          ? stepChordAtCh(sHarmFeederCh, st, &n) : 0;
    if (!nt || n == 0) {
      has[st] = false; bass[st] = 0; sHarmBassPc[st] = 0; continue;
    }
    uint8_t low = nt[0];
    for (uint8_t i = 1; i < n; i++) if (nt[i] < low) low = nt[i];
    bass[st] = (uint8_t)(low % 12);
    sHarmBassPc[st] = bass[st];
    has[st] = true;
  }
  // locked steps pin the path: KEYMODE4's F2 lock means "keep this chord",
  // so the inference passes through it and re-anchors either side
  static uint8_t lockDeg[64];
  for (uint8_t st = 0; st < (uint8_t)L; st++) lockDeg[st] = harmLockDeg(st);
  // Viterbi over the 7 framework degrees (emission = Mode A bass or Mode B
  // arp fit, chosen by the EMB ENC3 setting; transition = scorePc)
  static int32_t best[64][7];
  static int8_t  back[64][7];
  const GenreData *g = &genreTable[sGenre];
  for (uint8_t d = 0; d < 7; d++) {         // t = 0: emission + the opener
    best[0][d] = (int32_t)harmEmit(0, d, sHarmInput) * HARM_EMIT_W
               + (int32_t)openWeight(g, d) * HARM_OPEN_W;
    if (lockDeg[0] < 7 && d != lockDeg[0]) best[0][d] = HARM_LOCK_BAN;
  }
  back[0][0] = -1;
  for (uint8_t d = 1; d < 7; d++) back[0][d] = -1;
  for (uint8_t t = 1; t < (uint8_t)L; t++) {
    uint8_t consT[7];
    for (uint8_t d = 0; d < 7; d++)
      consT[d] = harmEmit(t, d, sHarmInput);
    for (uint8_t d = 0; d < 7; d++) {
      int32_t em = (int32_t)consT[d] * HARM_EMIT_W;
      int32_t bestPrev = -1;
      int8_t bestD = 0;
      for (uint8_t dp = 0; dp < 7; dp++) {
        uint32_t tr = scorePc(dp, sFw[d], t, sFw[dp], fwQuality(dp), 255,
                              K4_PLAN_NONE);
        int32_t cand = best[t - 1][dp] + (int32_t)tr;
        if (cand > bestPrev) { bestPrev = cand; bestD = (int8_t)dp; }
      }
      best[t][d] = em + bestPrev;
      back[t][d] = bestD;
    }
    if (lockDeg[t] < 7) {                   // the lock bans every other degree
      for (uint8_t d = 0; d < 7; d++)
        if (d != lockDeg[t]) best[t][d] = HARM_LOCK_BAN;
    }
  }
  // backtrack the best degree path
  uint8_t dCur = 0;
  {
    int32_t m = -1;
    for (uint8_t d = 0; d < 7; d++)
      if (best[L - 1][d] > m) { m = best[L - 1][d]; dCur = d; }
  }
  for (int t = L - 1; t >= 0; t--) {
    path[t] = (lockDeg[t] < 7) ? lockDeg[t] : dCur;
    if (t > 0) dCur = (uint8_t)back[t][dCur];
  }
  // hold-on-repeated-bass (HARM page HOLD, bass mode only): a repeated bass
  // note keeps the same degree instead of re-voicing, independent of MOTION
  if (sHarmHold && !sHarmInput) {
    for (uint8_t t = 1; t < (uint8_t)L; t++) {
      if (lockDeg[t] < 7) continue;          // a locked step keeps its chord
      if (!has[t] || !has[t - 1]) continue;
      if (bass[t] == bass[t - 1]) path[t] = path[t - 1];
    }
  }
  return L;
}

// shared bake body.  The manual M3 bake (automatic = false) claims the undo
// slot and re-anchors the KEYMODE4 context; the automatic re-bake that
// follows a feeder change (automatic = true) claims nothing - steps that
// already hold the inferred chord are skipped entirely (attributes survive,
// no sync churn) and the K4 context/proposal cache is left alone, so a
// feeder edit never disturbs the focus or the M3-hold undo
static int k4HarmBody(bool automatic) {
  uint8_t path[64];
  bool has[64];
  int L = harmInferPath(path, has);
  if (L <= 0) return -1;
  // rhythm of the manual bake: the track's own FILL% / ALGO, the same roll
  // gate the generators use (BASS page ENC2 / F1 ALGO) - a chord lands only
  // on the rolled steps, a fail turns the step to rest, so the baked
  // pattern keeps rests like a bassline instead of filling every step; M3
  // re-rolls the rhythm on every press (M3-hold undoes it).  The automatic
  // re-bake never rolls: it keeps the signature the last M3 roll left
  uint8_t fill = 100;
  bool euclid = false;
  uint64_t bits = 0;
  if (!automatic) {
    stepSnapshotTake();                     // M3 hold = undo the harmonize
    sRegenSnap = false;
    sChain = false;
    uint8_t idx = (uint8_t)(seqEditChannel() - 1);
    fill = seqGenFillOf(idx);
    euclid = seqGenAlgoOf(idx) == SEQ_GEN_EUCLID;
    if (euclid) {
      Bjorklund<uint64_t, 10> eu;
      int16_t pulses = (int16_t)(((uint32_t)L * fill + 50) / 100);  // round
      if (pulses > (int16_t)L) pulses = (int16_t)L;
      bits = eu.compute((int8_t)L, (int8_t)pulses);
    }
    genSeedOnce();
  }
  // bake the inferred chords into the HARM track's own steps (the feeder is
  // only read).  A REST step carries the previous chord, so the harmony
  // holds through a source gap rather than inventing a new chord there
  int written = 0;
  uint8_t carry = path[0];
  for (uint8_t st = 0; st < (uint8_t)L; st++) {
    // a locked step is kept whole: the roll never clears it and the bake
    // never writes over it - the rule the KEYMODE4 generator follows
    if (k4Locked(st)) continue;
    if (has[st]) carry = path[st];
    if (automatic) {
      // the re-bake keeps the rhythmic signature: it refreshes already-
      // active steps only and never activates a disabled one
      if (!stepIsActive(st)) continue;
    } else {
      bool on = euclid ? (((bits >> st) & 1) != 0)
                       : ((uint8_t)random(100) < fill);
      if (!on) {
        if (stepIsActive(st)) stepGenClear(st);   // the roll says rest
        continue;
      }
    }
    uint8_t deg = has[st] ? path[st] : carry;
    uint8_t q = fwQuality(deg);
    uint8_t root = harmRoot(deg, sHarmThisCh, sHarmFeederCh);
    uint8_t inv = sHarmInv;
    if (inv == HARM_INV_BASS)      // INV = Bass: seat the feeder's own note
      inv = (sHarmInput || !has[st]) ? 0
                                     : harmInvForBass(deg, q, sHarmBassPc[st]);
    uint8_t notes[8];
    uint8_t n = chordBuildVoiced(root, q, harmExtOf(q), inv, sHarmSprd,
                                 sHarmShape, notes);   // F2 voicing bank
    if (n == 0) continue;
    if (automatic && stepChordSame(st, notes, n)) { written++; continue; }
    if (stepChordWrite(st, notes, n) < 0) continue;
    written++;
  }
  if (!automatic) {
    histRebuild();        // M3 re-anchors the K4 context on the pattern...
    k4Refresh();          // ...and re-ranks the proposals
  }
  return written;
}

int k4Harm() { return k4HarmBody(false); }

// the deferred auto re-bake entry (Keyboard.cpp harmRebakePoll): same
// inference, no snapshot, no context rebuild
int k4HarmRebake() { return k4HarmBody(true); }

// The chord identity a re-voice rebuilds from: the same triad-template
// match fxRootQ uses (lowest matching note wins - inversions cannot fool
// it), but reporting whether a triad was found at all - a dyad or a quartal
// stack has none and is not ours to re-voice
static bool harmChordId(const uint8_t *ch, uint8_t n, int *root, uint8_t *q) {
  bool pc[12] = {false};
  for (uint8_t i = 0; i < n; i++) pc[ch[i] % 12] = true;
  int best = -1;
  uint8_t bq = CHORD_Q_MAJ;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t r = (uint8_t)(ch[i] % 12);
    uint8_t qTry = CHORD_Q_MAJ;
    if (pc[(r + 4) % 12] && pc[(r + 7) % 12])      qTry = CHORD_Q_MAJ;
    else if (pc[(r + 3) % 12] && pc[(r + 7) % 12]) qTry = CHORD_Q_MIN;
    else if (pc[(r + 3) % 12] && pc[(r + 6) % 12]) qTry = CHORD_Q_DIM;
    else if (pc[(r + 5) % 12] && pc[(r + 7) % 12]) qTry = CHORD_Q_SUS;
    else if (pc[(r + 2) % 12] && pc[(r + 7) % 12]) qTry = CHORD_Q_SUS;
    else continue;                                 // this note is no root
    if (best < 0 || ch[i] < best) { best = ch[i]; bq = qTry; }
  }
  if (best < 0) return false;
  *root = best;
  *q = bq;
  return true;
}

// Live re-voice (F2 knob turn): rebuild every stored chord of the HARM
// track with the current SHAPE/SIZE/VOICE/INV settings.  Root + quality are
// recovered from the stored notes (harmChordId) and snapped to the bake's
// register, so a re-voiced step sounds like the bake would write it; a
// chord with no triad inside is left alone rather than flattened.  Writes
// go through stepChordWriteKeepAtt: the notes move, the step's attributes
// (att/FX/EMB/TRANS/mods) stay put.  The undo slot is claimed once per
// tweak burst (sRegenSnap, shared with k4Regenerate): M3-hold after a knob
// burst still lands on the pre-tweak progression.  Returns the steps
// rewritten
int k4HarmRevoice() {
  int L = seqPatLen();
  if (L <= 0 || L > 64) return -1;
  if (!sRegenSnap) {
    stepSnapshotTake();
    sRegenSnap = true;
  }
  buildFw();
  uint8_t ch = seqEditChannel();
  int written = 0;
  for (int st = 0; st < L; st++) {
    uint8_t n = 0;
    const uint8_t *nt = stepChordAtCh(ch, (uint8_t)st, &n);
    if (!nt || n < 2) continue;
    int root = 0;
    uint8_t q = CHORD_Q_MAJ;
    if (!harmChordId(nt, n, &root, &q)) continue;  // not a HARM chord
    uint8_t inv = sHarmInv;
    if (inv == HARM_INV_BASS) {   // INV = Bass follows the feeder here too
      uint8_t fb = 0;
      bool fhave = false;
      if (!sHarmInput) {
        uint8_t fc = harmFeederChannelCfg();
        uint8_t fn = 0;
        const uint8_t *fnt = (st < (int)seqPatLenOf((uint8_t)(fc - 1)))
                               ? stepChordAtCh(fc, (uint8_t)st, &fn) : 0;
        if (fnt && fn > 0) {
          fb = fnt[0];
          for (uint8_t i = 1; i < fn; i++) if (fnt[i] < fb) fb = fnt[i];
          fb = (uint8_t)(fb % 12);
          fhave = true;
        }
      }
      inv = fhave ? harmInvForBassPc((uint8_t)(root % 12), q, fb) : 0;
    }
    uint8_t notes[8];
    uint8_t m = chordBuildVoiced((uint8_t)root, q, harmExtOf(q), inv,
                                 sHarmSprd, sHarmShape, notes);
    if (m == 0) continue;
    if (stepChordSame((uint8_t)st, notes, m)) continue;
    if (stepChordWriteKeepAtt((uint8_t)st, notes, m) < 0) continue;
    written++;
  }
  return written;
}

// The chord HARM infers for ONE step: the same Viterbi the M3 bake uses, so
// activating a HARM track's step (with no held gesture) records exactly the
// chord the bake would have written there - a chord that fits the feeder
// bass/arp (never the feeder's raw single note), voiced with the F2 bank's
// SHAPE/SIZE/VOICE/INV settings.  Returns the note count
// (0 = nothing to record: no feeder content yet, or step past the pattern)
int k4HarmStepChord(uint8_t step, uint8_t *notes) {
  if (!notes) return 0;
  // a locked step keeps the chord it already holds - activation is the one
  // gesture that would otherwise replace it
  if (k4Locked(step)) {
    uint8_t ln = 0;
    const uint8_t *lnt = stepChordAt(step, &ln);
    if (lnt && ln > 0) {
      for (uint8_t i = 0; i < ln && i < 8; i++) notes[i] = lnt[i];
      return ln;
    }
  }
  uint8_t path[64];
  bool has[64];
  int L = harmInferPath(path, has);
  if (L <= 0 || step >= (uint8_t)L) return 0;
  uint8_t carry = path[0];
  bool any = false;
  uint8_t deg = path[0];
  for (uint8_t st = 0; st <= step; st++) {
    if (has[st]) { carry = path[st]; any = true; }
    deg = has[st] ? path[st] : carry;
  }
  if (!any) return 0;             // feeder empty up to here: keep pending
  uint8_t q = fwQuality(deg);
  uint8_t root = harmRoot(deg, sHarmThisCh, sHarmFeederCh);
  uint8_t inv = sHarmInv;
  if (inv == HARM_INV_BASS)
    inv = (sHarmInput || !has[step]) ? 0
                                     : harmInvForBass(deg, q, sHarmBassPc[step]);
  return chordBuildVoiced(root, q, harmExtOf(q), inv, sHarmSprd,
                          sHarmShape, notes);   // F2 voicing bank
}

// live re-apply while a GENRE/knob turn changes the parameters: same walk
// as M3, but the undo slot is claimed only once per tweak burst - the
// first count after any other gesture snapshots, so M3-hold still lands
// on the pre-tweak progression.  Locked steps are never touched
int k4Regenerate() {
  if (!sRegenSnap) {
    stepSnapshotTake();
    sRegenSnap = true;
  }
  return k4ApplyBody();
}

// VARIATION OPERATOR (bank 4) - what M3 does when the generator re-seeds:
// TRANSPOSE is the plain reseed, the other four transform the material that
// is already written instead of drawing new material
static int k4VariationOperators() {
  int L = seqPatLen();
  if (L <= 0 || L > 64) return 0;
  buildFw();
  uint8_t op = sTona[28];
  static uint8_t src[64][9];            // REORDER reads the old pattern first
  if (op == 2) {
    for (uint8_t st = 0; st < (uint8_t)L; st++) {
      uint8_t cnt = 0;
      const uint8_t *nt = stepChordAt(st, &cnt);
      uint8_t n = (nt && cnt <= 8) ? cnt : 0;
      src[st][0] = n;
      for (uint8_t i = 0; i < n; i++) src[st][1 + i] = nt[i];
    }
  }
  int changed = 0;
  for (uint8_t st = 0; st < (uint8_t)L; st++) {
    if (k4Locked(st)) continue;
    uint8_t cnt = 0;
    uint8_t notes[8];
    uint8_t n = 0;
    if (op == 2) {                       // REORDER: hand each step its
      n = src[st][0];                    // neighbour's chord
      for (uint8_t i = 0; i < n; i++) notes[i] = src[st][1 + i];
    } else {
      const uint8_t *nt = stepChordAt(st, &cnt);
      if (!nt || cnt == 0 || cnt > 8) continue;
      for (uint8_t i = 0; i < cnt; i++) notes[i] = nt[i];
      n = cnt;
      if (op == 1) {                     // REVOICE: next inversion up
        uint8_t tmp = notes[0];
        for (uint8_t i = 1; i < n; i++) notes[i - 1] = notes[i];
        notes[n - 1] = (uint8_t)((tmp + 12 <= 127) ? tmp + 12 : tmp);
      } else if (op == 3 && n < 6) {     // EXTEND: add the seventh
        notes[n++] = (uint8_t)((notes[0] + 10 <= 127) ? notes[0] + 10 : notes[0]);
      } else if (op == 4) {              // SUBSTITUTE through the EMB table
        uint8_t d = decodeChord(notes, n, 0, 0);
        if (d < 7) {
          uint8_t nd = subSw[d];
          uint8_t built = chordBuild((uint8_t)(12 * keyOctave() + 24 + sFw[nd]),
                                     fwQuality(nd), 0, 0, notes);
          if (built) n = built;
        }
      }
    }
    if (n == 0) continue;
    if (stepChordWrite(st, notes, n) >= 0) changed++;
  }
  histRebuild();
  k4Refresh();
  return changed;
}

// M3 tap: a new draw (reseed + generate), or the armed VAR operator's
// transform of the chords already written
int k4Variation() {
  if (sTona[28] != 0) {                  // a transform, not a new draw
    stepSnapshotTake();
    sRegenSnap = false;
    return k4VariationOperators();
  }
  sSeed = hash32(sSeed ^ (uint32_t)millis() ^ 0xB5297A4Du);
  if (sSeed == 0) sSeed = 0x9E3779B9u;
  return k4ApplyAll();
}

int k4Undo() {
  if (stepSnapshotRestore() < 0) return -1;
  sRegenSnap = false;               // the next tweak claims a fresh slot
  sChain = false;
  histRebuild();
  k4Refresh();
  return 0;
}

void k4Stop() {
  chordKey4Clear();
  sChain = false;
  sChainSd = 255;
  sHistN = 0;
  sHold = false;
  sEmbMenu = false;            // the EMB row never outlives KEYMODE4
  sTonality = false;           // ...nor the M2 composition menu
  sTonaBase = true;
  sEditMenu = false;           // ...nor the M1 edit menu
  sStepSel = -1;               // ...nor the held-step encoder row
  headerStickClear();          // nor the persistent progression header
}

// entering KEYMODE4: the first chord of the progression is the chord
// played in KEYMODE2 (the engine's kept notes seed the chain and the
// header); otherwise the progression re-anchors on the stored step before
// the focus
// entering KEYMODE4: the progression starts from the chord the engine
// still holds - the G#Dim just played in KEYMODE2 is degree 1 here ("C=
// G#Dim").  No held chord: re-anchor on the stored step before the focus
void k4Enter() {
  k4SeedOnce();               // this boot's draw: entered on a key press, so
                              // the clock carries entropy the boot cannot
  sChain = false;
  sChainSd = 255;
  if (chordCount() > 0) {
    const uint8_t *nt = chordNotes();
    uint8_t r, q;
    uint8_t d = decodeChord(nt, chordCount(), &r, &q);
    sChainDeg = d;
    sChainBass = (uint8_t)(nt[0] % 12);
    sChainRoot = r;
    sChainQ = q;
    sChainSd = sdTgtOfNotes(nt, chordCount(), r);   // V/x seeds the pull
    sChain = true;
    sHistN = 0;
    histPush(r, q);
  } else {
    histRebuild();
  }
  k4Refresh();
  k4Announce();
}

// ---------------------------------------------------------------------------
// header announcements: roman numerals, e.g. "I", "vi", "bVII", "Vsus".
// Borrowed roots are named from the scale degree they sit below
// (Db->bII, Ab->bVI, F#->bV ...); minor/diminished are lowercase
// ---------------------------------------------------------------------------
static void numeral(uint8_t pc, uint8_t q, char *out, size_t cap) {
  static const char *up[7] = { "I", "II", "III", "IV", "V", "VI", "VII" };
  uint8_t d;
  char acc = 0;
  if (fwHas(pc)) {
    d = fwDeg(pc);
  } else {
    // borrowed root: name it from the NEAREST degree above it (Ab->bVI,
    // Db->bII, G#/Ab dim -> bvi) - smallest positive interval wins
    acc = 'b';
    d = 0;
    uint8_t best = 7;
    for (uint8_t i = 0; i < 7; i++) {
      uint8_t iv = (uint8_t)((sFw[i] - pc + 12) % 12);
      if (iv >= 1 && iv <= 6 && iv < best) { best = iv; d = i; }
    }
  }
  uint8_t n = 0;
  if (acc && n < cap - 1) out[n++] = acc;
  const char *base = up[d];
  bool lower = (q == CHORD_Q_MIN || q == CHORD_Q_DIM);
  while (*base && n < cap - 4) {
    out[n++] = lower ? (char)(*base + ('a' - 'A')) : *base;
    base++;
  }
  if (q == CHORD_Q_DIM && n < cap - 1) {
    out[n++] = '\xB0';               // degree sign as Latin-1 byte: drawStr
  } else if (q == CHORD_Q_SUS && n < cap - 4) {   // is 8-bit, not UTF-8
    out[n++] = 's';
    out[n++] = 'u';
    out[n++] = 's';
  }
  out[n] = '\0';
}

// the held-step row's value cells: DEG = the stored chord's degree as the
// header names it, INV = which chord tone sits in the bass (root / 1st /
// 2nd / 3rd from the LOWEST tone's interval to the root - the transforms
// keep the array sorted, so the audible bass is always nt[0]... unless a
// generator reordered it, hence the explicit minimum)
bool k4StepLabels(uint8_t step, char *deg, size_t dcap,
                  char *inv, size_t icap) {
  uint8_t n = 0;
  const uint8_t *nt = stepChordAt(step, &n);
  if (n == 0) return false;
  uint8_t root = 0, q = CHORD_Q_MAJ;
  decodeChord(nt, n, &root, &q);
  if (deg && dcap) numeral(root, q, deg, dcap);
  uint8_t low = nt[0];
  for (uint8_t i = 1; i < n; i++) if (nt[i] < low) low = nt[i];
  uint8_t iv = (uint8_t)(((low % 12) + 12 - (root % 12)) % 12);
  const char *b;
  if (iv == 0) b = "root";
  else if (iv <= 4) b = "1st";          // m3/M3 (+ the odd m2/M2 edge)
  else if (iv <= 8) b = "2nd";          // P4/tri/P5/A5 (aug 2nd inv = A5)
  else b = "3rd";                       // m6/M6/m7 (7th chord, 3rd inv)
  if (inv && icap) snprintf(inv, icap, "%s", b);
  return true;
}

// append a whole token (" V", " > ") only if it fits - numerals are never
// cut in half, the header just stops growing
static int annAppend(char *buf, int off, size_t cap, const char *s) {
  size_t len = strlen(s);
  if (off < 0 || (size_t)off + len >= cap) return off;
  memcpy(buf + off, s, len);
  off += (int)len;
  buf[off] = '\0';
  return off;
}

// the header's progression: the walk so far (first chord = the KEYMODE2
// chord on entry / the stored step before the focus), then the proposals
// the lit keys offer - "V vi > I IV".  The focused step itself needs no
// header prefix: the sequencer pads already mark it.  It STAYS in the
// header (persistent slot); the panel draws a transient message on the info
// stripe instead, so the progression is never covered there
void k4Announce() {
  char buf[24];
  int off = 0;
  buf[0] = '\0';
  for (uint8_t i = 0; i < sHistN; i++) {
    char sym[8], piece[10];
    numeral(sHistRoot[i], sHistQ[i], sym, sizeof(sym));
    snprintf(piece, sizeof(piece), " %s", sym);
    off = annAppend(buf, off, sizeof(buf), piece);
  }
  if (sHistN) off = annAppend(buf, off, sizeof(buf), " >");   // pieces
  for (uint8_t r = 0; r < K4_PROPOSE; r++) {                   // carry " "

    int pc = -1;
    for (uint8_t i = 0; i < 12; i++)
      if (sRank[i] == (int8_t)r) { pc = (int)i; break; }
    if (pc < 0) continue;
    char sym[8], piece[10];
    numeral((uint8_t)pc, sQual[pc], sym, sizeof(sym));
    snprintf(piece, sizeof(piece), " %s", sym);
    off = annAppend(buf, off, sizeof(buf), piece);
  }
  headerSetStick(buf);
}

// a held-step edit rewrote a stored chord: the audition chain re-anchors on
// the pattern (a stale chain must not outlive the edit), the walk is rebuilt
// so the header opens on the chord that is now stored, and the proposals are
// re-ranked before the announcement
void k4StepChanged() {
  sChain = false;
  histRebuild();
  k4Refresh();
  k4Announce();
}

// the WRITTEN progression: the pattern's chords in order, first four
// numerals + how many follow ("I V vi IV +8") - what M3/F1/undo produced.
// It takes the PERSISTENT header slot, not the info stripe: the header is
// where the progression lives, and announcing on the stripe left the walk +
// proposals of the pattern it had just replaced sitting above it, so the two
// progressions on screen disagreed.  A knob turn or a focus move re-ranks
// the slot as usual
void k4AnnouncePattern() {
  char buf[24];
  int off = 0;
  buf[0] = '\0';
  uint8_t shown = 0, rest = 0;
  int L = seqPatLen();
  for (uint8_t st = 0; st < (uint8_t)L && st < 64; st++) {
    uint8_t n = 0;
    const uint8_t *nt = stepChordAt(st, &n);
    if (n == 0) continue;
    uint8_t root, q;
    decodeChord(nt, n, &root, &q);
    if (shown >= 4) { rest++; continue; }
    char sym[8], piece[10];
    numeral(root, q, sym, sizeof(sym));
    snprintf(piece, sizeof(piece), " %s", sym);
    // annAppend never cuts a numeral, so a long `sus`/`dim` chord is left out
    // whole (and counted in the tail) instead of being spelled as another one
    int next = annAppend(buf, off, sizeof(buf), piece);
    if (next == off) { rest++; continue; }
    off = next;
    shown++;
  }
  if (off && rest) {
    char tail[8];
    snprintf(tail, sizeof(tail), " +%u", (unsigned)rest);
    annAppend(buf, off, sizeof(buf), tail);         // dropped when full
  }
  headerSetStick(buf[0] ? buf : "No Chords");
}

// ---------------------------------------------------------------------------
// proposals for the LED hook
// ---------------------------------------------------------------------------
int8_t k4KeyRank(uint8_t pc) {
  if (pc >= 12) return -1;
  return sRank[pc];
}

bool k4KeyBorrowed(uint8_t pc) {
  if (pc >= 12) return false;
  return sBorrow[pc];
}
