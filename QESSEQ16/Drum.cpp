#include "Drum.h"
#include "Keyboard.h"     // stepSnapshotTake / stepDrumWrite, CHORD_MAX
#include "SeqClock.h"     // seqEditChannel, seqTrackOf, seqPatLenOf
#include "Gen.h"          // genSeedOnce
#include "Encoders.h"     // encDrain - accelerated FILL / MOT dials

// parts written per step (the engine stores up to CHORD_MAX = 8 notes per
// step; stepDrumWrite clamps to its own limit, this keeps the page's buffer
// the same size)
#define DRUM_MAX_PARTS 8

// --- authoring tables -------------------------------------------------------
// THE KIT MAP (what this page's lanes play - the DRUM track's 16 parts are
// notes 36 (C1) .. 51 (D#2), device naming: MIDI 24 = C0):
//   36 C1  bass drum        44 G#1 low tom
//   37 C#1 hand clap        45 A1  mid tom
//   38 D1  closed hat       46 A#1 hi tom
//   39 D#1 open hat         47 B1  (unused)
//   40 E1  snare            48 C2  cow bell
//   41 F1  low conga        49 C#2 claves
//   42 F#1 mid conga        50 D2  maracas
//   43 G1  hi conga         51 D#2 cymbal
//
// Voice map per lane, indexed by the step char's letter (a=0 ... h=7).
// Only the letters a lane's lines actually use are hit; the slots exist so
// a line can reach a doubling voice (clap under a snare, claves as a click,
// open hat in place of a crash, a cowbell in the perc lane, ...).
// [0] = CUSTOM (this kit, the default), [1] = General MIDI percussion.
static const uint8_t kLaneVoice[2][DRUM_LANES][DRUM_VOICES] = {
  { // --- CUSTOM ---------------------------------------------------------
    { 36, 36, 36, 36, 36, 36, 36, 36 }, // KICK : a..h = 36 bass drum
    { 40, 37, 49, 40, 40, 40, 40, 40 }, // SNARE: a = 40 snare   b = 37 hand clap
                                        //        c = 49 claves  d = 40 snare (ghost)
                                        //        e..h = 40 snare
    { 38, 39, 50, 51, 38, 38, 38, 38 }, // HAT  : a = 38 closed  b = 39 open
                                        //        c = 50 maracas d = 51 cymbal
                                        //        e..h = 38 closed
    { 43, 42, 39, 41, 46, 45, 48, 38 }, // PERC : a = 43 hi conga  b = 42 mid conga
                                        //        c = 39 open hat  d = 41 low conga
                                        //        e = 46 hi tom    f = 45 mid tom
                                        //        g = 48 cow bell  h = 38 closed hat
                                        // 'h' is the short dry hat - the hi-hat
                                        // FOOT chick (JAZZ, beats 2 and 4).  It had
                                        // to be added: the perc lane mapped no
                                        // closed hat before, so the foot was read on
                                        // the open hat ('c') and rang over the bar.
                                        // The bar-start accent stays the OPEN hat:
                                        // the D#2 cymbal reads as a crash and rings
  },
  { // --- General MIDI percussion -----------------------------------------
    { 36, 36, 36, 36, 36, 36, 36, 36 }, // KICK : a..h = 36 bass drum
    { 38, 39, 37, 40, 38, 38, 38, 38 }, // SNARE: a = 38 snare  b = 39 hand clap
                                        //        c = 37 side stick d = 40 e.snare
                                        //        e..h = 38 snare
    { 42, 46, 44, 51, 42, 42, 42, 42 }, // HAT  : a = 42 closed b = 46 open
                                        //        c = 44 pedal  d = 51 ride
                                        //        e..h = 42 closed
    { 45, 47, 46, 48, 50, 49, 51, 42 }, // PERC : a = 45 low tom  b = 47 low-mid tom
                                        //        c = 46 open hat d = 48 hi-mid tom
                                        //        e = 50 high tom f = 49 crash
                                        //        g = 51 ride      h = 42 closed hat
  }
};

// bar-end VAR fill voices per map: snare + the tom run (high -> low)
static const uint8_t kFillSnare[2] = { 40, 38 };
static const uint8_t kFillTomHi[2] = { 46, 50 };
static const uint8_t kFillTomLo[2] = { 44, 45 };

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

// --- per-track parameters ---------------------------------------------------
static uint8_t dGenre[16]  = { 0 };                    // HOUSE
static uint8_t dVar[16]    = { 0 };                    // straight
static uint8_t dLine[16][DRUM_LANES] = {
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
  { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }
};
static uint8_t dFill[16][DRUM_LANES] = {               // ghost density
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 },
  { 60, 60, 60, 60 }
};
static uint8_t dMot[16][DRUM_LANES] = {                // accent chance
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }, { 20, 20, 20, 20 }, { 20, 20, 20, 20 },
  { 20, 20, 20, 20 }
};
static uint8_t dMap[16]   = { 0 };                     // DRUM_MAP_CUSTOM
static uint8_t dFillM[16] = { 60, 60, 60, 60, 60, 60, 60, 60,
                              60, 60, 60, 60, 60, 60, 60, 60 };
static uint8_t dMotM[16]  = { 20, 20, 20, 20, 20, 20, 20, 20,
                              20, 20, 20, 20, 20, 20, 20, 20 };

// encoder residuals (4 counts = 1 detent)
static int16_t rGenre, rVar, rFill, rMot;
static int16_t rLine[DRUM_LANES], rLF[DRUM_LANES], rLM[DRUM_LANES];
static unsigned long lastBake = 0;
#define DRUM_BAKE_GAP 600                    // ms: one undo per knob burst

static uint8_t drumIdx() {
  uint8_t ch = seqEditChannel() - 1;
  return ch < 16 ? ch : 0;
}

// list knobs (genre / variation / line): one value per detent, residual
// kept.  encStep carries the panel's wider detent, so a nudge on the
// detentless knobs no longer sweeps the whole list
static int16_t det(int16_t *res, int16_t counts) {
  return encStep(counts, res);
}

void drumGenreAdjust(int16_t counts) {
  int16_t s = det(&rGenre, counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dGenre[ch] + s;
  if (v < 0) v = 0;
  if (v >= DRUM_GENRES) v = DRUM_GENRES - 1;
  dGenre[ch] = (uint8_t)v;
}

void drumVarAdjust(int16_t counts) {
  int16_t s = det(&rVar, counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dVar[ch] + s;
  if (v < 0) v = 0;
  if (v > DRUM_VAR_8) v = DRUM_VAR_8;
  dVar[ch] = (uint8_t)v;
}

// the master knobs drive all four lanes (so the per-lane F sets start from
// the same place) and keep their own value for the display
void drumFillAdjust(int16_t counts) {
  int16_t s = encDrain(counts, &rFill);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dFillM[ch] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dFillM[ch] = (uint8_t)v;
  for (uint8_t l = 0; l < DRUM_LANES; l++) dFill[ch][l] = (uint8_t)v;
}

void drumLaneFillAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = encDrain(counts, &rLF[lane]);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dFill[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dFill[ch][lane] = (uint8_t)v;
}

void drumMotAdjust(int16_t counts) {
  int16_t s = encDrain(counts, &rMot);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dMotM[ch] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dMotM[ch] = (uint8_t)v;
  for (uint8_t l = 0; l < DRUM_LANES; l++) dMot[ch][l] = (uint8_t)v;
}

void drumLaneMotAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = encDrain(counts, &rLM[lane]);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dMot[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > 100) v = 100;
  dMot[ch][lane] = (uint8_t)v;
}

void drumLineAdjust(uint8_t lane, int16_t counts) {
  if (lane >= DRUM_LANES) return;
  int16_t s = det(&rLine[lane], counts);
  if (!s) return;
  uint8_t ch = drumIdx();
  int v = (int)dLine[ch][lane] + s;
  if (v < 0) v = 0;
  if (v > DRUM_LINE_OFF) v = DRUM_LINE_OFF;
  dLine[ch][lane] = (uint8_t)v;
}

uint8_t drumGenre()        { return dGenre[drumIdx()]; }
uint8_t drumVar()          { return dVar[drumIdx()]; }
uint8_t drumFill()         { return dFillM[drumIdx()]; }
uint8_t drumLaneFill(uint8_t l) { return l < DRUM_LANES ? dFill[drumIdx()][l] : 0; }
uint8_t drumMot()          { return dMotM[drumIdx()]; }
uint8_t drumLaneMot(uint8_t l) { return l < DRUM_LANES ? dMot[drumIdx()][l] : 0; }
uint8_t drumLine(uint8_t l)    { return l < DRUM_LANES ? dLine[drumIdx()][l] : 0; }

// two-state, NO wrap: CW = GM, CCW = CUSTOM; true when the flag moved
bool drumMapSetDir(int16_t dir) {
  uint8_t ch = drumIdx();
  uint8_t want = (dir > 0) ? DRUM_MAP_GM : DRUM_MAP_CUSTOM;
  if (dMap[ch] == want) return false;
  dMap[ch] = want;
  return true;
}
uint8_t drumMap() { return dMap[drumIdx()]; }
const char* drumMapName(uint8_t v) {
  return (v == DRUM_MAP_GM) ? "GM" : "CUSTOM";
}

const char* drumGenreName(uint8_t v) {
  return v < DRUM_GENRES ? kGenreName[v] : kGenreName[0];
}

const char* drumVarName(uint8_t v) {
  static const char *const n[3] = { "off", "fill4", "fill8" };
  return v <= DRUM_VAR_8 ? n[v] : n[0];
}

const char* drumLineName(uint8_t v) {
  static const char *const n[3] = { "A", "B", "OFF" };
  return v <= DRUM_LINE_OFF ? n[v] : n[0];
}

// --- persistence ------------------------------------------------------------
void drumGenreSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dGenre[ch] = (v < DRUM_GENRES) ? v : 0;
}
void drumVarSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dVar[ch] = (v <= DRUM_VAR_8) ? v : 0;
}
void drumFillSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dFillM[ch] = (v <= 100) ? v : 60;
}
void drumLaneFillSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dFill[ch][lane] = (v <= 100) ? v : 60;
}
void drumMotSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dMotM[ch] = (v <= 100) ? v : 20;
}
void drumLaneMotSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dMot[ch][lane] = (v <= 100) ? v : 20;
}
void drumLineSet(uint8_t ch, uint8_t lane, uint8_t v) {
  if (ch < 16 && lane < DRUM_LANES) dLine[ch][lane] = (v <= DRUM_LINE_OFF) ? v : 0;
}
void drumMapSet(uint8_t ch, uint8_t v) {
  if (ch < 16) dMap[ch] = (v <= DRUM_MAP_GM) ? v : DRUM_MAP_CUSTOM;
}
uint8_t drumMapOf(uint8_t ch) { return ch < 16 ? dMap[ch] : 0; }
uint8_t drumGenreOf(uint8_t ch)      { return ch < 16 ? dGenre[ch] : 0; }
uint8_t drumVarOf(uint8_t ch)        { return ch < 16 ? dVar[ch] : 0; }
uint8_t drumFillOf(uint8_t ch)       { return ch < 16 ? dFillM[ch] : 0; }
uint8_t drumLaneFillOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dFill[ch][l] : 0;
}
uint8_t drumMotOf(uint8_t ch)        { return ch < 16 ? dMotM[ch] : 0; }
uint8_t drumLaneMotOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dMot[ch][l] : 0;
}
uint8_t drumLineOf(uint8_t ch, uint8_t l) {
  return (ch < 16 && l < DRUM_LANES) ? dLine[ch][l] : 0;
}

// --- bake -------------------------------------------------------------------
static bool drumAdd(uint8_t *notes, uint8_t *n, uint8_t voice) {
  for (uint8_t i = 0; i < *n; i++)
    if (notes[i] == voice) return false;        // already in this step
  if (*n >= DRUM_MAX_PARTS) return false;
  notes[(*n)++] = voice;
  return true;
}

int drumProduce() {
  uint8_t ch = (uint8_t)(seqEditChannel() - 1);
  if (ch >= 16 || seqTrackOf(ch) != SEQ_TRACK_DRUM) return -1;
  uint16_t n = seqPatLenOf(ch);
  if (n == 0) return -1;
  if (n > 64) n = 64;

  // one undo per knob burst (a continuous turn restores the whole gesture)
  if ((unsigned long)(millis() - lastBake) > DRUM_BAKE_GAP) stepSnapshotTake();
  lastBake = millis();
  genSeedOnce();

  // The bake leaves the pattern length alone: a DRUM track boots at 16 steps
  // and the preset loops its first bar.  The whole four-bar phrase is still
  // rolled and stamped below - the steps past the length are not played, so
  // raising LEN (SEQMODE3 ENC2, or D# twice) uncovers bars 2-4 of a dynamic
  // style with no second bake, and a one-bar style repeats there.

  uint8_t genre = dGenre[ch] < DRUM_GENRES ? dGenre[ch] : 0;
  uint8_t var   = dVar[ch] <= DRUM_VAR_8 ? dVar[ch] : 0;
  uint8_t map   = (dMap[ch] <= DRUM_MAP_GM) ? dMap[ch] : 0;
  uint8_t fill[DRUM_LANES], mot[DRUM_LANES], line[DRUM_LANES], len[DRUM_LANES];
  for (uint8_t l = 0; l < DRUM_LANES; l++) {
    fill[l] = dFill[ch][l];
    mot[l]  = dMot[ch][l];
    line[l] = dLine[ch][l] <= DRUM_LINE_OFF ? dLine[ch][l] : 0;
    // length guard: a short authored line must not be read past its NUL.
    // An OFF lane has no line at all - DRUM_LINE_OFF is one past the A/B
    // pair - so it must never be dereferenced: on the LAST genre that slot
    // reads past kGenre into whatever the linker put next (kTriad, whose
    // bytes make a bogus pointer) and the strlen() faults, rebooting the
    // device.  It is also why lanes 0..2 got a neighbour's line length
    // instead of their own.
    len[l]  = (line[l] < DRUM_LINE_OFF)
                ? (uint8_t)strlen(kGenre[genre][l][line[l]]) : 0;
  }

  // bar-end fill zone: the last beat or the last half bar OF THE TRACK -
  // a 64-step phrase fills its fourth bar, a 16-step one its only bar
  uint8_t vStart = (var == DRUM_VAR_8) ? (uint8_t)(n > 8 ? n - 8 : 0)
                 : (var == DRUM_VAR_4) ? (uint8_t)(n > 4 ? n - 4 : 0)
                 : (uint8_t)DRUM_PHRASE;

  // roll the whole phrase ONCE, then stamp it over the track's length - a
  // longer pattern plays the authored four bars instead of re-rolling (and
  // the FILL/MOT rolls stay identical across repeats)
  uint8_t cellNotes[DRUM_PHRASE][DRUM_MAX_PARTS];
  uint8_t cellCnt[DRUM_PHRASE];
  uint16_t cellAcc[DRUM_PHRASE];

  for (uint8_t cell = 0; cell < DRUM_PHRASE; cell++) {
    uint8_t *notes = cellNotes[cell];
    uint8_t cnt = 0;
    uint16_t acc = 0;

    for (uint8_t l = 0; l < DRUM_LANES; l++) {
      if (line[l] >= DRUM_LINE_OFF) continue;              // lane off
      if (len[l] == 0) continue;
      // a one-bar line repeats inside the four-bar phrase
      char c = kGenre[genre][l][line[l]][cell % len[l]];
      if (c == '-' || c == 0) continue;
      bool upper = (c >= 'A' && c <= 'A' + DRUM_VOICES - 1);
      // In BREAKS and FUNK, uppercase snare symbols are deliberate accents,
      // not optional FILL-probability ghost hits. Keep the legacy optional-hit
      // meaning of uppercase symbols for every other genre/lane.
      bool snareAccent = upper && l == DRUM_SNARE &&
                         (genre == 2 || genre == 6);
      bool opt = upper && !snareAccent;
      uint8_t vx = upper ? (uint8_t)(c - 'A') : (uint8_t)(c - 'a');
      if (vx >= DRUM_VOICES) continue;
      if (opt && (uint8_t)random(100) >= fill[l]) continue; // optional hit
      uint8_t voice = kLaneVoice[map][l][vx];
      drumAdd(notes, &cnt, voice);
      if (snareAccent || (uint8_t)random(100) < mot[l])
        acc |= (uint16_t)1 << (voice - 36);                 // accent this hit
    }

    // four-to-the-floor: stamp the accent on the beat kick the line played
    // (MOT already had its say above - this is on top of it)
    if (kFourFloor[genre] && (cell & 3) == 0) {
      uint8_t kv = kLaneVoice[map][DRUM_KICK][0];
      for (uint8_t i = 0; i < cnt; i++)
        if (notes[i] == kv) {
          acc |= (uint16_t)1 << (kv - 36);
          break;
        }
    }

    // bar-end fill: a rolled snare/tom run through the zone, but only for
    // the lanes that are actually on (an OFF lane stays silent) and only
    // inside the track's own length - the fill ends the track, not every
    // stored bar of the phrase past it
    if (cell < n && cell >= vStart) {
      if (line[DRUM_SNARE] < DRUM_LINE_OFF &&
          (uint8_t)random(100) < fill[DRUM_SNARE]) {
        uint8_t sn = kFillSnare[map];
        drumAdd(notes, &cnt, sn);
        if ((uint8_t)random(100) < mot[DRUM_SNARE])
          acc |= (uint16_t)1 << (sn - 36);
      }
      if (cell + 2 >= n && cell < n && line[DRUM_PERC] < DRUM_LINE_OFF &&
          (uint8_t)random(100) < fill[DRUM_PERC]) {
        // high tom into low tom (A#1 -> G#1 on the custom kit)
        uint8_t tv = (cell == n - 2) ? kFillTomHi[map] : kFillTomLo[map];
        drumAdd(notes, &cnt, tv);
      }
    }

    cellCnt[cell] = cnt;
    cellAcc[cell] = acc;
  }

  // stamp the whole authored phrase: the track plays `n` steps, the rest
  // waits in its step table for a longer LEN
  for (uint8_t cell = 0; cell < DRUM_PHRASE; cell++)
    stepDrumWrite(cell, cellNotes[cell], cellCnt[cell], cellAcc[cell]);
  return (int)n;
}
