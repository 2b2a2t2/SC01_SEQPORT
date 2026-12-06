#pragma once

#include <stdint.h>

// The line DRIFT's HOW = PATH lays between its two anchors.
//
// Degrees live on a 7-cycle: from degree 6 to degree 0 is ONE step, not a drop
// of six, and there is no degree 3.5.  A Lagrange polynomial has no notion of
// either - through anchors at degrees 0/4/0/4 a cubic evaluates to about 5.3
// and -1.3 between them, i.e. chords that do not exist - so the anchors here
// are joined the shortest way round the cycle and every block moves at most
// one degree.  No overshoot by construction, endpoints exact.
//
// `a` / `b` are scale degrees (0..6, taken mod 7), `n` is the block count of
// the answer, `out` gets `n` degrees.  n = 0 writes nothing, n = 1 gives `a`.
inline void driftPathDeg(uint8_t a, uint8_t b, uint8_t n, uint8_t *out) {
  if (!n || !out) return;
  a = (uint8_t)(a % 7);
  b = (uint8_t)(b % 7);
  if (n == 1) { out[0] = a; return; }
  int d = (int)((b + 7 - a) % 7);   // 0..6 the forward way
  if (d > 3) d -= 7;                // shortest signed way: -3..+3
  const int den = (int)(n - 1);
  for (uint8_t i = 0; i < n; i++) {
    const int num = d * (int)i;
    // round half away from zero, so the middle of an odd walk sits on the
    // true midpoint and the last index stays exactly on `b` (d * den / den)
    const int off = (num >= 0) ? ((num * 2 + den) / (2 * den))
                              : -(((-num) * 2 + den) / (2 * den));
    int v = (int)a + off;
    out[i] = (uint8_t)(((v % 7) + 7) % 7);
  }
}
