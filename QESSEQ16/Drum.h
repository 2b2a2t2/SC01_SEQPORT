#pragma once

#include <Arduino.h>

// --- DRUM pattern page (SEQMODE M2 on a DRUM track) -------------------------
// Pre-authored drum patterns, INDEPENDENT of the KEYMODE4 progression genre
// (the drum style is its own list).  Every genre ships four LANES - KICK /
// SNARE / HAT / PERC - and each lane carries two authored lines: one bar
// (16 steps) for the straight styles, a four-bar phrase (DRUM_PHRASE = 64)
// for the dynamic ones.  A line is a string of step characters:
//   '-'      rest
//   'a'..'h' core hit, that lane's voice map entry 0..7
//   'A'..'H' optional hit, rolled by that lane's FILL %
// A lane knob picks line A, line B, VARY or OFF, so the four lanes recombine
// into one pattern.  VARY plays a seeded chop of the lane's own line A (line
// B is a separate authored alternate and plays no part): Vary 0 is line A
// unchanged, and integer moves repeat, skip, swap, push, pull, roll or drop
// hits, never a new voice, and never empty a bar.  The lowercase core hits of
// line A on the KICK and SNARE lanes are anchors and hold their step and
// letter always; on the snare lane VARY can add hits, but only on a step
// with 2 clear steps around it (the line loops), so no close snare double
// and every added snare survives the Snare 2 filter at 100 %.  The first half of each bar (steps 0..7) is locked while the
// lane's Vary 1st-half switch is off (M2 F1 page, ENC5..8), so all seven
// moves act on steps 8..15 of every bar; switched on, moves may change steps
// 0..7 too (except the kick / snare anchors).
// 1..3 = moves per bar, set per lane on the F2 VARY page (ENC1..4), together
// with the per-lane Vary probability (ENC5..8): the chance that the lane rolls
// a new chop at each loop pass.  FILL % is the ghost-layer density, MOT %
// the per-hit accent
// chance (it rides the existing per-voice drum accent mask, so the accent
// velocity shapes the dynamics), VAR adds a rolled bar-end fill (none /
// last beat / last half bar).  Core kick and snare hits (lowercase hits of
// the KICK / SNARE lane; on VARY only where line A has a hit) always carry
// the accent; the same lowercase core kicks / snares are the VARY anchors and
// never move or disappear.  VARY-added hits stay unaccented unless MOT rolls
// them.
// Manual step, accent, probability and ratchet edits sit in an overlay that
// each bake merges on top of the style result, so VARY and style changes
// keep them.  The Snare 2 knob (F3 FILL% page, row 2 ENC5,
// 0..100 %, default 100) is the chance to drop the second snare hit of a
// close pair (1 or 2 steps apart) when the pattern is baked.
//
// The page lives behind M2 on a DRUM track (indigo pad) and every knob turn
// rebuilds the pattern LIVE; M3 = re-roll, M3 hold = undo (the shared
// one-level step snapshot).  Everything is per drum track (16 slots) and
// persists in the SEQ EEPROM block.

#define DRUM_GENRES 41
#define DRUM_VOICES 8      // letters a..h per lane (h = the short closed hat on
                           // PERC, the hi-hat foot; see Drum.cpp)
#define DRUM_PHRASE 64     // the longest authored phrase (4 bars); a 16-step
                           // line repeats inside it
#define DRUM_SNARE2_DEFAULT 100 // Snare 2 knob default (%)

enum DrumLane : uint8_t {
  DRUM_KICK = 0, DRUM_SNARE, DRUM_HAT, DRUM_PERC, DRUM_LANES
};
enum DrumVar : uint8_t {
  DRUM_VAR_OFF = 0,   // straight pattern
  DRUM_VAR_4,         // rolled fill over the last beat
  DRUM_VAR_8          // rolled fill over the last half bar
};
// Stored in the SEQ EEPROM block as A=0, B=1, OFF=2, VARY=3: VARY took the
// unused code 3, so a save made before VARY existed still reads 2 as OFF
// (Keyboard.cpp maps both ways).
enum DrumLine : uint8_t {
  DRUM_LINE_A = 0, DRUM_LINE_B, DRUM_LINE_VARY, DRUM_LINE_OFF
};
// Kit MAPPING of the DRUM track (SEQMODE3 ENC7, the TYPE slot).  CUSTOM is
// the kit this controller drives (C1 bass drum, C#1 hand clap, D1/D#1 hats,
// E1 snare, F1/F#1/G1 congas, G#1/A1/A#1 toms, C2 cow bell, C#2 claves,
// D2 maracas, D#2 cymbal) and the default; GM is the General MIDI percussion
// map (36 kick, 37 rim, 38 snare, 39 clap, 40 e.snare, 41/43 floor toms,
// 42/44/46 hats, 45/47/48/50 toms, 49 crash, 51 ride).  Per track, RAM +
// the SEQ EEPROM block
enum DrumMap : uint8_t { DRUM_MAP_CUSTOM = 0, DRUM_MAP_GM };
// two-state, NO wrap (like KLOCK/ENCOD): CW = GM, CCW = CUSTOM, saturating;
// returns true when the flag actually changed
bool        drumMapSetDir(int16_t dir);
uint8_t     drumMap();                  // edit track
const char* drumMapName(uint8_t v);     // "CUSTOM" / "GM"
void        drumMapSet(uint8_t ch, uint8_t v);   // EEPROM load (bad -> CUSTOM)
uint8_t     drumMapOf(uint8_t ch);

// M2 page knobs (4 counts = 1 unit, clamped, no wrap; residuals kept)
void    drumGenreAdjust(int16_t counts);      // genre list
void    drumVarAdjust(int16_t counts);        // bar-end fill depth
void    drumFillAdjust(int16_t counts);       // master FILL % (fans out)
void    drumLaneFillAdjust(uint8_t lane, int16_t counts);
void    drumMotAdjust(int16_t counts);        // master MOT % (fans out)
void    drumLaneMotAdjust(uint8_t lane, int16_t counts);
void    drumLineAdjust(uint8_t lane, int16_t counts);   // A / B / VARY / OFF
void    drumLineVaryAdjust(uint8_t lane, int16_t counts); // VARY moves per bar (0..3)
void    drumLineVaryProbAdjust(uint8_t lane, int16_t counts); // VARY chance per loop (0..100 %)
void    drumLineVaryHalfAdjust(uint8_t lane, int16_t counts); // VARY 1st-half switch (0/1)
void    drumSnare2Adjust(int16_t counts);      // Snare 2: drop chance for a close 2nd snare (0..100 %)

uint8_t drumGenre();                          // edit track
uint8_t drumVar();
uint8_t drumFill();                           // master value (page)
uint8_t drumLaneFill(uint8_t lane);
uint8_t drumMot();
uint8_t drumLaneMot(uint8_t lane);
uint8_t drumLine(uint8_t lane);
uint8_t drumLineVary(uint8_t lane);
uint8_t drumLineVaryProb(uint8_t lane);   // percent 0..100
uint8_t drumLineVaryHalf(uint8_t lane);   // 0 = steps 0..7 locked, 1 = open
uint8_t drumSnare2();                     // percent 0..100

const char* drumGenreName(uint8_t v);         // "HOUSE" ... "REGGAE"
const char* drumVarName(uint8_t v);           // "off" "fill4" "fill8"
const char* drumLineName(uint8_t v);          // "A" "B" "VARY" "OFF"

// persistence (the SEQ EEPROM block; blank 0xFF falls back to the default)
void    drumGenreSet(uint8_t ch, uint8_t v);
void    drumVarSet(uint8_t ch, uint8_t v);
void    drumFillSet(uint8_t ch, uint8_t v);
void    drumLaneFillSet(uint8_t ch, uint8_t lane, uint8_t v);
void    drumMotSet(uint8_t ch, uint8_t v);
void    drumLaneMotSet(uint8_t ch, uint8_t lane, uint8_t v);
void    drumLineSet(uint8_t ch, uint8_t lane, uint8_t v);
void    drumLineVarySet(uint8_t ch, uint8_t lane, uint8_t v);
void    drumLineVaryProbIdxSet(uint8_t ch, uint8_t lane, uint8_t idx); // 0..7 = 0..100 %
void    drumLineVaryHalfSet(uint8_t ch, uint8_t lane, uint8_t v);      // 0/1
void    drumSnare2Set(uint8_t ch, uint8_t v);      // 0..100 %
// Manual edit overlay (RAM only): Keyboard.cpp calls these when the user
// toggles a drum step/voice or its accent (the step table itself keeps
// probability gates and ratchets through the bake).  drumBake merges the
// overlay on top of the style result, so VARY re-chops and style / lane
// changes keep the user's own edits.
void    drumManualNote(uint8_t ch, uint8_t step, uint8_t note, bool on);
void    drumManualAccent(uint8_t ch, uint8_t step, uint8_t note, bool on);
uint8_t drumGenreOf(uint8_t ch);
uint8_t drumVarOf(uint8_t ch);
uint8_t drumFillOf(uint8_t ch);
uint8_t drumLaneFillOf(uint8_t ch, uint8_t lane);
uint8_t drumMotOf(uint8_t ch);
uint8_t drumLaneMotOf(uint8_t ch, uint8_t lane);
uint8_t drumLineOf(uint8_t ch, uint8_t lane);
uint8_t drumLineVaryOf(uint8_t ch, uint8_t lane);
uint8_t drumLineVaryProbIdxOf(uint8_t ch, uint8_t lane);
uint8_t drumLineVaryHalfOf(uint8_t ch, uint8_t lane);
uint8_t drumSnare2Of(uint8_t ch);

// Loop poll (called once per loop pass from QESSEQ16.ino, beside driftPoll):
// when a DRUM track is on the last step of its pass, every VARY lane rolls its
// Vary probability; a hit moves to the next chop, so the next pass plays a new
// chop (the locked first half stays).  No undo snapshot - the page's
// drumProduce() still takes the snapshot.
void    drumVaryPoll();

// Bake the preset of the edit track WITHOUT touching its pattern length: a
// DRUM track boots at 16 steps, so a style loops its first bar.  The whole
// four-bar phrase is stamped into the step table anyway, the steps past the
// length unplayed, so raising LEN (SEQMODE3 ENC2, or D# twice) uncovers bars
// 2-4 of a dynamic style with no second bake (a one-bar line repeats there);
// the bar-end VAR fill stays inside the track's own length.  The undo
// snapshot is taken once per knob burst, so a continuous turn is a single
// undo.  Returns the steps the track plays, -1 = refused (the edit track is
// not DRUM / the pattern is empty)
int  drumProduce();
