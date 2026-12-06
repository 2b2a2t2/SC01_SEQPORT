// Operads.h - the operad of multi-patterns
// (S. Giraudo, "Generation of musical patterns through operads",
// arXiv:2104.12432, sections 1.2, 2.2 and 3.2).  Pure logic, no Arduino:
// Key4.cpp builds the OPERADS tool on it and tools/operad_test.cpp checks it
// against the paper's own examples, so the algebra and the phrase builder are
// verified without a board.
//
//   degree pattern   d = d_1 ... d_n            arity |d| = n
//   rhythm pattern   r, a word of cells over {rest, beat}; |r| = its beats
//   pattern          p = (d, r) with |d| = |r|
//   multi-pattern    m = (m_1 ... m_V): V patterns of equal arity and length
//
// The operad's only law is the partial composition (paper eq. 21-23):
//   d o_i d' = d_1 .. d_{i-1}, (d'_1 + d_i) .. (d'_{|d'|} + d_i), d_{i+1} .. d_n
//   r o_i r' = r with its i-th beat cell replaced by the whole word r'
//   p o_i p' = (d o_i d', r o_i r'),   m o_i m' = voice-wise
// so |x o_i y| = |x| + |y| - 1 and len(x o_i y) = len(x) - 1 + len(y).  P is the
// Hadamard product DP (x) RP; P_V is a suboperad of the V-fold product, and the
// restriction used here - every voice shares one rhythm word - is the part of
// it where the grafted lengths always agree, so composition is closed.
//
// The unit is one beat carrying degree 0.  mir() (prop. 2.2.8) reads a
// multi-pattern right to left and phi(alpha, beta) (prop. 2.2.7) multiplies
// every degree by alpha and every rest by beta; both are operad maps, so
// applying them to a whole phrase is the paper's own suggestion.
//
// build() is the paper's generation setting with a length target instead of a
// rule count: a pattern of L steps wants a word of L cells, so the phrase is
// grown by composing rules into it until its word covers the pattern, and
// `nest` extra rules are then grafted into the finished phrase (that is the
// depth of its composition tree).  One cell is one step, which is why the
// rhythm word decides how often the chord changes.

#ifndef OPERADS_H
#define OPERADS_H

#include <stdint.h>

namespace opd {

enum { MAX_VOICES = 6, MAX_BEATS = 64, MAX_CELLS = 96 };

struct Multi {
  uint8_t voices;                                 // V, the stacked voices
  uint8_t arity;                                  // |m|, beats (degrees per voice)
  uint8_t cells;                                  // len(m), rhythm word length
  uint8_t cell[MAX_CELLS];                        // 1 = beat, 0 = rest
  int8_t deg[MAX_VOICES][MAX_BEATS];              // one degree per voice per beat
};

// what the tool's knobs mean, in one place
struct Params {
  uint8_t voices;    // 1..4   stacked rows
  uint8_t nest;      // 0..5   extra rules grafted into the finished phrase
  uint8_t arity;     // 1..4   largest rule in beats (the grow step uses >= 2)
  uint8_t fam;       // 0..3   EVEN / DOT / SWING / SPARSE rhythm word
  uint8_t set;       // 0..3   TURN / WALK / LEAP / PEDAL melody cell
  uint8_t stepMax;   // 1..7   widest melodic step
  uint8_t span;      // 1..12  how far the walk may leave its beat
  uint8_t dir;       // 0..3   UP / DOWN / ZIG / ARCH
  uint8_t vox;       // 0..2   CLOSE / OPEN / WIDE voice stack
  uint8_t melody;    // 0..1   ALL rows walk, or only the TOP one
  uint8_t colour;    // 0..3   forbidden interval: 1 = 2nd, 2 = tritone
  uint8_t graft;     // 0..2   ALL / ODD / EVEN beats may take a rule
  uint8_t mem;       // 0..1   1ST / 2ND: after a leap the walk turns back
  bool ruleMir;      // mirror each rule as it is drawn
  bool orderUp;      // synchronous composition: up or (paper) down
  bool full;         // synchronous (whole composition) or partial
  bool mirror;       // mir on the finished phrase
  uint8_t alpha;     // 1..3   phi's degree multiple
  uint8_t beta;      // 0..3   phi's rest stretch (1 = untouched)
};

inline Params defaults() {
  Params p = { 3, 3, 2, 1, 0, 2, 7, 2, 0, 0, 1, 0, 0,
               false, false, false, false, 1, 1 };
  return p;
}

// the unit of the V-music box operad: one beat, every voice on degree 0
inline void unit(Multi &x, uint8_t voices) {
  x.voices = (uint8_t)(voices < 1 ? 1 : (voices > MAX_VOICES ? MAX_VOICES : voices));
  x.arity = 1;
  x.cells = 1;
  x.cell[0] = 1;
  for (uint8_t v = 0; v < MAX_VOICES; v++) x.deg[v][0] = 0;
}

// Cell index of the i-th beat (0-based).  -1 when the word has fewer beats.
inline int beatCell(const Multi &x, uint8_t i) {
  int seen = 0;
  for (int c = 0; c < x.cells; c++) {
    if (!x.cell[c]) continue;
    if (seen == (int)i) return c;
    seen++;
  }
  return -1;
}

// The beat that owns a cell.  Under the paper's duration convention each beat
// sounds for its own cell plus the rests after it, and the rests before the
// first beat are silence - so this returns -1 for the lead-in.
inline int beatOfCell(const Multi &x, int cell) {
  int seen = -1;
  for (int c = 0; c <= cell && c < x.cells; c++)
    if (x.cell[c]) seen++;
  return seen;
}

// x := x o_i y  (i is 0-based; the paper's i is 1-based).  Returns false and
// leaves x untouched when the two are not composable or the result would not
// fit the buffers.
inline bool compose(Multi &x, const Multi &y, uint8_t i) {
  if (x.voices != y.voices || y.arity == 0 || y.cells == 0) return false;
  if (i >= x.arity) return false;
  int beats = (int)x.arity + (int)y.arity - 1;
  int cells = (int)x.cells - 1 + (int)y.cells;
  if (beats > MAX_BEATS || cells > MAX_CELLS) return false;
  int pos = beatCell(x, i);
  if (pos < 0) return false;

  // RP: the i-th beat cell is replaced by the whole word of y.  Move the tail
  // right first, then copy y's word into the gap (the two regions cannot
  // overlap once the tail has moved).
  int tail = (int)x.cells - 1 - pos;
  for (int k = tail - 1; k >= 0; k--)
    x.cell[pos + (int)y.cells + k] = x.cell[pos + 1 + k];
  for (int c = 0; c < (int)y.cells; c++) x.cell[pos + c] = y.cell[c];
  x.cells = (uint8_t)cells;

  // DP: y's degrees are shifted by x's degree at the graft point, added per
  // voice (the monoid Z acts by translation).  The sum is folded by octaves
  // (7 degrees) so a long composition tree stays inside two octaves instead
  // of drifting away from the key.
  for (uint8_t v = 0; v < x.voices; v++) {
    int base = (int)x.deg[v][i];
    for (int q = (int)x.arity - 1; q > (int)i; q--)
      x.deg[v][q + (int)y.arity - 1] = x.deg[v][q];
    for (uint8_t q = 0; q < y.arity; q++) {
      int d = (int)y.deg[v][q] + base;
      while (d > 12) d -= 7;
      while (d < -12) d += 7;
      x.deg[v][i + q] = (int8_t)d;
    }
  }
  x.arity = (uint8_t)beats;
  return true;
}

// mir: read the multi-pattern right to left (prop. 2.2.8, an operad
// anti-automorphism - so it may be applied to a finished phrase).
inline void mir(Multi &x) {
  for (int c = 0; c < (int)x.cells / 2; c++) {
    uint8_t t = x.cell[c];
    x.cell[c] = x.cell[x.cells - 1 - c];
    x.cell[x.cells - 1 - c] = t;
  }
  for (uint8_t v = 0; v < x.voices; v++)
    for (int q = 0; q < (int)x.arity / 2; q++) {
      int8_t t = x.deg[v][q];
      x.deg[v][q] = x.deg[v][x.arity - 1 - q];
      x.deg[v][x.arity - 1 - q] = t;
    }
}

// phi: every degree times alpha (alpha 0 empties the phrase onto the tonic).
inline void multDegrees(Multi &x, int8_t alpha) {
  for (uint8_t v = 0; v < x.voices; v++)
    for (uint8_t q = 0; q < x.arity; q++) {
      int d = (int)x.deg[v][q] * (int)alpha;
      while (d > 12) d -= 7;
      while (d < -12) d += 7;
      x.deg[v][q] = (int8_t)d;
    }
}

// phi: every rest cell becomes beta rests (beta 0 removes them, which also
// shortens the phrase).
inline void stretch(Multi &x, uint8_t beta) {
  uint8_t out[MAX_CELLS];
  int n = 0;
  for (int c = 0; c < (int)x.cells; c++) {
    if (x.cell[c]) {
      if (n < MAX_CELLS) out[n++] = 1;
    } else {
      for (uint8_t k = 0; k < beta && n < MAX_CELLS; k++) out[n++] = 0;
    }
  }
  if (n < 1) {                      // a word of beats only cannot empty
    out[0] = 1;
    n = 1;
  }
  for (int c = 0; c < n; c++) x.cell[c] = out[c];
  x.cells = (uint8_t)n;
}

// fit: keep only the beats that sound inside the pattern.  A beat whose cell
// starts at or after the pattern's length never plays, and leaving it in the
// word would make the phrase look longer than the pattern can hear, so whole
// beats are dropped from the end - never part of one - and the rests that the
// last beat no longer reaches are trimmed.  What is left still ends on a beat,
// so the phrase's ending is a chord rather than a cut.
inline void fit(Multi &x, uint16_t target) {
  if (target < 1) target = 1;
  while (x.arity > 1) {
    int pos = beatCell(x, (uint8_t)(x.arity - 1));
    if (pos < 0 || pos < (int)target) break;   // this beat sounds: keep it
    x.cells = (uint8_t)pos;                    // drop its cell and its rests
    x.arity--;
  }
  if ((int)x.cells > (int)target) x.cells = (uint8_t)target;
}

// ---------------------------------------------------------------------------
// rules and generation
// ---------------------------------------------------------------------------

// where the other voices sit above the melody's degree
inline const int8_t *voxStack(uint8_t vox) {
  // one row per voice, up to MAX_VOICES: the first four are the old triad/7th
  // stacks, the two extra rows only sound at VOICES 5-6 (the loop folds a
  // degree above 12 back by 7, so a six-row stack stays a chord)
  static const int8_t v[3][MAX_VOICES] = {
    { 0, 2, 4, 6, 8, 10 },    // CLOSE - diatonic 1 3 5 7 9 11
    { 0, 4, 7, 10, 12, 14 },  // OPEN  - 1 5 8 11 13 15
    { 0, 4, 8, 12, 16, 20 },  // WIDE  - stacked fifths, 1 5 9 13 17 21
  };
  return v[vox % 3];
}

// one rule: a homorhythmic multi-pattern in scale degrees.  `beats` cells of
// the rhythm family carry the word; the melody walks the cell's interval word,
// clamped by stepMax and span and signed by dir, with `draw` varying the
// magnitudes so two rules of the same size are not the same rule.  Only the
// top voice takes the walk when melody = TOP, the rest hold their stack.
inline void rule(Multi &r, const Params &p, uint8_t beats, uint32_t draw) {
  // rhythm words: ONE beat each followed by its rests, so a rule of b beats
  // always carries exactly b beat cells (arity and word can never disagree)
  // and the family is the beat's length in steps: 1 / 2 / 3 / 4
  static const uint8_t famCells[4] = { 1, 2, 3, 4 };
  static const uint8_t famWord[4][4] = {
    { 1 }, { 1, 0 }, { 1, 0, 0 }, { 1, 0, 0, 0 }
  };
  // melodic interval words: TURN / WALK / LEAP / PEDAL
  static const int8_t cellStep[4][4][3] = {
    { { 0 }, { 1 }, { 1, -1 }, { 1, -1, 1 } },
    { { 0 }, { 1 }, { 1, 1 },  { 2, -1 } },
    { { 0 }, { 2 }, { 2, 1 },  { 3, -2 } },
    { { 0 }, { 0 }, { 1, -1 }, { 5, -5 } },
  };
  uint8_t fam = (uint8_t)(p.fam & 3);
  uint8_t set = (uint8_t)(p.set & 3);
  uint8_t dir = (uint8_t)(p.dir & 3);
  uint8_t stepMax = p.stepMax ? p.stepMax : 1;
  if (stepMax > 7) stepMax = 7;
  uint8_t span = p.span ? p.span : 1;
  if (span > 12) span = 12;

  unit(r, p.voices);
  if (beats < 1) beats = 1;
  if (beats > MAX_BEATS) beats = MAX_BEATS;
  r.arity = beats;
  r.cells = 0;
  for (uint8_t b = 0; b < beats; b++)
    for (uint8_t k = 0; k < famCells[fam]; k++)
      if (r.cells < MAX_CELLS) r.cell[r.cells++] = famWord[fam][k];

  int8_t mel[MAX_BEATS];
  mel[0] = 0;
  int cur = 0;
  int lastStep = 0;                  // the previous interval, signed
  // the interval word is one row per beat length, and both indices are held
  // inside the table: arity is 2..4 today, but the function takes any length
  // and reading past the third interval was undefined behaviour
  uint8_t ci = (beats > 4) ? 3 : (uint8_t)(beats - 1);
  for (uint8_t q = 1; q < beats; q++) {
    int s = cellStep[set][ci][(uint8_t)((q - 1) % 3)];
    if (s < 0) s = -s;
    if ((draw >> (q - 1)) & 1u)       // this rule's own variant of the cell
      s += (s < (int)stepMax) ? 1 : -1;
    if (s < 1) s = 1;
    if (s > (int)stepMax) s = (int)stepMax;
    bool up;
    if (dir == 1) up = false;                  // DOWN
    else if (dir == 2) up = (q & 1) != 0;      // ZIG
    else if (dir == 3) up = (2 * q) < beats;   // ARCH
    else up = true;                            // UP
    // WALK MEMORY (2ND order): once a cell has leapt three degrees or more,
    // the next interval turns back - without this every interval is drawn
    // independently and a rule can climb or fall in one direction forever,
    // which is what makes a long chain sound like a scale rather than a line
    if (p.mem && q >= 2 && (lastStep >= 3 || lastStep <= -3)) up = !up;
    int step = up ? s : -s;
    lastStep = step;
    cur += step;
    if (cur > (int)span) cur = (int)span;
    if (cur < -(int)span) cur = -(int)span;
    mel[q] = (int8_t)cur;
  }
  const int8_t *vox = voxStack(p.vox);
  for (uint8_t v = 0; v < r.voices; v++)
    for (uint8_t q = 0; q < beats; q++) {
      int d = (int)vox[v];
      if (p.melody == 0 || v + 1 == r.voices) d += (int)mel[q];
      if (d > 12) d -= 7;
      if (d < -12) d += 7;
      r.deg[v][q] = (int8_t)d;
    }
}

// the coloured gate (paper section 3.1): a composition is refused when the
// chord it would graft at beat i holds an interval the colour forbids.  That
// is the paper's use of colours - they forbid some intervals, nothing else -
// and the intervals are read in scale degrees (1 = a second, 3 = a fourth,
// where a diatonic tritone sits).
inline bool colourOk(const Multi &x, const Multi &y, uint8_t i, uint8_t colour) {
  if (!colour || x.voices < 2 || i >= x.arity) return true;
  for (uint8_t v = 0; v < x.voices; v++)
    for (uint8_t w = (uint8_t)(v + 1); w < x.voices; w++) {
      int d = ((int)x.deg[v][i] + (int)y.deg[v][0]) -
              ((int)x.deg[w][i] + (int)y.deg[w][0]);
      if (d < 0) d = -d;
      if ((colour & 1u) && d == 1) return false;   // NO 2ND
      if ((colour & 2u) && d == 3) return false;   // NO FOURTH / TRITONE
    }
  return true;
}

inline bool graftOk(uint8_t graft, uint8_t i) {
  if (graft == 1) return (i & 1) != 0;   // ODD
  if (graft == 2) return (i & 1) == 0;   // EVEN
  return true;
}

inline uint32_t next(uint32_t &s) {
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

// Grow `m` until its word covers `target` cells, then graft `nest` extra rules
// into the finished phrase.  scratch is a caller-owned second buffer so this
// needs no dynamic memory.  One cell is one step, so a longer pattern carries
// more beats - and therefore more chords - while the rhythm family decides how
// many cells each beat lasts.  A rule is only grafted when its word still fits
// inside `target`, and the finished phrase is fitted to it at the end, so the
// word finishes on a beat the pattern can hear instead of overshooting it and
// losing its last chords to the pattern's end.
inline bool build(Multi &m, Multi &scratch, const Params &p, uint16_t target,
                  uint32_t seed) {
  unit(m, p.voices);
  if (target < 1) target = 1;
  if (target > MAX_CELLS) target = MAX_CELLS;
  uint32_t s = seed ? seed : 0x9E3779B9u;
  uint8_t hi = p.arity < 2 ? 2 : (p.arity > 4 ? 4 : p.arity);

  // grow: a rule of b beats adds b - 1 beats and (famCells * b) - 1 cells
  uint32_t budget = (uint32_t)target * 4u + 16u;
  while (m.cells < target && m.cells < MAX_CELLS && budget--) {
    uint8_t beats = (uint8_t)(2 + next(s) % (hi - 1));   // 2..hi
    uint32_t draw = next(s);
    // a graft replaces one cell with the rule's whole word, so a rule that
    // would reach past the pattern is shortened until its word fits
    for (; beats >= 2; beats--) {
      rule(scratch, p, beats, draw);
      if ((int)m.cells - 1 + (int)scratch.cells <= (int)target) break;
    }
    if (beats < 2) break;               // not even the smallest rule fits
    if (p.ruleMir) mir(scratch);
    bool done = false;
    for (uint8_t t = 0; t < 6 && !done; t++) {
      uint8_t i = (uint8_t)(next(s) % m.arity);
      if (!graftOk(p.graft, i)) continue;
      if (!colourOk(m, scratch, i, p.colour)) continue;
      done = compose(m, scratch, i);
    }
    if (!done && m.cells >= target) break;
  }

  // nest: the depth of the composition tree above the grown phrase
  for (uint8_t r = 0; r < p.nest; r++) {
    uint8_t beats = (uint8_t)(1 + next(s) % hi);
    rule(scratch, p, beats, next(s));
    if (p.ruleMir) mir(scratch);
    if (p.full) {                       // synchronous composition
      if (p.orderUp) {
        // ascending: every graft pushes the beats above it right by |rule|-1
        uint8_t n0 = m.arity, off = 0;
        for (uint8_t j = 0; j < n0; j++) {
          uint8_t i = (uint8_t)(j + off);
          if (!graftOk(p.graft, j)) continue;
          if (i >= m.arity) break;
          if (!colourOk(m, scratch, i, p.colour)) continue;
          if (compose(m, scratch, i)) off = (uint8_t)(off + scratch.arity - 1);
        }
      } else {                          // descending, as the paper has it
        for (int j = (int)m.arity - 1; j >= 0; j--) {
          if (!graftOk(p.graft, (uint8_t)j)) continue;
          if (!colourOk(m, scratch, (uint8_t)j, p.colour)) continue;
          compose(m, scratch, (uint8_t)j);
        }
      }
    } else {                            // partial: one graft a round
      for (uint8_t t = 0; t < 8; t++) {
        uint8_t i = (uint8_t)(next(s) % m.arity);
        if (!graftOk(p.graft, i)) continue;
        if (!colourOk(m, scratch, i, p.colour)) continue;
        if (compose(m, scratch, i)) break;
      }
    }
  }

  if (p.mirror) mir(m);                 // MIRROR: the whole phrase
  if (p.alpha != 1) multDegrees(m, (int8_t)p.alpha);
  if (p.beta != 1) stretch(m, p.beta);
  fit(m, target);                       // the word ends on a beat that sounds
  return m.cells > 1 && m.arity > 0;
}

}  // namespace opd

#endif  // OPERADS_H
