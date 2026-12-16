#include "Config.h"
#include "Display.h"
#include "Screen.h"      // the panel-specific drawing layer (128x64 / 480x320)
#include "Settings.h"    // device settings page (LED / screen brightness, clock)
#include "Encoders.h"
#include "Bindings.h"
#include "SeqClock.h"
#include "Modes.h"
#include "Keyboard.h"
#include "Events.h"
#include "Chords.h"
#include "Gen.h"         // BASS page values (fill/acc/glide/tie)
#include "Key4.h"       // KEYMODE4 genre/knob values + control legend
#include "Skank.h"      // SKANK page: shape name (LIN/PP/RND)
#include "Drift.h"      // DRIFT page: how/span/read + voicing values
#include "Drum.h"       // DRUM page: genre/var/lane values
#include "Link.h"       // ENCABLETONMODE: Live track/clip/parameter state
#include "Mot.h"        // ENCMODE3: the CC MOTION lane page cells
#include <Wire.h>

static char headerLeft[24] = "";
static char headerText[40] = "";
static unsigned long headerDeadline = 0;
static bool headerActive = false;
static char headerStick[24] = "";
static bool headerStickOn = false;

// The boot page is on screen (displayShowBoot() drew it and the UI has not
// taken the page back yet).  While it is up, loop() turns the maker's mark in
// the page's bottom-right corner.
static bool bootPageUp = false;

// erase the header band
void clearHeader() {
  scrHeader("", "", false);
}

// erase the knob cells and the control legend.  Every screen then names only
// what it carries, so nothing from the previous mode is left behind.
void clearMainScreen() {
  scrClear();
}

// main screen layout:
//  encoders grid 4x4:  label/value rows at y16,24  (enc1-4)
//                               and y32,40         (enc5-8)
//  control buttons grid: row1 y54  PREV/NEXT/M1/M2/M3
//                        row2 y62  the F row - labels follow the context

// context-sensitive legend: what each control does RIGHT NOW
// (i 0..4 = PREV NEXT M1 M2 M3 top row, i 5..8 = F row below; the panel gives
// PREV/NEXT a row of their own, so it shows them as 0-1 / 2-4 / 5-8)
static const char* ctrlLegend(uint8_t i) {
  if (i > 8) return "";
  bool key2 = keyBehaviorVariant() == 2;   // quality / extension momentaries
  bool key4 = (modeBase == MODE_KEY && modeVariant == 4);  // genre row
  // ENCABLETONMODE renames its whole control row: PREV = tracks, M3 = the
  // clip-action set, F1-F4 = bank/device nav or the four clip actions
  if (abltOn() && modeBase == MODE_ENC && modeVariant != 3) {
    if (i >= 5) {
      if (!abltActionSet()) {
        static const char* bl[4] = { "BANK<", "BANK>", "DEV<", "DEV>" };
        return bl[i - 5];
      }
      static const char* cl[4] = { "FILL", "SCENE", "STOP", "ALL" };
      return cl[i - 5];
    }
    static const char* al[5] = { "TRACKS", "LIVE", "DRUM", "MUTE", "CLIPS" };
    return al[i];
  }
  if (i >= 5) {
    // SEQMODE + strum ADDS row (open with M2 on a POLY STRUM/HAND track):
    // F1..F4 = sus4 / add6 / add9 / clear - wins over the step-edit legend
    if (strumFRowActive()) {
      static const char* ad[4] = { "sus4", "add6", "add9", "off" };
      return ad[i - 5];
    }
    // SEQMODE + ARP page (open with M2 on a MONO ARP track): F1..F4 arm
    // that page's encoder sub-pages - order & shape / motion / generative /
    // engine opts.  Each sub-page owns the whole 8-knob row
    if (arpPageActive()) {
      static const char* ar[4] = { "ORD", "MOT", "GEN", "OPT" };
      return ar[i - 5];
    }
    // SEQMODE + BASS page (open with M2 on a MONO BASS track): F1 = the
    // full OPTS page, F2 = per-step OCT + MAP, F3 = per-step BRW,
    // F4 = per-step MOD PROB - wins over the step-edit legend
    if (genPageActive()) {
      static const char* gn[4] = { "OPTS", "OCT", "BRW", "PROB" };
      return gn[i - 5];
    }
    // SEQMODE + HARM page (open with M2 on a POLY HARM track): F1 = the
    // base row (GENRE/FILL/SRC/HOLD), F2 = the voicing bank (SHAPE/SIZE/
    // VOICE/INV), F3/F4 reserved - wins over the step-edit legend
    if (harmPageActive()) {
      static const char* hn[4] = { "BASE", "CHRD", "---", "---" };
      return hn[i - 5];
    }
    // SEQMODE + DRIFT page (open with M2 on a POLY DRIFT track): F1 = BASE
    // (OCT/FILL/HOW/ANCHOR), F2 = VOICE (SHAPE/SIZE/VOICE/INV), F3 = FIT
    // (SPAN/READ/RHYTHM/RATE), F4 = APPLY (an action, never lit) - wins over the
    // step-edit legend
    if (driftPageActive()) {
      static const char* dn[4] = { "BASE", "VOICE", "FIT", "APPLY" };
      return dn[i - 5];
    }
    // SEQMODE + DRUM page (open with M2 on a DRUM track): F1-F4 pick the
    // page's four knob sets - GROOVE / VARY / FILL % / MOTION % - so the F
    // row must name them instead of falling through to the generic row
    if (drumPageActive()) {
      static const char* dm[4] = { "GROOVE", "VARY", "FILL %", "MOTION %" };
      return dm[i - 5];
    }
    // SEQMODE + MONO step-edit: F1-F4 select TIE/GLIDE/ACCENT/PROB
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_MONO) {
      static const char* ed[4] = { "TIE", "GLIDE", "ACC", "PROB" };
      return ed[i - 5];
    }
    // SEQMODE + DRUM (page closed): F2 = RATCHET target, F3/F4 = accent /
    // probability; F1 is unbound.  These are the row's real jobs - before
    // F1/F2 fell through to the generic M1/M2 labels
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_DRUM) {
      static const char* ed[4] = { "---", "RATCH", "ACC", "PROB" };
      return ed[i - 5];
    }
    // SEQMODE + POLY: F1 = FX (sus/ext/color per step), F2 = TYPE
    // (STEP/STRUM/HAND override per step), F3/F4 edit accent / probability
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_POLY) {
      static const char* ed[4] = { "FX", "TYPE", "ACC", "PROB" };
      return ed[i - 5];
    }
    // ENCMODE: F1-F4 = the ENC5..8 CC-bank radio, and each button NAMES the
    // row FLAVOR that bank holds (DIAL / LEVEL / ENV / LFO) - the flavor lives
    // on the pad, so the strip is where you read it, and the fill still marks
    // which bank is armed.  The NEXT Live overlay (the pads are clip actions
    // there) and the ENCMODE3 channel picker keep the plain F1..F4
    if (modeBase == MODE_ENC) {
      if (modeVariant != 3 && !abltOn())
        return encFlavorShort(encFlavorOf((uint8_t)(i - 5)));
      static const char* fr[4] = { "F1", "F2", "F3", "F4" };
      return fr[i - 5];
    }
    // ...with the M2 TONALITY menu open, F1..F4 pick that page's four banks,
    // so the strip names them instead of the row's usual VAR/LOCK/LEAD/AUTO
    if (key4 && k4Tonality()) {
      return k4SetBankNameAt(k4Tool(), (uint8_t)(i - 5));
    }
    if (key4) {          // KEYMODE4: VAR / LOCK / LEAD / HOLD
      static const char* k4r2[4] = { "APPLY", "LOCK", "LEAD", "AUTO" };
      return k4r2[i - 5];
    }
    if (!key2) {
      static const char* row2[4] = { "M1", "M2", "M3", "M4" };
      return row2[i - 5];
    }
    static const char* ext[4] = { "6", "m7", "M7", "9" };
    return ext[i - 5];
  }
  // ...and SEQMODE4 names NEXT after its own job there: TAP TEMPO (the
  // timing screen has nothing else for the key, and it takes priority over
  // the KEYMODE2 Sus quality the other variants inherit)
  if (i == 1 && modeBase == MODE_SEQ && modeVariant == 4) return "TAP";
  // KEYMODE4 advertises the EMB menu on the NEXT key itself
  if (i == 1) return key2 ? "Sus" : (key4 ? "EMB" : "NEXT");
  if (i == 2) {
    // hold M1 = DRUM part-select (beats the KEYMODE2 quality, like Events);
    // SEQMODE MONO/POLY = step-edit radio (a tap lands it on STEPS on every
    // non-DRUM track and never turns the edit off); ENCMODE hold M1 =
    // drum-VOICE mute
    if (modeBase == MODE_SEQ && modeVariant != 3 && seqTrack() == SEQ_TRACK_DRUM)
      return "PART";
    if (modeBase == MODE_SEQ && modeVariant != 3)
      return "EDIT";
    if (modeBase == MODE_ENC) return "DRUM";
    if (key4) return "EDIT";          // M1 opens the edit menu
    return key2 ? "Maj" : "M1";
  }
  if (i == 3) {
    // hold M2 = ENCMODE channel mute; SEQMODE3 click = erase the track;
    // SEQMODE 1/2/4 + MONO/ARP = the ARP encoder page, + MONO/BASS = the
    // BASS page (all keep priority over the quality key, same as the handler)
    if (modeBase == MODE_ENC) return "MUTE";
    if (modeBase == MODE_SEQ && modeVariant == 3) return "ERASE";
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_MONO && seqMonoType() == SEQ_MONO_ARP)
      return "ARP";
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_MONO && seqMonoType() == SEQ_MONO_BASS)
      return "BASS";
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_MONO && seqMonoType() == SEQ_MONO_LEAD)
      return "LEAD";
    // SEQMODE 1/2/4 + POLY/DRIFT: M2 is the DRIFT encoder page's own button
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_POLY && seqPolyType() == SEQ_POLY_DRIFT)
      return "DRIFT";
    if (key4) return "MENU";
    return key2 ? "Min" : "M2";
  }
  if (i == 4) {
    // BASS/LEAD track: M3 = generate (tap) / undo (hold), like KEYMODE4 APPLY
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_MONO &&
        (seqMonoType() == SEQ_MONO_BASS || seqMonoType() == SEQ_MONO_LEAD))
      return "GEN";
    // ...and a POLY/DRIFT track: M3 derives + writes (tap) / undoes (hold)
    if (modeBase == MODE_SEQ && modeVariant != 3 &&
        seqTrack() == SEQ_TRACK_POLY && seqPolyType() == SEQ_POLY_DRIFT)
      return "GEN";
    // ENCMODE M3 = the ENC5..8 page-group toggle (CC1..16 / CC21..36)
    if (modeBase == MODE_ENC) return "PAGE";
    if (key4) return "VARY";      // M3 generates (F1 is the APPLY key)
    return key2 ? "Dim" : "M3";
  }
  // ENCMODE3: PREV is the CC CONFIG page key.  Only the motion page names it:
  // on ENCMODE 1/2/4 the dials print their CC number anyway, so PREV stays the
  // inherited KEYMODE2 overlay (NEXT = Live, M1 = drum voices, M2 = mute,
  // M3 = page group, F1..F4 = the CC banks)
  if (modeBase == MODE_ENC && modeVariant == 3 && !abltOn()) return "CONFIG";
  // SEQMODE4: PREV is the MUTE page key (a tap latches the page on / off)
  if (modeBase == MODE_SEQ && modeVariant == 4) return "MUTE";
  return "PREV";
}

// The nine control-column labels, and which of them is ARMED.
//
// The strip used to name the buttons and nothing else, so an open page or an
// armed radio was visible only on the pads.  The band can say it too: the
// chosen F1..F4 (the ENC CC bank, an ARP/BASS option, the step-edit attribute,
// the open TONALITY bank) and the M button whose menu is open are filled.
// This reads the same state Modes.cpp lights the pads from, so the two agree.
static void writeLegends() {
  for (uint8_t c = 0; c < 5; c++) {
    scrLegend(c, ctrlLegend(c));
    scrLegend((uint8_t)(5 + c), ctrlLegend((uint8_t)(5 + c)));
  }

  const bool k4m = (modeBase == MODE_KEY && modeVariant == 4);
  const bool polyRadio = (modeBase == MODE_SEQ && modeVariant != 3 &&
                          seqTrack() == SEQ_TRACK_POLY);
  // any encoder page of the open track: it owns the M2 button and the row
  const bool pageOwns = drumPageActive() || arpPageActive() ||
                        genPageActive() || leadPageActive() ||
                        harmPageActive() || compPageActive() ||
                        skankPageActive() || driftPageActive();
  // SEQMODE MONO: M1's label is EDIT - the edit radio's own button.  It is
  // filled while the radio sits on STEPS (target 0); once TIE/GLIDE/... is
  // chosen that F label carries the mark instead, still on the same radio
  const bool seqMono = (modeBase == MODE_SEQ && modeVariant != 3 &&
                        seqTrack() == SEQ_TRACK_MONO);

  // F row: 1..4 = the armed slot, 0 = this screen has no radio
  uint8_t wantF = 0;
  if (modeBase == MODE_ENC && modeVariant != 3 && !abltOn()) {
    wantF = (uint8_t)(encBank() + 1);             // F1..F4 = the CC bank
    if (modeVariant == 4 && encFlavorHeld() < 4)
      wantF = (uint8_t)(encFlavorHeld() + 1);     // the bank under the finger
  } else if (arpPageActive()) {
    const uint8_t s = arpOptionSel();
    if (s < 4) wantF = (uint8_t)(s + 1);
  } else if (genPageActive()) {
    const uint8_t s = genOptionSel();
    if (s < 4) wantF = (uint8_t)(s + 1);
  } else if (harmPageActive()) {
    const uint8_t s = harmSetSelGet();
    if (s < 4) wantF = (uint8_t)(s + 1);
  } else if (driftPageActive()) {
    wantF = (uint8_t)(driftSetSelGet() + 1);
  } else if (drumPageActive()) {
    const uint8_t s = drumSetSelGet();
    if (s < 4) wantF = (uint8_t)(s + 1);
  } else if (k4m && k4Tonality()) {
    // the composition row has no bank open, so nothing is filled - the four
    // F pads only name the banks they would open
    if (!k4TonaBase()) wantF = (uint8_t)(k4TonaBank() + 1);
  } else if (stepEditIsOn()) {
    // the same mapping Modes.cpp uses for the pads: MONO/DRUM = target 1..4,
    // POLY = F1 STEP FX (5), F2 STEP TYPE (6), then 3/4
    const uint8_t sel = stepEditSel();
    if (polyRadio && sel == 5) wantF = 1;
    else if (polyRadio && sel == 6) wantF = 2;
    else if (sel == 8) wantF = 2;        // DRUM RATCHET rides F2
    else if (sel >= 1 && sel <= 4) wantF = sel;
  }
  for (uint8_t c = 0; c < 4; c++)
    scrLegendSel((uint8_t)(5 + c), wantF == (uint8_t)(c + 1));

  // PREV is filled while its SEQMODE4 mute page is up, like the other page
  // keys: the strip says which panel the step pads and the keys belong to
  scrLegendSel(0, modeBase == MODE_SEQ && modeVariant == 4 && seq4MutePage());

  // M row: M2's menu (the TONALITY page, or the track page in SEQMODE) and
  // KEYMODE4's M1 edit menu
  scrLegendSel(3, k4m ? k4Tonality() : pageOwns);
  scrLegendSel(2, k4m ? k4EditMenu()
                      : (seqMono && stepEditIsOn() && stepEditSel() == 0 &&
                         !pageOwns));
}

// ---------------------------------------------------------------------------
// SC01 panel chrome: the step lane.
//
// The lane is the pads' own picture - one numbered square per pad of the edit
// window, the playhead marked, a square filled for a step that carries notes -
// so it reads the same numbers the pads do, from the same functions.  The
// channel marks are drawn by the panel itself (ScreenPanel.cpp reads
// seqEditChannel(), encChannel() and keyChannel() there): in every mode the lane
// shows all three at once, so the mode's own channel is no longer what decides
// what is lit.  The mask is rebuilt when the screen is (an edit, a page move, a
// track switch); the playhead and the three channels are read every loop, which
// is why a step costs two chips rather than the whole band.
// ---------------------------------------------------------------------------
static uint16_t laneUsed = 0;

static void panelLaneFromPattern() {
  laneUsed = 0;
  if (seqPatLen() <= 0) return;     // a silent track has no steps to show
  const uint8_t base = seqStepViewBase();
  for (uint8_t i = 0; i < 16; i++)
    if (seqStepUsed((uint8_t)(base + i)))
      laneUsed |= (uint16_t)(1u << i);
}

// Called every loop: the panel setter compares against what is already drawn,
// so the common case is a handful of reads and nothing on the bus.  There is
// no step counter to feed any more: the lane's playhead and the pads already
// say which step is running, so the header's right side is left to the
// persistent note.
// The bars readout on the help row's second line: how many bars the thing under
// the hand spans, which one the playhead is in, which ones already hold
// something, and which one an armed take will record into.  SEQMODE counts the
// edit track's NOTE pattern; every KEYMODE variant counts the keyboard channel's
// own sequence (the key row writes sequence N, so KEYMODE has bars too); the
// lane page counts the selected CC lane, whose LEN is its own - a 4-step lane
// repeats four times inside a 16-step pattern, so the two lengths are
// deliberately never mixed.  Only the FILL depends on the transport: stopped,
// the squares stay (the pattern still has that many bars) and none is lit.
#define PANEL_BAR_STEPS 16

// bit per bar: the bars of a note pattern that already hold a chord
static uint8_t panelBarsWritten(uint8_t ch, int L, uint8_t bars) {
  uint8_t mask = 0;
  for (uint8_t b = 0; b < bars; b++) {
    const int lo = (int)b * PANEL_BAR_STEPS;
    const int hi = lo + PANEL_BAR_STEPS;
    for (int i = lo; i < hi && i < L; i++) {
      uint8_t n = 0;
      stepChordAtCh(ch, (uint8_t)i, &n);
      if (n) { mask |= (uint8_t)(1u << b); break; }
    }
  }
  return mask;
}

// The bar an armed live take lands in: a running take marks the bar the playhead
// is in, an armed one the next bar it reaches (wrapping onto the pattern's
// head), and a stopped or silent transport starts at the head.
static uint8_t panelRecBar(uint8_t bars) {
  const uint8_t st = seqRecState();          // 0 off, 1 armed, 2 recording
  if (!st || !bars) return 0xFF;
  const uint8_t bar = seqPlayBar();
  if (bar == 0xFF) return 0;
  if (st >= 2) return (bar < bars) ? bar : 0xFF;
  const uint8_t next = (uint8_t)(bar + 1u);
  return (next < bars) ? next : 0;
}

static void panelBarChips() {
  uint8_t bars = 0;
  uint8_t play = 0xFF;
  uint8_t written = 0;
  if (modeBase == MODE_SEQ || modeBase == MODE_KEY) {
    // SEQMODE: the edit track.  KEYMODE: the keyboard's own sequence, since the
    // key row feeds sequence N - the pads' pattern, not the edit focus's
    const uint8_t ch = (modeBase == MODE_KEY) ? keyChannel() : seqEditChannel();
    const int L = (int)seqPatLenOf((uint8_t)(ch - 1));
    if (L > 0) {
      bars = (uint8_t)((L + PANEL_BAR_STEPS - 1) / PANEL_BAR_STEPS);
      written = panelBarsWritten(ch, L, bars);
    }
    if (seqIsRunning())
      play = (uint8_t)(seqHeadStep((uint8_t)(ch - 1)) / PANEL_BAR_STEPS);
  } else if (modeBase == MODE_ENC) {
    const uint8_t ch = encChannel();
    const uint8_t lane = motPageLane();
    const uint8_t L = motLaneLen(ch, lane);
    bars = (uint8_t)((L + PANEL_BAR_STEPS - 1) / PANEL_BAR_STEPS);
    written = motLaneWritten(ch, lane);
    if (seqIsRunning())
      play = (uint8_t)(motLanePhase(ch, lane) / PANEL_BAR_STEPS);
  }
  scrBarChips(bars, play, written, panelRecBar(bars));
}

// The keyboard legend (the legend's button-less third cell): the key pads are
// live on every page, so this follows the keyboard's own state, not the page's.
// A DRUM track's pads are drum notes, the KEYMODE3 picker's pads pick the
// channel, and the chord engine is shared by KEYMODE2 and KEYMODE4 - so the one
// cell that has no button finally says what the pads are doing.  It only
// repaints when the word changes.
static void panelKeyLegend() {
  if (keyDrumTrack()) scrKeyLegend("DRUMS");
  else if (modeBase == MODE_KEY && modeVariant == 3) scrKeyLegend("CHANNEL");
  else if (keyChordMode()) scrKeyLegend("CHORDS");
  else scrKeyLegend("NOTES");
}

static void panelChrome() {
  scrStepLane(laneUsed, seqStepPlayPad());
  panelBarChips();
  panelKeyLegend();
}

void refreshMainScreen() {
  // The UI takes the page back: the boot page's mark leaves the corner, the band
  // repaints under it with the chips this page wants, and the lane and info
  // stripe the taller square covered come back with the rest of the page.
  if (bootPageUp) {
    bootPageUp = false;
    scrBootLogoEnd();
  }
  // A frame, not a wipe: every scr*() below compares against what is already
  // on the panel and repaints only the cells, dials and legend slots that
  // really differ.  Clearing first blanked the whole model, which turned each
  // knob turn into a full-band repaint: a flash on screen, and a block in the
  // loop long enough to delay the sequencer's notes.
  scrFrameBegin();

  // DEVICE SETTINGS: three knobs and nothing else, so the turns can never
  // reach a binding behind the page.  Every other cell stays idle ("---" with
  // no value) and the legend band is blanked - there is nothing to press
  if (settingsOpen()) {
    static const char *const sl[SCR_CELLS] = { "LEDS", "SCREEN", "---", "---",
                                               "CLOCK", "---", "---", "---" };
    for (uint8_t i = 0; i < SCR_CELLS; i++) {
      char v[16];
      settingValueText(i, v, sizeof(v));
      scrCellLabel(i, sl[i]);
      scrCellValue(i, v);
    }
    for (uint8_t i = 0; i < SCR_LEGENDS; i++) {
      scrLegend(i, "");
      scrLegendSel(i, false);
    }
    return;
  }

  if (modeBase == MODE_ENC && abltOn() && modeVariant != 3 && linkAlive()) {
    // the eight knobs are the selected device's parameters: the script's
    // short name over Live's display value (or the raw number), two rows of
    // four in the same cells the CC dials occupy.  Only while the link is
    // alive: a dead script falls through to the CC screen below, which never
    // lies
    for (uint8_t c = 0; c < 4; c++) {
      char num[8];
      const char* nm = linkParamName(c);
      const char* tx = linkParamText(c);
      if (!nm[0]) nm = "--";
      if (!tx[0]) {
        snprintf(num, sizeof(num), "%u", (unsigned)linkParamValue(c));
        tx = num;
      }
      scrCellLabelSmall(c, nm);
      scrCellValue(c, tx);

      char num2[8];
      const char* nm2 = linkParamName((uint8_t)(4 + c));
      const char* tx2 = linkParamText((uint8_t)(4 + c));
      if (!nm2[0]) nm2 = "--";
      if (!tx2[0]) {
        snprintf(num2, sizeof(num2), "%u",
                 (unsigned)linkParamValue((uint8_t)(4 + c)));
        tx2 = num2;
      }
      scrCellLabelSmall((uint8_t)(4 + c), nm2);
      scrCellValue((uint8_t)(4 + c), tx2);
    }
    writeLegends();
    return;
  }

  // ENCMODE3 + PREV: the CC CONFIG page.  The motion page's cells carry the
  // lane parameters and no CC number at all; this page spends the whole grid on
  // the map - one cell per knob, the encoder above and the CC it sends below, in
  // the same face as every other value.  The numbers come from encCcNum(), so
  // the F1..F4 bank and the M3 page group move what the page prints
  if (ccCfgActive()) {
    char ccTxt[8];
    char encTxt[8];
    for (uint8_t c = 0; c < 4; c++) {
      snprintf(encTxt, sizeof(encTxt), "ENC%u", (unsigned)(c + 1));
      snprintf(ccTxt, sizeof(ccTxt), "CC%u", encCcNum(c));
      scrCellLabel(c, encTxt);
      scrCellValue(c, ccTxt);
      snprintf(encTxt, sizeof(encTxt), "ENC%u", (unsigned)(c + 5));
      snprintf(ccTxt, sizeof(ccTxt), "CC%u", encCcNum((uint8_t)(4 + c)));
      scrCellLabel((uint8_t)(4 + c), encTxt);
      scrCellValue((uint8_t)(4 + c), ccTxt);
    }
    writeLegends();
    return;
  }

  // ENCMODE (every variant but the channel picker, which keeps its own
  // screen): one CC knob per cell - a 270-degree ring open at 6 o'clock, a
  // pointer across the rim and the value inside it, with the CC number in the
  // ring's bottom notch.  The control legend stays: the OLED dropped it
  // because 128 px had no room under eight dials, the panel has a band of
  // its own for it.
  //
  // The second row is drawn in the ARMED F bank's FLAVOR on every ENCMODE page
  // - dials as above, level bars, or one ADSR curve across the four cells.
  // The flavor belongs to the bank, not to variant 4: clicking back from
  // ENCMODE4 to ENCMODE must keep the row you set under the hold instead of
  // dropping it to dials (only ENCMODE3, the channel picker, has its own
  // screen).  While an F pad is HELD in ENCMODE4 it previews that bank's
  // numbers and hands ENC1 to the FLAVOR knob
  if (modeBase == MODE_ENC && modeVariant != 3) {
    const uint8_t held = (modeVariant == 4) ? encFlavorHeld() : 0xFF;
    const bool menu = (held < 4);
    const uint8_t bank = menu ? held : encBank();
    char ccLab[8];

    for (uint8_t c = 0; c < 4; c++) {
      if (menu && c == 0) {
        scrCellLabel(0, "FLAVOR");          // the menu's own knob, not a CC
        scrCellValue(0, encFlavorName(encFlavorOf(bank)));
        continue;
      }
      const uint8_t cc = menu ? encCcNumIn(c, bank) : encCcNum(c);
      snprintf(ccLab, sizeof(ccLab), "CC%u", cc);
      scrDial(c, ccLab, menu ? encCcAt(cc) : encCcValue(c));
    }

    // the armed bank's flavor, on ENCMODE 1, 2 and 4 alike - the hold below
    // only decides WHICH bank that is (the one under the finger, in 4)
    const uint8_t flavor = encFlavorOf(bank);
    if (flavor == ENC_FLAVOR_ENV) {
      // the row splits in two: the filter (cutoff / resonance - ENC1 / ENC2's
      // CCs) on the left, the ADSR of ENC5..8 on the right
      // the four stage names, not the CC numbers: this row is the envelope,
      // and the chips above it already carry the CCs
      static const char* const stageCap[4] = { "A", "D", "S", "R" };
      const char* capPtr[4];
      uint8_t vals[4];
      for (uint8_t k = 0; k < 4; k++) {
        const uint8_t cc = menu ? encCcNumIn((uint8_t)(4 + k), bank)
                                : encCcNum((uint8_t)(4 + k));
        capPtr[k] = stageCap[k];
        vals[k] = menu ? encCcAt(cc) : encCcValue((uint8_t)(4 + k));
      }
      scrEnvRow(capPtr, vals, encCcValue(0), encCcValue(1));
    } else if (flavor == ENC_FLAVOR_LFO) {
      // the LFO row, laid out like the envelope row: the filter (ENC1/ENC2's
      // CCs) on the left, then the waveform with what the four values mean -
      // DEPTH 0..100%, RATE 0.01..10 Hz, SHAPE, SYNC - instead of the raw
      // 0..127 the dials above them carry
      static const char* const lfoCap[4] = { "DEPTH", "RATE", "SHAPE", "SYNC" };
      static const char* const shapeName[LFO_SHAPES] = {
        "SINE", "TRI", "RISE", "FALL", "SQUARE", "RANDOM" };
      static const char* const syncName[LFO_SYNCS] = { "HZ", "BEAT", "TRIG" };
      const char* vals[4];
      char txt[4][12];
      uint8_t raw[4];
      for (uint8_t k = 0; k < 4; k++) {
        const uint8_t cc = menu ? encCcNumIn((uint8_t)(4 + k), bank)
                                : encCcNum((uint8_t)(4 + k));
        raw[k] = menu ? encCcAt(cc) : encCcValue((uint8_t)(4 + k));
      }
      snprintf(txt[0], sizeof(txt[0]), "%u%%",
               (unsigned)((uint16_t)raw[0] * 100 / 127));
      // the rate keeps two decimals under 1 Hz and one above it, so the whole
      // value fits the 52 px readout column ("0.01HZ" .. "10.0HZ")
      const float hz = lfoRateHz(raw[1]);
      if (hz < 1.0f) snprintf(txt[1], sizeof(txt[1]), "%.2fHZ", (double)hz);
      else snprintf(txt[1], sizeof(txt[1]), "%.1fHZ", (double)hz);
      snprintf(txt[2], sizeof(txt[2]), "%s", shapeName[lfoShape(raw[2])]);
      snprintf(txt[3], sizeof(txt[3]), "%s", syncName[lfoSync(raw[3])]);
      for (uint8_t k = 0; k < 4; k++) vals[k] = txt[k];
      scrLfoRow(lfoCap, vals, raw[0], raw[1], raw[2], raw[3],
                encCcValue(0), encCcValue(1));
    } else {
      for (uint8_t k = 0; k < 4; k++) {
        const uint8_t cc = menu ? encCcNumIn((uint8_t)(4 + k), bank)
                                : encCcNum((uint8_t)(4 + k));
        snprintf(ccLab, sizeof(ccLab), "CC%u", cc);
        const uint8_t v = menu ? encCcAt(cc) : encCcValue((uint8_t)(4 + k));
        if (flavor == ENC_FLAVOR_BARS) scrCellBar((uint8_t)(4 + k), ccLab, v);
        else scrDial((uint8_t)(4 + k), ccLab, v);
      }
    }
    writeLegends();
    return;
  }

  ModeBinding b = currentBinding();
  char val[12];
  char ccL2[8];              // ENCMODE row-2 CC labels (follow the F bank)
  // SEQMODE3 encoders show state, not the raw shared counter
  bool seq3 = (modeBase == MODE_SEQ && modeVariant == 3);
  // SEQMODE + MONO + radio on: ENC5/6/8 shape the track (gate/vel/prob).
  // SEQMODE4's timing row has no gate/velocity knobs (ENC6 = NUDGE, ENC7 =
  // BPM, ENC8 = its decimals), so this row only reads on variants 1/2
  bool seqGe = (modeBase == MODE_SEQ && modeVariant != 3 && modeVariant != 4 &&
                seqTrack() == SEQ_TRACK_MONO && stepEditIsOn());
  // SEQMODE + M2 arp page: ENC2/3/4/7 take span/skip/mode/insert, the
  // other four keep their knobs (ENC1 octave, 5/6/8 gate/vel/prob)
  bool arpP = arpPageActive();
  uint8_t arpSeq = (uint8_t)(seqEditChannel() - 1);
  // SEQMODE + M2 BASS page: ENC2/3/4/7 take fill/accent/glide/tie, the
  // other four keep their knobs (ENC1 octave, 5/6/8 gate/vel/prob)
  bool genP = genPageActive();
  uint8_t genSeq = (uint8_t)(seqEditChannel() - 1);
  // SEQMODE + M2 LEAD page: ENC2/3/4 take contour/low/range, ENC5/6 take
  // CT/GD, ENC7 takes density; ENC1 (octave) and ENC8 (prob) keep their
  // knobs (GATE/VEL live in the M1 edit menu)
  bool leadP = leadPageActive();
  uint8_t leadSeq = (uint8_t)(seqEditChannel() - 1);
  // SEQMODE + M2 HARM page (POLY TYPE=HARM): ENC1..4 take genre/fill/src/
  // hold, the other four keep their knobs
  bool harmP = harmPageActive();
  // SEQMODE + M2 DRIFT page (POLY TYPE=DRIFT): ENC1..4 take the armed bank
  // (BASE = genre/fill/how/anchor, VOICE = shape/size/voice/inv, FIT = span/
  // read/rhythm), the other four keep their knobs like the HARM page
  bool driftP = driftPageActive();
  // SEQMODE + M2 COMP page (POLY TYPE=STEP): ENC1 = HITS, the rest idle
  bool compP = compPageActive();
  // SEQMODE + M2 SKANK page (POLY TYPE=SKANK): ENC1..4 take TES/MOT/SHP/
  // THN, ENC5..8 take EXT/SUB/LEN/SPEED (the whole row is the page)
  bool skankP = skankPageActive();
  // SEQMODE + M2 DRUM page (DRUM track): the eight knobs of the pattern
  // page, regrouped by the armed F set (0xFF = the base row)
  bool drumP = drumPageActive();
  uint8_t drumSet = drumSetSelGet();
  // ...or a held step with the M2 SKANK page open arms the per-step lock
  // row (encoders 1..7 override that step's knob, 8 = TRANS)
  bool skankStepOv = (b.enc == ENC_SEQ_SKANK_STEP);
  // ...and with PREV held the SHIFT/TRANS row takes the encoders (ENC1 =
  // rotate, ENC2 = semitone transpose).  The BASS page reuses this same
  // overlay, so the rotate value below still applies there
  bool genOv = (b.enc == ENC_SEQ_ROT_OV);
  // ...or a held step in SEQMODE (non-DRUM) arms the per-step TRANS overlay
  bool seqTrOv = (b.enc == ENC_SEQ_STEPOV);
  // ...and in SEQMODE3 a held C D E F bar pad arms the bar OCT/TRANS row
  bool barOv = (b.enc == ENC_SEQ_BAR_OV);
  // either SEQ-page overlay wins: suppress the M2-page label overrides so
  // SHIFT/TRANS (or the held-step TRANS / SKANK locks) keeps the row
  bool seqOv = genOv || seqTrOv || skankStepOv || barOv;
  // ...or with an F radio armed the whole row is the option sub-page
  // (F1 = the full page: TONES/RNG/LOW/ALGO on ENC1-4; F2 = OCT on
  // ENC2 + MAP on ENC3, F3 = BRW on ENC3, F4 = PROB on ENC4 - the rest
  // idle; the rotate row still wins whenever PREV is held)
  uint8_t gSub = (genP && !seqOv) ? genOptionSel() : 0xFF;
  // SEQMODE + DRUM/POLY + radio on: ENC5/6 are the MONO row's gate/vel
  // knobs (live here too), ENC8 the track probability
  bool seqDrumGe = (modeBase == MODE_SEQ && modeVariant != 3 &&
                    seqTrack() != SEQ_TRACK_MONO && stepEditIsOn());
  // ENC7 = ACCENT velocity (all track types) in SEQMODE: the label/value
  // below only apply while nothing else owns that slot - the M2 pages
  // binding ENC7 (ARP INSERT, BASS TIE, LEAD DENS, SKANK TES%), the DRUM
  // page (lane lines) and any SEQ overlay (their rows win later in the
  // chain anyway); the POLY step-edit exclusion lives in seqAccentEncCtx
  bool acc7 = seqAccentEncCtx() && !arpP && !genP && !leadP && !skankP &&
              !drumP && !seqOv;
  // SEQMODE4 timing row: ENC5 is idle (gate and velocity left this variant),
  // ENC6 = NUDGE (its cell reads "<>" at rest, "<<" / ">>" while the knob
  // bends), ENC7 = BPM and ENC8 = the tempo's hundredths.  An open page keeps
  // own slots, which is what this guard list mirrors
  bool t4 = (modeBase == MODE_SEQ && modeVariant == 4 && !drumP && !genP &&
             !leadP && !harmP && !compP && !skankP && !driftP && !arpP &&
             !seqOv);
  // KEYMODE2 rows: the main chord row, or the PREV overlay row
  bool key2 = (modeBase == MODE_KEY && modeVariant == 2 && b.enc != ENC_KEY2_PREV);
  bool keyOv = (b.enc == ENC_KEY2_PREV);
  // KEYMODE4: the genre row, or its OCT/SCALE/KEY overlay
  bool key4 = (modeBase == MODE_KEY && modeVariant == 4 && b.enc == ENC_KEY4);
  bool key4Ov = (b.enc == ENC_KEY4_PREV);
  // ...or its sticky EMB menu (EMB / PLACE)
  bool key4Emb = (b.enc == ENC_KEY4_EMB);
  // ...or the M1 EDIT menu (OCT/SCALE/KEY/FSCALE/GENRE/MOOD/TOOL/STEP)
  bool key4Edit = (b.enc == ENC_KEY4_EDIT);
  // ...or the M2 TONALITY page - four banks, F1..F4 pick one
  bool key4Menu = (b.enc >= ENC_KEY4_MENU && b.enc <= ENC_KEY4_MENU4);
  // ...or a TOOL's own composition sets (its base row or one of its four
  // banks).  Viterbi's row is ENC_KEY4 itself and keeps the generator code
  bool key4SetBase = (b.enc >= ENC_KEY4_XEN && b.enc <= ENC_KEY4_MRK);
  bool key4SetBank = (b.enc >= ENC_XEN_S1 && b.enc <= ENC_MRK_S4);
  bool key4Set = key4SetBase || key4SetBank;
  uint8_t key4SetTool = key4SetBase
                      ? (uint8_t)(b.enc - ENC_KEY4_XEN + 1)
                      : key4SetBank
                      ? (uint8_t)((b.enc - ENC_XEN_S1) / 4 + 1) : 0;
  // ...or the held-step row (OCT/DEG/INV/VOICE editing ONE step)
  bool key4Step = (b.enc == ENC_KEY4_STEP);

  for (uint8_t c = 0; c < 4; c++) {
    const char *l1 = encLabel(b.enc, c);
    if (arpP && !seqOv) {
      // an armed F sub-page owns its slots; the rest keep the plain row
      int8_t slot = arpSlotAt(arpOptionSel(), c);
      if (slot >= 0) l1 = seqArpPName((uint8_t)slot);
      else if (c >= 1 && c <= 3) {
        static const char *al[4] = { "OCT", "SPAN", "SKIP", "MODE" };
        l1 = al[c];
      }
    }
    if (genP && !seqOv && c >= 1 && c <= 3) {
      static const char *gl[4] = { "OCT", "FILL", "ACC", "GLIDE" };
      l1 = gl[c];
    }
    if (leadP && !seqOv && c >= 1 && c <= 3) {
      static const char *ll[4] = { "OCT", "CONTOUR", "LOW", "RANGE" };
      l1 = ll[c];
    }
    if (harmP && !seqOv) {
      if (harmSetSelGet() == 1) {          // F2: the voicing bank owns row 1
        static const char *hv[4] = { "SHAPE", "SIZE", "VOICE", "INV" };
        l1 = hv[c];
      } else {
        static const char *hl[4] = { "GENRE", "FILL", "SRC", "HOLD" };
        l1 = hl[c];
      }
    }
    if (driftP && !seqOv) {
      static const char *const db[4] = { "OCT", "FILL", "HOW", "ANCHOR" };
      static const char *const dv[4] = { "SHAPE", "SIZE", "VOICE", "INV" };
      static const char *const df[4] = { "SPAN", "READ", "RHYTHM", "RATE" };
      uint8_t set = driftSetSelGet();
      l1 = (set == 1) ? dv[c] : (set == 2) ? df[c] : db[c];
    }
    if (drumP && !seqOv) {
      // every set names its own job: base / F1 GROOVE = the four style
      // knobs, F2 VARY = per-lane Vary amount, F3 FILL % = per-lane fill,
      // F4 MOTION % = per-lane motion.  Row 2 names the lanes of the open
      // set (line selector, 1st-half switch, Vary probability, Snare 2)
      static const char *const dl[4] = { "GENRE", "VAR", "FILL %", "MOT %" };
      static const char *const da[4] = { "KICK AMT", "SNR AMT", "HAT AMT", "PERC AMT" };
      static const char *const df[4] = { "KICK F%", "SNR F%", "HAT F%", "PERC F%" };
      static const char *const dm[4] = { "KICK MOT", "SNR MOT", "HAT MOT", "PERC MOT" };
      l1 = (drumSet == 0xFF || drumSet == 0) ? dl[c]
         : (drumSet == 1) ? da[c]
         : (drumSet == 2) ? df[c] : dm[c];
    }
    if (compP && !seqOv) {
      static const char *cl[4] = { "HITS", "---", "---", "---" };
      l1 = cl[c];
    }
    if (skankP && !seqOv) {
      static const char *kl[4] = { "TES", "MOT", "SHP", "THN" };
      l1 = kl[c];
    }
    if (key4Emb) {
      static const char *el[4] = { "EMB", "PLACE", "---", "---" };
      l1 = el[c];
    }
    if (gSub == 0) {             // F1 full page: the four option knobs
      static const char *fl[4] = { "TONES", "RNG", "LOW", "ALGO" };
      l1 = fl[c];
    } else if (gSub != 0xFF) {   // F2..F4 mod pages: which knob binds
      static const char *mOc[4] = { "---", "OCT", "MAP", "---" };
      static const char *mBr[4] = { "---", "---", "BRW", "---" };
      static const char *mPb[4] = { "---", "---", "---", "PROB" };
      l1 = (gSub == 1) ? mOc[c] : (gSub == 2) ? mBr[c] : mPb[c];
    }
    // DRUM track: the row-1 record options do not exist - keep the idle
    // "--" legend so the slot reads unbound (only the DRUM page or an
    // overlay owns this row there, both guarded above)
    if (modeBase == MODE_SEQ && (modeVariant == 1 || modeVariant == 2) &&
        seqTrack() == SEQ_TRACK_DRUM && c >= 1 && c <= 3 &&
        !seqOv && !drumP)
      l1 = "--";
    // SEQMODE3 on a DRUM track: ENC3 carries PAD instead of FOLLOW (a drum
    // track never follows), same slot, new job
    if (seq3 && seqTrack() == SEQ_TRACK_DRUM && c == 2) l1 = "PAD";
    // SEQMODE3 on a MONO+ARP track: ENC1 carries HOLD instead of OCT (the
    // incoming live chord stays latched after release)
    if (seq3 && seqTrack() == SEQ_TRACK_MONO && seqMonoType() == SEQ_MONO_ARP &&
        c == 0)
      l1 = "HOLD";
    scrCellLabel(c, l1);
    if (genOv) {
      // SHIFT/TRANS row: ENC1 = the rotation position, ENC2 = the track's
      // semitone transpose, ENC3 = per-track scale-lock (Klock), the rest
      // stay idle
      if (c == 0) snprintf(val, sizeof(val), "%u", seqGenShiftPos() + 1);
      else if (c == 1) {
        int tv = seqTrans();
        if (tv == 0) snprintf(val, sizeof(val), "0");
        else snprintf(val, sizeof(val), "%+d", tv);
      } else if (c == 2) {
        snprintf(val, sizeof(val), "%s", seqKlock() ? "ON" : "OFF");
      } else snprintf(val, sizeof(val), "");
    } else if (seqTrOv) {
      // held-step TRANS row: ENC1 = that step's offset (0 = "0")
      if (c == 0) {
        int8_t tv = stepTrAt((uint8_t)seqTrStepSelGet());
        if (tv == 0) snprintf(val, sizeof(val), "0");
        else snprintf(val, sizeof(val), "%+d", tv);
      } else snprintf(val, sizeof(val), "");
    } else if (skankStepOv) {
      // SKANK lock row: that step's override, "inherit" = the page knob
      int8_t ss = seqTrStepSelGet();
      int16_t lk = (ss >= 0) ? stepSkankLockAt((uint8_t)ss, (uint8_t)c) : -1;
      if (lk < 0) snprintf(val, sizeof(val), "inherit");
      else snprintf(val, sizeof(val), "%d", lk);
    } else if (barOv) {
      // held-bar row: ENC1 = that bar's octave, ENC2 = its semitone TRANS
      uint8_t bd = seqBarEditSel();
      if (bd > 3) bd = 3;
      if (c == 0) snprintf(val, sizeof(val), "%+d", (int)seqBarOctAt(bd));
      else if (c == 1) snprintf(val, sizeof(val), "%+d", (int)seqBarTrAt(bd));
      else snprintf(val, sizeof(val), "");
    } else if (gSub == 0) {
      // F1 full options page: ENC1 TONES, ENC2 RANGE, ENC3 LOW, ENC4 ALGO
      if (c == 0) {
        snprintf(val, sizeof(val), "%s",
                 seqGenTonesName(seqGenTonesOf(genSeq)));
      } else if (c == 1) {
        snprintf(val, sizeof(val), "%uoct", seqGenRangeOf(genSeq));
      } else if (c == 2) {
        snprintf(val, sizeof(val), "%s",
                 seqGenLowName(seqGenLowOf(genSeq)));
      } else {
        snprintf(val, sizeof(val), "%s",
                 seqGenAlgoName(seqGenAlgoOf(genSeq)));
      }
    } else if (gSub != 0xFF) {
      // F2..F4 mod pages: the selected step's value (nothing picked yet
      // reads "pick"); MAP on F2/ENC3 needs no selection
      int8_t ss = genStepSelStep();
      if (gSub == 1) {
        if (c == 1) {
          if (ss < 0) snprintf(val, sizeof(val), "pick");
          else {
            int ov = stepOctAt((uint8_t)ss);
            if (ov == 0) snprintf(val, sizeof(val), "0");
            else snprintf(val, sizeof(val), "%+d", ov);
          }
        } else if (c == 2) {
          snprintf(val, sizeof(val), "%s", seqMapName(seqMap()));
        } else snprintf(val, sizeof(val), "");
      } else if (gSub == 2) {
        if (c == 2) {
          if (ss < 0) snprintf(val, sizeof(val), "pick");
          else if (stepBrwAt((uint8_t)ss) == 0)
            snprintf(val, sizeof(val), "off");
          else snprintf(val, sizeof(val), "%u", stepBrwAt((uint8_t)ss));
        } else snprintf(val, sizeof(val), "");
      } else {
        if (c == 3) {
          if (ss < 0) snprintf(val, sizeof(val), "pick");
          else snprintf(val, sizeof(val), "%u%%", stepModPAt((uint8_t)ss));
        } else snprintf(val, sizeof(val), "");
      }
    } else if (skankP && c == 0) {
      snprintf(val, sizeof(val), "%u", skankPrm(0));         // ENC1 = TES
    } else if (skankP && c == 1) {
      snprintf(val, sizeof(val), "%u", skankPrm(1));         // ENC2 = MOT
    } else if (skankP && c == 2) {
      snprintf(val, sizeof(val), "%s",
               skankShpName(skankPrm(2)));                   // ENC3 = SHP
    } else if (skankP && c == 3) {
      snprintf(val, sizeof(val), "%u", skankPrm(3));         // ENC4 = THN
    } else if (drumP && !seqOv) {
      // DRUM page row 1 (ENC1..4): GENRE / VAR / FILL / MOT on the base row
      // and on the F1 GROOVE set, the four lane values on F2 LINES, F3
      // FILL% and F4 MOT% (the F sets move the lane knobs onto row 1, so
      // every label/value pair stays in the same column)
      if (drumSet == 0xFF || drumSet == 0) {
        if (c == 0)      snprintf(val, sizeof(val), "%s",
                                  drumGenreName(drumGenre()));
        else if (c == 1) snprintf(val, sizeof(val), "%s",
                                  drumVarName(drumVar()));
        else if (c == 2) snprintf(val, sizeof(val), "%u%%",
                                  (unsigned)drumFill());
        else             snprintf(val, sizeof(val), "%u%%",
                                  (unsigned)drumMot());
      } else if (drumSet == 1) {
        snprintf(val, sizeof(val), "%u",
                 (unsigned)drumLineVary((uint8_t)c));     // F2: VARY amount
      } else if (drumSet == 2) {
        snprintf(val, sizeof(val), "%u%%",
                 (unsigned)drumLaneFill((uint8_t)c));
      } else {
        snprintf(val, sizeof(val), "%u%%",
                 (unsigned)drumLaneMot((uint8_t)c));
      }
    } else if (modeBase == MODE_SEQ && c == 0 && !compP && !driftP &&
               !(arpP && arpSlotAt(arpOptionSel(), 0) >= 0)) {
      if (modeVariant == 4) {
        // variant 4 is the timing screen: ENC1 = the per-track swing style
        snprintf(val, sizeof(val), "%s", seqSwingStyleName(seqSwingStyle()));
      } else if (modeVariant == 3 && seqTrack() == SEQ_TRACK_MONO &&
                 seqMonoType() == SEQ_MONO_ARP) {
        snprintf(val, sizeof(val), "%s", seqArpHold() ? "ON" : "OFF"); // ENC1 = HOLD
      } else {
        snprintf(val, sizeof(val), "%d", seqOctaveShift()); // ENC1 = octave shift
      }
    } else if (modeBase == MODE_SEQ && c == 1 && modeVariant == 4 && !genP &&
               !leadP && !harmP && !compP && !skankP && !drumP && !driftP &&
               !(arpP && arpSlotAt(arpOptionSel(), 1) >= 0)) {
      // variant 4 timing screen: ENC2 = the swing amount (0..100)
      snprintf(val, sizeof(val), "%u%%", seqSwingAmt());
    } else if (modeBase == MODE_SEQ && (c == 2 || c == 3) && modeVariant == 4 &&
               !genP && !leadP && !harmP && !compP && !skankP && !drumP &&
               !driftP && !arpP) {
      // variant 4 input row: ENC3 = EXT IN mode, ENC4 = source (every page
      // owns these slots when open, so the guard mirrors the plain row)
      if (c == 2)
        snprintf(val, sizeof(val), "%s", seqExtInModeName(seqExtInMode()));
      else
        snprintf(val, sizeof(val), "%s", seqExtInSrcName(seqExtInSrc()));
    } else if (genP && c == 1) {
      snprintf(val, sizeof(val), "%u%%", seqGenFillOf(genSeq));   // ENC2
    } else if (genP && c == 2) {
      snprintf(val, sizeof(val), "%u%%", seqGenAccOf(genSeq));    // ENC3
    } else if (genP && c == 3) {
      snprintf(val, sizeof(val), "%u%%", seqGenGlideOf(genSeq));  // ENC4
    } else if (arpP && arpSlotAt(arpOptionSel(), c) >= 0) {
      uint8_t slot = (uint8_t)arpSlotAt(arpOptionSel(), c);
      snprintf(val, sizeof(val), "%s",
               seqArpPValue(slot, seqArpPOf(arpSeq, slot)));  // sub-page knob
    } else if (arpP && c == 1) {
      snprintf(val, sizeof(val), "%u",
               seqArpSpanOf(arpSeq));           // ENC2 = span (octaves)
    } else if (arpP && c == 2) {
      snprintf(val, sizeof(val), "%s",
               seqArpSkipOf(arpSeq) ? "ON" : "OFF");   // ENC3 = skip rests
    } else if (arpP && c == 3) {
      snprintf(val, sizeof(val), "%s",
               seqArpModeName(seqArpModeOf(arpSeq)));  // ENC4 = mode
    } else if (leadP && c == 1) {
      snprintf(val, sizeof(val), "%s",
               seqLeadContourName(seqLeadContourOf(leadSeq))); // ENC2 contour
    } else if (leadP && c == 2) {
      snprintf(val, sizeof(val), "%s",
               seqGenLowName(seqGenLowOf(leadSeq)));          // ENC3 = LOW
    } else if (leadP && c == 3) {
      snprintf(val, sizeof(val), "%uoct",
               seqGenRangeOf(leadSeq));                       // ENC4 = RANGE
    } else if (harmP && c == 0) {
      if (harmSetSelGet() == 1)
        snprintf(val, sizeof(val), "%s", k4HarmShapeName());  // ENC1 = shape
      else
        snprintf(val, sizeof(val), "%s", k4GenreShort());     // ENC1 = genre
    } else if (harmP && c == 1) {
      if (harmSetSelGet() == 1)
        snprintf(val, sizeof(val), "%s", k4HarmSizeName());   // ENC2 = size
      else
        snprintf(val, sizeof(val), "%u%%",
                 seqGenFillOf((uint8_t)(seqEditChannel() - 1))); // ENC2 = fill
    } else if (harmP && c == 2) {
      if (harmSetSelGet() == 1)
        snprintf(val, sizeof(val), "%uoct", k4HarmSpread());  // ENC3 = voice
      else
        snprintf(val, sizeof(val), "%s", k4HarmInputName());  // ENC3 = src
    } else if (harmP && c == 3) {
      if (harmSetSelGet() == 1)
        snprintf(val, sizeof(val), "%s", k4HarmInvName());    // ENC4 = inv
      else
        snprintf(val, sizeof(val), "%s", k4HarmHoldName());   // ENC4 = hold
    } else if (driftP && c == 0) {
      if (driftSetSelGet() == 1)
        snprintf(val, sizeof(val), "%s", driftShapeName());   // ENC1 = shape
      else if (driftSetSelGet() == 2)
        snprintf(val, sizeof(val), "%s", driftSpanName());    // ENC1 = span
      else
        snprintf(val, sizeof(val), "%d", seqOctaveShift());   // ENC1 = octave
    } else if (driftP && c == 1) {
      if (driftSetSelGet() == 1)
        snprintf(val, sizeof(val), "%s", driftSizeName());    // ENC2 = size
      else if (driftSetSelGet() == 2)
        snprintf(val, sizeof(val), "%s", driftReadName());    // ENC2 = read
      else
        snprintf(val, sizeof(val), "%u%%",
                 seqGenFillOf((uint8_t)(seqEditChannel() - 1))); // ENC2 = fill
    } else if (driftP && c == 2) {
      uint8_t set = driftSetSelGet();
      if (set == 1)
        snprintf(val, sizeof(val), "%uoct", driftSpread());   // ENC3 = voice
      else if (set == 0)
        snprintf(val, sizeof(val), "%s", driftHowName());     // ENC3 = how
      else
        snprintf(val, sizeof(val), "%s", driftRhythmName());  // ENC3 = rhythm
    } else if (driftP && c == 3) {
      uint8_t set = driftSetSelGet();
      if (set == 1)
        snprintf(val, sizeof(val), "%s", driftInvName());     // ENC4 = inv
      else if (set == 0)
        snprintf(val, sizeof(val), "%u%%", driftAnchor());    // ENC4 = anchor
      else
        snprintf(val, sizeof(val), "%u%%", driftRate());      // ENC4 = rate
    } else if (compP && c == 0) {
      int h = seqCompHits();                                  // ENC1 = hits
      if (h <= 1) snprintf(val, sizeof(val), "off");
      else snprintf(val, sizeof(val), "%d", h);
    } else if (modeBase == MODE_SEQ &&
               (modeVariant == 1 || modeVariant == 2) &&
               c >= 1 && c <= 3 &&
               seqTrack() != SEQ_TRACK_DRUM &&
               !genP && !leadP && !harmP && !compP && !skankP && !drumP &&
               !arpP) {
      // M1 step-edit row, variants 1/2: ENC2 = LISTEN (CHORD/NOTE),
      // ENC3 = PLAYBACK (GATE/RECORDED), ENC4 = OVERDUB (OFF/ON).  A DRUM
      // track has no record options - blank, like an idle slot
      if (c == 1)
        snprintf(val, sizeof(val), "%s", seqRecListenName(seqRecListen()));
      else if (c == 2)
        snprintf(val, sizeof(val), "%s",
                 seqRecPlaybackName(seqRecPlayback()));
      else
        snprintf(val, sizeof(val), "%s", seqRecOverdubName(seqRecOverdub()));
    } else if (seq3 && c == 1) {
      snprintf(val, sizeof(val), "%d", seqPatLen());      // ENC2 = steps
    } else if (seq3 && c == 2) {
      if (seqTrack() == SEQ_TRACK_DRUM) {
        snprintf(val, sizeof(val), "%s",   // DRUM: PAD = LIVE / SELECT
                 seqPadModeName(seqPadMode()));
      } else {
        static const char *folN[3] = { "OFF", "ON", "FREEZE" };
        snprintf(val, sizeof(val), "%s", folN[seqFollowMode()]);
      }
    } else if (seq3 && c == 3) {
      snprintf(val, sizeof(val), "%s",
               seqSpeedName(seqSpeedIdxOf((uint8_t)(seqEditChannel() - 1))));
    } else if (key4 && c == 0) {
      snprintf(val, sizeof(val), "%s", k4MoodStartName()); // ENC1 = MOOD START
    } else if (key4 && c == 1) {
      snprintf(val, sizeof(val), "%s", k4MoodEndName());   // ENC2 = MOOD END
    } else if (key4 && c == 2) {
      snprintf(val, sizeof(val), "%u", k4Knob(1));      // ENC3 = TENS
    } else if (key4 && c == 3) {
      snprintf(val, sizeof(val), "%u", k4Knob(2));      // ENC4 = MOTION
    } else if (key4Set) {
      // a tool's own sets: base row or one of its banks, same 32 bytes
      uint8_t slot = key4SetBase
                   ? k4SetBaseSlot(key4SetTool, c)
                   : (uint8_t)(((b.enc - ENC_XEN_S1) % 4) * 8 + c);
      snprintf(val, sizeof(val), "%s", k4SetLabel(key4SetTool, slot));
    } else if (key4Menu) {
      snprintf(val, sizeof(val), "%s",   // the open bank's value for this knob
               k4TonaLabel((uint8_t)(k4TonaBank() * 8 + c)));
    } else if (key4Edit && c == 3) {
      snprintf(val, sizeof(val), "%s",
               chordFScale() ? "ON" : "OFF");       // M1 menu ENC4 = FScale
    } else if (key4Ov && c == 3) {
      snprintf(val, sizeof(val), "%s",
               chordFScale() ? "ON" : "OFF");       // overlay ENC4 = FScale
    } else if (key4Emb && c == 0) {
      snprintf(val, sizeof(val), "%s", k4EmbModeName());  // ENC1 = EMB
    } else if (key4Emb && c == 1) {
      snprintf(val, sizeof(val), "%s", k4EmbPlaceName()); // ENC2 = PLACE
    } else if (key4Emb && c == 2) {
      snprintf(val, sizeof(val), "%u", k4Knob(5));         // ENC3 = ERA
    } else if (key4Emb && c == 3) {
      snprintf(val, sizeof(val), "%s", k4OpenName());      // ENC4 = OPEN
    } else if (key4Emb && c == 4) {
      snprintf(val, sizeof(val), "%s", k4LandName());      // ENC5 = LAND
    } else if (key4Emb) {
      snprintf(val, sizeof(val), "");                   // ENC6..8 idle
    } else if (key4Step) {
      // held-step values: the step's own OCT / degree / inversion / spread
      int8_t ss = k4StepSelGet();
      char dgs[8], ivs[8];
      bool has = (ss >= 0 &&
                  k4StepLabels((uint8_t)ss, dgs, sizeof(dgs),
                               ivs, sizeof(ivs)));
      if (!has) {
        snprintf(val, sizeof(val), "");                 // no step / empty
      } else if (c == 0) {
        int ov = stepOctAt((uint8_t)ss);                   // ENC1 = octave
        if (ov == 0) snprintf(val, sizeof(val), "0");
        else snprintf(val, sizeof(val), "%+d", ov);
      } else if (c == 1) {
        snprintf(val, sizeof(val), "%s", dgs);             // ENC2 = degree
      } else if (c == 2) {
        snprintf(val, sizeof(val), "%s", ivs);             // ENC3 = inversion
      } else {
        // ENC4 = voice: octave spread between bass and top ("close" when
        // they sit inside one octave)
        uint8_t n = 0;
        const uint8_t *nt = stepChordAt((uint8_t)ss, &n);
        uint8_t lo = 0, hi = 0;
        for (uint8_t i = 0; i < n; i++) {
          if (i == 0 || nt[i] < lo) lo = nt[i];
          if (i == 0 || nt[i] > hi) hi = nt[i];
        }
        uint8_t sp = (uint8_t)((hi - lo) / 12);
        if (sp == 0) snprintf(val, sizeof(val), "close");
        else snprintf(val, sizeof(val), "%uoct", sp);
      }
    } else if (modeBase == MODE_KEY && c == 0) {
      snprintf(val, sizeof(val), "%d", keyOctave());         // ENC1 = octave
    } else if (modeBase == MODE_KEY && c == 1) {
      snprintf(val, sizeof(val), "%s", keyScaleName());      // ENC2 = scale
    } else if (modeBase == MODE_KEY &&
               (modeVariant == 1 || modeVariant == 2 || key4Ov ||
                key4Edit) && c == 2) {
      snprintf(val, sizeof(val), "%s", keyRootName());       // ENC3 = root
    } else if (keyOv && c == 3) {
      snprintf(val, sizeof(val), "%s", chordLatch() ? "ON" : "OFF");
    } else if (key2 && c == 3) {
      snprintf(val, sizeof(val), "%s", chordFScale() ? "ON" : "OFF"); // ENC4
    } else if (modeBase == MODE_KEY && modeVariant == 1 && c == 3) {
      snprintf(val, sizeof(val), "%s", chordFScale() ? "ON" : "OFF"); // ENC4
    } else if (modeBase == MODE_KEY && modeVariant == 3 && c == 2) {
      snprintf(val, sizeof(val), "%s",      // ENC3 = ENCOD link
               chanEncLocked() ? "locked" : "free");
    } else if (modeBase == MODE_KEY && modeVariant == 3 && c == 3) {
      snprintf(val, sizeof(val), "%s",      // ENC4 = KBOARD link
               chanKeyLocked() ? "locked" : "free");
    } else if (modeBase == MODE_ENC && modeVariant != 3) {
      snprintf(val, sizeof(val), "%u", encCcValue(c));       // CC value
    } else if (modeBase == MODE_ENC) {
      motPageValue(c, val, sizeof(val));       // ENC3 = the CC MOTION page
    } else if (l1[0] == '-' && l1[1] == '-') {
      snprintf(val, sizeof(val), "");      // "--" legend: no position noise
    } else {
      snprintf(val, sizeof(val), "%ld", encPosition(c));
    }
    scrCellValue(c, val);
    // row-2 labels follow the step-edit bindings while the radio is on
    // (the idle default row would contradict the live values)
    const char* l2 = encLabel(b.enc, 4 + c);
    if (drumP && !seqOv) {
      // row 2 names the per-lane job of the open set: base = line selector,
      // F1 = Vary 1st-half switch, F2 = Vary probability, F3 FILL % = Snare 2
      // (ENC5), F4 keeps its knobs on row 1 and leaves row 2 idle
      static const char *const dln[4] = { "KICK LN", "SNARE LN", "HAT LN", "PERC LN" };
      static const char *const dh[4] = { "KICK 1ST", "SNR 1ST", "HAT 1ST", "PERC 1ST" };
      static const char *const dp[4] = { "KICK %", "SNR %", "HAT %", "PERC %" };
      if (drumSet == 0xFF) l2 = dln[c];
      else if (drumSet == 0) l2 = dh[c];
      else if (drumSet == 1) l2 = dp[c];
      else if (drumSet == 2 && c == 0) l2 = "SNARE 2";
      else l2 = "---";
    } else if (seqGe) {
      static const char* sl[4] = { "GATE", "VEL", "---", "PROB" };
      l2 = sl[c];
    } else if (seqDrumGe) {
      // the MONO row's GATE/VEL knobs, live on DRUM/POLY too (the
      // step-edit targets below override ENC5/6 when they own them)
      static const char* sl[4] = { "GATE", "VEL", "---", "PROB" };
      l2 = sl[c];
    } else if (modeBase == MODE_ENC && modeVariant != 3) {
      // ENC5..8 follow the F1..F4 CC bank in the active M3 page group
      snprintf(ccL2, sizeof(ccL2), "CC%u", encCcNum(4 + c));
      l2 = ccL2;
    }
    if (c == 2 && acc7) l2 = "ACC";         // ENC7 = accent velocity (v. 1/2)
    if (t4) {                                // SEQMODE4 timing row: no
      static const char *t4l[4] = { "--", "NUDGE", "BPM", "DEC" };
      l2 = t4l[c];                           // gate/vel, so ENC5 idle, ENC6
    }                                        // nudge, ENC7 tempo, ENC8 1/100s
    if (!drumP && modeBase == MODE_SEQ && modeVariant == 3 &&
        seqTrack() == SEQ_TRACK_DRUM && 4 + c == 6)
      l2 = "MAP";           // DRUM track, SEQMODE3 only: the kit mapping sits
                             // on the dead TYPE knob (ENC7)
    if (arpP) {                                   // arp page: sub-page slots
      int8_t slot = arpSlotAt(arpOptionSel(), (uint8_t)(4 + c));
      if (slot >= 0) l2 = seqArpPName((uint8_t)slot);
      else if (4 + c == 6) l2 = "INST";           // plain page: ENC7 = insert
    }
    if (genP && 4 + c == 6) l2 = "TIE";           // gen page: ENC7 = tie %
    if (leadP && 4 + c == 4) l2 = "CT";           // lead page: ENC5 = ct blend
    if (leadP && 4 + c == 5) l2 = "GD";           // lead page: ENC6 = gd set
    if (leadP && 4 + c == 6) l2 = "DENS";         // lead page: ENC7 = density
    if (genOv) l2 = "---";                        // SHIFT/TRANS row: idle
    if (seqTrOv) l2 = "---";                      // held-step TRANS: idle
    if (barOv) l2 = "---";                        // held-bar row: idle
    if (seqDrumGe && 4 + c == 6 && stepEditSel() == 5)
      l2 = "FX";                                  // POLY edit: ENC7 = FX type
    if (seqDrumGe && 4 + c == 6 && stepEditSel() == 6)
      l2 = "TYPE";                                // POLY edit: ENC7 = TYPE arm
    if (seqDrumGe && 4 + c <= 5 && stepEditSel() == 7)
      l2 = (c == 0) ? "SUB" : (c == 1) ? "INV" : (c == 2) ? "PAS" : "COL"; // POLY edit: ENC5-8 = EMB params
    if (seqDrumGe && 4 + c == 5 && stepEditSel() == 8)
      l2 = "RATCH";                              // DRUM edit: ENC6 = ratchet count
    if (gSub != 0xFF) l2 = "---";            // option sub-page: row 2 idle
    if (skankStepOv) {          // lock row: EXT/SUB, TES% lock, TRANS (wins
      static const char *s2[4] = { "EXT", "SUB", "TES%", "TRANS" }; // over radio)
      l2 = s2[c];
    }
    if (skankP && !seqOv) {     // SKANK page: the whole second row follows
      static const char *s2[4] = { "EXT", "SUB", "TES%", "NOT%" };
      l2 = s2[c];
    }
    scrCellLabel((uint8_t)(4 + c), l2);
    if (t4) {
      // SEQMODE4 timing row: ENC5 idle, ENC6 = NUDGE, ENC7 = BPM, ENC8 = the
      // tempo's decimals.  The DRUM ratchet arm and the POLY FX/TYPE arm
      // still own ENC6/ENC7 while engaged, so their values keep printing
      if (4 + c == 4) {
        snprintf(val, sizeof(val), "");                     // ENC5 = idle
      } else if (4 + c == 5) {
        if (seqDrumGe && stepEditSel() == 8)
          snprintf(val, sizeof(val), "%u", stepRatArmSel()); // ratchet arm
        else {
          const char* bv = (seqBendDir() < 0) ? "<<"
                           : (seqBendDir() > 0) ? ">>" : "<>";
          snprintf(val, sizeof(val), "%s", bv);             // ENC6 = nudge
        }
      } else if (4 + c == 6) {
        if (seqDrumGe && stepEditSel() == 5)
          snprintf(val, sizeof(val), "%s", stepFxSelName());   // POLY FX arm
        else if (seqDrumGe && stepEditSel() == 6)
          snprintf(val, sizeof(val), "%s", stepTypeArmName()); // POLY TYPE arm
        else
          snprintf(val, sizeof(val), "%u", seqTempo());     // ENC7 = BPM
      } else {
        snprintf(val, sizeof(val), "%02u", seqTempoDec());  // ENC8 = hundredths
      }
    } else if (!drumP && modeBase == MODE_SEQ && modeVariant == 3 &&
        seqTrack() == SEQ_TRACK_DRUM && 4 + c == 6) {
      snprintf(val, sizeof(val), "%s", drumMapName(drumMap())); // CUSTOM / GM
    } else if (drumP && !seqOv) {
      // DRUM page row 2 (ENC5..8): the base row's four lane selectors (A /
      // B / VARY / OFF); on F1 GROOVE the same row is the Vary 1st-half
      // switch of each lane (LOCKED = steps 0..7 locked, OPEN = open); on
      // F2 VARY it is the Vary probability of each lane (% per loop); on
      // F3 FILL% ENC5 is the Snare 2 knob.  F4 keeps its knobs on row 1, so
      // row 2 is idle there
      if (drumSet == 0xFF)
        snprintf(val, sizeof(val), "%s",
                 drumLineName(drumLine((uint8_t)c)));
      else if (drumSet == 0)
        snprintf(val, sizeof(val), "%s",
                 drumLineVaryHalf((uint8_t)c) ? "OPEN" : "LOCKED");
      else if (drumSet == 1)
        snprintf(val, sizeof(val), "%u%%",
                 (unsigned)drumLineVaryProb((uint8_t)c));   // F2: VARY probability
      else if (drumSet == 2 && c == 0)
        snprintf(val, sizeof(val), "%u%%",
                 (unsigned)drumSnare2());                  // F3: Snare 2
      else snprintf(val, sizeof(val), "");
    } else if (genOv) {
      snprintf(val, sizeof(val), "");              // SHIFT/TRANS row idle
    } else if (seqTrOv) {
      snprintf(val, sizeof(val), "");              // held-step TRANS idle
    } else if (barOv) {
      snprintf(val, sizeof(val), "");              // held-bar row: row 2 idle
    } else if (skankStepOv) {
      // lock row: EXT / SUB / TES% override, ENC8 = the step's TRANS
      int8_t ss = seqTrStepSelGet();
      if (c <= 2) {
        int16_t lk = (ss >= 0)
                         ? stepSkankLockAt((uint8_t)ss, (uint8_t)(c + 4))
                         : -1;
        if (lk < 0) snprintf(val, sizeof(val), "inherit");
        else if (c == 2) snprintf(val, sizeof(val), "%d%%", lk);
        else snprintf(val, sizeof(val), "%d", lk);
      } else if (c == 3) {
        int8_t tv = (ss >= 0) ? stepTrAt((uint8_t)ss) : 0;
        if (tv == 0) snprintf(val, sizeof(val), "0");
        else snprintf(val, sizeof(val), "%+d", tv);
      } else snprintf(val, sizeof(val), "");
    } else if (gSub != 0xFF) {
      snprintf(val, sizeof(val), "");        // option sub-page: idle
    } else if (acc7 && 4 + c == 6) {
      snprintf(val, sizeof(val), "%d", seqAccentVelocity()); // ENC7 = acc vel
    } else if (driftP && 4 + c == 4) {
      snprintf(val, sizeof(val), "%d%%", seqGatePct());      // ENC5 = gate %
    } else if (driftP && 4 + c == 5) {
      snprintf(val, sizeof(val), "%d", seqVelocity());       // ENC6 = velocity
    } else if (driftP && 4 + c == 7) {
      snprintf(val, sizeof(val), "%d%%", seqProbPct());      // ENC8 = probability
    } else if (arpP && arpSlotAt(arpOptionSel(), (uint8_t)(4 + c)) >= 0) {
      uint8_t slot = (uint8_t)arpSlotAt(arpOptionSel(), (uint8_t)(4 + c));
      snprintf(val, sizeof(val), "%s",
               seqArpPValue(slot, seqArpPOf(arpSeq, slot)));  // sub-page knob
    } else if (arpP && 4 + c == 4) {
      snprintf(val, sizeof(val), "%d%%", seqGatePct());   // ENC5 = gate %
    } else if (arpP && 4 + c == 5) {
      snprintf(val, sizeof(val), "%d", seqVelocity());    // ENC6 = velocity
    } else if (arpP && 4 + c == 7) {
      snprintf(val, sizeof(val), "%d%%", seqProbPct());   // ENC8 = probability
    } else if (arpP && 4 + c == 6) {
      snprintf(val, sizeof(val), "%s",
               seqArpInstName(seqArpInstOf(arpSeq)));  // ENC7 = insert mode
    } else if (genP && 4 + c == 6) {
      snprintf(val, sizeof(val), "%u%%", seqGenTieOf(genSeq));  // ENC7 tie
    } else if (leadP && 4 + c == 4) {
      snprintf(val, sizeof(val), "%u%%", seqLeadCtOf(leadSeq));  // ENC5 ct
    } else if (leadP && 4 + c == 5) {
      snprintf(val, sizeof(val), "%s",
               seqLeadGdName(seqLeadGdOf(leadSeq)));             // ENC6 gd
    } else if (leadP && 4 + c == 6) {
      snprintf(val, sizeof(val), "%u%%", seqGenFillOf(leadSeq)); // ENC7 dens
    } else if (skankP && 4 + c == 4) {
      snprintf(val, sizeof(val), "%u%%", skankPrm(4));      // ENC5 = EXT
    } else if (skankP && 4 + c == 5) {
      snprintf(val, sizeof(val), "%u%%", skankPrm(5));      // ENC6 = SUB
    } else if (skankP && 4 + c == 6) {
      snprintf(val, sizeof(val), "%u%%", skankPrm(6));      // ENC7 = TES%
    } else if (skankP && 4 + c == 7) {
      snprintf(val, sizeof(val), "%u%%", skankPrm(7));      // ENC8 = NOT%
    } else if (seq3 && 4 + c == 4) {
      snprintf(val, sizeof(val), "%u", seqInputChannel()); // ENC5 = input ch
    } else if (seq3 && 4 + c == 5) {
      snprintf(val, sizeof(val), "%s", seqTrackName());   // ENC6 = TRACK
    } else if (seq3 && 4 + c == 6 && seqTrack() == SEQ_TRACK_MONO) {
      snprintf(val, sizeof(val), "%s", seqMonoTypeName()); // ENC7 = TYPE
    } else if (seq3 && 4 + c == 6 && seqTrack() == SEQ_TRACK_POLY) {
      snprintf(val, sizeof(val), "%s", seqPolyTypeName()); // ENC7 = TYPE
    } else if (seq3 && 4 + c == 7) {
      tempoValueText(val, sizeof(val));   // ENC8 = BPM, with its hundredths
    } else if (seqGe && 4 + c == 4) {
      snprintf(val, sizeof(val), "%d%%", seqGatePct());     // ENC5 = gate
    } else if (seqGe && 4 + c == 5) {
      snprintf(val, sizeof(val), "%d", seqVelocity());      // ENC6 = vel
    } else if (seqGe && 4 + c == 6) {
      snprintf(val, sizeof(val), "");                    // ENC7 = free
    } else if (seqGe && 4 + c == 7) {
      snprintf(val, sizeof(val), "%d%%", seqProbPct());  // ENC8 = track probability
    } else if (seqDrumGe && 4 + c == 4) {
      if (stepEditSel() == 7)
        snprintf(val, sizeof(val), "");  // EMB SUB owns ENC5 (no knob)
      else
        snprintf(val, sizeof(val), "%d%%", seqGatePct());  // ENC5 = gate
    } else if (seqDrumGe && 4 + c == 5) {
      if (stepEditSel() == 8)
        snprintf(val, sizeof(val), "%u", stepRatArmSel());  // ENC6 = ratchet
      else if (stepEditSel() == 7)
        snprintf(val, sizeof(val), "");  // EMB INV owns ENC6 (no knob)
      else
        snprintf(val, sizeof(val), "%d", seqVelocity());    // ENC6 = vel
    } else if (seqDrumGe && 4 + c == 6) {
      if (stepEditSel() == 7) {
        // EMB target: show SUB/INV/PAS/COL for focused step
        static const char* embLabels[4] = { "SUB", "INV", "PAS", "COL" };
        uint8_t p = stepEmbGet(k4Focus(), c);
        if (p == 255) p = (c == 0) ? k4EmbSubProb() : (c == 1) ? k4EmbInvBias()
            : (c == 2) ? k4EmbPassAmt() : k4EmbColorAmt();
        snprintf(val, sizeof(val), "%s=%u", embLabels[c], p);
      } else {
        snprintf(val, sizeof(val), "%s",
                 stepEditSel() == 5 ? stepFxSelName()
                 : stepEditSel() == 6 ? stepTypeArmName() : ""); // ENC7
      }
    } else if (seqDrumGe && 4 + c == 7) {
      snprintf(val, sizeof(val), "%d%%", seqProbPct());  // ENC8 = track probability
    } else if (key4 && 4 + c == 4) {
      snprintf(val, sizeof(val), "%s", k4CadencePair());    // CAD
    } else if (key4 && 4 + c == 5) {
      snprintf(val, sizeof(val), "%u", k4Knob(4));          // CPX
    } else if (key4 && 4 + c == 6) {
      snprintf(val, sizeof(val), "%s", k4PhraseName());      // PHRASE
    } else if (key4 && 4 + c == 7) {
      snprintf(val, sizeof(val), "%u", k4Knob(6));          // SURP
    } else if (key4Set) {
      uint8_t slot = key4SetBase
                   ? k4SetBaseSlot(key4SetTool, (uint8_t)(4 + c))
                   : (uint8_t)(((b.enc - ENC_XEN_S1) % 4) * 8 + 4 + c);
      snprintf(val, sizeof(val), "%s", k4SetLabel(key4SetTool, slot));
    } else if (key4Menu) {
      // M2 TONALITY page: the open bank's value for ENC5..8, like the first
      // row (a mirrored slot reads the control it forwards to)
      snprintf(val, sizeof(val), "%s",
               k4TonaLabel((uint8_t)(k4TonaBank() * 8 + 4 + c)));
    } else if (key4Edit) {
      // M1 EDIT menu row 2: GENRE / MOOD / TOOL / STEP
      if (c == 0) snprintf(val, sizeof(val), "%s", k4GenreName());
      else if (c == 1) snprintf(val, sizeof(val), "%s", k4MoodName());
      else if (c == 2) snprintf(val, sizeof(val), "%s", k4ToolName());
      else snprintf(val, sizeof(val), "%s", k4StepModeName());
    } else if (key4Ov) {
      // PREV overlay row ENC5..8 = the four embellishment amounts
      if (c == 0) snprintf(val, sizeof(val), "%u", k4EmbSubProb());      // SUB
      else if (c == 1) snprintf(val, sizeof(val), "%u", k4EmbInvBias()); // INV
      else if (c == 2) snprintf(val, sizeof(val), "%u", k4EmbPassAmt()); // PAS
      else snprintf(val, sizeof(val), "%u", k4EmbColorAmt());            // COL
    } else if (key4Emb) {
      snprintf(val, sizeof(val), "");          // EMB row 2 idle
    } else if (keyOv && 4 + c == 4) {
      snprintf(val, sizeof(val), "%s", chordKeyLock() ? "ON" : "OFF");
    } else if (keyOv && 4 + c == 5) {
      snprintf(val, sizeof(val), "%s", chordPerf() ? "ON" : "OFF");
    } else if (key2 && 4 + c == 4) {
      snprintf(val, sizeof(val), "%u", chordParam(1));      // ENC5 = bass
    } else if (key2 && 4 + c == 5) {
      snprintf(val, sizeof(val), "%u", chordParam(2));      // ENC6 = spread
    } else if (key2 && 4 + c == 6) {
      snprintf(val, sizeof(val), "%u", chordParam(3));      // ENC7 = density
    } else if (key2 && 4 + c == 7) {
      snprintf(val, sizeof(val), "%s", chordLatch() ? "ON" : "OFF"); // ENC8
    } else if (modeBase == MODE_ENC && modeVariant != 3) {
      snprintf(val, sizeof(val), "%u", encCcValue(4 + c)); // CC value
    } else if (modeBase == MODE_ENC) {
      motPageValue((uint8_t)(4 + c), val, sizeof(val));     // MOTION page
    } else if (l2[0] == '-' && l2[1] == '-') {
      snprintf(val, sizeof(val), "");      // "--" legend: no position noise
    } else {
      snprintf(val, sizeof(val), "%ld", encPosition(4 + c));
    }
    scrCellValue((uint8_t)(4 + c), val);
  }

  writeLegends();
  panelLaneFromPattern();   // the lane follows the pattern the cells show
}

void drawHeaderText() {
  // SEQMODE step-edit: while an attribute target is engaged, the left
  // header slot shows it instead of the mode name (TIE/GLIDE/ACCENT on MONO,
  // STEP FX/STEP TYPE/EMBED on POLY); an open page wins over both so the
  // rebind is always visible.  Every label here is a whole word - the strip
  // is read at a glance during a set, so "PROB" is not a label
  const char* left = headerLeft;
  // ENCABLETONMODE names the Live track it is bound to in the left slot
  char liveLeft[22];
  char flavorLeft[16];   // ENCMODE4: which bank's FLAVOR menu is up
  char motLeft[26];      // ENCMODE3: the CC MOTION lane page
  if (abltOn() && modeBase == MODE_ENC) {
    if (linkTrackName()[0]) {
      snprintf(liveLeft, sizeof(liveLeft), "LIVE %.12s", linkTrackName());
    } else {
      snprintf(liveLeft, sizeof(liveLeft), "LIVE LINK");
    }
    left = liveLeft;
  }
  if (settingsOpen()) {
    left = "DEVICE SETTINGS";    // the header tap opened the settings page
  } else if (ccCfgActive()) {
    left = "CC CONFIG";          // PREV in ENCMODE3: what each knob sends
  } else if (motPageCtx()) {
    snprintf(motLeft, sizeof(motLeft), "MOTION Ch %u Lane %c",
             (unsigned)encChannel(), (char)('A' + motPageLane()));
    left = motLeft;
  } else if (modeBase == MODE_ENC && modeVariant == 4 && encFlavorHeld() < 4) {
    snprintf(flavorLeft, sizeof(flavorLeft), "F%u FLAVOR",
             (unsigned)(encFlavorHeld() + 1));
    left = flavorLeft;
  } else if (drumPageActive()) {
    left = "DRUM PATTERN";       // the drum pattern page owns the row
  } else if (genPageActive()) {
    left = "GENERATOR";          // the generator page owns the encoder row
  } else if (modeBase == MODE_KEY && modeVariant == 4 && k4Tonality() &&
             k4TonaBase()) {
    left = k4ComposeName();    // M2's base row: the current TOOL's encoders
  } else if (currentBinding().enc == ENC_KEY4_EDIT) {
    left = "EDIT";             // the M1 edit menu owns the row
  } else if (currentBinding().enc >= ENC_XEN_S1 &&
             currentBinding().enc <= ENC_MRK_S4) {
    uint8_t xb = (uint8_t)(currentBinding().enc - ENC_XEN_S1);
    left = k4SetBankNameAt((uint8_t)(xb / 4 + 1), (uint8_t)(xb % 4));
  } else if (currentBinding().enc >= ENC_KEY4_MENU &&
             currentBinding().enc <= ENC_KEY4_MENU4) {
    left = k4TonaBankName();    // the M2 page owns the row: which bank
  } else if (arpPageActive()) {
    left = arpOptionName(arpOptionSel());   // ARP / ARP ORDER .. ARP OPTIONS
  } else if (strumFRowActive()) {
    left = "STRUM ADDS";        // strum ADDS row: the F row edits colors
  } else if (stepEditActive()) {
    static const char* ed[4] = { "TIE", "GLIDE", "ACCENT", "PROBABILITY" };
    if (stepEditSel() == 5) left = "STEP FX";
    else if (stepEditSel() == 6) left = "STEP TYPE";
    else if (stepEditSel() == 7) left = "EMBED";
    else if (stepEditSel() == 8) left = "RATCHET";
    else left = ed[stepEditSel() - 1];
  }
  // A transient message owns the whole strip; the persistent one (the KEY4
  // progression) sits on the right and yields room to the left label.  The
  // drawing layer does the fitting, because that strip is 128 px on the OLED
  // and 480 px on the panel
  const char* right = "";
  bool transient = false;
  if (headerActive && headerText[0]) {
    right = headerText;
    transient = true;
  } else if (headerStickOn && headerStick[0]) {
    right = headerStick;
  }
  scrHeader(left, right, transient);
  // the panel keeps the persistent note in its own slot: a temporary message
  // has the info stripe, so the progression no longer disappears for 2.5 s
  // on every knob turn in KEYMODE4
  scrHeaderNote(headerStickOn && headerStick[0] ? headerStick : "");

  // the panel's mode row follows the active family (no-op on the OLED)
  scrModeRow(modeBase == MODE_NONE ? SCR_MODE_NONE : (uint8_t)(modeBase - 1));
}

void headerSetLeft(const char* text) {
  strncpy(headerLeft, text, sizeof(headerLeft) - 1);
  headerLeft[sizeof(headerLeft) - 1] = '\0';
  drawHeaderText();
}

// top strip only: the left slot tracks state that can change without a
// mode switch (ARP page closed, radio target reset on a channel change)
void refreshHeader() {
  drawHeaderText();
}

void headerShow(const char* name) {
  strncpy(headerText, name, sizeof(headerText) - 1);
  headerText[sizeof(headerText) - 1] = '\0';
  headerDeadline = millis() + HEADER_MS;
  headerActive = true;
  drawHeaderText();
}

// the one announcement shape: a full parameter name, then its value.
// Every knob, switch and page in the firmware goes through here, so the
// strip can never drift back into "klock ON" / "mot 30%" codes
void headerAnnounce(const char* name, const char* value) {
  char buf[sizeof(headerText)];
  snprintf(buf, sizeof(buf), "%s %s", name, value ? value : "");
  headerShow(buf);
}

void headerAnnounceInt(const char* name, int value, const char* suffix) {
  char buf[sizeof(headerText)];
  snprintf(buf, sizeof(buf), "%s %d%s", name, value, suffix ? suffix : "");
  headerShow(buf);
}

void tempoValueText(char* out, size_t n) {
  if (!out || !n) return;
  snprintf(out, n, "%u,%02u", seqTempo(), seqTempoDec());
}

void headerSetStick(const char* text) {
  strncpy(headerStick, text, sizeof(headerStick) - 1);
  headerStick[sizeof(headerStick) - 1] = '\0';
  headerStickOn = headerStick[0] != '\0';
  drawHeaderText();
}

void headerStickClear() {
  if (!headerStickOn) return;
  headerStickOn = false;
  headerStick[0] = '\0';
  drawHeaderText();
}

void headerHide() {
  if (!headerActive) return;
  headerActive = false;
  drawHeaderText();
}

void displayMarkDirty() {
  refreshHeader();
  refreshMainScreen();
}

void initDisplay() {
  scrBegin();               // panel or strip up, drawing surface cleared
  refreshMainScreen();      // the first draw reads the restored knob values
  refreshHeader();
  displayUpdate();
}

// Bring-up report: the reset reason, the bring-up stage the previous boot
// died in, the failure count, the heap and what the hardware layer found, in
// the cells every mode uses.  It bypasses refreshMainScreen() on purpose:
// none of the firmware's mode or track state is up when it is drawn.
//
// The page also keeps its bottom-right corner for the maker's mark, which turns
// while bring-up runs (scrBootLogo*): on the panel the boot takes seconds, and a
// page that only changes per stage reads as a hung board.  The mark is taller
// than the legend band, so it covers the lane and the info stripe above it too.
void displayShowBoot(bool safeMode, const char* reset, const char* stage,
                     const char* boots, const char* heap, const char* devices,
                     const char* note) {
  clearMainScreen();
  scrHeader("BOOT", note ? note : "", true);
  scrModeRow(SCR_MODE_NONE);

  scrCellLabel(0, "RESET");
  scrCellValue(0, reset ? reset : "--");
  scrCellLabel(1, "LAST STAGE");
  scrCellValue(1, stage ? stage : "--");
  scrCellLabel(2, "FAILED BOOTS");
  scrCellValue(2, boots ? boots : "0");
  scrCellLabel(3, "FREE HEAP");
  scrCellValue(3, heap ? heap : "--");
  scrCellLabel(4, "MPR121 PADS");
  scrCellValue(4, devices ? devices : "--");
  scrCellLabel(5, "STATE");
  scrCellValue(5, safeMode ? "SAFE" : "normal");
  scrCellLabel(6, "STEP");
  scrCellValue(6, note ? note : "");
  scrCellLabel(7, "SAFE MODE");
  scrCellValue(7, safeMode ? "2 failed boots" : "after 2 fails");

  // the legend band stays empty: bring-up has no controls, and the panel's
  // legend strip is the control row of a running mode - except its corner,
  // which the turn of the mark fills for as long as the load lasts
  scrUpdate();
  scrBootLogoShow();
  bootPageUp = true;
}

// A channel switch changes what every cell means - and two tracks of the same
// type can sit on the same knob values, so the per-cell string comparison in
// refreshMainScreen() cannot be relied on to notice the switch.  Tracking the
// channel here, once per loop, covers every way the focus moves (the channel
// pads, the KEYMODE3 link, an undo or a paste that lands on another track, a
// restored session) instead of only the paths that refresh by hand.
static uint8_t shownChannel = 0;

static void channelFollow() {
  const uint8_t ch = seqEditChannel();
  if (shownChannel == 0) {     // first pass: initDisplay() has drawn this one
    shownChannel = ch;
    return;
  }
  if (ch == shownChannel) return;
  shownChannel = ch;
  scrClear();            // every region is stale: it is another track's page
  refreshMainScreen();
  refreshHeader();
}

void displayUpdate() {
  channelFollow();   // another track: repaint the page, not just what differs
  panelChrome();   // the lane's playhead and the header's status follow the step
  if (headerActive && (long)(millis() - headerDeadline) >= 0) {
    headerHide();
  }
  scrUpdate();   // OLED: one page per call; panel: only the dirty regions
  // The mark goes on last: it is wider than the legend band and covers cells
  // and lane chips, so a region repaint in the same pass would otherwise cut
  // a wedge out of it until its next frame.
  if (bootPageUp) scrBootLogoStep();   // still loading: the mark keeps turning
}
