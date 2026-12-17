<!-- section moved from the old README; edit freely -->
_Docs home: [Teensy2048](README.md) · [Cheat sheet](cheatsheet.md) · [Glossary](glossary.md)_

# Building & Flashing

1. Install Teensyduino (Arduino IDE or VS Code + PlatformIO)
2. Install libraries: FastLED, U8g2, Encoder, Adafruit_MPR121, uClock
3. Open `QESSEQ16.ino`
4. Select **Teensy 4.1**, **USB Type: MIDI**
5. Compile & upload

**arduino-cli** — no IDE, no copy step, works on the checked-out tree. The target
follows `Config.h`, so pick the matching FQBN:

```sh
# shipped configuration: SC01 panel (use_SC01Plus, ESP32-S3)
CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
"$CLI" compile --fqbn "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc" \
  --libraries "$HOME/Documents/Arduino/libraries,$HOME/Documents/Arduino/Arduino maison/libraries" \
  --build-path /tmp/sc01build .

# original target: Teensy 4.1 (use_Teensy)
"$CLI" compile --fqbn "teensy:avr:teensy41:usb=midi,speed=600" \
  --libraries "$HOME/Documents/Arduino/libraries,$HOME/Documents/Arduino/Arduino maison/libraries" \
  --build-path "${TMPDIR:-/tmp}/t2048build" .
```

Both commands pass the two library roots that hold the five required libraries
(sketchbook `~/Documents/Arduino/libraries` plus `~/Documents/Arduino/Arduino maison/libraries`).
To flash, add `upload --input-dir <build path> --port <port>` and take the port from
`arduino-cli board list` (the Teensy appears as `usb:…`; the SC01 as its ESP32-S3 port).

Last SC01 build (2026-12-17): 817547 B flash (62 %), 214516 B RAM (65 %), 113164 B free
for locals.

Because USB Type is MIDI the board has no serial tty: it appears only under
"Teensy Ports" (`usb:…`), and a `/dev/cu.usbmodem*` port left over from an older
non-MIDI build disappears after flashing — that is success, not a disconnect.

`tools/header_lint.py` guards the OLED header text: it fails on any
`headerShow()`/`headerAnnounce()` message wider than the 21-character band and on
the shorthand codes the strip must not use again (`PROB`, `mot`, `klock`, `GNR8`,
…), and it lists the snprintf-built messages whose worst case would overflow.
Run it after touching a message (exit status 1 = findings).

`tools/drum_vary_test.cpp` is the host check for the DRUM page's VARY lane mode:
`clang++ -std=c++11 -O1 tools/drum_vary_test.cpp -o /tmp/drum_vary_test && /tmp/drum_vary_test`.
It runs the seeded chop generator (`DrumVary.h`) against the real style tables
(`DrumTables.h`) and pins the line A base (VARY 0 = line A, line B unused), the
anchors (locked first-half steps 0..7 with the switch off, and the lowercase
core hits of line A on KICK / SNARE always), the snare gap (an added snare
hit keeps 2 clear steps in the looping line; copy moves land on the nearest
clear step; ROLL blocked on SNARE; added snares survive Snare 2 at 100 %), all
seven moves being
legal on the unlocked non-anchor steps, a legal 16/32/64-step bar length, the
pass-through at 0, that a lane never goes silent, that a seed always gives the
same line, the lowercase added hits, the Snare 2 filter (`drumSnareThin`,
a close pair 1 or 2 steps apart, checked against kept hits), and the per-loop
chops (the alt seeds) with the same anchors.

**No-compile fallback** — an image built elsewhere can be flashed without the toolchain: drag `QESSEQ16.ino.hex` onto the Teensy Loader window and press its button, or `teensy_loader_cli -mmcu=imxrt1062 -w QESSEQ16.ino.hex -v`. The loader only writes bytes, it does not build, so the `.hex` must come from the commit you mean to run. This also needs the board on a USB port of the machine running the command: a cloud/remote session can compile and lint the tree but has no USB, so the flash itself always happens on the local checkout.
