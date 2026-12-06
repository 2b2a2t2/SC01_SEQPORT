// Host test for MarkovReg.h - the MSM's register window.
//
//   clang++ -std=c++11 -Wall -Wextra -O1 tools/markov_reg_test.cpp -o /tmp/markov_reg_test
//
// The engine's complaint that started this: a Markov chord could sit four
// octaves above the track octave, so a 9th reached the sixth octave.  What
// the page promises now is a window (OCT MIN / OCT MAX) the root's octave
// cannot leave and a reach (SPAN) the chord cannot exceed, with the ends of
// the window still a range when they are crossed.

#include <stdio.h>

#include "../MarkovReg.h"

static int checks = 0;
static int failures = 0;

static void ok(bool cond, const char *what) {
  checks++;
  if (!cond) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

static void windowCase(int oct, uint8_t lo, uint8_t hi, int want,
                       const char *what) {
  int got = mrkOctWindow(oct, lo, hi);
  checks++;
  if (got != want) {
    failures++;
    printf("FAIL: %s (oct %d, %u..%u -> %d, want %d)\n", what, oct,
           (unsigned)lo, (unsigned)hi, got, want);
  }
}

// the whole promise in one place: every note inside the span, ascending, and
// no unison a fold could have created
static void spanCase(const uint8_t *in, uint8_t n, int root, uint8_t span,
                     uint8_t wantN, const char *what) {
  uint8_t nt[8];
  for (uint8_t i = 0; i < n; i++) nt[i] = in[i];
  uint8_t got = mrkSpanFold(nt, n, root, span);
  char msg[128];
  int top = root + 12 * (int)(span ? span : 1);
  snprintf(msg, sizeof(msg), "%s: note count", what);
  ok(got == wantN, msg);
  ok(got > 0, msg);
  for (uint8_t i = 0; i < got; i++) {
    snprintf(msg, sizeof(msg), "%s: note %u within the span", what,
             (unsigned)i);
    ok((int)nt[i] <= top, msg);
    snprintf(msg, sizeof(msg), "%s: note %u above 0", what, (unsigned)i);
    ok((int)nt[i] > 0, msg);
    if (i) {
      snprintf(msg, sizeof(msg), "%s: note %u above the one below", what,
               (unsigned)i);
      ok(nt[i] > nt[i - 1], msg);
    }
  }
}

int main() {
  // --- the octave window ------------------------------------------------
  windowCase(3, 2, 3, 3, "inside the window is untouched");
  windowCase(5, 2, 3, 3, "above the window lands on its ceiling");
  windowCase(0, 2, 3, 2, "below the window lands on its floor");
  windowCase(3, 2, 3, 3, "the boot window (2..3) holds the track octave");
  windowCase(3, 4, 2, 3, "crossed ends give a range, not an empty window");
  windowCase(5, 4, 2, 4, "crossed ends still have a ceiling");
  windowCase(1, 4, 2, 2, "crossed ends still have a floor");
  windowCase(9, 7, 7, 7, "a one-octave window is a single value");
  windowCase(3, 2, 3, mrkOctWindow(3, 3, 2), "the pair commutes");

  // --- the span fold ----------------------------------------------------
  // a close triad, root and fifth inside one octave: nothing moves
  const uint8_t triad[3] = { 60, 64, 67 };
  spanCase(triad, 3, 60, 1, 3, "a close triad fits a one-octave span");

  // a 9th above the root: the 9th (74) folds back to a 2nd (62)
  const uint8_t ninth[5] = { 60, 64, 67, 70, 74 };
  spanCase(ninth, 5, 60, 1, 5, "a 9th folds inside the span");
  {
    uint8_t nt[5] = { 60, 64, 67, 70, 74 };
    mrkSpanFold(nt, 5, 60, 1);
    ok(nt[0] == 60 && nt[1] == 62 && nt[2] == 64 && nt[3] == 67 &&
       nt[4] == 70, "the folded 9th reads as its 2nd");
  }

  // the same chord with a wider span keeps the 9th where it was
  spanCase(ninth, 5, 60, 2, 5, "a two-octave span leaves the 9th alone");
  {
    uint8_t nt[5] = { 60, 64, 67, 70, 74 };
    mrkSpanFold(nt, 5, 60, 2);
    ok(nt[4] == 74, "the 9th stays a 9th inside a two-octave span");
  }

  // SPREAD's octave doubling is what SPAN also caps
  const uint8_t wide[4] = { 60, 76, 79, 84 };
  spanCase(wide, 4, 60, 1, 4, "an open stack folds onto the one octave");
  {
    uint8_t nt[4] = { 60, 76, 79, 84 };
    mrkSpanFold(nt, 4, 60, 1);
    // 76 -> 64, 79 -> 67, 84 -> 72
    ok(nt[0] == 60 && nt[1] == 64 && nt[2] == 67 && nt[3] == 72,
       "every doubled voice lands one octave up");
  }

  // a fold that collides with a voice already there drops the duplicate
  const uint8_t dup[3] = { 60, 64, 76 };   // 76 folds onto 64
  spanCase(dup, 3, 60, 1, 2, "a colliding fold collapses, not doubles");

  // a span of 0 is read as 1 (a chord never loses its reach)
  spanCase(ninth, 5, 60, 0, 5, "span 0 behaves as span 1");

  // the top of the boot window: root octave 3 (60) + span 1 = nothing above
  // 72, which is what keeps the MSM out of the fifth octave
  const uint8_t high[4] = { 71, 75, 78, 83 };
  spanCase(high, 4, 71, 1, 4, "the highest root still tops out inside it");
  {
    uint8_t nt[4] = { 71, 75, 78, 83 };
    mrkSpanFold(nt, 4, 71, 1);
    ok(nt[3] == 71 + 12, "the top voice stops at the root's reach");
  }

  printf("%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
