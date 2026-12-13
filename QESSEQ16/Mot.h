#pragma once

#include <Arduino.h>

// --- CC MOTION LANES -------------------------------------------------------
// One sequence per MIDI channel, so a "track" is a channel here: every
// channel carries MOT_LANES rows of 64 values (one value per step) that the
// playback sends as CC, through the knob each lane is DESTINED to.
//
// A lane keeps the CC NUMBER it was bound to as well as the knob: DEST says
// which knob records it, the stored CC says what it sends.  The CC is taken
// when the lane is assigned (DEST turn) or when a take records it, so changing
// the F bank / M3 page moves the KNOB to another CC without dragging the lanes
// that were recorded for the old one along with it.
//
// A lane is independent of the note pattern: it keeps a phase of its own that
// advances one entry per step of its channel and wraps at its own LEN (1..64),
// so a 4-step lane repeats inside a 16-step pattern and a 64-step lane runs
// four bars over it.
//
// Storage is RAM only, like every pattern field (no EEPROM change: the block
// sizes are the de-facto version markers of the stored config).
//
//   ENCMODE3 (hold ENC)  = the lane parameter page: LANE / LEN / SMOOTH /
//                          SPEED / DEST / OVDUB, ENC7 = ERASE (CW empties the
//                          selected lane, CCW restores that lane's erase - each
//                          lane keeps its own snapshot)
//   SEQMODE1/2           = REC taps the motion arm (its note pass with it)
//   SEQMODE3 (hold SEQ)  = the cells draw the lanes; REC keeps its erase-all
#define MOT_NONE    0xFF        // an empty lane entry (hold the previous value)
#define MOT_LANES      4        // 2 = one constant, everything follows
#define MOT_STEPS     64        // STEP_MAX
#define MOT_LEN_DEF   16        // a fresh lane loops over one bar
#define MOT_SPEED_DEF  6        // rung 6 = one update per step
#define MOT_SPEED_RUNGS 7       // 1/64 .. 1, the values the SPEED knob steps
#define MOT_CLIP_BYTES 272      // 4 x (dest, len, speed, cc, 64 values)

// --- ENCMODE3 page (hold ENC) ---------------------------------------------
bool        motPageCtx();               // the page owns the knobs right now
uint8_t     motPageLane();              // selected lane 0..MOT_LANES-1
void        motPageAdjust(uint8_t ei, int16_t d);   // a knob turned
void        motPageValue(uint8_t ei, char *out, size_t cap);  // cell text

// --- SEQMODE3 arm / view (hold SEQ) ---------------------------------------
bool        motArmToggle(uint8_t ch);   // REC tap (SEQ 1/2): true = now armed
bool        motArmed(uint8_t ch);       // channel armed (1..16)
int8_t      motBarValue(uint8_t ei);    // 0..127 for the cell bar, -1 = none

// the lane's own cycle, for the panel's bars readout: its LEN (1..64) and the
// phase it is on (0..LEN-1; frozen while the transport is stopped).  The lane
// keeps a clock of its own, so these are NOT the note pattern's numbers
uint8_t     motLaneLen(uint8_t ch, uint8_t lane);
uint8_t     motLanePhase(uint8_t ch, uint8_t lane);
// bit per bar of that cycle: 1 = the bar already holds values (the panel's
// bars readout rings those, so a written bar reads apart from an empty one)
uint8_t     motLaneWritten(uint8_t ch, uint8_t lane);

// --- record / playback -----------------------------------------------------
// a knob moved: `cc` is the number the knob sends RIGHT NOW.  Only the lane
// bound to that number follows it; a running take rebinds the lane to it (the
// page the take is played on decides the CC, the take is what stores it)
void        motCapture(uint8_t ch, uint8_t ei, uint8_t v, uint8_t cc);
void        motPoll(void);              // loop context (pollSeqClock)
void        motResetOutputs(void);      // transport start/stop: resend all
const char* motSpeedName(uint8_t rung); // "1/64" .. "1"

// --- pattern lifecycle -----------------------------------------------------
void        motEraseCh(uint8_t ch0);                  // seqErase
void        motShiftCh(uint8_t ch0, uint8_t n, int8_t dir);
void        motRepeatCh(uint8_t ch0, uint8_t oldLen); // D# doubling
void        motChTo(uint8_t ch0, uint8_t *dst);       // clipboard copy
void        motChFrom(uint8_t ch0, const uint8_t *src);  // ...and paste
