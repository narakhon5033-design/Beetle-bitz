// Beetle Bitz handheld firmware for ESP32-C3 + GC9A01 round display.
#include <Arduino.h>
#include <Preferences.h>
#include <esp_sleep.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <sys/time.h>
#include "core/app.h"
#include "gc9a01.h"
#include "hw_config.h"

using namespace bb;

static GC9A01 tft;
static uint16_t frameBuf[SCREEN * SCREEN];  // 115 KB, byte-swapped RGB565
static World world;
static Preferences prefs;
RTC_DATA_ATTR static uint8_t lastAlerts = 0;  // survives deep sleep

struct FrameGfx : Gfx {
  void fillRect(int x, int y, int w, int h, uint16_t c) override {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN) w = SCREEN - x;
    if (y + h > SCREEN) h = SCREEN - y;
    if (w <= 0 || h <= 0) return;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    for (int yy = y; yy < y + h; yy++) {
      uint16_t *row = frameBuf + yy * SCREEN + x;
      for (int i = 0; i < w; i++) row[i] = sw;
    }
  }
};
static FrameGfx gfx;

// Wireless link: ESP-NOW broadcast packets, locked to the first device that
// answers. The radio is only switched on during a link battle.
static uint8_t airBuf[256];
static volatile uint16_t airHead = 0, airTail = 0;
static uint8_t airPeer[6];
static volatile bool airLocked = false;

static void onAirRecv(const uint8_t *mac, const uint8_t *data, int len) {
  if (airLocked && memcmp(mac, airPeer, 6) != 0) return;  // someone else's game
  if (!airLocked) {
    memcpy(airPeer, mac, 6);
    airLocked = true;
  }
  for (int i = 0; i < len; i++) {
    uint16_t next = (airHead + 1) % sizeof(airBuf);
    if (next == airTail) break;  // full
    airBuf[airHead] = data[i];
    airHead = next;
  }
}

// Shake switch: count its pulses, ignoring contact bounce under 8 ms.
static volatile uint16_t shakePulses = 0;
static volatile uint32_t lastShakeUs = 0;
static void IRAM_ATTR onShake() {
  uint32_t t = micros();
  if (t - lastShakeUs > 8000) {
    shakePulses++;
    lastShakeUs = t;
  }
}

struct DevicePlatform : Platform {
  uint16_t shakeCount() override { return shakePulses; }
  bool linkOn = false;
  uint32_t now() override { return (uint32_t)time(nullptr); }
  void setTime(uint32_t t) override {
    timeval tv = {(time_t)t, 0};
    settimeofday(&tv, nullptr);
  }
  // Buzzer on LEDC channel 0 (timer 0): the duty sets the loudness, and
  // loop() stops the note. Backlight on channel 2 (timer 1), PWM dimmed.
  uint8_t vol = 3;
  uint32_t beepEnd = 0;
  void beep(uint16_t f, uint16_t ms) override {
    static const uint16_t DUTY[4] = {0, 12, 80, 512};  // of 1023
    if (!vol) return;
    ledcSetup(0, f, 10);
    ledcAttachPin(PIN_BUZZER, 0);
    ledcWrite(0, DUTY[vol & 3]);
    beepEnd = millis() + ms;
  }
  void beepTick() {
    if (beepEnd && (int32_t)(millis() - beepEnd) >= 0) {
      ledcWrite(0, 0);
      beepEnd = 0;
    }
  }
  void setVolume(uint8_t l) override { vol = l > 3 ? 3 : l; }
  void setBrightness(uint8_t l) override {
    static const uint8_t DUTY[6] = {0, 20, 50, 100, 170, 255};
    ledcSetup(2, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, 2);
    ledcWrite(2, DUTY[l > 5 ? 5 : l]);
  }
  uint32_t random32() override { return esp_random(); }
  void save(const World &w) override { prefs.putBytes("world", &w, sizeof(World)); }
  int batteryPercent() override {
    uint32_t mv = analogReadMilliVolts(PIN_BAT_ADC) * 2;  // 100k/100k divider
    int pct = (int)((mv - 3300) * 100 / 900);              // 3.3 V empty, 4.2 V full
    if (mv < 3300) pct = 0;
    return pct > 100 ? 100 : pct;
  }
  bool charging() override { return analogReadMilliVolts(PIN_BAT_ADC) * 2 > 4250; }
  // Both links start together: the radio and the 3.5 mm cable. Once the
  // radio hears the other device it is used; until then the cable is read.
  // Packets go out on both, and the game ignores the duplicates.
  void linkBegin(bool host, bool) override {
    linkOn = true;
    airHead = airTail = 0;
    airLocked = false;
    WiFi.mode(WIFI_STA);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
    esp_now_init();
    esp_now_register_recv_cb(onAirRecv);
    esp_now_peer_info_t peer = {};
    memset(peer.peer_addr, 0xFF, 6);
    peer.channel = 1;
    peer.encrypt = false;
    esp_now_add_peer(&peer);
    // Host talks on the tip and listens on the ring, the guest the other way
    // round, so a straight TRS cable works.
    int tx = host ? PIN_LINK_TIP : PIN_LINK_RING;
    int rx = host ? PIN_LINK_RING : PIN_LINK_TIP;
    Serial1.begin(LINK_BAUD, SERIAL_8N1, rx, tx);
  }
  void linkEnd() override {
    if (!linkOn) return;
    esp_now_deinit();
    WiFi.mode(WIFI_OFF);
    Serial1.end();
    pinMode(PIN_LINK_TIP, INPUT);
    pinMode(PIN_LINK_RING, INPUT);
    linkOn = false;
  }
  int linkRead(uint8_t *buf, int max) override {
    if (!linkOn) return 0;
    int n = 0;
    if (airLocked) {
      while (n < max && airTail != airHead) {
        buf[n++] = airBuf[airTail];
        airTail = (airTail + 1) % sizeof(airBuf);
      }
      while (Serial1.available()) Serial1.read();  // radio wins, drop the cable copy
      return n;
    }
    while (n < max && Serial1.available()) buf[n++] = (uint8_t)Serial1.read();
    return n;
  }
  void linkWrite(const uint8_t *buf, int n) override {
    if (!linkOn) return;
    static const uint8_t bcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    esp_now_send(bcast, buf, n);  // the game protocol resends lost packets
    Serial1.write(buf, n);
  }
};
static DevicePlatform plat;
static App app(world, plat);

static const uint8_t BTN_PINS[3] = {PIN_BTN_A, PIN_BTN_B, PIN_BTN_C};
static uint8_t btnState = 0;
static uint32_t btnChanged[3] = {0, 0, 0};

static uint8_t readButtons() {
  uint8_t pressed = 0;
  uint32_t ms = millis();
  for (int i = 0; i < 3; i++) {
    bool down = digitalRead(BTN_PINS[i]) == LOW;
    bool was = btnState & (1 << i);
    if (down != was && ms - btnChanged[i] > 25) {  // debounce
      btnChanged[i] = ms;
      if (down) {
        btnState |= (1 << i);
        pressed |= (1 << i);
      } else {
        btnState &= ~(1 << i);
      }
    }
  }
  return pressed;
}

static void loadWorld() {
  size_t n = prefs.getBytesLength("world");
  if (n > 0 && n <= sizeof(World)) prefs.getBytes("world", &world, n);
  // an older save (before the ZIP box and the bag) is upgraded in place
  if (n == 0 || n > sizeof(World) || !worldLoad(world, (uint32_t)n)) worldInit(world, plat.now());
}

static void goToSleep() {
  plat.linkEnd();
  plat.save(world);
  ledcWrite(0, 0);
  ledcDetachPin(PIN_TFT_BL);
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);
  tft.sleep(true);
  uint64_t mask = 0;
  for (int i = 0; i < 3; i++) {
    gpio_pullup_en((gpio_num_t)BTN_PINS[i]);
    gpio_pulldown_dis((gpio_num_t)BTN_PINS[i]);
    mask |= 1ULL << BTN_PINS[i];
  }
  esp_deep_sleep_enable_gpio_wakeup(mask, ESP_GPIO_WAKEUP_GPIO_LOW);
  esp_sleep_enable_timer_wakeup((uint64_t)WAKE_EVERY_MIN * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  for (int i = 0; i < 3; i++) pinMode(BTN_PINS[i], INPUT_PULLUP);
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);
  pinMode(PIN_SHAKE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_SHAKE), onShake, FALLING);
  pinMode(PIN_LINK_TIP, INPUT);
  pinMode(PIN_LINK_RING, INPUT);
  analogReadResolution(12);
  prefs.begin("beetle", false);
  loadWorld();

  bool timerWake = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
  if (timerWake) {
    // Background check: simulate, and only light the screen if something new
    // needs attention (hungry, sick, evolved, died).
    uint8_t a = worldCatchUp(world, plat.now(), esp_random());
    uint8_t fresh = a & ~lastAlerts;
    lastAlerts = a & ~(AL_EVOLVE | AL_DIED);
    if (!fresh) {
      plat.save(world);
      goToSleep();
    }
    for (int i = 0; i < 3 && volumeLevel(world); i++) {
      plat.setVolume((uint8_t)volumeLevel(world));
      plat.beep(900, 80);
      delay(80);
      plat.beepTick();
      delay(80);
    }
    app.notify(a);
  }
  tft.begin();
  app.begin(millis());
  app.draw(gfx);
  tft.push(frameBuf);
  plat.setBrightness((uint8_t)brightLevel(world));
}

void loop() {
  static uint32_t lastFrame = 0;
  uint32_t ms = millis();
  if (ms - lastFrame < 33) return;  // ~30 fps
  lastFrame = ms;
  plat.beepTick();
  uint8_t pressed = readButtons();
  app.update(ms, pressed);
  app.draw(gfx);
  tft.push(frameBuf);
  if (app.idle(ms)) {
    lastAlerts = zipped(world, world.active) ? 0 : alertsFor(world.slot[world.active]);
    goToSleep();
  }
}
