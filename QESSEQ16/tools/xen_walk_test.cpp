// Host check of XenWalk.h - the DSS pitch walk's own arithmetic, no board:
//
//   clang++ -std=c++11 -Wall -Wextra -O1 tools/xen_walk_test.cpp -o /tmp/xen_walk_test
//   /tmp/xen_walk_test
//
// What it asserts:
//   1. fold() reflects at both walls (a mirror, not a clamp) and never leaves
//      the barrier, so the walk keeps its motion instead of sticking;
//   2. every DIST law is finite (including the clamped ends of u), bounded and
//      centred on 0 - exactly antisymmetric in u where the law allows it, and
//      a ~0 mean for all four;
//   3. quantise() always returns a class the sieve passes, at the grid line
//      nearest the breakpoint, and rootOf() keeps that pitch class through the
//      octave shift and the CEILING / floor clamps;
//   4. a 64-chord walk through all four laws stays in range and actually moves.

#include <stdio.h>
#include <math.h>

#include "../XenWalk.h"

static int failures = 0;
static int checks = 0;
static char msg[128];

static void expect(bool ok, const char *what) {
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL  %s\n", what);
  }
}

// The walk only ever sees a 32-bit word from the pattern seed's hash; any
// well-mixed source will do here, so the check does not depend on hash32.
static uint32_t h32(uint32_t x) {
  x ^= x >> 16; x *= 0x7FEB352Du;
  x ^= x >> 15; x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

static int pclass(int note) { return ((note % 12) + 12) % 12; }

int main() {
  // 1. the elastic barrier ---------------------------------------------------
  {
    static const float win[4][2] = { { 24.0f, 72.0f },   // a 4-octave window
                                     { 36.0f, 72.0f },   // 3 octaves
                                     {  0.0f, 12.0f },   // one octave
                                     { 60.0f, 84.0f } }; // the top of the range
    for (int w = 0; w < 4; w++) {
      float lo = win[w][0], hi = win[w][1], span = hi - lo;
      bool inside = true, mirror_lo = true, mirror_hi = true;
      bool identity = true, periodic = true, moved_at_lo = true,
           moved_at_hi = true;
      for (float x = -400.0f; x <= 400.0f; x += 0.37f)
        if (xenw::fold(x, lo, hi) < lo - 1e-3f ||
            xenw::fold(x, lo, hi) > hi + 1e-3f)
          inside = false;
      for (float d = 0.0f; d <= span; d += 0.31f) {
        if (fabsf(xenw::fold(lo - d, lo, hi) - xenw::fold(lo + d, lo, hi)) > 1e-3f)
          mirror_lo = false;
        if (fabsf(xenw::fold(hi + d, lo, hi) - xenw::fold(hi - d, lo, hi)) > 1e-3f)
          mirror_hi = false;
        if (d > 0.0f && d < span &&
            fabsf(xenw::fold(lo + d, lo, hi) - (lo + d)) > 1e-3f)
          identity = false;
        if (fabsf(xenw::fold(lo + d + span + span, lo, hi) -
                  xenw::fold(lo + d, lo, hi)) > 1e-3f)
          periodic = false;
      }
      // an over-range displacement comes back in, away from the wall
      moved_at_lo = xenw::fold(lo - 6.0f, lo, hi) > lo + 5.0f;
      moved_at_hi = xenw::fold(hi + 6.0f, lo, hi) < hi - 5.0f;
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: every x lands inside", lo, hi);
      expect(inside, msg);
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: mirrors at the low wall", lo, hi);
      expect(mirror_lo, msg);
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: mirrors at the high wall", lo, hi);
      expect(mirror_hi, msg);
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: inside the wall it is the identity", lo, hi);
      expect(identity, msg);
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: repeats every two spans", lo, hi);
      expect(periodic, msg);
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: 6 under lo reflects back up", lo, hi);
      expect(moved_at_lo, msg);
      snprintf(msg, sizeof(msg), "fold [%.0f,%.0f]: 6 over hi reflects back down", lo, hi);
      expect(moved_at_hi, msg);
    }
    // the degenerate window cannot be built by the knobs (span >= 12), but the
    // guard must still return a point of the barrier rather than divide by it
    expect(xenw::fold(5.0f, 10.0f, 10.0f) == 10.0f,
           "fold of an empty window returns its wall");
  }

  // 2. the four laws: finite, bounded, centred ------------------------------
  {
    static const char *const law[4] = { "UNIF", "CAUCHY", "LOGIST", "GAUSS" };
    static const float bound[4] = { 1.0f, 6.0f, 4.7f, 3.5f };
    for (uint8_t d = 0; d < 4; d++) {
      float sum = 0.0f;
      bool finite = true, inb = true;
      int n = 0;
      for (uint32_t i = 0; i < 20000; i++) {
        float v = xenw::draw(d, h32(i * 2654435761u + d));
        if (!(v == v) || v > 1e6f || v < -1e6f) finite = false;  // NaN / inf
        if (fabsf(v) > bound[d]) inb = false;
        sum += v;
        n++;
      }
      snprintf(msg, sizeof(msg), "%s: 20000 draws are all finite", law[d]);
      expect(finite && n == 20000, msg);
      snprintf(msg, sizeof(msg), "%s: every draw within %.1f of 0", law[d], bound[d]);
      expect(inb, msg);
      snprintf(msg, sizeof(msg), "%s: mean %.4f is centred on 0", law[d], sum / n);
      expect(fabsf(sum / n) < 0.05f, msg);

      // the ends of u are where tanf and logf blow up: the clamps must hold
      const uint32_t ends[2] = { 0u, 0xFFFFFF00u };
      for (int e = 0; e < 2; e++) {
        float v = xenw::draw(d, ends[e]);
        snprintf(msg, sizeof(msg), "%s: finite at the end of u (%s)", law[d],
                 e ? "u~1" : "u=0");
        expect(v == v && v < 1e6f && v > -1e6f && fabsf(v) <= bound[d], msg);
      }

      // antisymmetric in u: unit(h) and 1-unit(h) give opposite draws.  GAUSS
      // mixes three more hashes of the word, so it has no such mirror - its
      // mean above is the check instead.
      if (d != 3) {
        bool anti = true;
        for (uint32_t i = 0; i < 500; i++) {
          uint32_t h = h32(i * 40503u + 7u);
          uint32_t k = h >> 8;
          if (k == 0) continue;                    // 1-u would need bit 24
          float a = xenw::draw(d, h);
          float b = xenw::draw(d, (0x1000000u - k) << 8);
          if (fabsf(a + b) > 1e-3f) anti = false;
        }
        snprintf(msg, sizeof(msg), "%s: draw(1-u) == -draw(u)", law[d]);
        expect(anti, msg);
      }
    }
    // CAUCHY's own clamp, both tails
    expect(fabsf(xenw::draw(1, 0u) + 6.0f) < 1e-6f,
           "CAUCHY: the u=0 tail clamps to -6");
    expect(fabsf(xenw::draw(1, 0xFFFFFF00u) - 6.0f) < 1e-6f,
           "CAUCHY: the u=1 tail clamps to +6");
    // UNIF's own range
    expect(fabsf(xenw::draw(0, h32(12345u))) <= 1.0f,
           "UNIF: a draw is within [-1, 1]");
  }

  // 3. the sieve read --------------------------------------------------------
  {
    // single class, all twelve, the default family (4&3 with two conditions:
    // classes 2 3 5 6 9 11), and a pair
    static const uint16_t mask[4] = { 0x080u, 0xFFFu, 0xA6Cu, 0x081u };
    static const char *const name[4] = { "class 7", "all twelve",
                                         "4&3 two conditions", "classes 0 and 7" };
    for (int m = 0; m < 4; m++) {
      bool passing = true, nearest = true, keeps_pc = true;
      for (float pos = -36.0f; pos <= 132.0f; pos += 0.5f) {
        uint8_t pc = 0;
        int note = 0;
        if (!xenw::quantise(mask[m], pos, pc, note)) { passing = false; continue; }
        if ((mask[m] & ((uint16_t)1u << pc)) == 0) passing = false;
        if (fabsf((float)note - pos) > 6.0001f) nearest = false;
        if (pclass(note) != (int)pc) keeps_pc = false;
      }
      snprintf(msg, sizeof(msg), "quantise (%s): always a passing class", name[m]);
      expect(passing, msg);
      snprintf(msg, sizeof(msg), "quantise (%s): the nearest grid line to pos", name[m]);
      expect(nearest, msg);
      snprintf(msg, sizeof(msg), "quantise (%s): the note keeps the chosen class", name[m]);
      expect(keeps_pc, msg);
    }
    // exact cases
    {
      uint8_t pc = 0;
      int note = 0;
      expect(xenw::quantise(0x080u, 31.0f, pc, note) && pc == 7 && note == 31,
             "quantise: pos 31 on class 7 is note 31, not a clamped octave");
      expect(xenw::quantise(0x081u, 5.0f, pc, note) && pc == 7 && note == 7,
             "quantise: {0,7} at pos 5 picks 7 (two semitones) over 0");
      expect(xenw::quantise(0x081u, 1.0f, pc, note) && pc == 0 && note == 0,
             "quantise: {0,7} at pos 1 picks 0");
      expect(xenw::quantise(0x041u, 3.0f, pc, note) && pc == 0 && note == 0,
             "quantise: a tie keeps the lower class");
      expect(!xenw::quantise(0u, 60.0f, pc, note),
             "quantise: an empty sieve passes nothing");
      // the octave follows the breakpoint: a class-7 sieve read at 67 must
      // give 67, not 55 (the class's own octave, losing the walk's register)
      expect(xenw::quantise(0x080u, 67.0f, pc, note) && note == 67,
             "quantise: the walked octave survives the read");
    }
  }

  // 4. the octave shift: whole octaves only, inside CEILING and 0 -----------
  {
    bool keeps = true, in_range = true;
    for (int note = 0; note <= 120; note += 3)
      for (int octD = -2; octD <= 2; octD++)
        for (int c = 0; c < 3; c++) {
          int cap = 72 + 24 * c;              // CEILING 4, 6, 8 octaves
          int r = xenw::rootOf(note, octD, cap);
          if (pclass(r) != pclass(note)) keeps = false;
          if (r < 0 || r > cap) in_range = false;
        }
    expect(keeps, "rootOf: the pitch class survives the octave shift and clamps");
    expect(in_range, "rootOf: every root stays in 0..CEILING");
    expect(xenw::rootOf(84, 0, 72) == 72,
           "rootOf: an octave over CEILING lands on it");
    expect(xenw::rootOf(72, 1, 72) == 72,
           "rootOf: UP at CEILING stays at CEILING");
    expect(xenw::rootOf(0, -2, 72) == 0, "rootOf: the floor wraps up to 0");
    expect(xenw::rootOf(200, 0, 120) <= 120,
           "rootOf: MIDI 127 is never reached once CEILING is applied");
  }

  // 5. a walk as the engine runs it -----------------------------------------
  {
    const float lo = 24.0f, hi = 72.0f;     // the window a CEILING of 72 leaves
    const int cap = 72;
    static const char *const law[4] = { "UNIF", "CAUCHY", "LOGIST", "GAUSS" };
    for (uint8_t d = 0; d < 4; d++) {
      const uint16_t sieve = (uint16_t)((1u << 2) | (1u << 3) | (1u << 5) |
                                        (1u << 6) | (1u << 9) | (1u << 11));
      float pos = lo + (hi - lo) * xenw::unit(h32(0x4B1D4B1Du));
      float vel = 0.0f;
      int changes = 0, prevRoot = -1;
      bool shaped = true, inside = true;
      for (int i = 1; i <= 64; i++) {
        float s = xenw::draw(d, h32((uint32_t)i * 0x9E3779B9u)) * 3.0f;  // STRIDE 6
        vel = vel * 0.5f + s;                        // ORDER 2ND
        pos = xenw::fold(pos + vel, lo, hi);
        if (pos < lo - 1e-3f || pos > hi + 1e-3f) inside = false;
        uint8_t pc = 0;
        int note = 0;
        if (!xenw::quantise(sieve, pos, pc, note)) { shaped = false; break; }
        int root = xenw::rootOf(note, 0, cap);
        if (root < 0 || root > cap) shaped = false;
        if ((sieve & ((uint16_t)1u << pc)) == 0) shaped = false;
        if (pclass(root) != (int)pc) shaped = false;
        if (prevRoot >= 0 && root != prevRoot) changes++;
        prevRoot = root;
      }
      snprintf(msg, sizeof(msg), "walk (%s): 64 chords stay in range on passing classes",
               law[d]);
      expect(shaped, msg);
      snprintf(msg, sizeof(msg), "walk (%s): the breakpoint stays inside the barrier",
               law[d]);
      expect(inside, msg);
      snprintf(msg, sizeof(msg), "walk (%s): the register actually moves (%d changes)",
               law[d], changes);
      expect(changes >= 8, msg);
    }
    // the wall itself: a breakpoint pushed at a wall must come back in rather
    // than sit on it (whether a 64-chord walk happens to reach a wall is the
    // seed's business, so this is stated directly)
    expect(xenw::fold((hi - 0.5f) + 4.0f, lo, hi) < hi - 1.0f,
           "a walk pushed at the top wall comes back in");
    expect(xenw::fold((lo + 0.5f) - 4.0f, lo, hi) > lo + 1.0f,
           "a walk pushed at the bottom wall comes back up");
  }

  printf("xen walk tests: %d checks, %d failure(s)\n", checks, failures);
  return failures ? 1 : 0;
}
