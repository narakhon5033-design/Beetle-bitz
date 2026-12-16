// Browser build of the handheld game: the same core compiled to WebAssembly.
// The page (index.html) calls the exported functions below every frame and
// paints the 240x240 RGB565 frame onto a round canvas.
#include <string.h>
#include "app.h"
#include "game.h"

using namespace bb;

// Placement new without the C++ library.
void *operator new(unsigned long, void *p) noexcept { return p; }

#define WASM_IMPORT(name) __attribute__((import_module("env"), import_name(name)))
#define WASM_EXPORT(name) extern "C" __attribute__((export_name(name)))

extern "C" {
WASM_IMPORT("js_now") double js_now();  // local time, seconds since 1970
WASM_IMPORT("js_beep") void js_beep(int freq, int ms);
WASM_IMPORT("js_settings") void js_settings(int bright, int vol);
WASM_IMPORT("js_random") uint32_t js_random();
WASM_IMPORT("js_save") void js_save(const void *p, int n);
WASM_IMPORT("js_link_write") void js_link_write(const uint8_t *p, int n);
}

static uint16_t fb[SCREEN * SCREEN];

struct WebGfx : Gfx {
  void fillRect(int x, int y, int w, int h, uint16_t c) override {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN) w = SCREEN - x;
    if (y + h > SCREEN) h = SCREEN - y;
    if (w <= 0 || h <= 0) return;
    for (int yy = y; yy < y + h; yy++) {
      uint16_t *row = fb + yy * SCREEN + x;
      for (int i = 0; i < w; i++) row[i] = c;
    }
  }
};

static uint8_t linkBuf[512];
static int linkHead = 0, linkTail = 0;
static bool linkOn = false;
static uint16_t shakes = 0;

struct WebPlatform : Platform {
  uint32_t now() override { return (uint32_t)js_now(); }
  void setTime(uint32_t) override {}  // the browser clock is used
  void beep(uint16_t f, uint16_t ms) override { js_beep(f, ms); }
  uint32_t random32() override { return js_random(); }
  void save(const World &w) override { js_save(&w, sizeof(World)); }
  int batteryPercent() override { return -1; }
  bool charging() override { return false; }
  void linkBegin(bool, bool) override {
    linkOn = true;
    linkHead = linkTail = 0;
  }
  void linkEnd() override { linkOn = false; }
  int linkRead(uint8_t *buf, int max) override {
    int n = 0;
    while (n < max && linkTail != linkHead) {
      buf[n++] = linkBuf[linkTail];
      linkTail = (linkTail + 1) % (int)sizeof(linkBuf);
    }
    return n;
  }
  void linkWrite(const uint8_t *buf, int n) override {
    if (linkOn) js_link_write(buf, n);
  }
  uint16_t shakeCount() override { return shakes; }
  int br = 5, vo = 3;
  void setBrightness(uint8_t l) override { br = l; js_settings(br, vo); }
  void setVolume(uint8_t l) override { vo = l; js_settings(br, vo); }
};

static World world;
static WebPlatform plat;
static WebGfx gfx;
static App *app = nullptr;
alignas(App) static uint8_t appMem[sizeof(App)];

WASM_EXPORT("world_ptr") void *world_ptr() { return &world; }
WASM_EXPORT("world_size") int world_size() { return (int)sizeof(World); }
WASM_EXPORT("frame_ptr") void *frame_ptr() { return fb; }

// loaded: how many bytes of a saved world the page copied into world_ptr()
// first (0 = none). Older, shorter saves are upgraded.
WASM_EXPORT("start") void start(int loaded, uint32_t ms) {
  if (loaded <= 0 || !worldLoad(world, (uint32_t)loaded)) worldInit(world, plat.now());
  app = new (appMem) App(world, plat);
  app->begin(ms);
}

WASM_EXPORT("frame") void frame(uint32_t ms, int pressed) {
  if (!app) return;
  app->update(ms, (uint8_t)pressed);
  app->draw(gfx);
}

WASM_EXPORT("shake") void shake(int n) { shakes = (uint16_t)(shakes + n); }

WASM_EXPORT("link_push") void link_push(const uint8_t *p, int n) {
  if (!linkOn) return;
  for (int i = 0; i < n; i++) {
    int next = (linkHead + 1) % (int)sizeof(linkBuf);
    if (next == linkTail) break;
    linkBuf[linkHead] = p[i];
    linkHead = next;
  }
}

static uint8_t inbox[64];
WASM_EXPORT("inbox_ptr") void *inbox_ptr() { return inbox; }
