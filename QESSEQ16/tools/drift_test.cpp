// Host test for DriftPath.h - the degree line behind DRIFT's HOW = PATH.
//
//   clang++ -std=c++11 -Wall -Wextra -O1 tools/drift_test.cpp -o /tmp/drift_test
//
// The properties it pins are the ones the engine relies on: the anchors are
// exact, the walk takes the shortest way round the 7-cycle, it stays inside
// the band between the two anchors (which is exactly what a polynomial
// interpolation would not promise), and it never jumps further than it has to
// - one degree per block whenever the line has the blocks to walk it.

#include <stdio.h>
#include <string.h>

#include "../DriftPath.h"

static int checks = 0;
static int failures = 0;

static void ok(bool cond, const char *what) {
  checks++;
  if (!cond) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

// shortest signed distance on the 7-cycle
static int circ(int a, int b) {
  int d = ((b - a) % 7 + 7) % 7;
  if (d > 3) d -= 7;
  return d;
}

// the biggest single step the line can be allowed with `n` blocks for `d`
// degrees: one degree per block once there are enough blocks to walk it
static int maxStep(int d, int n) {
  int a = d < 0 ? -d : d;
  if (n < 2) return 0;
  return (a + (n - 2)) / (n - 1);   // ceil(a / (n-1))
}

// every property of one line, reported by name
static void checkLine(uint8_t a, uint8_t b, uint8_t n, const char *what) {
  uint8_t p[64];
  char msg[160];
  driftPathDeg(a, b, n, p);
  const int d = circ(a, b);
  const int lim = maxStep(d, n);
  snprintf(msg, sizeof(msg), "%s: start anchor is a (%u->%u n=%u)", what, a, b, n);
  ok(p[0] == a, msg);
  snprintf(msg, sizeof(msg), "%s: end anchor is b (%u->%u n=%u)", what, a, b, n);
  ok(p[n - 1] == b, msg);
  int prev = 0;
  for (uint8_t i = 0; i < n; i++) {
    const int s = circ(a, p[i]);
    snprintf(msg, sizeof(msg), "%s: inside the anchor band (%u->%u n=%u at %u)",
             what, a, b, n, i);
    ok(d >= 0 ? (s >= 0 && s <= d) : (s <= 0 && s >= d), msg);
    if (i) {
      snprintf(msg, sizeof(msg), "%s: monotone toward b (%u->%u n=%u at %u)",
               what, a, b, n, i);
      ok(d >= 0 ? (s >= prev) : (s <= prev), msg);
      snprintf(msg, sizeof(msg), "%s: step within %d (%u->%u n=%u at %u)",
               what, lim, a, b, n, i);
      ok((s - prev <= lim) && (prev - s <= lim), msg);
    }
    prev = s;
  }
}

int main(void) {
  uint8_t p[64];

  // n = 0 writes nothing, n = 1 gives the start anchor
  memset(p, 0xAA, sizeof(p));
  driftPathDeg(3, 5, 0, p);
  ok(p[0] == 0xAA, "n=0 leaves the buffer alone");
  driftPathDeg(3, 5, 1, p);
  ok(p[0] == 3, "n=1 is the start anchor");

  // n = 2 is the pair itself
  driftPathDeg(0, 4, 2, p);
  ok(p[0] == 0 && p[1] == 4, "n=2 is {a,b}");

  // same anchor at both ends: a flat line
  driftPathDeg(6, 6, 9, p);
  for (int i = 0; i < 9; i++) ok(p[i] == 6, "a==b is flat");

  // the wrap the polynomial would get wrong: 6 -> 1 is +2 through 0, not -5
  driftPathDeg(6, 1, 4, p);
  ok(p[0] == 6 && p[1] == 0 && p[2] == 0 && p[3] == 1, "6->1 goes up through 0");
  checkLine(6, 1, 4, "wrap up");
  checkLine(1, 6, 4, "wrap down");

  // the named cases
  checkLine(0, 4, 5, "fifth up");
  checkLine(4, 0, 5, "fifth down");
  checkLine(2, 5, 8, "fourth up");
  checkLine(5, 2, 8, "fourth down");
  checkLine(0, 3, 2, "two blocks");
  checkLine(3, 0, 2, "two blocks down");
  checkLine(0, 0, 3, "flat");

  // every pair, every length
  for (uint8_t a = 0; a < 7; a++)
    for (uint8_t b = 0; b < 7; b++)
      for (uint8_t n = 2; n <= 16; n++) checkLine(a, b, n, "grid");

  // enough blocks to walk it: exactly one degree at a time
  for (uint8_t a = 0; a < 7; a++)
    for (uint8_t b = 0; b < 7; b++) {
      driftPathDeg(a, b, 9, p);
      for (uint8_t i = 1; i < 9; i++) {
        checks++;
        if (circ(p[i - 1], p[i]) > 1 || circ(p[i - 1], p[i]) < -1) {
          failures++;
          printf("FAIL: 9 blocks still jump %u->%u (%u->%u)\n",
                 p[i - 1], p[i], a, b);
        }
      }
    }

  printf("drift tests: %d checks, %d failure(s)\n", checks, failures);
  return failures ? 1 : 0;
}
