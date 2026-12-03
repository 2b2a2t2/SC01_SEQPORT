# SC01 SEQPORT — Agent rules

Firmware for the SC01 Plus panel and the Teensy 4.1 build it came from: a 16-track
MIDI sequencer on touch pads, eight encoders, a display and WS2812 LEDs, driven over
USB-MIDI (plus a notes-only 5-pin DIN input). This checkout is
`SC01_SEQPORT/QESSEQ16` — sketch `QESSEQ16.ino` — sharing every line above the
hardware layer with the original Teensy build (see `PORT_NOTES.md`).

Architecture, modes and workflows are documented in `docs/` (start at
`docs/README.md`) — treat that tree as the reference and keep it updated when behavior
changes. `README.md` is the one-page landing page. The docs still carry the project's
original name, *Teensy2048*: that is the same firmware.

## Backlog workflow (docs/TODO.md)

`docs/TODO.md` is the single source of truth for bugs, tuning work and feature ideas.
It persists across sessions — never rely on chat memory for tasks.

- **Before feature or bug work**: read `docs/TODO.md`.
- **User reports a bug / tuning issue**: append it to `Active — tuning & bug hunt`.
- **User mentions an idea** (even in passing): append it to `Backlog` or
  `Parking lot` immediately — do not let it drop.
- **Item finished**: tick the checkbox and move it to `Done`.
- **Freeze rule**: do not start work from `Backlog` while `Active` has open items,
  unless the user explicitly overrides.
- Doc wording, page structure and the rules for what goes where are in
  `docs/style-guide.md` — this checkout has no `CLAUDE.md`, so that guide plus this
  file are the written rules.

## Hardware target (Config.h)

`Config.h` carries one switch: uncomment **exactly one** of `use_Teensy` and
`use_SC01Plus` (the checkout ships with `use_SC01Plus` selected). Both, or neither,
stops the build with an `#error`.

- `use_Teensy` — Teensy 4.1, SSD1306 128x64, quadrature encoders, IRQ-driven MPR121,
  42 WS2812s on pin 6.
- `use_SC01Plus` — ESP32-S3, ST7796 480x320 through `ScreenPanel.cpp`, AS5600 knobs
  behind a TCA9548A mux, polled MPR121, 50 WS2812s on pin 12.

The hardware layer is `Display.cpp` + `Screen.h` with `ScreenOled.cpp` /
`ScreenPanel.cpp`, plus `Encoders`, `TouchChips`, `Buttons`, `Settings` and
`UsbMidiShim`; `PORT_NOTES.md` records what the port changed (pad/LED mapping, device
settings page, the uClock 2.3.0 microsecond-timer shim) and what is left. Everything
else is shared code: keep both targets compiling, and draw through the `Screen.h`
interface so a change to the 480x320 layout never has to touch the 128x64 one.

## Build & flash

Work in the local checkout `~/Desktop/SC01_SEQPORT` (branch `main`), not in a scratch
copy — it is the source of truth. This machine has the toolchain: `arduino-cli` from the
Arduino IDE bundle, cores `teensy:avr 1.62.0` and `esp32:esp32 3.3.11`, libraries in
`~/Documents/Arduino/libraries` and `~/Documents/Arduino/Arduino maison/libraries`. No
board is attached, so it can compile and lint but **cannot flash** — never report an
upload that was not performed.

**SC01 target (the shipped configuration)**: `tools/fw.sh` is Teensy-only, so compile
the ESP32-S3 FQBN directly:

```sh
CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
"$CLI" compile --fqbn "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc" \
  --libraries "$HOME/Documents/Arduino/libraries,$HOME/Documents/Arduino/Arduino maison/libraries" \
  --build-path /tmp/sc01build .
```

Last run 2026-12-03: exit 0 — 744283 B flash (56 %), 234052 B RAM (71 %), 93628 B free
for locals. The log prints in French on this machine (`Le croquis utilise …`).

**Teensy target (only with `use_Teensy`)**: `./tools/fw.sh build` or
`./tools/fw.sh upload` (FQBN `teensy:avr:teensy41:usb=midi,speed=600`). The script
finds the CLI, the library roots, the build dir and the **Teensy port**
(`arduino-cli board list`, `usb:…`) itself; overrides are `ARDUINO_CLI`, `T2048_LIBS`
(colon-separated), `T2048_BUILD`, `T2048_PORT`.

- USB Type MIDI exposes no serial tty: the board appears only under *Teensy Ports*, and
  a `/dev/cu.usbmodem*` left over from an older non-MIDI build disappears after
  flashing — that is success, not a disconnect.
- **No-compile fallback**: a `QESSEQ16.ino.hex` built from the exact commit can be
  written with the Teensy Loader, or
  `teensy_loader_cli -mmcu=imxrt1062 -w QESSEQ16.ino.hex -v`.
- **There is no test suite** — verification is compiling plus on-hardware behaviour.
  After edits, at minimum compile the target you touched. `./tools/header_lint.py` is
  the one automated guard: it fails (exit 1) on a `headerShow()` / `headerAnnounce()`
  message wider than the 21-character band and on the shorthand codes the strip must
  not use (`PROB`, `mot`, `klock`, `GNR8`, …), and lists snprintf-built messages whose
  worst case overflows. Run it after touching a header message; its `note wide:` lines
  are information, not findings.

## Conventions

- Modules are flat `.h/.cpp` pairs in the sketch folder; responsibilities are listed in
  `docs/architecture.md` ("Module Overview").
- Mode/binding changes: `Bindings.cpp` table + `Events.cpp` dispatch + encoder labels in
  `Display.cpp` (see `docs/extending.md`).
- EEPROM layout changes must stay backward-tolerant — blank `0xFF` means defaults, and
  a grown block needs its size cascade and marker byte — see the save blocks in
  `Keyboard.cpp` and `Events.cpp`, and the map in `docs/architecture.md`.
- Keep the docs in sync with user-visible changes: the page that describes the
  behaviour, `docs/status.md`, `CHANGELOG.md`, and the map in `README.md` if a page
  moved. Follow `docs/style-guide.md`.
- RAM is the real ceiling (about 93 KB of locals left on the SC01 build, about 18 KB on
  Teensy per `PORT_NOTES.md`): measure before adding a 16-channel table.
- **`Remote Scripts/` is not in this checkout** (neither are the phone-app `Tap/`
  scripts). If they are restored they stay verbatim, because the companion app loads
  those same files — fix bridge behaviour in the firmware or in the docs instead.
- `genre_data.h` is **generated** by `tools/genre_data/generate.py` (method in
  `GENRE_DATA.md`, counts in `tools/genre_data/results.json`) — never edit it by hand;
  the Python corpora under `tools/genre_data/` are research data, not firmware.
