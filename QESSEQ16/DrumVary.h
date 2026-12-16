#pragma once
// Seeded variation generator behind the DRUM page's VARY lane mode (Drum.h
// DRUM_LINE_VARY).  No Arduino dependencies, so tools/drum_vary_test.cpp
// checks it on the host against the real tables (DrumTables.h).
//
// VARY works on the lane's own line A (the main authored line).  Line B is a
// separate authored alternate and plays no part here.  VARY 0 = line A byte
// for byte.
//
// Anchors: the core hits of line A on the KICK and SNARE lanes (lowercase
// letters, flags DRUM_VARY_KEEP_CORE) keep their step and their letter
// always - a move never cancels or shifts an anchor kick or snare.  While
// the lane's 1st-half switch is off, steps 0..7 of every bar (the first two
// beats) are locked too (anchors for every lane).  With the switch on moves
// may change steps 0..7 except those kick / snare anchors.
//
// Every other unlocked hit may be repeated, skipped, swapped, pushed, pulled,
// rolled or dropped, so all seven moves work on the HAT and PERC lanes and on
// non-anchor hits of the KICK and SNARE lanes.  On the SNARE lane (flags
// DRUM_VARY_SNARE_GAP) an added hit always keeps a clear 3-step gap: copy
// moves (REPEAT / PUSH / PULL) place the copied hit on the nearest empty step
// in their direction that has no other hit within 2 steps (the line loops),
// and ROLL is blocked.  VARY can therefore add snares but never writes a
// close snare double, and every added snare keeps its place under the Snare 2
// filter at 100 %.
//
// Each bar draws `amount` moves (0..3) from a 32-bit LCG seeded by track,
// genre and lane (drumVarySeed, then drumVarySeedAlt for each loop pass), so
// the same knobs always give the same line.  A hit written on a step where
// line A was empty is lowercase: a normal note, not an optional/accent
// upper-case note.

#include <stdint.h>
#include <string.h>

#ifndef DRUM_PHRASE
#define DRUM_PHRASE 64
#endif

#define DRUM_VARY_MAX 3     // moves per bar (VARY 0 = pass-through)
// move kinds: repeat, skip, swap, push, roll, drop, pull
#define DRUM_VARY_MOVES 7
// lane flags (Drum.cpp sets them: KICK / SNARE keep their core hits, the
// SNARE lane also forbids close added hits)
#define DRUM_VARY_KEEP_CORE 1   // lowercase hits of line A are anchors
#define DRUM_VARY_SNARE_GAP 2   // no written hit within 2 steps of a hit

// the seed: track, genre and lane, hashed with FNV-1a (integer only)
static inline uint32_t drumVarySeed(uint8_t track, uint8_t genre, uint8_t lane) {
  uint32_t s = 2166136261u;
  s = (s ^ (uint32_t)(track + 1u)) * 16777619u;
  s = (s ^ (uint32_t)(genre + 1u)) * 16777619u;
  s = (s ^ (uint32_t)(lane + 1u)) * 16777619u;
  return s;
}

// the loop-pass seed: the next chop of a lane on each pass (alt = the lane's
// pass counter, 0 = the first chop, the same line as before)
static inline uint32_t drumVarySeedAlt(uint32_t base, uint16_t alt) {
  return base ^ ((uint32_t)alt * 2654435761u);
}

// locked first half: steps 0..7 of every bar are frozen while the lane's
// 1st-half switch is off
static inline bool drumVaryLocked(bool firstHalf, size_t k) {
  return !firstHalf && (k % 16u) < 8u;
}

// One anchor step (mirrors drumVaryLine): a locked step of the first half
// while the 1st-half switch is off, or a lowercase core hit of line A on a
// lane with DRUM_VARY_KEEP_CORE (KICK / SNARE).
static inline bool drumVaryAnchorAt(const char *a, size_t k, bool firstHalf,
                                    uint8_t flags) {
  if (!a || k >= strlen(a)) return false;
  if (drumVaryLocked(firstHalf, k)) return true;
  if (flags & DRUM_VARY_KEEP_CORE) {
    char c = a[k];
    return c >= 'a' && c <= 'z';
  }
  return false;
}

// one LCG draw (the top 24 bits: the low bits of an LCG are weak)
static inline uint32_t drumVaryRand(uint32_t *s) {
  *s = (*s) * 1664525u + 1013904223u;
  return (*s) >> 8;
}

// used[] marks the steps an earlier move of this bar has touched; a step is
// free only when it and both its neighbours are unmarked, so two moves never
// sit on top of each other or next to each other
static inline bool drumVaryFree(const uint8_t *used, uint8_t i) {
  if (used[i]) return false;
  if (i > 0 && used[i - 1]) return false;
  if (i < 15 && used[i + 1]) return false;
  return true;
}

// A hit that VARY writes at a step where line A was empty comes out
// lowercase: an upper-case letter in the tables is an optional / accent hit
// (FILL% may drop it, MOT accents it), and a note VARY adds or moves to a new
// step must not all come out accented.  A hit that stays on a step where line
// A had a hit keeps its authored letter.
static inline char drumVaryLower(char c) {
  return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

// "Snare 2" filter (Drum.cpp dSnare2): lower the chance of two close snare
// hits.  A hit that follows a kept hit within 2 steps (1 = a 16th apart,
// 2 = an 8th apart) is dropped with `pct` % chance; the earlier kept hit
// stays.  The line loops: step 0 looks at the end of the line.  `rng` = a
// drumVaryRand() state.  No Arduino dependencies, so the host test checks it.
static inline void drumSnareThin(const char *in, uint8_t pct, uint32_t *rng,
                                 char *out) {
  if (!out) return;
  size_t n = in ? strlen(in) : 0;
  if (n > DRUM_PHRASE) n = DRUM_PHRASE;
  if (pct > 100) pct = 100;
  for (size_t k = 0; k < n; k++) out[k] = in[k];
  out[n] = '\0';
  for (size_t k = 0; k < n; k++) {
    char c = out[k];
    if (c != '-' && c != '\0' && pct > 0 && n > 2) {
      size_t p1 = (k + n - 1u) % n;
      size_t p2 = (k + n - 2u) % n;
      bool near = (out[p1] != '-' && out[p1] != '\0') ||
                  (out[p2] != '-' && out[p2] != '\0');
      if (near && (drumVaryRand(rng) % 100u) < pct)
        out[k] = '-';
    }
  }
}

// true when step m is within 2 steps (circular inside the 16-step bar) of a
// hit in o, skipping step `skip` (-1 = none)
static inline bool drumVaryGapHit(const char *o, uint8_t m, int skip) {
  for (uint8_t d = 1; d <= 2; d++) {
    uint8_t a = (uint8_t)((m + 16 - d) & 15);
    uint8_t b = (uint8_t)((m + d) & 15);
    if ((int)a != skip && o[a] != '-') return true;
    if ((int)b != skip && o[b] != '-') return true;
  }
  return false;
}

// true when line position `g` is within 2 steps (the line loops at its end)
// of a hit in ctx, skipping line position `skip` (-1 = none)
static inline bool drumVaryGapLine(const char *ctx, size_t len, size_t g,
                                   int skip) {
  if (!ctx || len < 3) return false;
  for (size_t d = 1; d <= 2; d++) {
    size_t a = (g + len - d) % len;
    size_t b = (g + d) % len;
    if ((int)a != skip && ctx[a] != '-') return true;
    if ((int)b != skip && ctx[b] != '-') return true;
  }
  return false;
}

// gap test for a bar position m: use the whole line when `ctx` is given (so
// hits added near a bar edge keep clear of the next / previous bar too),
// else the 16-step bar itself is the whole line
static inline bool drumVaryNear(const char *o, const char *ctx, size_t ctxLen,
                                size_t ctxPos, uint8_t m, int skip) {
  if (ctx && ctxLen >= 3) {
    size_t g = (ctxPos + m) % ctxLen;
    int sg = (skip < 0) ? -1 : (int)(ctxPos + (size_t)skip);
    return drumVaryGapLine(ctx, ctxLen, g, sg);
  }
  return drumVaryGapHit(o, m, skip);
}

// nearest empty step in the 16-step bar for an added snare hit: scan from
// `start` in direction `dir` (+1 / -1), up to all 16 steps; a step is legal
// when it is not an anchor, is empty in o, is untouched by the moves, and has
// no hit within 2 steps, ignoring step `skip` (-1 = none)
static inline int drumVarySnareSlot(const char *o, const uint8_t *anc,
                                    const uint8_t *used, int start, int dir,
                                    int skip, const char *ctx, size_t ctxLen,
                                    size_t ctxPos) {
  for (int d = 0; d < 16; d++) {
    uint8_t m = (uint8_t)((start + dir * d + 16) & 15);
    if (anc[m] || o[m] != '-' || !drumVaryFree(used, m)) continue;
    if (drumVaryNear(o, ctx, ctxLen, ctxPos, m, skip)) continue;
    return (int)m;
  }
  return -1;
}

// one move on a 16-step bar `o`; base[] is the bar's original line A (to know
// which steps were empty), anc[i] != 0 marks an anchor step, used[] is the
// touched-step map of this bar, snareGap forbids writing a hit close to
// another hit (SNARE lane).  Returns true when the move was legal and made.
// A move never writes or clears an anchor step, never changes a voice (it
// only copies, moves or removes a hit already in the bar) and never empties
// the bar.
static inline bool drumVaryMove(char *o, const char *base, const uint8_t *anc,
                                uint8_t *used, uint8_t type, uint8_t n,
                                bool snareGap, const char *ctx = 0,
                                size_t ctxLen = 0, size_t ctxPos = 0) {
  switch (type % DRUM_VARY_MOVES) {
    case 0: {   // REPEAT: play slice n twice (n, n+1): copy onto an empty step
      if (n >= 15 || o[n] == '-') return false;
      if (!drumVaryFree(used, n)) return false;
      if (snareGap) {   // SNARE: nearest safe step after n
        int t = drumVarySnareSlot(o, anc, used, (n + 1) & 15, 1, -1,
                                  ctx, ctxLen, ctxPos);
        if (t < 0) return false;
        uint8_t m = (uint8_t)t;
        o[m] = drumVaryLower(o[n]);    // new hit: lowercase
        used[n] = 1;
        used[m] = 1;
        return true;
      }
      uint8_t m = (uint8_t)(n + 1);
      if (anc[m] || o[m] != '-' || !drumVaryFree(used, m)) return false;
      o[m] = drumVaryLower(o[n]);      // new hit: lowercase
      used[n] = 1;
      used[m] = 1;
      return true;
    }
    case 1: {   // SKIP: drop slice n (never an anchor, never the only hit)
      if (anc[n] || o[n] == '-') return false;
      uint8_t hits = 0;
      for (uint8_t i = 0; i < 16; i++)
        if (o[i] != '-') hits++;
      if (hits <= 1) return false;
      if (!drumVaryFree(used, n)) return false;
      o[n] = '-';
      used[n] = 1;
      return true;
    }
    case 2: {   // SWAP: exchange slices n and n+1 (a hit with a rest too)
      if (n >= 15 || anc[n] || anc[n + 1] || o[n] == o[n + 1]) return false;
      if (!drumVaryFree(used, n) || !drumVaryFree(used, (uint8_t)(n + 1)))
        return false;
      char o0 = o[n], o1 = o[n + 1];
      o[n] = o1;
      o[n + 1] = o0;
      // a hit that moves onto a step where line A was empty becomes lowercase
      if (base[n] == '-') o[n] = drumVaryLower(o[n]);
      if (base[n + 1] == '-') o[n + 1] = drumVaryLower(o[n + 1]);
      if (snareGap &&
          ((o[n] != '-' &&
            drumVaryNear(o, ctx, ctxLen, ctxPos, n, -1)) ||
           (o[n + 1] != '-' &&
            drumVaryNear(o, ctx, ctxLen, ctxPos, (uint8_t)(n + 1), -1)))) {
        o[n] = o0;
        o[n + 1] = o1;
        return false;
      }
      used[n] = 1;
      used[n + 1] = 1;
      return true;
    }
    case 3: {   // PUSH: slice n two steps later: a copy from an anchor,
                // a move otherwise
      if (n + 2 >= 16 || o[n] == '-') return false;
      if (!drumVaryFree(used, n)) return false;
      if (snareGap) {   // SNARE: nearest safe step from n+2
        int t = drumVarySnareSlot(o, anc, used, n + 2, 1,
                                  anc[n] ? -1 : (int)n,
                                  ctx, ctxLen, ctxPos);
        if (t < 0) return false;
        uint8_t m = (uint8_t)t;
        o[m] = drumVaryLower(o[n]);    // new step: lowercase
        if (!anc[n]) o[n] = '-';       // an anchor stays where it is
        used[n] = 1;
        used[m] = 1;
        return true;
      }
      uint8_t m = (uint8_t)(n + 2);
      if (anc[m] || o[m] != '-') return false;
      if (!drumVaryFree(used, (uint8_t)(n + 1)) || !drumVaryFree(used, m))
        return false;
      o[m] = drumVaryLower(o[n]);      // new step: lowercase
      if (!anc[n]) o[n] = '-';         // an anchor stays where it is
      used[n] = 1;
      used[n + 1] = 1;
      used[m] = 1;
      return true;
    }
    case 4: {   // ROLL: double the bar's last hit into steps 14 and 15
      if (snareGap) return false;      // 14 and 15 are a close snare pair
      if (anc[14] || anc[15] || o[14] != '-' || o[15] != '-') return false;
      if (!drumVaryFree(used, 14) || !drumVaryFree(used, 15)) return false;
      char v = 0;
      for (int i = 13; i >= 0; i--)
        if (o[i] != '-') {
          v = o[i];
          break;
        }
      if (!v) return false;
      o[14] = drumVaryLower(v);        // new hits: lowercase
      o[15] = drumVaryLower(v);
      used[14] = 1;
      used[15] = 1;
      return true;
    }
    case 5: {   // DROP: remove the last hit of the bar (never an anchor)
      int last = -1;
      for (int i = 15; i >= 0; i--)
        if (o[i] != '-') {
          last = i;
          break;
        }
      if (last < 0 || anc[last]) return false;
      uint8_t hits = 0;
      for (uint8_t i = 0; i < 16; i++)
        if (o[i] != '-') hits++;
      if (hits <= 1) return false;
      if (!drumVaryFree(used, (uint8_t)last)) return false;
      o[last] = '-';
      used[last] = 1;
      return true;
    }
    default: {  // PULL: slice n one step earlier: a copy from an anchor,
                // a move otherwise
      if (n == 0 || o[n] == '-') return false;
      if (!drumVaryFree(used, n)) return false;
      if (snareGap) {   // SNARE: nearest safe step before n
        int t = drumVarySnareSlot(o, anc, used, (int)n - 1, -1,
                                  anc[n] ? -1 : (int)n,
                                  ctx, ctxLen, ctxPos);
        if (t < 0) return false;
        uint8_t m = (uint8_t)t;
        o[m] = drumVaryLower(o[n]);    // new step: lowercase
        if (!anc[n]) o[n] = '-';       // an anchor stays where it is
        used[m] = 1;
        used[n] = 1;
        return true;
      }
      uint8_t m = (uint8_t)(n - 1);
      if (anc[m] || o[m] != '-') return false;
      if (!drumVaryFree(used, m)) return false;
      o[m] = drumVaryLower(o[n]);      // new step: lowercase
      if (!anc[n]) o[n] = '-';         // an anchor stays where it is
      used[m] = 1;
      used[n] = 1;
      return true;
    }
  }
}

// Build the VARY line of one lane into `out` (room for DRUM_PHRASE + 1).
// `a` = line A (the base), `seed` = drumVarySeed() or drumVarySeedAlt(),
// `amount` = moves per bar (0 = line A unchanged), `firstHalf` = true lets
// moves change steps 0..7 too (the 1st-half switch), `flags` = lane flags
// (DRUM_VARY_KEEP_CORE / DRUM_VARY_SNARE_GAP).
static inline void drumVaryLine(const char *a, uint32_t seed, uint8_t amount,
                                bool firstHalf, uint8_t flags, char *out) {
  if (!out) return;
  size_t lb = a ? strlen(a) : 0;
  if (lb > DRUM_PHRASE) lb = DRUM_PHRASE;
  if (amount > DRUM_VARY_MAX) amount = 0;
  uint32_t s = seed;
  uint8_t bars = (uint8_t)((lb + 15u) / 16u);
  char work[DRUM_PHRASE + 1];
  for (size_t k = 0; k <= DRUM_PHRASE; k++) work[k] = '-';
  for (size_t k = 0; k < lb; k++) work[k] = a[k];
  work[lb] = '\0';
  for (uint8_t bar = 0; bar < bars; bar++) {
    char *o = work + (size_t)bar * 16u;
    char base[16];
    uint8_t anc[16];
    uint8_t used[16];
    memset(used, 0, sizeof(used));
    for (uint8_t i = 0; i < 16; i++) {
      size_t k = (size_t)bar * 16u + i;
      char c = (k < lb) ? work[k] : '-';
      base[i] = c;
      // anchor = locked first-half step (switch off), or a lowercase core
      // hit of line A on a KICK / SNARE lane (always)
      if (drumVaryLocked(firstHalf, k))
        anc[i] = 1;
      else if ((flags & DRUM_VARY_KEEP_CORE) && c >= 'a' && c <= 'z')
        anc[i] = 1;
      else
        anc[i] = 0;
    }
    for (uint8_t mv = 0; mv < amount; mv++) {
      uint32_t r = drumVaryRand(&s);
      uint8_t type = (uint8_t)(r % DRUM_VARY_MOVES);
      uint8_t start = (uint8_t)((r >> 8) & 15u);
      // try the seed's move type and position first, then the other six move
      // types; a move is skipped only when the bar has no legal move at all
      bool done = false;
      for (uint8_t t = 0; t < DRUM_VARY_MOVES && !done; t++) {
        uint8_t ty = (uint8_t)((type + t) % DRUM_VARY_MOVES);
        for (uint8_t d = 0; d < 16; d++) {
          uint8_t n = (uint8_t)((start + d) & 15u);
          if (drumVaryMove(o, base, anc, used, ty, n,
                           (flags & DRUM_VARY_SNARE_GAP) != 0,
                           work, lb, (size_t)bar * 16u)) {
            done = true;
            break;
          }
        }
      }
    }
  }
  work[lb] = '\0';
  memcpy(out, work, lb + 1u);
}
