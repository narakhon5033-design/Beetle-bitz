// Pin map for the prototype: ESP32-C3 SuperMini + 1.28" GC9A01 round display.
// See handheld/docs/BUILD.th.md for the wiring diagram.
#pragma once

// Display (SPI)
#define PIN_TFT_SCK 6
#define PIN_TFT_MOSI 7
#define PIN_TFT_CS 10
#define PIN_TFT_DC 2
#define PIN_TFT_RST -1  // tie the display RST pin to 3V3
#define PIN_TFT_BL 8    // backlight (BLK). Shares the SuperMini's blue LED.

// Buttons (to GND). GPIO 0-5 are the only pins that can wake the ESP32-C3
// from deep sleep, so the buttons live there.
#define PIN_BTN_A 3
#define PIN_BTN_B 4
#define PIN_BTN_C 5

// Shake (vibration) switch, e.g. SW-18010P, between this pin and GND.
// It closes for a moment on every shake; each pulse charges battle power.
// GPIO 9 is also the SuperMini's BOOT button: pressing BOOT counts as a shake,
// which is harmless.
#define PIN_SHAKE 9

// Battery voltage through a 100k/100k divider
#define PIN_BAT_ADC 0

// Piezo buzzer
#define PIN_BUZZER 1

// Link cable, 3.5 mm TRS jack: tip, ring, sleeve = GND.
// Put a 1k resistor in series on tip and ring.
#define PIN_LINK_TIP 21
#define PIN_LINK_RING 20
#define LINK_BAUD 57600

// Power behaviour
#define SCREEN_TIMEOUT_MS 30000
#define WAKE_EVERY_MIN 15  // background check for hungry / sick beetles
