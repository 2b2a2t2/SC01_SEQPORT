#include "Mot.h"
#include "Keyboard.h"    // seqHeadStep / seqHeadInRange / seqIsMuted / seqSpeed*
#include "SeqClock.h"    // seqTempo / seqIsRunning / seqSpeedNumOf / DenOf
#include "Events.h"      // encCcNumOfCh / encCcIncoming
#include "CcConfig.h"    // CC_MAP_MAX, the store the lane's CC has to live in
#include "Encoders.h"    // encChannel
#include "Modes.h"       // modeBase / modeVariant
#include "Display.h"     // headerShow / refreshMainScreen
#include "UsbMidiShim.h" // usbMIDI
#include <string.h>
#include <stdio.h>

// One lane: which knob feeds it, which CC it sends, how long its loop is, how
// often it emits, and the 64 values (MOT_NONE = empty, hold the previous value).
struct MotLane {
  uint8_t dest;                 // 1..8 = ENC1..ENC8, 0 = unassigned
  uint8_t cc;                   // the CC it sends; 0 = resolve live (boot lanes)
  uint8_t len;                  // loop length 1..64
  uint8_t speed;                // rung 0..6 = 1/64 .. 1 updates per step
  uint8_t val[MOT_STEPS];
};

static MotLane mot[16][MOT_LANES];
static uint8_t motSmooth[16];          // retime ON/OFF, per channel
static uint8_t motOvdub[16];           // OVERDUB ON/OFF, per channel
static uint8_t motArm[16];             // motion record arm, per channel
static uint8_t motRec[16];             // take state: 0 idle, 1 armed, 2 running a pass
static uint8_t motRecLeft[16];         // steps left in the running pass (longest lane)
static uint8_t motRecLeftL[16][MOT_LANES]; // ...and that lane's own pass
static uint8_t motRecHead[16];         // last head the running pass saw
static uint8_t motLast[16][MOT_LANES]; // the knob's value, as last turned
static uint8_t motGen[16];             // record-pass generation (punch-in)
static uint8_t motPass[16][MOT_LANES]; // generation the lane was cleared for
static uint8_t motSent[16][MOT_LANES]; // last value on the wire, MOT_NONE = ?
static uint8_t motIdx[16][MOT_LANES];  // lane entry the playhead is on
static uint8_t motPos[16][MOT_LANES];  // the lane's own phase, 0..LEN-1
static uint8_t motHeadSeen[16];        // last note head, to count the channel's steps
static uint8_t motFrom[16][MOT_LANES]; // ramp start (the value on the wire)
static uint32_t motT0[16][MOT_LANES];  // when that entry started
static uint32_t motNext[16][MOT_LANES]; // earliest next emit (ms)

static uint8_t motSelLane = 0;         // ENCMODE3 ENC1 selection
static int16_t motRes[8];              // leftover counts of the page's knobs

// Sends per poll pass.  Round-robin over channels/lanes, so a page full of
// armed tracks degrades in resolution instead of stalling the MIDI pipe
#define MOT_BUDGET   8
#define MOT_MIN_MS   4     // never more than ~250 CC/s from one lane
#define MOT_SMOOTH_N 8     // SMOOTH renders one ramp in ~8 sends

static bool motReady = false;

static void motInit() {
  if (motReady) return;
  motReady = true;
  for (uint8_t c = 0; c < 16; c++) {
    motHeadSeen[c] = 0xFF;
    for (uint8_t l = 0; l < MOT_LANES; l++) {
      // boot: lane A..D on ENC1..ENC4 (CC17..20), one bar, one update per step
      mot[c][l].dest = (uint8_t)(l + 1);
      mot[c][l].cc = 0;          // lanes A..D ride ENC1..4, the fixed CCs
      mot[c][l].len = MOT_LEN_DEF;
      mot[c][l].speed = MOT_SPEED_DEF;
      memset(mot[c][l].val, MOT_NONE, sizeof(mot[c][l].val));
      motSent[c][l] = MOT_NONE;
      motIdx[c][l] = 0xFF;
      motPos[c][l] = 0;
      motLast[c][l] = MOT_NONE;
    }
  }
}

static uint8_t motUpd(uint8_t rung) {
  if (rung > 6) rung = 6;
  return (uint8_t)(1u << (6 - rung));
}

// ---------------------------------------------------------------------------
// A lane's cycle is its OWN LEN - independent of the note pattern.  Automation
// is not note content: a 4-step lane repeats inside a 16-step pattern, and a
// 64-step lane sweeps over four bars of it.  So the lane does not index off the
// playhead any more, it keeps a phase of its own (motPos) that advances one
// entry per step of its channel and wraps at LEN; recording, playback and the
// BAR cell all read that same phase, so a take and its playback always agree.
// ---------------------------------------------------------------------------
static uint8_t motLenOf(const MotLane &L) {
  if (!L.len) return (uint8_t)MOT_LEN_DEF;
  return (L.len > MOT_STEPS) ? (uint8_t)MOT_STEPS : L.len;
}

// The panel's bars readout reads the same clock the sends do: a lane's own LEN
// and where its phase sits.  A 4-step lane lives inside a 16-step pattern, so
// the pattern's length is not the number to show for it
uint8_t motLaneLen(uint8_t ch, uint8_t lane) {
  if (ch < 1 || ch > 16 || lane >= MOT_LANES) return (uint8_t)MOT_LEN_DEF;
  return motLenOf(mot[ch - 1][lane]);
}

uint8_t motLanePhase(uint8_t ch, uint8_t lane) {
  if (ch < 1 || ch > 16 || lane >= MOT_LANES) return 0;
  uint8_t n = motLenOf(mot[ch - 1][lane]);
  uint8_t p = motPos[ch - 1][lane];
  return (p < n) ? p : 0;
}

// Which bars of the lane's own cycle already hold values (bit per bar, up to
// four) - the panel rings the bars that have something written in them.  The
// entries are the lane's cycle, so bar k covers k*16..k*16+15 clipped to LEN: a
// 4-step lane fills bar 0 and leaves the rest empty.
uint8_t motLaneWritten(uint8_t ch, uint8_t lane) {
  if (ch < 1 || ch > 16 || lane >= MOT_LANES) return 0;
  const MotLane &L = mot[ch - 1][lane];
  const uint8_t n = motLenOf(L);
  uint8_t mask = 0;
  for (uint8_t i = 0; i < n && i < MOT_STEPS; i++)
    if (L.val[i] != MOT_NONE) mask |= (uint8_t)(1u << (i / 16));
  return mask;
}

// One entry per step of the channel, wrapped at the lane's own LEN.  Called for
// every channel whether or not the sends have budget left, so a lane never
// skips a step because another channel used the pass up.
static void motLaneClock(uint8_t c) {
  uint8_t head = seqHeadStep(c);
  if (head == motHeadSeen[c]) return;   // the playhead is parked on that step
  motHeadSeen[c] = head;
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    uint8_t n = motLenOf(mot[c][l]);
    uint8_t p = (uint8_t)(motPos[c][l] + 1);
    motPos[c][l] = (p >= n) ? 0 : p;
  }
}

// ---------------------------------------------------------------------------
// ENC7 on the lane page: erase and its undo.  Every lane keeps its OWN slot, so
// the CCW turn puts back the last erase of the lane under the hand - erasing
// lane A and then lane B no longer throws A's snapshot away.  It is one slot
// per lane, not a history: a second erase on the same lane replaces it.
// ---------------------------------------------------------------------------
static bool motLaneEmpty(uint8_t c, uint8_t l) {
  const MotLane &L = mot[c][l];
  for (uint8_t i = 0; i < MOT_STEPS; i++)
    if (L.val[i] != MOT_NONE) return false;
  return true;
}

static uint8_t motUndoVal[16][MOT_LANES][MOT_STEPS];  // per lane: what it held
static bool    motUndoOk[16][MOT_LANES];              // ...and whether it can go back

static void motEraseLane(uint8_t c, uint8_t l) {
  MotLane &L = mot[c][l];
  memcpy(motUndoVal[c][l], L.val, MOT_STEPS);
  motUndoOk[c][l] = true;
  memset(L.val, MOT_NONE, MOT_STEPS);  // DEST / LEN / SPEED stay set
  motSent[c][l] = MOT_NONE;            // the wire has to see the empty lane
}

static bool motUndoTake(uint8_t c, uint8_t l) {
  if (!motUndoOk[c][l]) return false;  // this lane has nothing to put back
  MotLane &L = mot[c][l];
  memset(L.val, MOT_NONE, MOT_STEPS);
  memcpy(L.val, motUndoVal[c][l], MOT_STEPS);
  motSent[c][l] = MOT_NONE;
  motUndoOk[c][l] = false;             // one undo per erase, per lane
  return true;
}

const char* motSpeedName(uint8_t rung) {
  static const char* const n[MOT_SPEED_RUNGS] = { "1/64", "1/32", "1/16", "1/8",
                                                  "1/4", "1/2", "1" };
  return n[rung >= MOT_SPEED_RUNGS ? MOT_SPEED_RUNGS - 1 : rung];
}

// ---------------------------------------------------------------------------
// ENCMODE3 page
// ---------------------------------------------------------------------------
bool motPageCtx() {
  return modeBase == MODE_ENC && modeVariant == 3 && !abltOn();
}

uint8_t motPageLane() { return motSelLane; }

void motPageValue(uint8_t ei, char *out, size_t cap) {
  motInit();
  if (!out || cap == 0) return;
  out[0] = 0;
  uint8_t c = encChannel() - 1;
  if (c >= 16) return;
  const MotLane &L = mot[c][motSelLane];
  switch (ei) {
    case 0: snprintf(out, cap, "%c", (char)('A' + motSelLane)); break;
    case 1: snprintf(out, cap, "%u", (unsigned)motLenOf(L)); break;
    case 2: snprintf(out, cap, "%s", motSmooth[c] ? "on" : "off"); break;
    case 3: snprintf(out, cap, "%s", motSpeedName(L.speed)); break;
    case 4:
      if (L.dest) snprintf(out, cap, "ENC%u", (unsigned)L.dest);
      else        snprintf(out, cap, "off");
      break;
    case 5: snprintf(out, cap, "%s", motOvdub[c] ? "on" : "off"); break;
    case 6: snprintf(out, cap, "%s",        // ENC7: the lane is empty or not
                     motLaneEmpty(c, motSelLane) ? "EMPTY" : "ERASE");
      break;
    default: break;   // ENC8 is idle for now
  }
}

void motPageAdjust(uint8_t ei, int16_t d) {
  motInit();
  if (!d || ei >= 8) return;
  uint8_t c = encChannel() - 1;
  if (c >= 16) return;
  MotLane &L = mot[c][motSelLane];
  char hb[26];

  // SMOOTH / OVERDUB are two-state, NO wrap: the sign is the state (CW = on,
  // CCW = off), so a detent flips them whatever its count - the same rule
  // KLOCK and ENCOD follow
  if (ei == 2 || ei == 5) {
    uint8_t want = (d > 0) ? 1 : 0;
    uint8_t &flag = (ei == 2) ? motSmooth[c] : motOvdub[c];
    if (flag == want) return;
    flag = want;
    if (ei == 2) snprintf(hb, sizeof(hb), "Smooth %s", want ? "on" : "off");
    else         snprintf(hb, sizeof(hb), "Overdub %s", want ? "on" : "off");
    headerShow(hb);
    refreshMainScreen();
    return;
  }

  // ERASE is a one-shot gesture, not a stepped value: CW empties the selected
  // lane, CCW puts back what the last CW took (that lane only).  It never goes
  // through encStep, so one turn is one erase and no residual is left behind
  if (ei == 6) {
    if (d > 0) {
      if (motLaneEmpty(c, motSelLane)) {
        headerShow("Lane Empty");
      } else {
        motEraseLane(c, motSelLane);
        headerShow("Lane Erased");
      }
    } else {
      headerShow(motUndoTake(c, motSelLane) ? "Lane Undone" : "Nothing To Undo");
    }
    refreshMainScreen();
    return;
  }

  // stepped values move like every other stepped knob: one value per
  // encStep() step (12 counts on the panel's detentless knobs, 4 on the
  // Teensy), with the leftover counts carried in the residual
  int16_t n = encStep(d, &motRes[ei]);
  if (!n) return;

  switch (ei) {
    case 0: {   // LANE
      int8_t v = (int8_t)motSelLane + (int8_t)n;
      if (v < 0) v = 0;
      if (v >= MOT_LANES) v = (int8_t)(MOT_LANES - 1);
      motSelLane = (uint8_t)v;
      snprintf(hb, sizeof(hb), "Lane %c", (char)('A' + motSelLane));
      break;
    }
    case 1: {   // LENGTH: the lane's own cycle, 1..64 on any pattern length
      int16_t v = (int16_t)L.len + n;
      if (v < 1) v = 1;
      if (v > MOT_STEPS) v = MOT_STEPS;
      L.len = (uint8_t)v;
      // the phase restarts on the step the channel is on, so the new cycle
      // stays aligned with the bar it was dialled on
      motPos[c][motSelLane] = (uint8_t)(seqHeadStep(c) % motLenOf(L));
      snprintf(hb, sizeof(hb), "Lane Len %u", (unsigned)L.len);
      break;
    }
    case 3: {   // SPEED
      int8_t v = (int8_t)L.speed + (int8_t)n;
      if (v < 0) v = 0;
      if (v >= MOT_SPEED_RUNGS) v = (int8_t)(MOT_SPEED_RUNGS - 1);
      L.speed = (uint8_t)v;
      snprintf(hb, sizeof(hb), "Speed %s", motSpeedName(L.speed));
      break;
    }
    case 4: {   // DEST: the knob this lane rides (steals it from a sibling)
      int8_t v = (int8_t)L.dest + (int8_t)n;
      if (v < 0) v = 0;
      if (v > 8) v = 8;
      L.dest = (uint8_t)v;
      if (L.dest) {
        for (uint8_t k = 0; k < MOT_LANES; k++)
          if (k != motSelLane && mot[c][k].dest == L.dest) mot[c][k].dest = 0;
        // the lane is bound to the CC that knob sends on this page NOW: the
        // later F bank / M3 page switches move the knob, not this lane
        L.cc = encCcNumOfCh((uint8_t)(c + 1), (uint8_t)(L.dest - 1));
        snprintf(hb, sizeof(hb), "Dest ENC%u", (unsigned)L.dest);
      } else {
        snprintf(hb, sizeof(hb), "Dest off");
      }
      break;
    }
    default:
      return;
  }
  headerShow(hb);
  refreshMainScreen();
}

// ---------------------------------------------------------------------------
// SEQMODE3: arm and the cell bars
// ---------------------------------------------------------------------------
bool motArmToggle(uint8_t ch) {
  motInit();
  if (ch < 1 || ch > 16) return false;
  uint8_t c = (uint8_t)(ch - 1);
  if (motArm[c]) {             // tap off: a running pass dies here too
    motArm[c] = 0;
    motRec[c] = 0;
    motRecLeft[c] = 0;
    for (uint8_t l = 0; l < MOT_LANES; l++) motRecLeftL[c][l] = 0;
    return false;
  }
  motArm[c] = 1;
  motRec[c] = 1;               // armed: the take starts on the next step seen
  motRecLeft[c] = 0;
  for (uint8_t l = 0; l < MOT_LANES; l++) motRecLeftL[c][l] = 0;
  motRecHead[c] = 0xFF;
  motGen[c]++;                 // a fresh pass punches in fresh lanes
  return true;
}

bool motArmed(uint8_t ch) {
  motInit();
  return ch >= 1 && ch <= 16 && motArm[ch - 1] != 0;
}

int8_t motBarValue(uint8_t ei) {
  motInit();
  if (!(modeBase == MODE_SEQ && modeVariant == 3) || ei >= 8) return -1;
  uint8_t c = (uint8_t)(seqEditChannel() - 1);
  if (c >= 16) return -1;
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    const MotLane &L = mot[c][l];
    if (L.dest != (uint8_t)(ei + 1)) continue;
    if (motSent[c][l] != MOT_NONE) return (int8_t)motSent[c][l];
    uint8_t v = L.val[motPos[c][l]];
    return (v == MOT_NONE) ? -1 : (int8_t)v;
  }
  return -1;
}

// ---------------------------------------------------------------------------
// Record: a knob move on the encoder channel lands in every lane of that
// channel bound to the knob.  Nothing else ever writes a lane.
// ---------------------------------------------------------------------------
static void motRecStore(uint8_t c, uint8_t l, uint8_t slot, uint8_t v) {
  MotLane &L = mot[c][l];
  if (!motOvdub[c] && motPass[c][l] != motGen[c]) {
    memset(L.val, MOT_NONE, sizeof(L.val));   // punch-in: fresh take
    motPass[c][l] = motGen[c];
  }
  L.val[slot] = v;                             // the entry the lane is on
}

void motCapture(uint8_t ch, uint8_t ei, uint8_t v, uint8_t cc) {
  motInit();
  if (ch < 1 || ch > 16 || ei >= 8) return;
  uint8_t c = (uint8_t)(ch - 1);
  // the knob's position is remembered even outside a take, so the per-step
  // sampler below knows where the knob sits
  bool rec = motArm[c] && motRec[c] == 2 && seqIsRunning();
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    MotLane &L = mot[c][l];
    if (L.dest != (uint8_t)(ei + 1) || !L.len) continue;
    if (!rec) {
      // no take: only the lane bound to THIS CC follows the knob.  A lane
      // recorded on another F bank / M3 page rides the same knob but sends a
      // different CC, so it keeps its own value and its own CC - switching
      // page must not hand its motion to the newly selected page's knob
      if (L.cc && L.cc != cc) continue;
      motLast[c][l] = v;
      continue;
    }
    // a running take binds the lane to the CC the knob sends on the page it is
    // played on, so turning the knob on a new page records that page's CC
    L.cc = cc;
    motLast[c][l] = v;
    motRecStore(c, l, motPos[c][l], v);
  }
}

void motResetOutputs() {
  motInit();
  memset(motSent, MOT_NONE, sizeof(motSent));
  for (uint8_t c = 0; c < 16; c++) {
    for (uint8_t l = 0; l < MOT_LANES; l++) {
      motIdx[c][l] = 0xFF;
      motPos[c][l] = 0;              // every lane restarts on its first entry
      motRecLeftL[c][l] = 0;
    }
    motHeadSeen[c] = seqHeadStep(c);  // count from here: no step is invented
    // a stopped take starts over instead of finishing a half pass: the
    // restart has to count a whole lane length before the arm ends
    if (motRec[c] == 2) motRec[c] = 1;
    motRecLeft[c] = 0;
    motRecHead[c] = 0xFF;
  }
}

// ---------------------------------------------------------------------------
// Take length: ONE pass over each lane's OWN length.  The lane is independent
// of the note pattern, so a 64-step lane on a 16-step pattern records 64 steps
// (four bars) while a 4-step lane on the same channel records 4.  The take
// starts on the step the playhead is on when the arm is set (step 1 when the
// transport is started afterwards); every lane counts down its own LEN and the
// arm clears when the LONGEST lane is done, so the REC pad goes dark at the end
// of the take instead of staying armed out to 64.
// ---------------------------------------------------------------------------
static void motRecAdvance(uint8_t c) {
  uint8_t head = seqHeadStep(c);
  if (motRec[c] != 2) {                 // armed: the take starts with this step
    motRec[c] = 2;
    uint8_t longest = 1;
    for (uint8_t l = 0; l < MOT_LANES; l++) {
      const MotLane &L = mot[c][l];
      uint8_t n = L.dest ? motLenOf(L) : 0;   // an unassigned lane records nothing
      motRecLeftL[c][l] = n;
      if (n > longest) longest = n;
    }
    motRecLeft[c] = longest;
    motRecHead[c] = head;
    return;
  }
  if (head == motRecHead[c]) return;    // the playhead is parked on that step
  motRecHead[c] = head;                 // it took a step
  // ONE value per step, written at each lane's own phase: every entry of a
  // lane this take covers holds the knob's value, so a lane reads back as a
  // per-step line instead of a few turns and a hold across the rest (a lane
  // the take has not touched yet is left alone, so OVERDUB keeps what the take
  // does not write)
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    if (!motRecLeftL[c][l]) continue;   // this lane's own pass is already full
    if (motLast[c][l] != MOT_NONE && motPass[c][l] == motGen[c])
      motRecStore(c, l, motPos[c][l], motLast[c][l]);
    motRecLeftL[c][l]--;
  }
  if (--motRecLeft[c] == 0) {           // the longest lane is up: done
    motRec[c] = 0;
    motArm[c] = 0;
  }
}

// ---------------------------------------------------------------------------
// Playback: one value per lane step, retimed by SPEED and sloped by SMOOTH.
// The lane loops on its own LEN, which is independent of the note pattern.
// ---------------------------------------------------------------------------
void motPoll() {
  motInit();
  if (!seqIsRunning()) return;
  uint16_t bpm = seqTempo();
  if (bpm < 20) bpm = 120;
  uint32_t now = millis();
  uint32_t masterMs = 60000UL / ((uint32_t)bpm * 4UL);    // one 1/16 step (125 ms at 120)
  if (!masterMs) masterMs = 1;
  uint8_t budget = MOT_BUDGET;

  // the lane clocks and the record passes run for every channel, budget or
  // not: a lane must not skip a step because another channel spent the pass's
  // sends, and an arm has to end on its own last step
  for (uint8_t c = 0; c < 16; c++) {
    motLaneClock(c);
    if (motArm[c]) motRecAdvance(c);
  }

  for (uint8_t c = 0; c < 16 && budget; c++) {
    if (!seqHeadInRange(c) || seqIsMuted(c)) continue;   // motSent stays
    // a take armed on this channel owns its CCs: SMOOTH waits until the take is
    // done (the ramp is a playback shape, and its ~8 sends per step pull the
    // stored knob value around while the hand is recording from it), and the
    // lane's sends do not mirror back onto the knobs either, so the value the
    // take reads stays the position under the hand
    bool take = motArm[c] != 0;
    uint8_t num = seqSpeedNumOf(c), den = seqSpeedDenOf(c);
    uint32_t sd = masterMs;
    if (num && den) sd = masterMs * den / num;
    if (!sd) sd = 1;
    for (uint8_t l = 0; l < MOT_LANES && budget; l++) {
      MotLane &L = mot[c][l];
      if (!L.dest || !L.len) continue;
      uint8_t idx = motPos[c][l];       // the lane's own clock, not the notes
      if (idx != motIdx[c][l]) {
        motFrom[c][l] = (motSent[c][l] == MOT_NONE) ? L.val[idx]
                                                   : motSent[c][l];
        motIdx[c][l] = idx;
        motT0[c][l] = now;
      }
      if ((int32_t)(now - motNext[c][l]) < 0) continue;

      uint8_t target = L.val[motIdx[c][l]];
      if (target == MOT_NONE) {          // empty entry: hold, look again
        motNext[c][l] = now + 40;
        continue;
      }
      uint32_t iv = sd / motUpd(L.speed);
      if (iv < MOT_MIN_MS) iv = MOT_MIN_MS;
      uint8_t val = target;
      if (motSmooth[c] && !take) {
        // SMOOTH turns the jump into a ramp: the value leaves what is on the
        // wire and reaches the step's own value over the lane's update
        // interval, and the ramp is EMITTED as it travels.  Sampling it once,
        // at the step boundary, always sent the value it was leaving - the
        // motion only got shallower instead of smoother
        uint32_t ramp = (iv > sd) ? iv : sd;
        uint32_t el = now - motT0[c][l];
        if (el < ramp) {
          int32_t a = motFrom[c][l], b = target;
          val = (uint8_t)(a + (b - a) * (int32_t)el / (int32_t)ramp);
          uint32_t sv = ramp / MOT_SMOOTH_N;
          if (sv < MOT_MIN_MS) sv = MOT_MIN_MS;
          if (sv < iv) iv = sv;            // keep the ramp coming
        }
      }
      motNext[c][l] = now + iv;
      if (val == motSent[c][l]) continue;

      // the lane's OWN CC, not the one its knob happens to send now: a lane
      // recorded on F4 keeps sending F4's number after the page moves to F2
      uint8_t cc = L.cc ? L.cc
                        : encCcNumOfCh((uint8_t)(c + 1), (uint8_t)(L.dest - 1));
      motSent[c][l] = val;
      budget--;
      usbMIDI.sendControlChange(cc, val, (uint8_t)(c + 1));
      // mirror onto the dials, but never from the lane page (variant 3 shows
      // the lane parameters, and the mirror would repaint the row per send),
      // and never onto an armed take (it reads that value as the knob position)
      if (!(modeBase == MODE_ENC && modeVariant == 3) && !take)
        encCcIncoming((uint8_t)(c + 1), cc, val);
    }
  }
}

// ---------------------------------------------------------------------------
// Pattern lifecycle
// ---------------------------------------------------------------------------
void motEraseCh(uint8_t ch0) {
  motInit();
  if (ch0 >= 16) return;
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    memset(mot[ch0][l].val, MOT_NONE, sizeof(mot[ch0][l].val));
    motSent[ch0][l] = MOT_NONE;
    motLast[ch0][l] = MOT_NONE;
    motUndoOk[ch0][l] = false;      // a pattern erase leaves nothing to undo to
  }
}

void motShiftCh(uint8_t ch0, uint8_t n, int8_t dir) {
  motInit();
  if (ch0 >= 16 || n == 0 || n > MOT_STEPS || !dir) return;
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    uint8_t *row = mot[ch0][l].val;
    if (dir > 0) {                    // content delays one step
      uint8_t last = row[n - 1];
      for (int i = (int)n - 1; i > 0; i--) row[i] = row[i - 1];
      row[0] = last;
    } else {
      uint8_t first = row[0];
      for (uint8_t i = 0; i + 1 < n; i++) row[i] = row[i + 1];
      row[n - 1] = first;
    }
  }
}

void motRepeatCh(uint8_t ch0, uint8_t oldLen) {
  motInit();
  if (ch0 >= 16 || oldLen < 1 || oldLen >= MOT_STEPS) return;
  uint8_t n = oldLen;
  if (n > MOT_STEPS - oldLen) n = (uint8_t)(MOT_STEPS - oldLen);
  if (!n) return;
  for (uint8_t l = 0; l < MOT_LANES; l++)
    for (uint8_t i = 0; i < n; i++)
      mot[ch0][l].val[oldLen + i] = mot[ch0][l].val[i];
}

void motChTo(uint8_t ch0, uint8_t *dst) {
  motInit();
  if (ch0 >= 16 || !dst) return;
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    const MotLane &L = mot[ch0][l];
    *dst++ = L.dest;
    *dst++ = L.len;
    *dst++ = L.speed;
    *dst++ = L.cc;
    memcpy(dst, L.val, MOT_STEPS);
    dst += MOT_STEPS;
  }
}

void motChFrom(uint8_t ch0, const uint8_t *src) {
  motInit();
  if (ch0 >= 16 || !src) return;
  for (uint8_t l = 0; l < MOT_LANES; l++) {
    MotLane &L = mot[ch0][l];
    L.dest = *src++;
    L.len = *src++;
    L.speed = *src++;
    L.cc = *src++;
    if (L.dest > 8) L.dest = 0;
    if (!L.len || L.len > MOT_STEPS) L.len = MOT_LEN_DEF;
    if (L.speed > 6) L.speed = MOT_SPEED_DEF;
    if (L.cc > CC_MAP_MAX) L.cc = 0;   // a pasted lane outside the store resolves live
    memcpy(L.val, src, MOT_STEPS);
    src += MOT_STEPS;
    motSent[ch0][l] = MOT_NONE;      // the pasted lane must go out again
    motLast[ch0][l] = MOT_NONE;      // no knob position is known for it
    motUndoOk[ch0][l] = false;       // ...and no undo points at the old content
  }
}
