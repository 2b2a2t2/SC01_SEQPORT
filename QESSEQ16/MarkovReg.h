#pragma once

// MARKOV's register window: the MSM took its octave from the track octave
// plus INTENS's spread (and the FORM arc), so a strong step sat four octaves
// up and a 9th chord reached the sixth octave.  OCT MIN / OCT MAX put a hard
// window round the root's octave and SPAN caps the chord's own reach above
// its root, so the page can keep the engine inside a register the player
// chose.  The law lives here (not in Key4.cpp) so tools/markov_reg_test.cpp
// can check it without a board, the way DriftPath.h and XenWalk.h do.

#include <stdint.h>

// Clamp the root's octave into the window.  The pair is a RANGE, not an
// order: crossed ends (MIN 4 / MAX 2) still give 2..4 rather than an empty
// window that would strand the engine on one octave.
inline int mrkOctWindow(int oct, uint8_t octMin, uint8_t octMax) {
  int lo = (int)(octMin & 7), hi = (int)(octMax & 7);
  if (hi < lo) { int t = lo; lo = hi; hi = t; }
  if (oct < lo) oct = lo;
  if (oct > hi) oct = hi;
  return oct;
}

// SPAN: fold every note more than `span` octaves above the root back inside
// it (a 9th two registers up reads as a 2nd), then sort and drop the unisons
// a fold can create, so the voicing stays a stack.  span 0 is read as 1: a
// chord never loses its reach altogether.
inline uint8_t mrkSpanFold(uint8_t *nt, uint8_t n, int root, uint8_t span) {
  int top = root + 12 * (int)(span ? span : 1);
  for (uint8_t i = 0; i < n; i++)
    while ((int)nt[i] > top) nt[i] = (uint8_t)((int)nt[i] - 12);
  for (uint8_t i = 1; i < n; i++) {           // insertion sort (n <= 8)
    uint8_t k = nt[i];
    int j = (int)i - 1;
    while (j >= 0 && nt[j] > k) { nt[j + 1] = nt[j]; j--; }
    nt[j + 1] = k;
  }
  uint8_t m = 0;
  for (uint8_t i = 0; i < n; i++)
    if (m == 0 || nt[i] != nt[m - 1]) nt[m++] = nt[i];
  return m;
}
