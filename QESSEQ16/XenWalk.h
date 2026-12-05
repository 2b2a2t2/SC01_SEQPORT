// XenWalk.h - Xenakis' stochastic half: the DSS pitch walk behind the XENAKIS
// tool.  Pure arithmetic, no Arduino, so Key4.cpp runs it and
// tools/xen_walk_test.cpp checks it without a board (Operads.h's arrangement).
//
// Xenakis' sieves fix the SET of pitches; his stochastic synthesis (DSS, the
// method behind GENDY3) decides how the set is crossed - a breakpoint is
// displaced every period by a random walk, scaled by a step size and folded
// back inside a pair of elastic barriers (Radna, "Dynamic Stochastic Wavetable
// Synthesis", DAFx23, section 2.3; the Xenos plug-in adds first- and second-
// order memory and a choice of laws).  Here the sieve is the quantiser the
// walk is read through - the part a Scala scale plays in Xenos.
//
// The engine owns the state (breakpoint, velocity, draw counter) and the four
// knobs; everything below is a function of that state alone, which is what
// makes it checkable.

#ifndef XENWALK_H
#define XENWALK_H

#include <stdint.h>
#include <math.h>

namespace xenw {

// [0, 1), 24 bits of a 32-bit word
inline float unit(uint32_t h) {
  return (float)(h >> 8) * (1.0f / 16777216.0f);
}

// One draw, centred on 0 at roughly unit scale, so STRIDE reads as semitones
// whichever law is picked: UNIF is flat, CAUCHY the heavy tail Xenakis liked
// (rare large leaps out of a still background), LOGIST rounder, GAUSS tame.
// u is held off both ends because tan and log are infinite there, and CAUCHY
// is clamped at 6 so one wild draw cannot throw the breakpoint across the
// whole keyboard in a single chord.
inline float draw(uint8_t dist, uint32_t h) {
  float u = unit(h);
  if (u < 1e-4f) u = 1e-4f;
  if (u > 1.0f - 1e-4f) u = 1.0f - 1e-4f;
  switch (dist & 3) {
    case 1: {                                  // CAUCHY
      float v = tanf(3.14159265f * (u - 0.5f));
      if (v > 6.0f) v = 6.0f;
      if (v < -6.0f) v = -6.0f;
      return v;
    }
    case 2: return 0.5f * logf(u / (1.0f - u));            // LOGISTIC
    case 3: return (unit(h ^ 0x9E3779B9u) + unit(h ^ 0x85EBCA6Bu) +
                    unit(h ^ 0xC2B2AE35u) + unit(h ^ 0x27D4EB2Fu) -
                    2.0f) * 1.7f;                          // GAUSS
    default: return 2.0f * u - 1.0f;                       // UNIFORM
  }
}

// The elastic barrier: a displacement that leaves the range folds back inside
// it (a mirror, not a clamp), so the walk keeps its energy at the wall the way
// DSS reflects an over-range breakpoint.
inline float fold(float x, float lo, float hi) {
  float span = hi - lo;
  if (span <= 0.0f) return lo;
  float period = span + span;
  float t = fmodf(x - lo, period);
  if (t < 0.0f) t += period;
  if (t > span) t = period - t;
  return lo + t;
}

// The sieve read: the passing pitch class whose grid line is nearest the
// breakpoint in pitch space, plus that line's own pitch - so the octave
// follows the walk instead of the phase grid.  False when the phase passes
// nothing at all.  Ties keep the lower pitch class (strict <).
inline bool quantise(uint16_t sieve, float pos, uint8_t &pc, int &note) {
  float best = 1e9f;
  uint8_t bp = 255;
  int bn = 0;
  for (uint8_t p = 0; p < 12; p++) {
    if (!(sieve & ((uint16_t)1u << p))) continue;
    int k = (int)floorf((pos - (float)p) / 12.0f + 0.5f);  // that line's octave
    int c = p + 12 * k;                // exact, both signs of pos
    float d = fabsf((float)c - pos);
    if (d < best) { best = d; bp = p; bn = c; }
  }
  if (bp == 255) return false;
  pc = bp;
  note = bn;
  return true;
}

// OCT and the FORM arc move a root by whole octaves, and CEILING (plus MIDI's
// floor) is where the moving stops.  Both clamps take whole octaves, so a root
// never changes pitch class on the way down.
inline int rootOf(int note, int octD, int cap) {
  int r = note + 12 * octD;
  while (r > cap) r -= 12;
  while (r < 0) r += 12;
  return r;
}

}  // namespace xenw

#endif  // XENWALK_H
