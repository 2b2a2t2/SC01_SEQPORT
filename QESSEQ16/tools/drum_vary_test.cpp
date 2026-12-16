// Host test for the DRUM page's VARY lane mode: tools/drum_vary_test.cpp
//
//   clang++ -std=c++11 -Wall -Wextra -O1 tools/drum_vary_test.cpp -o /tmp/drum_vary_test
//
// Runs against the real tables (DrumTables.h) and the real generator
// (DrumVary.h), no Arduino.  The rules it pins (DrumVary.h header):
//   - VARY works on line A only (line B plays no part): VARY 0 is line A
//     byte for byte.
//   - the lowercase core hits of line A on KICK and SNARE are anchors: they
//     hold their step and letter whatever VARY amount, pass or 1st-half
//     switch.  On the snare lane VARY can add snares: copy moves place the
//     copied hit on the nearest empty step in their direction with 2 clear
//     steps around it (the whole line loops), and ROLL is blocked.  So VARY
//     adds no close snare double, and every added snare survives Snare 2 at
//     100 %.
//   - the first half of every bar (steps 0..7) is locked while the lane's
//     1st-half switch is off: steps 0..7 equal line A for every style, lane,
//     amount and pass.  Switched on, moves may change steps 0..7 too (except
//     the kick / snare anchors).
//   - the unlocked non-anchor steps carry all seven moves: a hit may be
//     repeated, skipped, swapped, pushed, pulled, rolled or dropped, so SKIP,
//     SWAP, DROP and ROLL are reachable (each checked on a bar, and the table
//     shows lanes with fewer hits, more hits, and changed hits).
//   - the bar length is legal: line A's length (16, 32 or 64) is kept
//   - only voices already in line A appear, and a lane never goes silent
//   - VARY 1, 2 and 3 give different chops (JUNGLE, DNB)
//   - the same seed always gives the same line, and each loop pass gets its
//     own seed (drumVarySeedAlt) with the same locked steps
//   - VARY works on every style: all 41 styles have at least one lane whose
//     VARY line differs from line A at amount 1..3 (1st-half switch off)
//   - a hit VARY adds at a step where line A was empty is lowercase: not an
//     optional / accented upper-case note
//   - Snare 2 filter (drumSnareThin): 0 % leaves the line unchanged, 100 %
//     leaves no two hits 1 or 2 steps apart (the line loops: step 0 follows
//     the last step), the length is kept, the same seed gives the same line
//   - the table itself: A and B differ on every lane, no authored line is
//     silent, and every line is a legal 16/32/64-step bar
#define DRUM_GENRES 41
#define DRUM_LANES 4
#define DRUM_PHRASE 64
#include "../DrumTables.h"
#include "../DrumVary.h"

#include <stdio.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

static void ok(bool cond, const char *what) {
  checks++;
  if (!cond) {
    failures++;
    if (failures <= 25) printf("FAIL: %s\n", what);
  }
}

static bool hit(char c) { return c != '-' && c != '\0'; }

// real per-lane flags Drum.cpp passes: KICK / SNARE keep their core anchors,
// the SNARE lane also forbids close added hits
static uint8_t laneFlags(int l) {
  return (uint8_t)(((l == 0 || l == 1) ? DRUM_VARY_KEEP_CORE : 0) |
                   ((l == 1) ? DRUM_VARY_SNARE_GAP : 0));
}

// all steps of the first half (0..7 of every bar) equal line A
static bool firstHalfSame(const char *a, const char *o, size_t n) {
  for (size_t k = 0; k < n; k++)
    if ((k % 16) < 8 && o[k] != a[k]) return false;
  return true;
}

int main() {
  char out[DRUM_PHRASE + 1], out2[DRUM_PHRASE + 1];

  ok(DRUM_GENRES == 41, "41 styles in the table");
  for (int g = 0; g < DRUM_GENRES; g++) {
    ok(kGenreName[g] && kGenreName[g][0] != '\0', "style has a name");
    for (int l = 0; l < DRUM_LANES; l++) {
      const char *a = kGenre[g][l][0];
      const char *b = kGenre[g][l][1];
      size_t la = strlen(a), lb = strlen(b);
      ok(lb == 16 || lb == 32 || lb == 64, "line B is a legal 16/32/64-step bar");
      ok(la == lb, "line A as long as line B");
      ok(strcmp(a, b) != 0, "A and B differ on every lane");
      int hA = 0, hB = 0;
      for (size_t k = 0; k < la; k++) {
        if (hit(a[k])) hA++;
        if (hit(b[k])) hB++;
      }
      ok(hA > 0 && hB > 0, "no authored lane line is silent");
      for (int hf = 0; hf <= 1; hf++) {
        for (uint8_t amt = 0; amt <= DRUM_VARY_MAX; amt++) {
          drumVaryLine(a, drumVarySeed(0, (uint8_t)g, (uint8_t)l), amt,
                       hf != 0, laneFlags(l), out);
          ok(strlen(out) == lb, "VARY keeps the legal bar length");
          ok(strlen(out) % 16 == 0, "VARY length is a multiple of 16");
          bool anc = true, alpha = true;
          int hits = 0;
          for (size_t k = 0; k < lb; k++) {
            if (drumVaryAnchorAt(a, k, hf != 0, laneFlags(l)) && out[k] != a[k]) anc = false;
            if (hit(out[k])) {
              hits++;
              if (!strchr(a, out[k]) && !strchr(a, drumVaryLower(out[k])) &&
                  !strchr(a, (char)(out[k] - 'a' + 'A')))
                alpha = false;
            }
          }
          // every upper-case letter in line A also allows its lowercase form
          // and the reverse (VARY only lowers letters, never changes voice)
          ok(anc, "every anchor step is unchanged");
          ok(alpha, "VARY uses only voices already in line A");
          ok(hits > 0, "VARY lane is not silent");
          for (size_t k = 0; k < lb; k++)
            if (a[k] == '-' && out[k] != '-')
              ok(out[k] >= 'a' && out[k] <= 'z',
                 "a hit VARY adds at an empty step is lowercase");
          if (amt == 0) ok(strcmp(out, a) == 0, "VARY 0 is line A unchanged");
          if (!hf)
            ok(firstHalfSame(a, out, lb),
               "1st-half switch off: steps 0..7 equal line A");
          // determinism
          drumVaryLine(a, drumVarySeed(0, (uint8_t)g, (uint8_t)l), amt,
                       hf != 0, laneFlags(l), out2);
          ok(strcmp(out, out2) == 0, "same seed, same line");
        }
      }
      // a second track (different seed) must not be forced to the same chop
      drumVaryLine(a, drumVarySeed(0, (uint8_t)g, (uint8_t)l), 2, false, laneFlags(l), out);
      drumVaryLine(a, drumVarySeed(1, (uint8_t)g, (uint8_t)l), 2, false, laneFlags(l), out2);
      ok(strlen(out) == strlen(out2), "other track: same legal length");
      // 1st-half switch off: all three passes keep steps 0..7 of line A
      {
        uint32_t base = drumVarySeed(0, (uint8_t)g, (uint8_t)l);
        for (uint16_t alt = 0; alt <= 2; alt++)
          for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++) {
            drumVaryLine(a, drumVarySeedAlt(base, alt), amt, false, laneFlags(l), out);
            ok(firstHalfSame(a, out, la),
               "1st-half switch off: steps 0..7 hold on every pass");
          }
      }
    }
  }

  // 1st-half switch on: moves reach steps 0..7 (count the lanes that change
  // there at amount 1..3)
  {
    int halfLanes = 0, halfTried = 0;
    for (int g = 0; g < DRUM_GENRES; g++)
      for (int l = 0; l < DRUM_LANES; l++) {
        const char *a = kGenre[g][l][0];
        size_t la = strlen(a);
        uint32_t base = drumVarySeed(0, (uint8_t)g, (uint8_t)l);
        halfTried++;
        for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++) {
          drumVaryLine(a, base, amt, true, laneFlags(l), out);
          bool anc = true;
          for (size_t k = 0; k < la; k++)
            if (drumVaryAnchorAt(a, k, true, laneFlags(l)) && out[k] != a[k]) anc = false;
          ok(anc, "1st-half switch on: anchors stay unchanged");
          if (!firstHalfSame(a, out, la)) {
            halfLanes++;
            break;
          }
        }
      }
    ok(halfLanes > 0, "1st-half switch on: some lanes change steps 0..7");
    printf("lanes that change in steps 0..7 with the switch ON: %d of %d\n",
           halfLanes, halfTried);
  }

  // VARY is for every style, not only JUNGLE / DNB: every one of the 41
  // styles has at least one lane whose VARY line differs from line A
  // (amounts 1..3, first pass and the two next passes, switch off)
  {
    int stylesVary = 0;
    for (int g = 0; g < DRUM_GENRES; g++) {
      bool any = false;
      for (int l = 0; l < DRUM_LANES && !any; l++) {
        const char *a = kGenre[g][l][0];
        uint32_t base = drumVarySeed(0, (uint8_t)g, (uint8_t)l);
        for (uint16_t alt = 0; alt <= 2 && !any; alt++)
          for (uint8_t amt = 1; amt <= DRUM_VARY_MAX && !any; amt++) {
            drumVaryLine(a, drumVarySeedAlt(base, alt), amt, false, laneFlags(l), out);
            if (strcmp(out, a) != 0) any = true;
          }
      }
      ok(any, "every style has a lane whose VARY differs from line A");
      if (any) stylesVary++;
    }
    printf("styles with at least one lane varying: %d of %d\n",
           stylesVary, DRUM_GENRES);
  }

  // every lane line of the table differs from line A at some amount 1..3 or
  // pass (print the count; not all lanes need to move with the switch off)
  {
    int moved = 0, tried = 0;
    for (int g = 0; g < DRUM_GENRES; g++)
      for (int l = 0; l < DRUM_LANES; l++) {
        const char *a = kGenre[g][l][0];
        uint32_t base = drumVarySeed(0, (uint8_t)g, (uint8_t)l);
        bool diff = false;
        for (uint16_t alt = 0; alt <= 2 && !diff; alt++)
          for (uint8_t amt = 1; amt <= DRUM_VARY_MAX && !diff; amt++) {
            drumVaryLine(a, drumVarySeedAlt(base, alt), amt, false, laneFlags(l), out);
            if (strcmp(out, a) != 0) diff = true;
          }
        tried++;
        if (diff) moved++;
      }
    printf("lane lines that differ from line A (switch off): %d of %d\n",
           moved, tried);
  }

  // the unlocked steps show every kind of change: lanes with fewer hits
  // (SKIP / DROP), more hits (REPEAT / PUSH / PULL / ROLL), the same count
  // but different steps (SWAP / PUSH / PULL)
  {
    int fewer = 0, more = 0, moved = 0;
    for (int g = 0; g < DRUM_GENRES; g++)
      for (int l = 0; l < DRUM_LANES; l++) {
        const char *a = kGenre[g][l][0];
        size_t la = strlen(a);
        int ha = 0;
        for (size_t k = 0; k < la; k++) if (hit(a[k])) ha++;
        uint32_t base = drumVarySeed(0, (uint8_t)g, (uint8_t)l);
        bool f = false, m = false, s = false;
        for (uint16_t alt = 0; alt <= 2; alt++)
          for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++) {
            drumVaryLine(a, drumVarySeedAlt(base, alt), amt, false, laneFlags(l), out);
            int ho = 0;
            for (size_t k = 0; k < la; k++) if (hit(out[k])) ho++;
            if (ho < ha) f = true;
            if (ho > ha) m = true;
            if (ho == ha && strcmp(out, a) != 0) s = true;
          }
        if (f) fewer++;
        if (m) more++;
        if (s) moved++;
      }
    ok(fewer > 0, "some lanes lose a hit (SKIP / DROP)");
    ok(more > 0, "some lanes gain a hit (REPEAT / PUSH / PULL / ROLL)");
    ok(moved > 0, "some lanes move a hit with the same count (SWAP / PUSH / PULL)");
    printf("lanes with fewer / more / moved hits: %d / %d / %d of %d\n",
           fewer, more, moved, DRUM_GENRES * DRUM_LANES);
  }

  // JUNGLE / DNB: the locked first half keeps kick 0 and snare 4 of every
  // bar, they hold under VARY whatever the amount or the pass, and VARY 1,
  // 2 and 3 give three different chops
  int jg = -1, dn = -1;
  for (int g = 0; g < DRUM_GENRES; g++) {
    if (strcmp(kGenreName[g], "JUNGLE") == 0) jg = g;
    if (strcmp(kGenreName[g], "DNB") == 0) dn = g;
  }
  ok(jg >= 0 && dn >= 0, "JUNGLE and DNB are in the table");
  if (jg >= 0 && dn >= 0) {
    const int gs[2] = { jg, dn };
    for (int x = 0; x < 2; x++) {
      const char *ka = kGenre[gs[x]][0][0];
      size_t kl = strlen(ka);
      for (size_t k = 0; k < kl; k++)
        ok((ka[k] != '-') == ((k % 16 == 0) || (k % 16 == 10)),
           "kick line A hits are 0 and 10 of every bar");
      const char *sa = kGenre[gs[x]][1][0];
      size_t sl = strlen(sa);
      for (size_t k = 0; k < sl; k++)
        ok((sa[k] != '-') == ((k % 16 == 4) || (k % 16 == 12)),
           "snare line A hits are 4 and 12 of every bar");
      int snareHitsA = 0;
      for (size_t k = 0; k < sl; k++) if (sa[k] != '-') snareHitsA++;
      bool snareAdds = false, snareVaries = false;
      for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++)
        for (int hf = 0; hf <= 1; hf++) {
          char ch[DRUM_LANES][DRUM_PHRASE + 1];
          for (int l = 0; l < DRUM_LANES; l++)
            drumVaryLine(kGenre[gs[x]][l][0],
                         drumVarySeed(0, (uint8_t)gs[x], (uint8_t)l), amt,
                         hf != 0, laneFlags(l), ch[l]);
          for (size_t k = 0; k < kl; k++)
            if (ka[k] != '-' && ch[0][k] != ka[k])
              ok(false, "JUNGLE/DNB anchor kick holds under VARY");
          for (size_t k = 0; k < sl; k++)
            if (sa[k] != '-' && ch[1][k] != sa[k])
              ok(false, "JUNGLE/DNB anchor snare holds under VARY");
          if (strcmp(ch[1], sa) != 0) snareVaries = true;
          int hits = 0;
          for (size_t k = 0; k < sl; k++) {
            if (hit(ch[1][k])) hits++;
            if (hit(ch[1][k]) && !hit(sa[k]))
              ok(!drumVaryGapLine(ch[1], sl, k, -1),
                 "JUNGLE/DNB added snare keeps 2 clear steps");
          }
          if (hits > snareHitsA) snareAdds = true;
        }
      ok(snareVaries, "JUNGLE/DNB VARY snare varies from line A");
      ok(snareAdds, "JUNGLE/DNB VARY snare adds a snare");
      // VARY amounts 0..3 give four different chops (all four lanes together)
      for (int hf = 0; hf <= 1; hf++) {
        char sig[4][4 * DRUM_PHRASE + 4];
        for (int amt = 0; amt <= 3; amt++) {
          sig[amt][0] = 0;
          for (int l = 0; l < DRUM_LANES; l++) {
            char ln[DRUM_PHRASE + 1];
            drumVaryLine(kGenre[gs[x]][l][0],
                         drumVarySeed(0, (uint8_t)gs[x], (uint8_t)l),
                         (uint8_t)amt, hf != 0, laneFlags(l), ln);
            strcat(sig[amt], ln);
          }
        }
        for (int amt = 1; amt <= 3; amt++)
          for (int prev = 0; prev < amt; prev++)
            ok(strcmp(sig[amt], sig[prev]) != 0,
               "VARY amounts 0..3 give different chops");
      }
    }
  }

  // SNARE lane across all styles: VARY can add snares on most styles (the
  // dense ones have no clear step left); every added snare keeps 2 clear
  // steps in the looping line and survives Snare 2 at 100 %.  Anchors hold.
  {
    int snareVaries = 0, snareAdds = 0;
    for (int g = 0; g < DRUM_GENRES; g++) {
      const char *sa = kGenre[g][1][0];
      size_t sl = strlen(sa);
      int ha = 0;
      for (size_t k = 0; k < sl; k++) if (hit(sa[k])) ha++;
      bool ch = false, add = false;
      for (uint16_t alt = 0; alt <= 2; alt++)
        for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++)
          for (int hf = 0; hf <= 1; hf++) {
            uint32_t sd = drumVarySeedAlt(
                drumVarySeed(0, (uint8_t)g, 1), alt);
            drumVaryLine(sa, sd, amt, hf != 0, laneFlags(1), out);
            if (strcmp(out, sa) != 0) ch = true;
            int ho = 0;
            for (size_t k = 0; k < sl; k++) {
              if (drumVaryAnchorAt(sa, k, hf != 0, laneFlags(1)) &&
                  out[k] != sa[k])
                ok(false, "SNARE anchor holds in every style");
              if (hit(out[k])) ho++;
              if (hit(out[k]) && !hit(sa[k])) {
                ok(!drumVaryGapLine(out, sl, k, -1),
                   "added snare keeps 2 clear steps in the looping line");
                char th[DRUM_PHRASE + 1];
                uint32_t s2 = drumVarySeed(0, (uint8_t)g, 1);
                drumSnareThin(out, 100, &s2, th);
                ok(hit(th[k]), "added snare survives Snare 2 at 100%");
              }
            }
            if (ho > ha) add = true;
          }
      snareVaries += ch ? 1 : 0;
      snareAdds += add ? 1 : 0;
    }
    printf("SNARE lane: styles that vary %d of %d, styles that add a snare %d\n",
           snareVaries, DRUM_GENRES, snareAdds);
    ok(snareVaries > 0, "SNARE lane VARY varies");
    ok(snareAdds > 0, "SNARE lane VARY adds snares");
  }

  // the per-loop chops: alt 0 is the first chop, alt 1..3 the next passes
  // (drumVarySeedAlt).  Each keeps the legal length and the locked steps
  {
    int altMoves = 0, altTried = 0;
    for (int g = 0; g < DRUM_GENRES; g++)
      for (int l = 0; l < DRUM_LANES; l++) {
        const char *a = kGenre[g][l][0];
        size_t la = strlen(a);
        uint32_t base = drumVarySeed(0, (uint8_t)g, (uint8_t)l);
        ok(drumVarySeedAlt(base, 0) == base, "alt 0 is the first chop seed");
        for (uint16_t alt = 1; alt <= 3; alt++) {
          uint32_t sd = drumVarySeedAlt(base, alt);
          ok(sd != drumVarySeedAlt(base, (uint16_t)(alt - 1)),
             "each pass gets its own seed");
          drumVaryLine(a, sd, 2, false, laneFlags(l), out);
          drumVaryLine(a, sd, 2, false, laneFlags(l), out2);
          ok(strcmp(out, out2) == 0, "alt chop is deterministic");
          ok(strlen(out) == la && strlen(out) % 16 == 0,
             "alt chop keeps the legal bar length");
          bool anc = true;
          int hits = 0;
          for (size_t k = 0; k < la; k++) {
            if (drumVaryAnchorAt(a, k, false, laneFlags(l)) && out[k] != a[k]) anc = false;
            if (hit(out[k])) hits++;
          }
          ok(anc, "alt chop keeps every locked step");
          ok(hits > 0, "alt chop never empties the lane");
          altTried++;
          if (strcmp(out, a) != 0) altMoves++;
        }
      }
    printf("alt chops (pass 1..3) that differ from line A: %d of %d\n",
           altMoves, altTried);
  }

  // anchors: locked first half (steps 0..7 with switch off) plus the
  // lowercase core hits of KICK / SNARE (steps 0 and 10 here, always)
  {
    const char *a = "a---------a-----";
    for (size_t k = 0; k < 16; k++) {
      ok(drumVaryAnchorAt(a, k, false, 0) == ((k % 16) < 8),
         "flags 0, switch off: only steps 0..7 are anchors");
      ok(drumVaryAnchorAt(a, k, true, 0) == false,
         "flags 0, switch on: no step is an anchor");
      bool core = (k == 0 || k == 10);
      ok(drumVaryAnchorAt(a, k, false, DRUM_VARY_KEEP_CORE) ==
             (((k % 16) < 8) || core),
         "KICK/SNARE anchors: core hit or locked step (switch off)");
      ok(drumVaryAnchorAt(a, k, true, DRUM_VARY_KEEP_CORE) == core,
         "KICK/SNARE anchors: core hit holds with switch on");
    }
  }

  // all seven moves are legal on an unlocked bar (no anchors): each move is
  // tried directly, so SKIP / SWAP / DROP / ROLL cannot go dead
  {
    const char *base = "--------a---a---";
    uint8_t anc[16] = { 0 }, used[16];
    char o[17];

    // 0 REPEAT: copy slice 8 onto empty step 9
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 0, 8, false), "REPEAT is legal");
    ok(o[8] == 'a' && o[9] == 'a', "REPEAT copies slice 8 to 9");

    // 1 SKIP: drop slice 8
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 1, 8, false), "SKIP is legal");
    ok(o[8] == '-' && o[12] == 'a', "SKIP drops slice 8 only");

    // 2 SWAP: exchange slice 8 (hit) and 9 (rest)
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 2, 8, false), "SWAP is legal");
    ok(o[8] == '-' && o[9] == 'a', "SWAP moves the hit from 8 to 9");

    // 3 PUSH: move slice 8 two steps later, leaving a gap
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 3, 8, false), "PUSH is legal");
    ok(o[8] == '-' && o[9] == '-' && o[10] == 'a', "PUSH moves slice 8 to 10");

    // 4 ROLL: double the last hit (12) into steps 14 and 15
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 4, 0, false), "ROLL is legal");
    ok(o[14] == 'a' && o[15] == 'a', "ROLL doubles the last hit into 14/15");

    // 5 DROP: remove the last hit of the bar (12)
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 5, 0, false), "DROP is legal");
    ok(o[12] == '-' && o[8] == 'a', "DROP removes the last hit of the bar");

    // 6 PULL: move slice 12 one step earlier
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 6, 12, false), "PULL is legal");
    ok(o[11] == 'a' && o[12] == '-', "PULL moves slice 12 to 11");

    // a locked step blocks SKIP and DROP
    uint8_t lock[16] = { 0 };
    lock[8] = 1; lock[12] = 1;
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(!drumVaryMove(o, base, lock, used, 1, 8, false), "SKIP refuses a locked step");
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(!drumVaryMove(o, base, lock, used, 5, 0, false), "DROP refuses a locked last hit");

    // snare gap: an added hit keeps 2 clear steps (circular in the bar)
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 0, 8, true),
       "snare REPEAT adds on the nearest clear step");
    ok(o[8] == 'a' && o[9] == '-' && o[15] == 'a',
       "snare REPEAT from 8 lands on 15 (2 clear steps)");
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 3, 8, true),
       "snare PUSH moves to the nearest clear step");
    ok(o[8] == '-' && o[10] == '-' && o[15] == 'a',
       "snare PUSH from 8 lands on 15");
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, lock, used, 6, 12, true),
       "snare PULL of an anchor adds on the nearest clear step");
    ok(o[12] == 'a' && o[11] == '-' && o[5] == 'a',
       "snare PULL from anchor 12 lands on 5 (anchor holds)");
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(!drumVaryMove(o, base, anc, used, 4, 0, true), "snare gap blocks ROLL");
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 1, 8, true),
       "snare gap allows SKIP (removing a hit adds no double)");
    strcpy(o, base); memset(used, 0, sizeof(used));
    ok(drumVaryMove(o, base, anc, used, 5, 0, true),
       "snare gap allows DROP (removing a hit adds no double)");
    // a hit every 4 steps leaves no clear step: a sparse-safe line does not
    // force a close double, and every anchor stays
    {
      const char *dense = "a---a---a---a---";
      drumVaryLine(dense, drumVarySeed(0, 0, 1), 2, false, laneFlags(1), out);
      ok(strcmp(out, dense) == 0,
         "snare line with no clear step stays line A (no close double)");
    }
  }

  // named lanes: TRAP 16th hats and FUNK snare have unlocked hits that VARY
  // changes; HOUSE kick changes steps 0..7 only with the switch on
  {
    int tr = -1, fk = -1, hs = -1;
    for (int g = 0; g < DRUM_GENRES; g++) {
      if (strcmp(kGenreName[g], "TRAP") == 0) tr = g;
      if (strcmp(kGenreName[g], "FUNK") == 0) fk = g;
      if (strcmp(kGenreName[g], "HOUSE") == 0) hs = g;
    }
    ok(tr >= 0 && fk >= 0, "TRAP and FUNK are in the table");
    if (tr >= 0) {
      const char *a = kGenre[tr][2][0];
      for (size_t k = 0; k < 16; k++) ok(hit(a[k]), "TRAP hat hits all 16 steps");
      drumVaryLine(a, drumVarySeed(0, (uint8_t)tr, 2), 2, false, laneFlags(2), out);
      ok(firstHalfSame(a, out, 16), "TRAP hat: switch off keeps steps 0..7");
      ok(strcmp(out, a) != 0, "TRAP hat VARY 2 differs from line A");
    }
    if (fk >= 0) {
      const char *a = kGenre[fk][1][0];
      drumVaryLine(a, drumVarySeed(0, (uint8_t)fk, 1), 2, false, laneFlags(1), out);
      ok(strcmp(out, a) != 0, "FUNK snare VARY 2 differs from line A");
      ok(firstHalfSame(a, out, strlen(a)),
         "FUNK snare: switch off keeps steps 0..7");
    }
    // HOUSE kick: one hit every 4 steps; every line A hit is a core anchor,
    // so it holds with the switch off and with the switch on; HOUSE hats
    // change steps 0..7 with the switch on
    if (hs >= 0) {
      const char *a = kGenre[hs][0][0];
      bool offChange = false;
      uint32_t base = drumVarySeed(0, (uint8_t)hs, 0);
      for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++) {
        drumVaryLine(a, base, amt, false, laneFlags(0), out);
        if (!firstHalfSame(a, out, strlen(a))) offChange = true;
        drumVaryLine(a, base, amt, true, laneFlags(0), out);
        bool keep = true;
        for (size_t k = 0; k < strlen(a); k++)
          if (a[k] != '-' && out[k] != a[k]) keep = false;
        ok(keep, "HOUSE kick anchors hold with the switch on");
      }
      ok(!offChange, "HOUSE kick: switch off keeps steps 0..7");
      const char *h = kGenre[hs][2][0];
      bool hatHalf = false;
      base = drumVarySeed(0, (uint8_t)hs, 2);
      for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++) {
        drumVaryLine(h, base, amt, true, laneFlags(2), out);
        if (!firstHalfSame(h, out, strlen(h))) hatHalf = true;
      }
      ok(hatHalf, "HOUSE hat: switch on changes steps 0..7 at some amount");
    }
  }

  // a hit VARY adds is lowercase even when the source hit is upper-case:
  // here the only legal move is ROLL, from the upper-case 'A' at step 1
  {
    const char *a = "-A--------------";
    drumVaryLine(a, drumVarySeed(0, 0, 0), 1, false, laneFlags(0), out);
    ok(out[14] == 'a' && out[15] == 'a', "ROLL adds lowercase notes");
    ok(out[1] == 'A', "the authored upper-case hit stays");
    ok(firstHalfSame(a, out, 16),
       "locked first half untouched (upper-case hit)");
  }

  // synthetic: a single hit in the locked half stays; moves keep the bar
  // legal and not silent
  {
    const char *a = "-------a--------";
    for (uint8_t amt = 1; amt <= DRUM_VARY_MAX; amt++) {
      int hits = 0;
      drumVaryLine(a, drumVarySeed(0, 1, 2), amt, false, laneFlags(2), out);
      for (int k = 0; k < 16; k++) if (hit(out[k])) hits++;
      ok(out[7] == 'a', "locked hit stays");
      ok(strlen(out) == 16 && hits >= 1, "a single hit is never dropped");
    }
  }

  // an all-rest line A is safe: all rests, right length, no crash
  {
    const char *a = "----------------";
    drumVaryLine(a, drumVarySeed(0, 1, 2), 3, true, laneFlags(2), out);
    ok(strlen(out) == 16, "all-rest line keeps its length");
    for (int k = 0; k < 16; k++) ok(out[k] == '-', "all-rest line stays rest");
  }

  // Snare 2 filter: lower the chance of two close snare hits (1 or 2 steps)
  {
    const char *a = "a-aa---a---aa---";
    uint32_t s = drumVarySeed(0, 1, 1);
    drumSnareThin(a, 0, &s, out);
    ok(strcmp(out, a) == 0, "Snare 2 0% leaves the line unchanged");
    s = drumVarySeed(0, 1, 1);
    drumSnareThin(a, 100, &s, out);
    ok(strlen(out) == 16, "Snare 2 keeps the line length");
    ok(out[0] == 'a' && out[3] == 'a' && out[7] == 'a' && out[11] == 'a',
       "Snare 2 keeps the first hit and a hit 3 steps after it");
    ok(out[2] == '-' && out[12] == '-',
       "Snare 2 drops hits 1 or 2 steps after a kept hit");
    for (size_t k = 0; k < 16; k++) {
      size_t p1 = (k + 15) % 16, p2 = (k + 14) % 16;
      ok(!(hit(out[k]) && (hit(out[p1]) || hit(out[p2]))),
         "Snare 2 100% leaves no hits 1 or 2 steps apart");
    }
    // the user's case: snares on 4, 6, 12 and 14 -> 6 and 14 are dropped
    const char *q = "----a-a-----a-a-";
    s = drumVarySeed(0, 1, 1);
    drumSnareThin(q, 100, &s, out);
    ok(out[4] == 'a' && out[12] == 'a' && out[6] == '-' && out[14] == '-',
       "Snare 2 100% drops snares 6 and 14 after 4 and 12");
    // the line loops: step 0 follows step 15, so that pair is caught too
    const char *w = "a--------------a";
    s = drumVarySeed(0, 1, 2);
    drumSnareThin(w, 100, &s, out);
    int whits = 0;
    for (int k = 0; k < 16; k++) if (hit(out[k])) whits++;
    ok(whits == 1, "Snare 2 wraps at the end of the line");
    // deterministic for the same seed, at any percent
    s = drumVarySeed(0, 1, 1);
    drumSnareThin(a, 50, &s, out);
    s = drumVarySeed(0, 1, 1);
    drumSnareThin(a, 50, &s, out2);
    ok(strcmp(out, out2) == 0, "Snare 2 is deterministic for a seed");
    // all-rest and empty lines are safe
    const char *r = "----------------";
    s = drumVarySeed(0, 1, 2);
    drumSnareThin(r, 100, &s, out);
    ok(strcmp(out, r) == 0, "Snare 2 leaves an all-rest line alone");
    s = drumVarySeed(0, 1, 2);
    drumSnareThin("", 100, &s, out);
    ok(out[0] == '\0', "Snare 2 handles an empty line");
    // every snare line of the table: 100% leaves no hit 1 or 2 steps after
    // another hit, the length is kept, and only '-' replaces a hit
    for (int g = 0; g < DRUM_GENRES; g++) {
      const char *sa = kGenre[g][1][0];   // lane 1 = SNARE
      size_t sl = strlen(sa);
      s = drumVarySeed(0, (uint8_t)g, 1);
      drumSnareThin(sa, 100, &s, out);
      ok(strlen(out) == sl, "Snare 2 keeps the snare line length");
      bool onlyDrop = true, adj = false;
      for (size_t k = 0; k < sl; k++) {
        if (out[k] != sa[k] && out[k] != '-') onlyDrop = false;
        size_t p1 = (k + sl - 1) % sl, p2 = (k + sl - 2) % sl;
        if (hit(out[k]) && (hit(out[p1]) || hit(out[p2]))) adj = true;
      }
      ok(onlyDrop, "Snare 2 only drops hits");
      ok(!adj, "Snare 2 100%: no close snare hits in any style");
    }
  }

  printf("checks: %d, failures: %d\n", checks, failures);
  return failures ? 1 : 0;
}
