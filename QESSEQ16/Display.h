#pragma once

#include <Arduino.h>

// Display content layer.
//
// Every screen in this firmware is described in the OLED's vocabulary: a
// header strip, eight knob cells (four per row), and nine control-legend
// slots.  The drawing itself lives behind Screen.h, so the same content runs
// on the Teensy's 128x64 SSD1306 and on the SC01 Plus 480x320 panel - the
// latter with a header (name + the persistent note), a step lane, one card of 4x2
// cells at 117x65, a help row whose right side carries the temporary message,
// and a 3 + 3 + 4 legend, plus CC dials.  The step lane is panel-only:
// scrStepLane() is a no-op on the 128x64 strip.

#define HEADER_MS   2500

void initDisplay();
void headerSetLeft(const char* text);           // permanent, top-left (e.g. mode)
void headerShow(const char* name);              // temporary, info stripe's right side, HEADER_MS
// "<Parameter> <value>" - the temporary strip names WHAT changed and its
// value in full words, so no knob turn is silent and no message is a code
// ("Pattern Length 16", not "LEN 16").  Too-wide text is pinned left, so the
// start of a message is always readable
void headerAnnounce(const char* name, const char* value);
void headerAnnounceInt(const char* name, int value, const char* suffix = "");
// The tempo as every readout prints it: the whole BPM and its hundredths
// ("120,87") in one run, so SEQMODE3's cell and header agree with the fraction
// SEQMODE4's DEC knob sets - and with what the clock is actually running.
// At a whole tempo it reads "120,00", never a bare 120 that hides the fraction
void tempoValueText(char* out, size_t n);
void headerSetStick(const char* text);          // persistent, right side (KEY4 progression)
void headerStickClear();                        // erase the persistent right text
void headerHide();                              // erase temporary right text now
void clearHeader();                  // erase the header band
void clearMainScreen();              // erase the knob cells + the legend band
void refreshMainScreen();            // redraw encoder/control grids (changed cells only)
void refreshHeader();                // redraw the top strip (mode/ARP/radio)
void displayMarkDirty();             // redraw everything
void displayUpdate();                // call every loop: timeout + push changes

// Bring-up report: the cells name the reset reason, the last bring-up stage
// reached, how many boots in a row failed and the free heap, so a board that
// resets tells you where it died on the panel itself.  Available before any
// of the firmware's state is up (it bypasses refreshMainScreen()).
void displayShowBoot(bool safeMode, const char* reset, const char* stage,
                     const char* boots, const char* heap, const char* devices,
                     const char* note);
