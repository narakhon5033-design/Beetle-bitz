# Beetle Bitz Handheld

A pocket version of Beetle Bitz for an ESP32-C3 with a 1.28" round GC9A01
display and three buttons. It plays offline: raise a larva on different foods,
watch it pupate and become an adult that keeps the stats it earned, train it
with a timing mini-game, and fight 3 vs 3 slot-reel battles in the arena or
against a friend's device (wireless or over a 3.5 mm cable). Beetles that die
go into the encyclopedia with their dates, cause and stats.

- **Thai build guide (shopping list, wiring, battery, updating):** [docs/BUILD.th.md](docs/BUILD.th.md)
- **Web updater:** `web/handheld/` (served at `/handheld/` by Firebase Hosting)

## Layout

| Path | What |
| --- | --- |
| `src/core/` | Game logic and screens. No hardware calls, so it also runs on a PC. |
| `src/main.cpp` | ESP32 glue: display, buttons, buzzer, deep sleep, saves, link. |
| `src/gc9a01.h` | Small display driver (no third-party library). |
| `src/hw_config.h` | Pin map. |
| `host/` | Desktop test build: rule checks, a two-device link battle with packet loss, screenshots. |
| `tools/build-firmware.sh` | Builds with arduino-cli and copies binaries to the web updater. |

## Build

```bash
cd handheld/host && make test          # rules + screenshots in host/out/
cd handheld && pio run                 # firmware with PlatformIO
handheld/tools/build-firmware.sh       # or with arduino-cli, refreshes web/handheld/firmware
```

Firmware was built against Arduino-ESP32 2.0.17. It has not been tested on
real hardware yet.
