#pragma once
// --- DRUM style tables -----------------------------------------------------
// Moved out of Drum.cpp just as they were, so the host check
// tools/drum_vary_test.cpp can include the real tables: it defines
// DRUM_GENRES / DRUM_LANES / DRUM_PHRASE as macros before this file.
#ifndef DRUM_LANES
#include "Drum.h"
#endif

// One bar (16 chars) or a four-bar phrase (64 chars) per line: '-' rest,
// 'a'..'g' core hit, 'A'..'G' optional (rolled by that lane's FILL %).  Lane
// order: KICK, SNARE, HAT, PERC; per lane [0] = line A, [1] = line B.  Both
// lines are authored on every lane of every style (no silent lane):
// the line selector is a musical choice on every lane, percussion most of
// all (the perc lane carries real conga / tom / cowbell lines, not just the
// bar-start accent).  Line B is a second choice - a ghost layer promoted to
// hits, a different figure, an open hat or a pickup - never a copy of line A.
static const char *const kGenre[DRUM_GENRES][DRUM_LANES][2] = {
  // HOUSE - four on the floor, offbeat open hat, congas on the offbeats
  { { "a---a---a---a---", "a---a---a-a-a-a-" },
    { "----a-------a---", "----a---a-a-a---" },
    { "--b---b---b---b-", "aAaAaAaAaAaAaAaA" },
    { "c-a---a---a---a-", "ca-d--a--d-a--a-" } },
  // TECHNO - driving, ghosted 16th hats, tom stabs + cowbell
  { { "a---a---a---a---", "a---a---a-a---a-" },
    { "----a-------a---", "----a---a-a-a---" },
    { "--b---b---b---b-", "AaAaAaAaAaAaAaAa" },
    { "c--e-------f----", "c-g---a---g---a-" } },
  // BREAKS - four-bar breakbeat groove: syncopated kicks, clean backbeat,
  // light ghost notes and changing hats/perc. No adjacent main snare hits.
  { { "a-------a--a----" "a-----a---a-----"
      "a-------a--a----" "a-----a---a--a--",
      "a-------a---a---" "a---a-----a-----"
      "a-------a---a---" "a---a-----a--a--" },
    { "----A--a-a--A---" "----A--a-a--A---" "----A--a-a--A---" "----A--a-a--A---", "----A-------A-aa----A-------A-aa----A-------A-aa----A-------A-aa"},
    { "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-a-b-"
      "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-a-b-",
      "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-b-a-"
      "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-b-a-" },
    { "d---a---d---a---" "d---a---d--a----"
      "d---a---d---a---" "d---a---d--e-f--",
      "d---a---d---a---" "--a-d---d---a---"
      "d---a---d---a---" "d---a---d--e-f--" } },
  // HIPHOP - laid-back kick, ghost snares, lazy congas
  { { "a-----a-a-------", "a--a--a---a--a--" },
    { "----a-------a---", "----a--Aa-a-a--A" },
    { "aAaAaAaAaAaAaAaA", "--b---b---b---b-" },
    { "c-------d---a---", "---a--d----a--d-" } },
  // TRAP - sparse kick, hat rolls, 808 cowbell
  { { "a-----a---a--a--", "a---a---a-a---a-" },
    { "----a-------a---", "----a--a---a--a-" },
    { "aaaaaaaaaaaaaaaa", "aAaAaAaAaAaAaAaA" },
    { "c--g----g---g---", "--a-a--a--a-A--A" } },
  // JUNGLE - the jungle two-step, the backbone of the break canon: KICK on the
  // ONE and on the & of 3 (steps 0 and 10), SNARE on 2 and 4 (steps 4 and 12),
  // so the bar reads "boom, tchak ... boom, tchak" under the ride 8ths.  Line A
  // is that clean two-step; the Apache bongo figure rides the perc lane.  Line
  // B is the chopped break: the Amen's e-of-1 kick and double kick on the &/a
  // of 3, the a-of-2 snare pickup (bars 1-2), the Think break's two-in-a-row
  // snare into 2 and 4 (bar 3), and bar 4 enters on the e of 1 with the open
  // hat lifting into the next phrase
  { { "a---------a-----" "a---------a-----"
      "a---------a-----" "a---------a-----",
      "a-a-------a-----" "a-a-------aa----"
      "a-a-----a-a-----" "--aa------a-----" },
    { "----a-------a---" "----a-------a---"
      "----a-------a---" "----a-------a---",
      "----a--a-a--a---" "----a--a-a--a---"
      "---aa------aa---" "----a--a-a--a--a" },
    { "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-a-a-"
      "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-a-b-",
      "aaaaaaaaaaaaaaaa" "aaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaa" "aaaaaaaaaaaaaaaa" },
    { "d-d----d-a------" "d-d----d-a--d---"
      "d-d----d-a------" "--a-d-a---e-f---",
      "d--a-d--a--d-a--" "--a-d--a--d--a-d"
      "d-a--d-a--a-d-a-" "---e-f-e---a-d-a" } },
  // FUNK - tight four-bar pocket: steady 16th hats, syncopated kick,
  // snare on beats 2 and 4, with occasional non-adjacent optional ghost notes.
  // The main snare never doubles on neighboring 16ths around beat 4.
  { { "a-a-------a-----" "a-a-------a--a--"
      "a-a-------a-----" "a-a-------a--a--",
      "a-a-------a-----" "a-a--a----a-----"
      "a-a-------a-----" "a-a--a----a--a--" },
    { "----A--a-a--A--a" "----A--a-a--A--a" "----A--a-a--A--a" "----A--a-a--A--a", "----A--a-a--A-------A--a-a--A-------A--a-a--A-------A--a-a--A---"},
    { "aaaaaaaaaaaaaaaa" "aaaaabaaaaaaaaaa"
      "aaaaaaaaaaaaaaaa" "aaaaabaaaaaaabaa",
      "aAaAaAaAaAaAaAaA" "aaaaabaaaaaaaaaa"
      "aAaAaAaAaAaAaAaA" "aaaaabaaaaaaabaa" },
    { "g---------------" "----------------"
      "----------------" "--------------ef",
      "----------------" "----------------"
      "g---------------" "--------------ef" } },
  // ROCK - straight backbeat, ghosted 16ths, cowbell + tom fill
  { { "a-----a---a-----", "a-----a---a--a-a" },
    { "----a-------a---", "----a----a--a-a-" },
    { "aAaAaAaAaAaAaAaA", "--b---b---b---b-" },
    { "c-----g-----g---", "c--e--f--e--f---" } },
  // JAZZ - fast swing with sticks, after the NMEA All-State Jazz Drum Kit
  //   Style Patterns Set D "Fast Swing" page (nmeanebraska.org, Set D,
  //   h = c. 132): the ride plays the six-note pattern 1 / 2 / "2 a" / 3 / 4 /
  //   "4 a" (steps 0/4/7/8/12/15 of each bar on this straight grid), the
  //   hi-hat closes with the foot on 2 and 4 (perc lane, 'h' = 38 closed hat), the
  //   bass drum feathers the quarters and the snare comps instead of keeping a
  //   backbeat.  Four bars: the comping answers itself, line B moves the
  //   comping, drops the bar-3 foot hat and adds the bass drum bomb
  { { "a---a---a---a---a---a---a---a---a---a---a---a---a---a---a---a---",
      "a---a---a---a---a---a---a-a-a---a---a---a---a---a---a---a-a-a---" },
    { "------a----a------------------a-------a---a-----------a-----a---",
      "----------a-----------a-------a--------------a--------a---a---a-" },
    { "a---a--aa---a--aa---a--aa---a--aa---a--aa---a--aa---a--aa---a--a",
      "a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-" },
    { "----h-------h-------h-------h-------h-------h-------h-------h---",
      "----h-------h-------h-------h---------------h-------h-------h---" } },
  // LATIN - son clave on the snare lane, conga tumbao.  Four bars: the
  // clave holds, the congas and the kick answer it and bar 4 turns it around
  { { "a--a--a---a--a--a--a--a---a--a-aa--a--a---a--a--a--a--a-a-a--a--",
      "a--a--a---a-a-a-a--a--a---a-a---a--a--a---a-a-a-a--a--a---a-a-a-" },
    { "c--c--c---c-c---c--c--c---c-c---c--c--c---c-c-c-c--c--c---c-c---",
      "----b-------b-------b-----b-b-------b-------b-------b-----b-b-b-" },
    { "aAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAaAAa",
      "--b---b---b---b---b---b---b---b---b---b---b---b-----b---b---b-b-" },
    { "c--d--a---d--a--c--d--a-d-d--a--c--d--a---d--a-dc-d--a-d--a-d-a-",
      "--a-a--d--a-a--d--a-a--d-a-a-a----a-a--d--a-a--d--a-a--d--a-a-d-" } },
  // AFRO - 3-2 feel, conga conversation
  { { "a-----a---a--a--", "a--a--a---a-a---" },
    { "----a-------a---", "----a-----a---a-" },
    { "aAaAaAaAaAaAaAaA", "--b---b---b---b-" },
    { "c-a--d-a--a--d-a", "--a-a--d--a-a--d" } },
  // ELECTRO - machine kick, clap backbeat, cowbell
  { { "a-----a---a-----", "a--a--a-a-a-----" },
    { "----b-------b---", "----b--b---b--b-" },
    { "aAaAaAaAaAaAaAaA", "--b---b---b---b-" },
    { "c------g---g----", "--g--g---g--g---" } },
  // DNB - the two-step, the drum & bass backbone heard as "boom, tchak, boom,
  // tchak": KICK on the ONE and on the & of 3 (steps 0 and 10), SNARE on 2 and
  // 4 (steps 4 and 12), ride 8ths all the way (HAT A) with the crash on the &
  // of 3 of bar 4.  The backbeat never moves off 2 and 4.  Line B is the jungle
  // chop over 16th hats: the same two-step spine plus the Amen's e-of-1 kick,
  // the double kick on the &/a of 3 and the a-of-2 / a-of-3 snare pickups;
  // PERC B is the cowbell on the & of 3, PERC A the tom pickup into the phrase
  { { "a---------a-----" "a---------a-----"
      "a---------a-----" "a---------a-----",
      "a-a-------a-----" "a-a-------aa----"
      "a-a-------a-----" "--aa------a-----" },
    { "----a-------a---" "----a-------a---"
      "----a-------a---" "----a-------a---",
      "----a--a-a--a---" "----a--a-a--a---"
      "----a--a-a--a---" "----a--a-a--a--a" },
    { "a-a-a-a-a-a-a-a-" "a-a-a-a-a-a-a-a-"
      "a-a-a-a-a-a-a-a-" "a-a-a-a-a-d-a-a-",
      "aaaaaaaaaaaaaaaa" "aaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaa" "aaaaaaaaaaaaaaaa" },
    { "----------------" "----------------"
      "----------------" "--------------ef",
      "--------g-------" "--------g-------"
      "--------g-------" "--------g-------" } },
  // GARAGE - 2-step shuffle: swung 8ths on the hats, skipped kick.
  // Four bars: the kick and snare ghost in, bar 4 shuffles the turnaround
  { { "a---------a-----a---------a-----a---------a--a--a---------a-a---",
      "a-----a---a---a-a-----a---a---a-a-----a-a-a---a-a-----a---a-a-a-" },
    { "----a-------a-------a-------a-------a-------a-------a---a---a-a-",
      "----a--a----a--a----a--a----a--a----a--a--a-a--a----a--a---a-a-a" },
    { "a--aa--aa--aa--aa--aa--aa--aa--aa--aa--aa--aa--aa--aa--aa--aa-aa",
      "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-aa" },
    { "c---a---d---a---c---a---d---a---c---a---d---a-d-c---a-d-a---a-d-",
      "--a--d-a--a--d-a--a--d-a--a--d-a--a--d-a--a--d-a--a--d-a--a-d-a-" } },
  // PUNK - fast straight 8ths, no-nonsense backbeat
  { { "a-------a-------", "a-----a-a-----a-" },
    { "----a-------a---", "----a--a----a--a" },
    { "a-a-a-a-a-a-a-a-", "AaAaAaAaAaAaAaAa" },
    { "c-----e-----f---", "----e--f----e--f" } },
  // SKA - offbeat skank, cowbell on the up-beats
  { { "a-------a-------", "a---a---a---a---" },
    { "----a-------a---", "----a---a---a-a-" },
    { "--a---a---a---a-", "--b---b---b---b-" },
    { "c-g---g---g---g-", "c-a-a--a-a--a-a-" } },
  // DISCO - four on the floor, open hats, conga groove
  { { "a---a---a---a---", "a---a---a-a-a-a-" },
    { "----b-------b---", "----b---b---b--b" },
    { "--b---b---b---b-", "aAaAaAaAaAaAaAaA" },
    { "c--a---a---a---a", "---a-d-a---a-d-a" } },
  // REGGAE - steppers, after Online Sequencer "Reggae Beat" (#1730623):
  // kick on every beat, snare on 2 and 4, closed hats pushed on the 16th
  // before each beat, claves on the ONE, open hat + cowbell on the 4&
  // (step 14) lifting into the next bar, percussion tumbao on B, shaker 8ths
  // on the hat B.  Four bars: bar 4 answers the turnaround
  { { "a---a---a---a---a---a---a---a---a---a---a---a---a---a---a---a-a-",
      "a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-a---a-a-a-a-a-a-" },
    { "c---a-------a---c---a-------a---c---a-------a---c---a---c---a---",
      "----b-------b--c----b-------b--c----b-------b--c----b-----c-b--c" },
    { "a--aa--aa--aa-b-a--aa--aa--aa-b-a--aa--aa--aa-b-a--aa--aa--aa-b-",
      "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c---" },
    { "b-----c---a---g-b-----c---a---g-b-----c---a---g-b-----c---a-a-g-",
      "---a--d--a---g-----a--d--a---g-----a--d--a---g-----a--d--a-a-g--" } },

  // --- the nine below come from "Drum Patterns Cheat Sheet" (The Sonic
  // Secrets): two bars of 16ths per genre, folded into these four lanes.
  // Sheet rows -> lanes: Kick = KICK; Snare/Clap/Rim = SNARE ('a'/'b'/'c',
  // rim as claves / side stick); Closed/Open/Crash/Shaker = HAT
  // ('a'/'b'/'d'/'c').  A sheet ghost note is written upper-case here, so it
  // rides that lane's FILL % (a soft layer) instead of being an always-on hit;
  // line B is the same pattern with the ghosts promoted to plain hits.  The
  // sheet's 1/32 rolls have no step here, so a rolled hit is just a hit.  The
  // sheet has no percussion row, so the PERC lane carries an authored cowbell /
  // conga / tom line per style, with A and B different; the bar-end VAR fill adds
  // its snare and tom run on top of that lane instead of filling an empty one
  //  DRILL - half-time snare, 3-3-2 hats, sliding 808s
  //  Percussion: cowbell stabs with the kick (B: cowbell on 2 and 4, hi conga answering)
  { { "a---------a-------a-------------", "a---------a-------a-------a-----"},
    { "-------Aa----c--------c-----a--A", "-------aa----c--------c-----a--a" },
    { "a--a--a-a--a--a-a--a--a-a--a-aa-", "aaaaaaaaaaaaaaabaaaaaaaaaaaaaaab"},
    { "g-----b---g-------g---b---------", "----a---g---a-------a---g---a---" } },
  // BOOMBAP - swung 16ths, hard snare on 2 and 4
  //  Percussion: mid conga on the offbeat 8ths (B: cowbell on the backbeat, hi conga on 7 and 23)
  { { "a------a--a-----a-a-------a--a--", "a------a--a-----a-------a-------"},
    { "----a-------a-------a-------a---", "----a-A-----a-------a-A-----a---"},
    { "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-aa", "a-a-a-a-a-a-a-b-a-a-a-a-a-a-a-b-"},
    { "--b---b---b---b---b---b---b---b-", "----g--a----g-------g--a----g---" } },
  // LOFI - lazy swing, soft kick, ghosted off-beat hats
  //  Percussion: hi conga lazily, low conga on the & of 4 (B: mid conga offbeats, hi conga on the ONE)
  { { "a------a--a-----a-------a-----a-", "a------a--a-----a-------a--a----"},
    { "----a-------a-------a-------a---", "----a--A----a-------a--A----a---"},
    { "a-A-a-A-a-A-a-A-a-A-a-A-a-A-a-Aa", "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-aa" },
    { "--a-------a---d---a-------a---d-", "a-----b-------b-a-----b-------b-" } },
  // POP - kick and snare backbeat, steady 8th hats, clap on the snare
  //  Percussion: cowbell on the quarters (B: mid conga on the offbeat 8ths)
  { { "a------a-a------a------a-a---a--", "a------a-a------a------a-a------"},
    { "----b-------b-------b-------b---", "----b-------b-------b-------b--b"},
    { "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-b-", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaba"},
    { "g-------g-------g-------g-------", "--b---b---b---b---b---b---b---b-" } },
  // RNB - laid-back swing, 16th hats with ghosts, clap on 2 and 4
  //  Percussion: hi conga with the low conga answering (B: cowbell on the clap)
  { { "a------a--a-----a-a-------a-----", "a------a--a-----a---------a---a-"},
    { "----b--C----b-C-----b------Cb---", "----b--c----b-c-----b------cb---" },
    { "a-aAa-aAa-aAa-aAa-aAa-aAa-aaa-aA", "a-aaa-aaa-aaa-aaa-aaa-aaa-aaa-aa" },
    { "--a---d---a---d---a---d---a---d-", "----g-------g-------g-------g---" } },
  // JERSEY - five-kick pattern, claps on 2 and 4, fast kick runs
  //  Percussion: cowbell with the clap (B: hi conga on the offbeat 8ths)
  { { "a---a---a-a---a-a---a---a-a---a-", "a---a---a-a---a-a---a---a-a-a--a"},
    { "----b-------b-------b-------b---", "----b------bb-------b------bb---"},
    { "--a---a---a---a---a---a---a---a-", "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-"},
    { "a---g-------g---a---g-------g---", "--a---a---a---a---a---a---a---a-" } },
  // AMAPIANO - soft four-on-the-floor, busy shaker, skipping rim
  //  Percussion: hi conga 8ths with the low conga on the beats (B: mid conga on the a of each beat)
  { { "a---a---a---a---a---a---a---a---", "a---a-a-a---a---a---a-a-a---a---"},
    { "c--cb-c---c-b---c--cb-c---c-b---", "c--cb-c---c-b-b-c--cb-c---c-b-b-"},
    { "c-bc--b---b-c-b-c-bc--b---b-c-b-", "cccccccccccccccccccccccccccccccc"},
    { "--a-d-a---a-d-a---a-d-a---a-d-a-", "---b---b---b---b---b---b---b---b" } },
  // DUBSTEP - half-time snare on 3, sparse kick, room for the bass
  //  Percussion: cowbell with the drop kick, hi tom on the & of 3 (B: cowbell on the backbeat, mid tom)
  { { "a---------a-----a-----a---------", "a---------a-----a-------a-------"},
    { "--------a---------------a-------", "--------a--------------aa-------"},
    { "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-", "aaaaaaaaaaaaaaabaaaaaaaaaaaaaaab"},
    { "g-----------e---g-----------e---", "--------g-----f---------g-----f-" } },
  // REGGAETON - dembow: kick on every beat, snare on the 3-3-2 off-beats
  //  Percussion: cowbell with the dembow (B: hi conga on the dembow, low conga answering)
  { { "a---a---a---a---a---a---a---a---", "a---a---a---a-a-a---a---a---a-a-"},
    { "---a--a----a--a----a--a----a--a-", "---a--a----a--a----a--a----a----"},
    { "a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-a-", "a-a-a-a-a-a-a-aba-a-a-a-a-a-a-ab"},
    { "---g-------g-------g-------g----", "--d---a---d---a---d---a---d---a-" } },

  // BOSSA - bossa nova after the Lumbeat drum-machine reference (Latin page,
  //   "Bossa nova on the rim"): the cross-stick clave rides the snare lane as
  //   claves, the surdo kick pairs each hit with a soft one just ahead of it, the
  //   hats stay on the quarters (line B is the same bar with the soft 16ths
  //   underneath, rolled by FILL).  The congas keep the bossa feel: the hi conga
  //   on the & of every beat, the low conga on 2 and 4 (line B: mid conga there
  //   and an open hi conga on the last 16th into the next bar)
  { { "a--aa--aa--aa--a", "a---a---a---a---" },
    { "c--c--c---c--c--", "c--c--c-c-c--c--" },
    { "a---a---a---a---", "aAaAaAaAaAaAaAaA" },
    { "--a-d-a---a-d-a-", "--a-b-a---a-b-aa" } },
  // SAMBA - samba after the Lumbeat reference (Latin page): the rim plays the
  //   samba 16th figure, the shaker sits on the fourth 16th of every beat, and the
  //   kick is the surdo on both halves of the bar.  Line B is the full shaker.
  //   The congas walk under it: hi conga on the 8ths, low conga on the last 16th
  //   of each beat (line B: mid conga answering, hi conga on the beats)
  { { "a--aa--aa--aa--a", "a---a--aa---a--a" },
    { "c-cc--c--cc--c-c", "c-cc--c-ccc--c-c" },
    { "---c---c---c---c", "cccccccccccccccc" },
    { "a-ada-ada-ada-ad", "a-bda-bda-bda-bd" } },
  // SON - son clave 3-2 with a conga tumbao (Lumbeat Latin page).  The page's
  //   clave grids count eighths, so every stroke sits on a 16th of this 32-step
  //   line: clave 0/6/12/20/24, high conga on the tumbao, low conga on the open
  //   tones, a soft bombo on the ONE of each bar
  { { "a-------a-------a-------a-------", "a-------a-------a---------------" },
    { "c-----c-----c-------c---c-------", "c-----c-----c-------c---c-----c-" },
    { "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-", "c-c-c-c-c-c-c-cbc-c-c-c-c-c-c-cb" },
    { "a-a-a---a-a-d-d-a-a---a-a-a-d-d-", "b-a-a-b-a-a-b---a-a---a-a-a---b-" } },
  // RUMBA - rumba clave 3-2: the same five strokes as SON with the third one
  //   late (0/6/14/20/24), so the figure tips off balance.  Shaker 8ths, high
  //   conga answering, low conga on the open tones (Lumbeat Latin page)
  { { "a---------------a---------------", "a-------a-------a---------------" },
    { "c-----c-------c-----c---c-------", "c-----c-------c-----c---c---c---" },
    { "c---c---c---c---c---c---c---c---", "c---c---c---c--bc---c---c---c--b" },
    { "--a-a-----a-d-----a-a-----a-d---", "--a-a-----a-d-d---a-a-----a-d-d-" } },
  // CHACHA - chachacha after the Lumbeat reference (Latin page): cowbell
  //   quarters on the perc lane, guiro 8ths on the hat lane, claves on the dance
  //   pulse (2 and 4), low conga on the 4& (line B), kick on the ONE and the last
  //   16th
  { { "a-------------a-", "a-------a-----a-" },
    { "----c-------c---", "----c-------c--c" },
    { "c-c-c-c-c-c-c-c-", "c---c-c-c---c-c-" },
    { "g---g---g---g---", "g---g---g---g-d-" } },
  // HARDROCK - half-time heavy rock after the Lumbeat reference (Rock and pop page):
  //   the backbeat only arrives on beat 3, the kick answers on the & of 2 and the
  //   & of 3, hats on the 8ths with an open hat on the last one (line B)
  //   Percussion: cowbell on the quarters with the tom pickup on the last
  //   beat (line B: cowbell on 2 and 4, hi/mid/hi tom walking down the end)
  { { "a------a--a-----", "a------a--a---a-" },
    { "--------a-------", "--------a---a---" },
    { "a-a-a-a-a-a-a-a-", "a-a-a-a-a-a-a-b-" },
    { "g---g---g---g-ef", "----g-------gefe" } },
  // POPROCK - driving pop rock after the Lumbeat reference (Rock and pop page): the
  //   kick doubles up on every beat and its & (1 and 3 here), even 8th hats, plain
  //   2 and 4 backbeat; line B opens the hat on the last 8th
  //   Percussion: cowbell on the & of 1 / 3 and on 2 / 4, line B a tom run
  //   over the last beat
  { { "a-a-----a-a-----", "a-a-----a-a---a-" },
    { "----a-------a---", "----a-------a--a" },
    { "a-a-a-a-a-a-a-a-", "a-a-a-a-a-a-a-b-" },
    { "--g-g-----g-g---", "--g-------g-eeff" } },
  // FUSION - linear jazz-funk after the Lumbeat reference (Funk and soul page): in a
  //   linear groove no two drums play at once.  The kick takes 1, the e of 1 and
  //   the & of 3, the snare the backbeat plus two ghost pickups, the hats fill the
  //   16ths nobody else uses.  Line B moves the ghosts onto the line
  //   Percussion: the cowbell marks the 8ths (B: the offbeat 8ths) - it is a
  //   separate layer, so the kit keeps its one-drum-per-step rule
  { { "a--a------a-----", "a--a------a---a-" },
    { "----a--A----a--A", "----a--a----a--a" },
    { "-aa--aa-aa-a-aa-", "a-a-a-a-a-a-a-a-" },
    { "g-g-g-g-g-g-g-g-", "--g---g---g---g-" } },
  // NEOSOUL - the Lumbeat "ghost notes around the backbeat" funk beat: the snare
  //   plays 2 and 4 hard and three soft ghosts between them, the kick sits on the
  //   ONE, the e of 1, the & of 2 and the & of 3, hats 8ths (line B rolls the
  //   16ths under them)
  //   Percussion: cowbell on the backbeat with the mid conga answering (B: hi
  //   and low conga on the same steps)
  { { "a-a----a--a-----", "a-a----a--a---a-" },
    { "----a-A--A--a-A-", "----a-a--a--a-a-" },
    { "a-a-a-a-a-a-a-a-", "aAaAaAaAaAaAaAaA" },
    { "----g-b-----g-b-", "--a---d---a---d-" } },
  // BOOGIE - the Lumbeat "open hats on the offbeat" funk beat: the closed hat
  //   plays the 8ths the open hat does not, the open hat lands on the & of 2 and
  //   the & of 4, the kick answers off the beat on the & of 1 and the & of 3
  //   Percussion: cowbell on the quarters (B: mid conga on the & of each beat)
  { { "a--a----a--a----", "a--a----a--a--a-" },
    { "----a-------a--A", "----a-------a--a" },
    { "a-a-a-b-a-a-a-b-", "a-a-a-a-a-a-a-a-" },
    { "g---g---g---g---", "--b---b---b---b-" } },
  // SALSA - salsa after the Latin convention: son clave 2-3 on the rim (the
  //   snare lane plays claves), conga tumbao on the perc lane (hi conga on the
  //   beats, mid conga answering, low conga open tone on the & of 2 and 4), the
  //   shaker 8ths on the hat lane, a soft bombo on the ONE of each bar.  Two
  //   bars: the clave turns around in bar 2 (line A), the cascara answer on B
  { { "a---------------a---------------", "a-------a-------a---------------" },
    { "----c---c-------c-----c-----c---", "----c---c---c---c-----c-----c-c-" },
    { "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-", "cccccccccccccccccccccccccccccccc" },
    { "a--b--d-a--b--d-a--b--d-a--b--d-", "a---d-b-a---d-b-a---d-b-a---d-b-" } },
  // MAMBO - mambo after Rhythm Dictionary "Mambo bell (timbale bell, 2-3)"
  //   (rhythmdictionary.com/p/mambo-bell): the bell reads x.xx.xx. | x.x.xx.x
  //   on the eighth-note grid, i.e. steps 0/4/6/10/12 | 16/20/24/26/30; the
  //   snare lane carries the 2-3 son clave as claves, the hat lane the 8th
  //   shaker, and the conga marcha (slap on 2, open tones on 4 and 4&) is the
  //   perc line B while the bombo pushes the fifth on the & of 2
  { { "a-----a---------a-----a---------", "a-------a-------a-------a-------" },
    { "----c---c-------c-----c-----c---", "----c---c-------c-----c-----c-c-" },
    { "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-", "c-c-c-c-c-c-c-cbc-c-c-c-c-c-c-cb" },
    { "g---g-g---g-g---g---g---g-g---g-", "----a-b-----d-d-----a-b-----d-d-" } },
  // MERENGUE - merengue after Rhythm Dictionary "Merengue (piano jaleo +
  //   tambora)" (rhythmdictionary.com/p/merengue-jaleo): the tambora plays the
  //   palitos on the rim through the first half of the bar (snare lane as
  //   claves), a muted slap on beat 3 (hi tom) and three open tones rolling
  //   into the next downbeat (low drum); the guira scrapes every eighth on the
  //   hat lane, the bass holds 1 and 3 and pushes the fifth on the & of 2
  { { "a-------a-------a-------a-------", "a-----a-a-----a-a-----a-a-----a-" },
    { "c-c-c-c---------c-c-c-c---------", "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-" },
    { "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-", "cccccccccccccccccccccccccccccccc" },
    { "--------e----ddd--------e----ddd", "--------e---e-dd--------e---e-dd" } },
  // CUMBIA - cumbia after Rhythm Dictionary "Cumbia"
  //   (rhythmdictionary.com/p/cumbia): the guacharaca plays "chk - chk-chk"
  //   (a hit on each beat and two short ones on the & and the a) on the hat
  //   lane, the llamador keeps 2 and 4 and the alegre answers on every off-beat
  //   (perc lane), the kick marks 1 and 3, and the snare lane reads the off-beat
  //   chord stab - the accordion / guitar comp of the style - as a clap
  { { "a-------a-------a-------a-------", "a-----a-a-----a-a-----a-a-----a-" },
    { "--b---b---b---b---b---b---b---b-", "--b-c-b---b-c-b---b-c-b---b-c-b-" },
    { "c-ccc-ccc-ccc-ccc-ccc-ccc-ccc-cc", "c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-c-" },
    { "--a-d-a---a-d-a---a-d-a---a-d-a-", "--b-d-a---b-d-a---b-d-a---b-d-a-" } },
};

static const char *const kGenreName[DRUM_GENRES] = {
  "HOUSE", "TECHNO", "BREAKS", "HIPHOP", "TRAP", "JUNGLE",
  "FUNK", "ROCK", "JAZZ", "LATIN", "AFRO", "ELECTRO",
  "DNB", "GARAGE", "PUNK", "SKA", "DISCO", "REGGAE",
  "DRILL", "BOOMBAP", "LOFI", "POP", "RNB", "JERSEY",
  "AMAPIANO", "DUBSTEP", "REGGAETON",
  "BOSSA", "SAMBA", "SON", "RUMBA", "CHACHA",
  "HARDROCK", "POPROCK", "FUSION", "NEOSOUL", "BOOGIE",
  "SALSA", "MAMBO", "MERENGUE", "CUMBIA"
};

// Four-to-the-floor styles: the kick on every beat (steps 0/4/8/12) is
// accented on EVERY hit, whatever MOT rolled.  The pulse of a four-on-the-
// floor beat is the style's identity, so it must not depend on a dice roll;
// MOT keeps shaping the other voices and any off-beat kick a B line adds.
// Only the beats the kick line actually plays are touched, so a lane set to
// OFF stays silent instead of being ghosted in.
static const bool kFourFloor[DRUM_GENRES] = {
  true,   // HOUSE
  true,   // TECHNO
  false,  // BREAKS
  false,  // HIPHOP
  false,  // TRAP
  false,  // JUNGLE
  false,  // FUNK
  false,  // ROCK
  false,  // JAZZ
  false,  // LATIN
  false,  // AFRO
  false,  // ELECTRO
  false,  // DNB
  false,  // GARAGE
  false,  // PUNK
  false,  // SKA
  true,   // DISCO
  true,   // REGGAE (steppers: the kick is on every beat)
  false,  // DRILL
  false,  // BOOMBAP
  false,  // LOFI
  false,  // POP
  false,  // RNB
  false,  // JERSEY
  true,   // AMAPIANO (soft four-on-the-floor)
  false,  // DUBSTEP
  true,   // REGGAETON (dembow: the kick is on every beat)
  false,  // BOSSA
  false,  // SAMBA
  false,  // SON
  false,  // RUMBA
  false,  // CHACHA
  false,  // HARDROCK
  false,  // POPROCK
  false,  // FUSION
  false,  // NEOSOUL
  false,  // BOOGIE
  false,  // SALSA
  false,  // MAMBO
  false,  // MERENGUE
  false   // CUMBIA
};
