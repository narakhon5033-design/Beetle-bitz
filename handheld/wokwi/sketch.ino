// Beetle Bitz pin test for Wokwi.
// The screen here is a square ILI9341, standing in for the round GC9A01:
// both use the same SPI wires (SCK, MOSI, DC, CS, backlight).
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

#define PIN_TFT_SCK 6
#define PIN_TFT_MOSI 7
#define PIN_TFT_CS 10
#define PIN_TFT_DC 2
#define PIN_TFT_BL 8
#define PIN_BUZZER 1
#define PIN_SHAKE 9
const int BTN[3] = {3, 4, 5};
const char *NAME[3] = {"A", "B", "C"};

Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC, -1);
int shakes = 0;

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 3; i++) pinMode(BTN[i], INPUT_PULLUP);
  pinMode(PIN_SHAKE, INPUT_PULLUP);
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, HIGH);
  SPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.begin();
  tft.fillScreen(0x9F13);  // light green
  tft.fillCircle(120, 160, 110, ILI9341_BLACK);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(52, 120);
  tft.print("BEETLE BITZ");
  tft.setTextSize(1);
  tft.setCursor(62, 150);
  tft.print("press A, B, C or SHAKE");
  Serial.println("Beetle Bitz pin test ready");
}

void loop() {
  static bool last[4] = {true, true, true, true};
  for (int i = 0; i < 4; i++) {
    int pin = i < 3 ? BTN[i] : PIN_SHAKE;
    bool up = digitalRead(pin);
    if (!up && last[i]) {
      tone(PIN_BUZZER, 600 + i * 300, 60);
      if (i == 3) shakes++;
      tft.fillRect(40, 175, 160, 40, ILI9341_BLACK);
      tft.setTextSize(3);
      tft.setCursor(60, 180);
      if (i < 3) {
        tft.print("BTN ");
        tft.print(NAME[i]);
      } else {
        tft.print("SHAKE ");
        tft.print(shakes);
      }
      Serial.printf("pressed %s (GPIO %d)\n", i < 3 ? NAME[i] : "SHAKE", pin);
    }
    last[i] = up;
  }
  delay(10);
}
