#pragma once
// Seeded variation generator behind the DRUM page's VARY lane mode (Drum.h
// DRUM_LINE_VARY).  No Arduino dependencies, so tools/drum_vary_test.cpp
// checks it on the host against the real tables (DrumTables.h).
//
// VARY works on the lane's own line A (the main authored line).  Line B is a
// separate authored alternate and plays no part here.  VARY 0 = line A byte
// for byte.  The first half of each bar (steps 0..7, the first two beats) is
// LOCKED while the lane's 1st-half switch is off (M2 F1 page, Drum.cpp
// dVaryHalf): those steps are the anchors and nothing there changes.  Every
// hit on the unlocked steps (8..15 of each bar) may be repeated, skipped,
// swapped, pushed, pulled, rolled or dropped, so all seven moves work on any
// lane.  With the switch ON, steps 0..7 may change too and there are no
// anchors.  A move never changes a voice and never empties a bar.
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
// while the 1st-half switch is off.  Every other step may change.
static inline bool drumVaryAnchorAt(const char *a, size_t k, bool firstHalf) {
  if (!a || k >= strlen(a)) return false;
  return drumVaryLocked(firstHalf, k);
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
// hits.  A hit that follows another hit within 2 steps (1 = a 16th apart,
// 2 = an 8th apart) is dropped with `pct` % chance; the earlier hit stays.
// The line loops: step 0 follows the last step.  `rng` = a drumVaryRand()
// state.  No Arduino dependencies, so the host test checks it.
static inline void drumSnareThin(const char *in, uint8_t pct, uint32_t *rng,
                                 char *out) {
  if (!out) return;
  size_t n = in ? strlen(in) : 0;
  if (n > DRUM_PHRASE) n = DRUM_PHRASE;
  if (pct > 100) pct = 100;
  for (size_t k = 0; k < n; k++) {
    char c = in[k];
    if (c != '-' && c != '\0' && pct > 0 && n > 2) {
      size_t p1 = (k + n - 1u) % n;
      size_t p2 = (k + n - 2u) % n;
      bool near = (in[p1] != '-' && in[p1] != '\0') ||
                  (in[p2] != '-' && in[p2] != '\0');
      if (near && (drumVaryRand(rng) % 100u) < pct)
        c = '-';
    }
    out[k] = c;
  }
  out[n] = '\0';
}

// one move on a 16-step bar `o`; base[] is the bar's original line A (to know
// which steps were empty), anc[i] != 0 marks a locked step, used[] is the
// touched-step map of this bar.  Returns true when the move was legal and
// made.  A move never writes or clears a locked step, never changes a voice
// (it only copies, moves or removes a hit already in the bar) and never
// empties the bar.
static inline bool drumVaryMove(char *o, const char *base, const uint8_t *anc,
                                uint8_t *used, uint8_t type, uint8_t n) {
  switch (type % DRUM_VARY_MOVES) {
    case 0: {   // REPEAT: play slice n twice (n, n+1): copy onto an empty step
      if (n >= 15 || o[n] == '-') return false;
      uint8_t m = (uint8_t)(n + 1);
      if (anc[m] || o[m] != '-' || !drumVaryFree(used, n) ||
          !drumVaryFree(used, m))
        return false;
      o[m] = drumVaryLower(o[n]);      // new hit: lowercase
      used[n] = 1;
      used[m] = 1;
      return true;
    }
    case 1: {   // SKIP: drop slice n (never a locked step, never the only hit)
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
      char t = o[n];
      o[n] = o[n + 1];
      o[n + 1] = t;
      // a hit that moves onto a step where line A was empty becomes lowercase
      if (base[n] == '-') o[n] = drumVaryLower(o[n]);
      if (base[n + 1] == '-') o[n + 1] = drumVaryLower(o[n + 1]);
      used[n] = 1;
      used[n + 1] = 1;
      return true;
    }
    case 3: {   // PUSH: slice n two steps later: a copy from a locked step,
                // a move otherwise
      if (n + 2 >= 16 || o[n] == '-' || anc[n + 2] || o[n + 2] != '-')
        return false;
      uint8_t m = (uint8_t)(n + 2);
      if (!drumVaryFree(used, n) || !drumVaryFree(used, (uint8_t)(n + 1)) ||
          !drumVaryFree(used, m))
        return false;
      o[m] = drumVaryLower(o[n]);      // new step: lowercase
      if (!anc[n]) o[n] = '-';         // a locked step stays where it is
      used[n] = 1;
      used[n + 1] = 1;
      used[m] = 1;
      return true;
    }
    case 4: {   // ROLL: double the bar's last hit into steps 14 and 15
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
    case 5: {   // DROP: remove the last hit of the bar (never a locked step)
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
    default: {  // PULL: slice n one step earlier: a copy from a locked step,
                // a move otherwise
      if (n == 0 || o[n] == '-' || anc[n - 1] || o[n - 1] != '-') return false;
      uint8_t m = (uint8_t)(n - 1);
      if (!drumVaryFree(used, n) || !drumVaryFree(used, m)) return false;
      o[m] = drumVaryLower(o[n]);      // new step: lowercase
      if (!anc[n]) o[n] = '-';         // a locked step stays where it is
      used[m] = 1;
      used[n] = 1;
      return true;
    }
  }
}

// Build the VARY line of one lane into `out` (room for DRUM_PHRASE + 1).
// `a` = line A (the base), `seed` = drumVarySeed() or drumVarySeedAlt(),
// `amount` = moves per bar (0 = line A unchanged), `firstHalf` = true lets
// moves change steps 0..7 too (the 1st-half switch).
static inline void drumVaryLine(const char *a, uint32_t seed, uint8_t amount,
                                bool firstHalf, char *out) {
  if (!out) return;
  size_t lb = a ? strlen(a) : 0;
  if (lb > DRUM_PHRASE) lb = DRUM_PHRASE;
  if (amount > DRUM_VARY_MAX) amount = 0;
  uint32_t s = seed;
  uint8_t bars = (uint8_t)((lb + 15u) / 16u);
  for (uint8_t bar = 0; bar < bars; bar++) {
    char o[16];
    char base[16];
    uint8_t anc[16];
    uint8_t used[16];
    memset(used, 0, sizeof(used));
    for (uint8_t i = 0; i < 16; i++) {
      size_t k = (size_t)bar * 16u + i;
      char c = (k < lb) ? a[k] : '-';
      o[i] = c;
      base[i] = c;
      // anchor = locked first-half step only (switch off); every unlocked
      // step and its hits may change
      anc[i] = drumVaryLocked(firstHalf, k) ? 1 : 0;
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
          if (drumVaryMove(o, base, anc, used, ty, n)) {
            done = true;
            break;
          }
        }
      }
    }
    for (uint8_t i = 0; i < 16; i++) {
      size_t k = (size_t)bar * 16u + i;
      if (k < lb) out[k] = o[i];
    }
  }
  out[lb] = '\0';
}
