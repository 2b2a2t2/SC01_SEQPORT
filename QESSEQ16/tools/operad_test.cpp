// Host check of Operads.h against the paper's own worked examples and the operad
// axioms.  No board, no Arduino - this is the algebra, so it can be checked here:
//
//   clang++ -std=c++11 -Wall -Wextra -O1 tools/operad_test.cpp -o /tmp/operad_test
//   /tmp/operad_test

#include <stdio.h>

#include "../Operads.h"

static int failures = 0;
static int checks = 0;

static void expect(bool ok, const char *what) {
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL  %s\n", what);
  }
}

// --- builders --------------------------------------------------------------
// degree pattern as a multi-pattern of one voice, one cell per degree
static opd::Multi fromDegrees(const int8_t *d, int n) {
  opd::Multi x;
  opd::unit(x, 1);
  x.arity = (uint8_t)n;
  x.cells = (uint8_t)n;
  for (int i = 0; i < n; i++) x.cell[i] = 1;
  for (int i = 0; i < n; i++) x.deg[0][i] = d[i];
  return x;
}

// rhythm word over `beats` with explicit cells (1 = beat, 0 = rest)
static opd::Multi fromWord(const uint8_t *w, int cells, int beats) {
  opd::Multi x;
  opd::unit(x, 1);
  x.arity = (uint8_t)beats;
  x.cells = (uint8_t)cells;
  for (int i = 0; i < cells; i++) x.cell[i] = w[i];
  for (int i = 0; i < beats; i++) x.deg[0][i] = (int8_t)i;
  return x;
}

static bool sameWord(const opd::Multi &x, const uint8_t *w, int n) {
  if (x.cells != n) return false;
  for (int i = 0; i < n; i++) if (x.cell[i] != w[i]) return false;
  return true;
}

static bool sameDegrees(const opd::Multi &x, const int8_t *d, int n) {
  if (x.arity != n) return false;
  for (int i = 0; i < n; i++) if (x.deg[0][i] != d[i]) return false;
  return true;
}

// number of beat cells in the word: it must equal the arity
static int wordBeats(const opd::Multi &m) {
  int n = 0;
  for (int c = 0; c < m.cells; c++) if (m.cell[c]) n++;
  return n;
}

// how often the chord (the whole voice tuple) changes over the first `steps`
// steps of the pattern: the count a player hears as movement
static int chordChanges(const opd::Multi &m, int steps) {
  int changes = 0, prevBeat = -1;
  for (int c = 0; c < steps; c++) {
    int beat = opd::beatOfCell(m, c);
    if (beat < 0) continue;
    if (prevBeat >= 0) {
      bool same = true;
      for (uint8_t v = 0; v < m.voices; v++)
        if (m.deg[v][beat] != m.deg[v][prevBeat]) same = false;
      if (!same) changes++;
    }
    prevBeat = beat;
  }
  return changes;
}

int main() {
  // 1. the paper's degree example (eq. 22): 01234 o_2 1 1 0 = 0021234
  {
    int8_t d[] = { 0, 1, 2, 3, 4 };
    int8_t e[] = { -1, 1, 0 };
    int8_t want[] = { 0, 0, 2, 1, 2, 3, 4 };
    opd::Multi x = fromDegrees(d, 5);
    opd::Multi y = fromDegrees(e, 3);
    bool ok = opd::compose(x, y, 1);        // 0-based i = the paper's 2
    expect(ok, "degree example composes");
    expect(sameDegrees(x, want, 7), "01234 o_2 1-10 = 0021234");
    expect(x.cells == 7, "degree example keeps 7 cells");
  }

  // 2. rhythm: the i-th beat cell becomes the whole word of the rule (eq. 23)
  {
    uint8_t w[] = { 1, 1, 1 };
    uint8_t e[] = { 1, 0 };
    uint8_t want[] = { 1, 0, 1, 1 };
    opd::Multi x = fromWord(w, 3, 3);
    opd::Multi y = fromWord(e, 2, 1);
    expect(opd::compose(x, y, 0), "rhythm example composes");
    expect(sameWord(x, want, 4), "the beat cell is replaced by the rule word");
    expect(x.arity == 3 && x.cells == 4, "|x o y| = 3, len = 4");
  }

  // 3. unit laws: 1 o_1 y = y and x o_i 1 = x
  {
    int8_t d[] = { 3, -2, 5 };
    opd::Multi y = fromDegrees(d, 3);
    opd::Multi one;
    opd::unit(one, 1);
    opd::Multi a = one;
    expect(opd::compose(a, y, 0), "unit composes on the left");
    expect(sameDegrees(a, d, 3), "1 o_1 y = y");
    opd::Multi b = y;
    opd::Multi u;
    opd::unit(u, 1);
    expect(opd::compose(b, u, 1), "unit composes on the right");
    expect(sameDegrees(b, d, 3), "x o_i 1 = x");
  }

  // 4. associativity (eq. 12): (x o_i y) o_{i+j} z = x o_i (y o_j z)
  {
    int8_t xd[] = { 1, 2, 3, -4 };
    int8_t yd[] = { 5, -1 };
    int8_t zd[] = { 2, 2, 2 };
    opd::Multi x = fromDegrees(xd, 4);
    opd::Multi y = fromDegrees(yd, 2);
    opd::Multi z = fromDegrees(zd, 3);
    opd::Multi left = x, right = x, yz = y;
    expect(opd::compose(left, y, 1), "assoc left first graft");
    expect(opd::compose(left, z, 1 + 1), "assoc left second graft");
    expect(opd::compose(yz, z, 1), "assoc right inner graft");
    expect(opd::compose(right, yz, 1), "assoc right outer graft");
    expect(left.arity == right.arity && left.cells == right.cells,
           "associativity keeps the arity and length");
    bool same = left.arity == right.arity;
    for (uint8_t i = 0; same && i < left.arity; i++)
      if (left.deg[0][i] != right.deg[0][i]) same = false;
    expect(same, "(x o_i y) o_{i+j} z = x o_i (y o_j z)");
  }

  // 5. locality (eq. 13): (x o_i y) o_{j+|y|-1} z = (x o_j z) o_i y, i < j
  {
    int8_t xd[] = { 0, 4, 1, -2 };
    int8_t yd[] = { 1, 1 };
    int8_t zd[] = { -3, 2 };
    opd::Multi x = fromDegrees(xd, 4);
    opd::Multi y = fromDegrees(yd, 2);
    opd::Multi z = fromDegrees(zd, 2);
    opd::Multi left = x, right = x;
    expect(opd::compose(left, y, 0), "locality left inner");
    expect(opd::compose(left, z, 2 + 2 - 1), "locality left outer");
    expect(opd::compose(right, z, 2), "locality right inner");
    expect(opd::compose(right, y, 0), "locality right outer");
    bool same = left.arity == right.arity && left.cells == right.cells;
    for (uint8_t i = 0; same && i < left.arity; i++)
      if (left.deg[0][i] != right.deg[0][i]) same = false;
    expect(same, "two disjoint grafts commute");
  }

  // 6. mir is an involution and mirrors the word and the degrees
  {
    int8_t d[] = { 0, 1, 2 };
    uint8_t w[] = { 1, 0, 1, 0 };
    opd::Multi x = fromDegrees(d, 3);
    for (int i = 0; i < 4; i++) x.cell[i] = w[i];
    x.cells = 4;
    opd::Multi back = x;
    opd::mir(x);
    expect(sameDegrees(x, (const int8_t[]){ 2, 1, 0 }, 3), "mir reverses degrees");
    expect(sameWord(x, (const uint8_t[]){ 0, 1, 0, 1 }, 4), "mir reverses cells");
    opd::mir(x);
    bool same = sameDegrees(x, d, 3);
    for (int i = 0; same && i < 4; i++) if (back.cell[i] != x.cell[i]) same = false;
    expect(same, "mir twice is the identity");
  }

  // 7. phi: multDegrees scales, stretch expands the rests
  {
    int8_t d[] = { 1, -2, 3 };
    opd::Multi x = fromDegrees(d, 3);
    opd::multDegrees(x, 2);
    expect(sameDegrees(x, (const int8_t[]){ 2, -4, 6 }, 3), "multDegrees(2) doubles");
    uint8_t w[] = { 1, 0, 1 };
    opd::Multi r = fromWord(w, 3, 2);
    opd::stretch(r, 2);
    expect(sameWord(r, (const uint8_t[]){ 1, 0, 0, 1 }, 4), "stretch(2) doubles a rest");
    opd::Multi q = fromWord(w, 3, 2);
    opd::stretch(q, 0);
    expect(sameWord(q, (const uint8_t[]){ 1, 1 }, 2), "stretch(0) removes the rests");
  }

  // 8. the duration convention: rests lengthen the beat before them, and the
  //    lead-in rests are silence
  {
    uint8_t w[] = { 0, 1, 1, 0 };
    opd::Multi x = fromWord(w, 4, 2);
    expect(opd::beatOfCell(x, 0) == -1, "lead-in rest is silent");
    expect(opd::beatOfCell(x, 1) == 0, "first beat owns its cell");
    expect(opd::beatOfCell(x, 2) == 1, "second beat owns its cell");
    expect(opd::beatOfCell(x, 3) == 1, "a rest sustains the beat before it");
  }

  // 9. the phrase covers the pattern: more steps, more chords.  This is the
  //    behaviour a 64-step pattern needs - one word per step, not a short
  //    phrase stretched over the whole pattern.
  {
    opd::Params p = opd::defaults();
    opd::Multi m16, m64, scratch;
    expect(opd::build(m16, scratch, p, 16, 0x1234567u), "16-step phrase builds");
    expect(opd::build(m64, scratch, p, 64, 0x1234567u), "64-step phrase builds");
    expect(m16.cells >= 16, "the 16-step word covers 16 steps");
    expect(m64.cells >= 64, "the 64-step word covers 64 steps");
    expect(m16.cells <= 16, "the 16-step word does not run past the pattern");
    expect(m64.cells <= 64, "the 64-step word does not run past the pattern");
    expect(m64.arity > m16.arity, "a longer pattern carries more beats");
    expect(wordBeats(m16) == m16.arity, "16 steps: the word's beats equal the arity");
    expect(wordBeats(m64) == m64.arity, "64 steps: the word's beats equal the arity");
    // the ending: the phrase's last beat starts inside the pattern, and the
    // pattern's last step sounds that beat instead of cutting a later chord
    expect((int)opd::beatCell(m16, (uint8_t)(m16.arity - 1)) < 16,
           "16 steps: the phrase ends on a beat that fits");
    expect((int)opd::beatCell(m64, (uint8_t)(m64.arity - 1)) < 64,
           "64 steps: the phrase ends on a beat that fits");
    expect(opd::beatOfCell(m64, 63) == (int)m64.arity - 1,
           "64 steps: the last step sounds the phrase's last beat");
    expect(opd::beatOfCell(m16, 15) == (int)m16.arity - 1,
           "16 steps: the last step sounds the phrase's last beat");
    int c16 = chordChanges(m16, 16), c64 = chordChanges(m64, 64);
    printf("  16 steps: %u cells, %u beats, %d chord changes\n",
           (unsigned)m16.cells, (unsigned)m16.arity, c16);
    printf("  64 steps: %u cells, %u beats, %d chord changes\n",
           (unsigned)m64.cells, (unsigned)m64.arity, c64);
    expect(c16 >= 3, "16 steps change chord at least 3 times");
    expect(c64 >= 12, "64 steps change chord at least 12 times");
    expect(c64 > c16, "more steps, more chord changes");
  }

  // 10. the rhythm family sets the density: EVEN fills every step, SPARSE
  //     leaves the chords room - and every family still ends inside the
  //     pattern, whatever its beat length
  {
    opd::Params p = opd::defaults();
    opd::Multi m, scratch;
    p.fam = 0;                                  // EVEN
    expect(opd::build(m, scratch, p, 64, 0x2222u), "EVEN builds");
    int evenCells = m.cells;
    p.fam = 3;                                  // SPARSE
    expect(opd::build(m, scratch, p, 64, 0x2222u), "SPARSE builds");
    expect(evenCells >= 64, "EVEN still covers the pattern");
    expect(m.cells >= 64, "SPARSE still covers the pattern");
    for (uint8_t fam = 0; fam < 4; fam++) {
      p.fam = fam;
      expect(opd::build(m, scratch, p, 64, 0x2222u), "each family builds");
      expect(m.cells <= 64, "each family's word fits 64 steps");
      expect(wordBeats(m) == m.arity, "each family: beats equal the arity");
      expect((int)opd::beatCell(m, (uint8_t)(m.arity - 1)) < 64,
             "each family ends on a beat that fits 64 steps");
    }
  }

  // 11. fit(): a word that runs past the pattern loses whole beats from its
  //     end, so its last chord is heard and no beat is cut in half
  {
    opd::Params p = opd::defaults();
    opd::Multi m, scratch;
    expect(opd::build(m, scratch, p, 64, 0x51EDu), "the phrase to fit builds");
    opd::Multi kept = m;
    opd::fit(kept, 40);
    expect(kept.cells <= 40, "fit: the word fits 40 steps");
    expect(wordBeats(kept) == kept.arity, "fit: the word's beats still equal the arity");
    expect((int)opd::beatCell(kept, (uint8_t)(kept.arity - 1)) < 40,
           "fit: the last beat starts inside the pattern");
    expect(kept.arity <= m.arity, "fit: only whole beats are dropped");
    bool prefix = true;
    for (uint8_t v = 0; v < kept.voices; v++)
      for (uint8_t q = 0; q < kept.arity; q++)
        if (kept.deg[v][q] != m.deg[v][q]) prefix = false;
    expect(prefix, "fit: the beats that fit keep their degrees");
    opd::Multi tiny = m;
    opd::fit(tiny, 1);
    expect(tiny.arity == 1 && tiny.cells == 1 && tiny.cell[0] == 1,
           "fit: a one-step pattern keeps the first beat");
  }

  // 12. WALK MEMORY (2ND order): once a cell has leapt three degrees or more,
  //     the next interval turns back - the first-order walk under the same
  //     knobs climbs in one direction for the whole rule
  {
    opd::Params p = opd::defaults();
    p.voices = 1;
    p.melody = 0;
    p.dir = 0;                                  // UP: first order climbs
    p.set = 2;                                  // LEAP cells: 3, 2, 1
    p.stepMax = 7;
    p.span = 12;                                // room to climb, no octave fold
    p.mem = 0;
    opd::Multi a;
    opd::rule(a, p, 4, 0xFFFFu);
    int climbs = 0, falls = 0;
    for (uint8_t q = 1; q < a.arity; q++) {
      if ((int)a.deg[0][q] > (int)a.deg[0][q - 1]) climbs++;
      if ((int)a.deg[0][q] < (int)a.deg[0][q - 1]) falls++;
    }
    expect(climbs == 3, "1ST order UP climbs the whole rule");
    expect(falls == 0, "1ST order UP never turns down");
    p.mem = 1;
    opd::Multi b;
    opd::rule(b, p, 4, 0xFFFFu);
    bool ok = true;
    int down = 0;
    for (uint8_t q = 2; q < b.arity; q++) {
      int i1 = (int)b.deg[0][q - 1] - (int)b.deg[0][q - 2];
      int i2 = (int)b.deg[0][q] - (int)b.deg[0][q - 1];
      if (i1 >= 3 && i2 >= 3) ok = false;
      if (i1 <= -3 && i2 <= -3) ok = false;
    }
    for (uint8_t q = 1; q < b.arity; q++)
      if ((int)b.deg[0][q] < (int)b.deg[0][q - 1]) down++;
    expect(ok, "2ND order: no two large same-sign intervals in a row");
    expect(down >= 1, "2ND order: the leap turns back at least once");
    expect(b.arity == a.arity, "2ND order keeps the rule's size");
    expect(b.cells == a.cells, "2ND order keeps the rhythm word");
  }

  // 12b. a rule longer than the interval word's four beat rows must not read
  //      past the table (the clamp: the fourth row is reused)
  {
    opd::Params p = opd::defaults();
    p.voices = 2;
    p.mem = 1;
    opd::Multi m;
    opd::rule(m, p, 9, 0x1F1Fu);
    expect(m.arity == 9, "a nine-beat rule keeps its length");
    bool sane = true;
    for (uint8_t v = 0; v < m.voices; v++)
      for (uint8_t q = 0; q < m.arity; q++)
        if (m.deg[v][q] < -12 || m.deg[v][q] > 12) sane = false;
    expect(sane, "a nine-beat rule stays inside its span");
  }

  // 13. six voices: a stack above four still builds and still spells a chord
  {
    opd::Params p = opd::defaults();
    opd::Multi m, scratch;
    p.voices = 6;
    expect(opd::build(m, scratch, p, 64, 0x33u), "six voices build");
    expect(m.voices == 6, "six voices kept through the build");
    p.voices = 7;                              // clamped to MAX_VOICES
    expect(opd::build(m, scratch, p, 64, 0x33u), "seven voices still build");
    expect(m.voices == 6, "voices clamp at MAX_VOICES");
  }

  printf("operad tests: %d checks, %d failure(s)\n", checks, failures);
  return failures ? 1 : 0;
}
