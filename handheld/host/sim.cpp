#include <stddef.h>
// Desktop test build: runs the game logic without hardware, checks the main
// rules, plays a linked battle between two virtual devices and saves
// screenshots (PPM) of each screen.
//
//   g++ -std=c++17 -O1 -I../src/core ../src/core/*.cpp sim.cpp -o sim && ./sim out/
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "../src/core/creatures.h"
#include "app.h"
#include "sprites.h"

using namespace bb;

struct HostGfx : Gfx {
  uint16_t px[SCREEN * SCREEN];
  void fillRect(int x, int y, int w, int h, uint16_t c) override {
    for (int yy = y; yy < y + h; yy++)
      for (int xx = x; xx < x + w; xx++)
        if (xx >= 0 && yy >= 0 && xx < SCREEN && yy < SCREEN) px[yy * SCREEN + xx] = c;
  }
  void savePPM(const std::string &path) {
    FILE *f = fopen(path.c_str(), "wb");
    fprintf(f, "P6 %d %d 255\n", SCREEN, SCREEN);
    for (int i = 0; i < SCREEN * SCREEN; i++) {
      uint16_t c = px[i];
      uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63),
                        (uint8_t)((c & 31) * 255 / 31)};
      fwrite(rgb, 1, 3, f);
    }
    fclose(f);
  }
};

struct Pipe {
  std::vector<uint8_t> q;
};

struct HostPlatform : Platform {
  uint16_t shakes = 0;
  uint16_t shakeCount() override { return shakes; }
  bool askOwner = false;  // tests skip the first-run keeper screens unless asked
  bool firstRun() override { return askOwner; }
  uint8_t bright = 0, vol = 0;
  void setBrightness(uint8_t l) override { bright = l; }
  void setVolume(uint8_t l) override { vol = l; }

  uint32_t t = makeTime(2026, 12, 15, 20, 0);
  uint32_t seed;
  Pipe *out = nullptr, *in = nullptr;
  int saves = 0;
  explicit HostPlatform(uint32_t s) : seed(s) {}
  uint32_t now() override { return t; }
  void setTime(uint32_t v) override { t = v; }
  void beep(uint16_t, uint16_t) override {}
  uint32_t random32() override {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
  }
  void save(const World &) override { saves++; }
  int batteryPercent() override { return 76; }
  bool charging() override { return false; }
  void linkBegin(bool, bool) override {}
  void linkEnd() override {}
  int linkRead(uint8_t *buf, int max) override {
    if (!in) return 0;
    int n = 0;
    while (n < max && !in->q.empty()) {
      buf[n++] = in->q.front();
      in->q.erase(in->q.begin());
    }
    return n;
  }
  void linkWrite(const uint8_t *buf, int n) override {
    if (!out) return;
    // drop ~10% of packets to exercise the resend logic
    if (random32() % 10 == 0) return;
    out->q.insert(out->q.end(), buf, buf + n);
  }
};

static std::string outDir = "out/";
static int fails = 0;
#define CHECK(c, ...)                         \
  do {                                        \
    if (!(c)) {                               \
      printf("FAIL %s:%d ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                    \
      printf("\n");                           \
      fails++;                                \
    }                                         \
  } while (0)

// A good keeper fixes every disaster and heals injuries right away.
static void tend(World &w) {
  for (int i = 0; i < SLOTS; i++) {
    fixDisaster(w, i);
    Beetle &b = w.slot[i];
    while ((b.stage == LARVA || b.stage == PUPA || b.stage == ADULT) && b.injury > 0 && healBeetle(b)) {
    }
  }
}

static void careWell(World &w, Beetle &b) {
  tend(w);
  if (b.stage != LARVA) return;
  if (b.foodLeft < 30) feedLarva(b, SPECIES[b.species].pref);
  if (b.moist < 45) waterLarva(b);
  if (b.dirt > 55) {
    b.dirt = 0;  // gentle clean without the stress, like changing the top soil
  }
}

// Raise a beetle with good or bad care, checking in every `every` hours.
static void raise(World &w, int slot, uint8_t sp, bool good, uint32_t &t, int hours, int every) {
  startLarva(w.slot[slot], sp, slot, t);
  for (int h = 0; h < hours; h += every) {
    t += every * HOUR;
    worldCatchUp(w, t, 42);
    if (good) careWell(w, w.slot[slot]);
    if (good) tend(w);
    if (w.slot[slot].stage == ADULT && good && w.slot[slot].hunger > 50) feedJelly(w.slot[slot]);
  }
}

static void testRaising() {
  World w;
  uint32_t t = makeTime(2026, 12, 1, 8, 0);
  worldInit(w, t);
  raise(w, 0, 0, true, t, 24 * 4, 4);
  Beetle &b = w.slot[0];
  CHECK(b.stage == ADULT, "good care should reach adult, stage=%d cause=%d", b.stage, b.cause);
  printf("good care: care=%.2f hp=%d atk=%d def=%d spd=%d size=%dmm (base 100/24/22/20)\n",
         careQuality(b), b.hp, b.atk, b.def, b.spd, b.sizeMm);
  CHECK(b.hp > SPECIES[0].hp, "good care should beat base hp");

  // bad care: never feed again after the start
  World w2;
  t = makeTime(2026, 12, 1, 8, 0);
  worldInit(w2, t);
  raise(w2, 0, 1, false, t, 24 * 5, 6);
  CHECK(w2.slot[0].stage == DEAD, "neglected larva should die, stage=%d", w2.slot[0].stage);
  CHECK(w2.bookCount == 1, "death goes in the book");
  printf("neglect: died of %s\n", CAUSE_NAME[w2.slot[0].cause]);

  // so-so care: fed but too wet
  World w3;
  t = makeTime(2026, 12, 1, 8, 0);
  worldInit(w3, t);
  startLarva(w3.slot[0], 2, 0, t);
  for (int h = 0; h < 24 * 4; h += 3) {
    t += 3 * HOUR;
    worldCatchUp(w3, t, 7);
    Beetle &c = w3.slot[0];
    if (c.stage == LARVA) {
      if (c.foodLeft < 30) feedLarva(c, PROTEIN);
      waterLarva(c);  // over-watering
    }
  }
  printf("over-watered + protein: stage=%s cause=%s care=%.2f\n", w3.slot[0].stage == DEAD ? "DEAD" : "ALIVE",
         CAUSE_NAME[w3.slot[0].cause], careQuality(w3.slot[0]));

  // adult lifespan ends
  t += 12 * DAY;
  for (int i = 0; i < 12 * 24; i++) {
    worldCatchUp(w, t - (12 * 24 - i) * HOUR, 1);
    tend(w);
    if (w.slot[0].stage == ADULT && w.slot[0].hunger > 50) feedJelly(w.slot[0]);
  }
  worldCatchUp(w, t, 1);
  CHECK(w.slot[0].stage == DEAD && w.slot[0].cause == C_OLD, "adult dies of old age, cause=%d", w.slot[0].cause);
}

static void testTraining() {
  World w;
  uint32_t t = makeTime(2026, 12, 1, 8, 0);
  worldInit(w, t);
  raise(w, 0, 5, true, t, 24 * 4, 4);
  Beetle &b = w.slot[0];
  int before = b.atk, total = 0;
  for (int i = 0; i < 40; i++) {
    b.stamina = 3;
    b.hunger = 0;
    total += applyTraining(b, 1, 5);
  }
  CHECK(total == trainingCap(b, 1), "training stops at cap: %d vs %d", total, trainingCap(b, 1));
  printf("training: atk %d -> %d (cap +%d)\n", before, b.atk, trainingCap(b, 1));
}

static void testArenaBalance() {
  // Perfectly raised + fully trained teams vs each league.
  int wins[5] = {0};
  for (int lg = 0; lg < 5; lg++) {
    for (int game = 0; game < 200; game++) {
      Battle bt;
      uint32_t seed = 1000 + game * 7 + lg;
      battleStart(bt, seed);
      uint32_t r = seed;
      for (int i = 0; i < TEAM; i++) {
        Beetle be;
        memset(&be, 0, sizeof(be));
        be.species = (game + i) % SPECIES_COUNT;
        const Species &s = SPECIES[be.species];
        be.hp = s.hp * 1.12f;
        be.atk = s.atk * 1.1f;
        be.def = s.def * 1.1f;
        be.spd = s.spd * 1.1f;
        bt.t[0][i] = fighterFromBeetle(be, -1);
        bt.t[1][i] = cpuFighter(r, lg);
      }
      Symbol r0[REEL], r1[REEL];
      int guard = 0;
      while (bt.winner < 0 && guard++ < 200) {
        makeReel(bt.t[0][bt.act[0]], r0);
        makeReel(bt.t[1][bt.act[1]], r1);
        battleRound(bt, r0[battleRand(bt) % REEL], r1[battleRand(bt) % REEL]);
      }
      CHECK(bt.winner >= 0, "battle must end");
      if (bt.winner == 0) wins[lg]++;
    }
  }
  // the dungeon boss against a team of one, two or three, every boss of the week
  for (int n = 1; n <= 3; n++) {
    int bossWins = 0;
    for (int game = 0; game < 700; game++) {
      Battle bt;
      battleStart(bt, 5000 + game * 13 + n);
      uint32_t day = makeTime(2026, 12, 1, 12, 0) + (game % 7) * DAY;
      for (int i = 0; i < TEAM; i++) {
        Beetle be;
        memset(&be, 0, sizeof(be));
        be.species = (game + i) % SPECIES_COUNT;
        const Species &s = SPECIES[be.species];
        be.hp = s.hp * 1.12f;
        be.atk = s.atk * 1.1f;
        be.def = s.def * 1.1f;
        be.spd = s.spd * 1.1f;
        bt.t[0][i] = fighterFromBeetle(be, -1, (uint8_t)((game + i) % EL_BASIC));
        if (i >= n) bt.t[0][i].hp = 0, bt.t[0][i].maxHp = 1;
        bt.t[1][i] = bossFighter(day, n);
        if (i) bt.t[1][i].hp = 0, bt.t[1][i].maxHp = 1;
      }
      Symbol r0[REEL], r1[REEL];
      int guard = 0;
      while (bt.winner < 0 && guard++ < 300) {
        makeReel(bt.t[0][bt.act[0]], r0);
        makeReel(bt.t[1][bt.act[1]], r1);
        battleRound(bt, r0[battleRand(bt) % REEL], r1[battleRand(bt) % REEL]);
      }
      if (bt.winner == 0) bossWins++;
    }
    printf("dungeon boss vs a team of %d: well-raised team wins %d%%\n", n, bossWins / 7);
    CHECK(bossWins > 140 && bossWins < 560, "boss is hard but beatable for %d: %d/700", n, bossWins);
  }
  printf("well-raised team win rate by league:");
  for (int i = 0; i < 5; i++) printf(" L%d=%d%%", i + 1, wins[i] / 2);
  printf("\n");
  CHECK(wins[0] > wins[4], "higher leagues should be harder");
}

// Fill a world with three adults so battles are possible.
static void threeAdults(World &w, uint32_t &t, uint8_t a, uint8_t b, uint8_t c) {
  worldInit(w, t);
  uint8_t sp[3] = {a, b, c};
  for (int i = 0; i < 3; i++) {
    uint32_t tt = t;
    World tmp;
    worldInit(tmp, tt);
    raise(tmp, 0, sp[i], true, tt, 24 * 3, 4);
    w.slot[i] = tmp.slot[0];
    w.ext2[i] = tmp.ext2[0];
    w.ext2[i].el = (uint8_t)((a + b * 2 + c * 3 + i * 5) % EL_COUNT + 1);  // NORMAL included
    w.ext2[i].dis = DZ_NONE;
    w.slot[i].nameIdx = (uint8_t)((i * 3 + a) % NAME_COUNT);
    w.slot[i].stageAt = t - HOUR;
    w.slot[i].born = t - 3 * DAY;
  }
  w.lastSim = t;
}

static void press(App &a, HostPlatform &p, uint32_t &ms, uint8_t btn, int frames = 3) {
  a.update(ms, btn);
  for (int i = 0; i < frames; i++) {
    ms += 33;
    a.update(ms, 0);
  }
}

// Walks the home menu to item m (main menu, then its sub menu). `open`:
// the menu is already on screen at its first item. A B press then uses it.
static void toMenu(App &a, HostPlatform &p, uint32_t &ms, MenuItem m, bool open) {
  int g, sub;
  App::menuPath(m, g, sub);
  if (!open) press(a, p, ms, BTN_A);
  for (int i = 0; i < g; i++) press(a, p, ms, BTN_A);
  if (sub >= 0) {
    press(a, p, ms, BTN_B);
    for (int i = 0; i < sub; i++) press(a, p, ms, BTN_A);
  }
}

static void shot(App &a, const char *name) {
  static HostGfx g;
  a.draw(g);
  g.savePPM(outDir + name + ".ppm");
}

static void testLinkBattle() {
  uint32_t t = makeTime(2026, 12, 15, 20, 0);
  World w1, w2;
  threeAdults(w1, t, 2, 3, 6);
  threeAdults(w2, t, 1, 5, 8);
  HostPlatform p1(11), p2(22);
  p1.t = p2.t = t;
  Pipe a2b, b2a;
  p1.out = &a2b;
  p1.in = &b2a;
  p2.out = &b2a;
  p2.in = &a2b;
  App A(w1, p1), B(w2, p2);
  uint32_t ms = 1000;
  A.begin(ms);
  B.begin(ms);
  // A: menu -> LINK -> HOST ; B: menu -> LINK -> JOIN
  auto openLink = [&](App &x, HostPlatform &p, bool host) {
    press(x, p, ms, BTN_A);                                  // menu opens on STATUS
    toMenu(x, p, ms, M_LINK, true);
    press(x, p, ms, BTN_B);
    press(x, p, ms, BTN_B);                                  // BATTLE (not TRADE)
    if (!host) press(x, p, ms, BTN_A);
    press(x, p, ms, BTN_B);
  };
  openLink(A, p1, true);
  openLink(B, p2, false);
  CHECK(A.scene == SC_LINK_WAIT || A.scene == SC_BATTLE, "A waiting, scene=%d", A.scene);
  int steps = 0;
  bool shotTaken = false;
  while ((A.scene == SC_BATTLE || A.scene == SC_LINK_WAIT || B.scene == SC_BATTLE || B.scene == SC_LINK_WAIT) &&
         steps < 20000) {
    ms += 33;
    // both players press random buttons: fast enough to win the tapping
    // rounds, a lucky guess sometimes in the others
    static const uint8_t K[3] = {BTN_A, BTN_B, BTN_C};
    uint8_t ba = (steps % 4 == 1) ? K[(steps / 4 * 7) % 3] : 0;
    uint8_t bb = (steps % 5 == 2) ? K[(steps / 5 * 5 + 1) % 3] : 0;
    if (A.scene == SC_BATTLE_END) ba = 0;  // wait on the result for the other side
    if (B.scene == SC_BATTLE_END) bb = 0;
    A.update(ms, ba);
    B.update(ms, bb);
    if (!shotTaken && A.scene == SC_BATTLE && steps > 30) {
      shot(A, "07_link_battle");
      shotTaken = true;
    }
    if (steps == 40 && A.scene == SC_BATTLE) {
      // a friend battle: four skills to pick from, then a timing press
      A.restartRound();
      for (int i = 0; i < 3; i++) press(A, p1, ms, BTN_A, 2);
      shot(A, "07_link_skills");
      press(A, p1, ms, BTN_B, 10);
      shot(A, "07_link_ultra");
    }
    steps++;
  }
  CHECK(A.scene == SC_BATTLE_END && B.scene == SC_BATTLE_END, "both finish, A=%d B=%d", A.scene, B.scene);
  shot(A, "08_battle_end");
  // Both devices must agree on the result: no one died (friendly) and exactly one won.
  int winsA = w1.slot[0].wins + w1.slot[1].wins + w1.slot[2].wins;
  int winsB = w2.slot[0].wins + w2.slot[1].wins + w2.slot[2].wins;
  CHECK((winsA == 3) != (winsB == 3), "exactly one side wins: A=%d B=%d", winsA, winsB);
  for (int i = 0; i < 3; i++) CHECK(w1.slot[i].stage == ADULT && w2.slot[i].stage == ADULT, "link battles never kill");
  printf("link battle: %s won after %d frames (10%% packet loss)\n", winsA == 3 ? "host" : "guest", steps);
}

static void screenshots() {
  uint32_t t = makeTime(2026, 12, 15, 20, 49);
  World w;
  threeAdults(w, t, 3, 2, 7);
  // slot 3: a larva in need of care
  startLarva(w.slot[3], 0, 4, t - 20 * HOUR);
  w.slot[3].foodLeft = 8;
  w.slot[3].dirt = 75;
  w.slot[3].growth = 40;
  HostPlatform p(5);
  p.t = t;
  App a(w, p);
  uint32_t ms = 1000;
  a.begin(ms);
  w.active = 0;
  shot(a, "01_home_adult");
  w.active = 3;
  shot(a, "02_home_larva");
  {
    uint8_t keep = w.slot[3].moist;
    const char* nm[3] = {"02_soil_wet", "02_soil_mid", "02_soil_dry"};
    const uint8_t mv[3] = {85, 50, 15};
    for (int i = 0; i < 3; i++) { w.slot[3].moist = mv[i]; shot(a, nm[i]); }
    w.slot[3].moist = keep;
  }
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_A);
  shot(a, "03_menu");
  press(a, p, ms, BTN_B);
  shot(a, "04_food");
  press(a, p, ms, BTN_C);
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);
  shot(a, "05_status_larva");
  press(a, p, ms, BTN_C);
  w.active = 0;
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);
  shot(a, "06_status_adult");
  press(a, p, ms, BTN_C);
  // training
  toMenu(a, p, ms, M_SPEED, false);
  press(a, p, ms, BTN_B);
  for (int i = 0; i < 9; i++) press(a, p, ms, 0);
  shot(a, "09_training");
  for (int r = 0; r < 5; r++) {
    press(a, p, ms, BTN_B, 20);
  }
  shot(a, "10_training_done");
  press(a, p, ms, BTN_C);
  // arena
  toMenu(a, p, ms, M_ARENA, false);
  press(a, p, ms, BTN_B);
  shot(a, "11_arena");
  press(a, p, ms, BTN_B);
  // arena: choose a skill first
  CHECK(a.scene == SC_BATTLE, "arena fight starts");
  press(a, p, ms, BTN_A, 2);
  press(a, p, ms, BTN_A, 2);
  shot(a, "12_skill_pick");
  press(a, p, ms, BTN_B, 12);
  shot(a, "12_skill_slide");
  press(a, p, ms, BTN_A, 2);
  press(a, p, ms, BTN_C, 2);
  CHECK(a.slidePresses() == 0, "only B stops the skill slider, %d", a.slidePresses());
  // three presses stack power: red, yellow, purple
  a.testSlide(true);
  press(a, p, ms, 0, 10);
  shot(a, "12_slide_hit1");
  a.testSlide(true);
  press(a, p, ms, 0, 10);
  shot(a, "12_slide_hit2");
  CHECK(a.slideStack() == 2, "two presses landed, %d", a.slideStack());
  a.testSlide(true);
  press(a, p, ms, 0, 2);
  shot(a, "12_slide_hit3");
  CHECK(a.myStack() == 3, "three hits stack to 3, %d", a.myStack());
  press(a, p, ms, 0, 60);
  // the four challenges
  a.forceChallenge(0);  // SHAKE
  for (int i = 0; i < 8; i++) {
    p.shakes += 1;  // somebody shaking the device
    press(a, p, ms, 0, 2);
  }
  shot(a, "12_fight_shake");
  a.forceChallenge(1);  // TAP FAST
  for (int i = 0; i < 7; i++) press(a, p, ms, BTN_B, 2);
  shot(a, "12_fight_tap");
  a.forceChallenge(2);  // PRESS IN ORDER
  press(a, p, ms, 0, 20);
  shot(a, "12_fight_order");
  a.forceChallenge(3);  // ROCK PAPER SCISSORS
  shot(a, "12_fight_rps");
  press(a, p, ms, BTN_A, 1);  // rock
  shot(a, "12_fight_rps_pick");
  press(a, p, ms, 0, 20);
  shot(a, "12_fight_rps_result");
  // too slow: the 3 second bar runs out and the attack misses
  a.forceChallenge(1);
  press(a, p, ms, 0, 95);
  shot(a, "12_fight_miss");
  int guard = 0;
  while (a.inChallenge() && guard++ < 200) press(a, p, ms, 0, 1);
  CHECK(!a.inChallenge(), "a missed challenge moves on");
  a.forceChallenge(1);
  for (int i = 0; i < 16; i++) press(a, p, ms, BTN_C, 1);
  shot(a, "12_fight_hit");
  press(a, p, ms, 0, 40);  // the attack, mid-move
  shot(a, "12_arena_hit");
  // play the fight out
  guard = 0;
  static const uint8_t K[3] = {BTN_A, BTN_B, BTN_C};
  while (a.scene == SC_BATTLE && guard++ < 20000) press(a, p, ms, guard % 3 == 0 ? K[guard / 3 % 3] : 0, 1);
  shot(a, "13_arena_end");
  press(a, p, ms, 0, 40);
  press(a, p, ms, BTN_C);
  // a dead larva for the encyclopedia
  World &ww = w;
  killBeetle(ww, ww.slot[3], C_MOLD, t);
  toMenu(a, p, ms, M_BOOK, false);
  press(a, p, ms, BTN_B);
  shot(a, "14_book");
  press(a, p, ms, BTN_C);
  toMenu(a, p, ms, M_TANK, false);
  press(a, p, ms, BTN_B);
  shot(a, "15_tanks");
  // the dead tank shows a grave; A+C together lays it to rest and opens the larva picker
  press(a, p, ms, BTN_C);
  w.active = 3;
  press(a, p, ms, 0, 10);
  shot(a, "17_grave");
  press(a, p, ms, BTN_A, 1);
  press(a, p, ms, BTN_C, 3);
  CHECK(a.scene == SC_NEW, "A+C at the grave opens the larva picker, scene=%d", a.scene);
  CHECK(w.slot[3].stage == EMPTY, "grave cleared");
  for (int i = 0; i < 3; i++) press(a, p, ms, BTN_A);
  shot(a, "16_new_larva");
  // all nine species
  static HostGfx g;
  g.fill(C_LEAF);
  for (int i = 0; i < SPECIES_COUNT; i++) {  // every species at its record size, same scale
    int x = 40 + (i % 3) * 80, y = 44 + (i / 3) * 80;
    drawSpecies(g, i, SPECIES[i].mmMax, x, y, 1, 0, false, false);
    char mm[8];
    snprintf(mm, sizeof(mm), "%dMM", SPECIES[i].mmMax);
    g.text(x, y + 26, mm, C_INK, 1, MIDDLE);
  }
  g.savePPM(outDir + "00_species.ppm");
}

// ZIP box stops time; items from the bag work; an old save upgrades.
static void testZipItems() {
  World w;
  uint32_t t = makeTime(2026, 12, 1, 8, 0);
  worldInit(w, t);
  startLarva(w.slot[0], 0, 0, t);
  worldCatchUp(w, t + 2 * HOUR, 1);
  t += 2 * HOUR;
  Beetle before = w.slot[0];
  CHECK(zipToggle(w, 0, t), "larva goes into the ZIP box");
  t += 3 * DAY;  // three days away: unboxed it would have starved
  uint8_t al = worldCatchUp(w, t, 1);
  CHECK(w.slot[0].stage == LARVA && w.slot[0].growth == before.growth && w.slot[0].foodLeft == before.foodLeft,
        "nothing changes in the box, stage=%d growth %.1f -> %.1f", w.slot[0].stage, before.growth, w.slot[0].growth);
  CHECK(al == 0, "no alerts from a boxed beetle");
  zipToggle(w, 0, t);
  worldCatchUp(w, t + HOUR, 1);
  CHECK(w.slot[0].growth > before.growth, "grows again after unzipping");
  // larva stage takes about one day with good care
  World w2;
  uint32_t t2 = makeTime(2026, 12, 1, 8, 0);
  worldInit(w2, t2);
  startLarva(w2.slot[0], 0, 0, t2);
  int hours = 0;
  while (w2.slot[0].stage == LARVA && hours < 72) {
    t2 += HOUR;
    hours++;
    worldCatchUp(w2, t2, 3);
    careWell(w2, w2.slot[0]);
  }
  printf("larva stage: %d hours\n", hours);
  CHECK(hours <= 30, "larva stage about a day, took %d h", hours);
  // items
  w.items[IT_TIME] = 1;
  w.items[IT_VITA] = 1;
  float g0 = w.slot[0].growth, a0 = w.slot[0].gAtk;
  CHECK(useItem(w, 0, IT_TIME, t) != nullptr && w.slot[0].growth > g0 + 19, "time boost grows the larva");
  CHECK(useItem(w, 0, IT_VITA, t) != nullptr && w.slot[0].gAtk > a0, "vitamin raises stats");
  CHECK(useItem(w, 0, IT_VITA, t) == nullptr, "no item left: nothing happens");
  // pupa time boost and zipped pupa keeps its hatch time
  Beetle &b = w.slot[0];
  b.stage = PUPA;
  b.stageAt = t;
  zipToggle(w, 0, t);
  t += 10 * HOUR;
  worldCatchUp(w, t, 1);
  CHECK(b.stage == PUPA, "boxed pupa does not hatch");
  zipToggle(w, 0, t);
  CHECK(b.stageAt == t, "hatch clock skips the boxed time");
  // old save upgrade
  World old;
  worldInit(old, t);
  old.magic = SAVE_MAGIC_V3;
  old.slot[1].stage = ADULT;
  memset((uint8_t *)&old + offsetof(World, ext), 0x55, sizeof(World) - offsetof(World, ext));
  CHECK(worldLoad(old, offsetof(World, ext)) && old.slot[1].stage == ADULT && old.items[0] == 0 && !old.ext[1].zip,
        "old save keeps its beetles");
  CHECK(!worldLoad(old, 10), "junk is not a save");
}

// ZIP box, kinshi bottle, growth bar, mini game and bag screens.
static void screenshotsNew() {
  uint32_t t = makeTime(2026, 12, 15, 20, 49);
  World w;
  worldInit(w, t);
  startLarva(w.slot[0], 6, 2, t - 10 * HOUR);  // a stag larva in a kinshi bottle
  feedLarva(w.slot[0], KINSHI);
  w.slot[0].growth = 55;
  startLarva(w.slot[1], 0, 4, t - 10 * HOUR);
  w.slot[1].growth = 30;
  w.slot[1].moist = 55;
  HostPlatform p(9);
  p.t = t;
  App a(w, p);
  uint32_t ms = 1000;
  a.begin(ms);
  w.active = 0;
  const char *kn[3] = {"18_kinshi_full", "18_kinshi_half", "18_kinshi_low"};
  const uint8_t kf[3] = {100, 50, 10};
  for (int i = 0; i < 3; i++) { w.slot[0].foodLeft = kf[i]; shot(a, kn[i]); }
  w.active = 1;
  const char *fn[3] = {"19_food_full", "19_food_half", "19_food_low"};
  for (int i = 0; i < 3; i++) { w.slot[1].foodLeft = kf[i]; shot(a, fn[i]); }
  w.slot[1].foodLeft = 70;
  // the larva digs to a new spot now and then
  press(a, p, ms, 0, (int)(18000 / 33));
  shot(a, "20_larva_digging");
  // ZIP box
  toMenu(a, p, ms, M_ZIP, false);
  shot(a, "21_menu_zip");
  press(a, p, ms, BTN_B);
  press(a, p, ms, 0, 80);
  shot(a, "21_zip_box");
  CHECK(zipped(w, 1), "menu ZIP boxes the larva");
  press(a, p, ms, BTN_B);
  toMenu(a, p, ms, M_FEED, true);
  press(a, p, ms, BTN_B);  // FEED while boxed
  CHECK(a.scene == SC_HOME, "can't feed a boxed larva");
  press(a, p, ms, 0, 80);
  shot(a, "21_menu_grey");
  CHECK(a.menuGroup() == 2 && a.menuSub() == 0, "a grey item keeps its sub menu open");
  press(a, p, ms, BTN_C);
  CHECK(a.menuGroup() == 2 && a.menuSub() == -1, "C goes back to the main menus");
  press(a, p, ms, BTN_C);
  CHECK(a.menuGroup() == -1, "C again closes the menu");
  // mini game
  toMenu(a, p, ms, M_GAME, false);
  shot(a, "22_play");
  CHECK(a.menuGroup() == 4 && a.menuSub() == 2, "TRAIN menu shows GAME, %d/%d", a.menuGroup(), a.menuSub());
  press(a, p, ms, BTN_B);
  CHECK(a.scene == SC_GAME, "game starts");
  // play: always move under the lowest falling thing that is not an ant
  bool shotTaken = false;
  int frames = 0;
  while (a.scene == SC_GAME && frames < 2000) {
    uint8_t btn = (uint8_t)(frames % 9 == 0 ? (BTN_A << (frames / 9 % 3)) : 0);
    a.update(ms, btn);
    ms += 33;
    frames++;
    if (!shotTaken && frames == 300) {
      shot(a, "23_game");
      shotTaken = true;
    }
  }
  CHECK(a.scene == SC_GAME_END, "game ends, scene=%d", a.scene);
  shot(a, "24_game_end");
  int total = 0;
  for (int i = 0; i < IT_COUNT; i++) total += w.items[i];
  printf("mini game: %d items won\n", total);
  press(a, p, ms, 0, 30);
  press(a, p, ms, BTN_B);
  w.items[IT_TIME] = 2;
  w.items[IT_SKIN] = 1;
  toMenu(a, p, ms, M_BAG, false);
  press(a, p, ms, BTN_B);
  CHECK(a.scene == SC_BAG, "bag opens, scene=%d", a.scene);
  shot(a, "25_bag");
  // skins on an adult: natural, gold, sapphire, pearl
  World w4;
  uint32_t t4 = t;
  threeAdults(w4, t4, 3, 0, 1);
  App a4(w4, p);
  a4.begin(ms);
  w4.active = 1;
  const char *sn[4] = {"26_skin_0", "26_skin_1", "26_skin_2", "26_skin_3"};
  for (int i = 0; i < 4; i++) {
    shot(a4, sn[i]);
    w4.items[IT_SKIN] = 1;
    CHECK(useItem(w4, 1, IT_SKIN, t4) != nullptr, "skin paint works on an adult");
  }
  CHECK(w4.ext[1].skin == 0, "four skins wrap round to natural");

  // the skill library: open SKILL from the menu, pick slot 2, browse the library
  w4.active = 0;
  w4.coins = 150;  // enough for the species special (120), not for the ultimates
  for (int i = 0; i < SLOTS; i++) w4.ext2[i].dis = DZ_NONE;
  press(a4, p, ms, BTN_A);
  toMenu(a4, p, ms, M_SKILL, true);
  shot(a4, "30_menu_ring");
  press(a4, p, ms, BTN_B);
  CHECK(a4.scene == SC_SKILLS, "skills open, scene=%d", a4.scene);
  shot(a4, "28_skills");
  press(a4, p, ms, BTN_A);
  press(a4, p, ms, BTN_B);
  press(a4, p, ms, BTN_A);
  press(a4, p, ms, BTN_A);
  shot(a4, "28_skills_library");
  uint8_t before = w4.ext2[0].equip[1];
  press(a4, p, ms, BTN_B);
  CHECK(w4.ext2[0].equip[1] != before, "buy and equip a new skill from the library");
  CHECK(skillOwned(w4, SK_SPECIAL) && w4.coins == 30, "the special cost 120 coins: %u", (unsigned)w4.coins);
  press(a4, p, ms, 0, 70);  // the LEARNED! message goes away
  shot(a4, "28_skills_bought");
  press(a4, p, ms, BTN_C);
  // a disaster on the home screen: B fixes it
  const uint8_t dz[4] = {DZ_FLOOD, DZ_HEAT, DZ_ANTS, DZ_QUAKE};
  const char *dn[4] = {"29_disaster_flood", "29_disaster_heat", "29_disaster_ants", "29_disaster_quake"};
  for (int i = 0; i < 4; i++) {
    w4.active = (uint8_t)(i % 3);
    w4.ext2[w4.active].dis = dz[i];
    w4.ext2[w4.active].disAt = w4.lastSim;
    press(a4, p, ms, 0, 8);
    shot(a4, dn[i]);
    w4.ext2[w4.active].dis = DZ_NONE;
  }
  w4.active = 1;
  w4.ext2[1].dis = DZ_FLOOD;
  press(a4, p, ms, BTN_B);
  CHECK(w4.ext2[1].dis == DZ_NONE, "B on home fixes the disaster");
  // hurt: heal badge, then HEAL from the menu
  w4.slot[1].injury = 60;
  press(a4, p, ms, 0, 120);
  shot(a4, "31_hurt");
  press(a4, p, ms, BTN_A);
  toMenu(a4, p, ms, M_HEAL, true);
  press(a4, p, ms, BTN_B);
  CHECK(w4.slot[1].injury < 60, "HEAL lowers injury: %d", (int)w4.slot[1].injury);
  // element aura on a larva and a fresh egg
  World w5;
  uint32_t t5 = t;
  worldInit(w5, t5);
  App a5(w5, p);
  a5.begin(ms);
  const char *an[3] = {"32_aura_fire", "32_aura_water", "32_aura_dark"};
  const uint8_t ae[3] = {FIRE, WATER, DARK};
  for (int i = 0; i < 3; i++) {
    startLarva(w5.slot[0], (uint8_t)(i * 3), 0, t5 - 3 * HOUR);
    w5.ext2[0].el = (uint8_t)(ae[i] + 1);
    w5.ext2[0].dis = DZ_NONE;
    w5.active = 0;
    press(a5, p, ms, 0, 20);
    shot(a5, an[i]);
  }
}

// Eggs, separate tank clocks, the NORMAL element and the daily dungeon.
static void testEggsDungeon() {
  uint32_t t = makeTime(2026, 12, 16, 9, 0);
  {  // coins and the skill shop
    World w;
    worldInit(w, t);
    CHECK(skillOwned(w, SK_RAM) && skillOwned(w, SK_ELEM1) && !skillOwned(w, SK_SPECIAL), "four free skills");
    CHECK(!buySkill(w, SK_SPECIAL), "can't buy with no coins");
    CHECK(trainCoins(5) < fightCoins(true, false, false, false, 1.0f), "training pays less than a fight");
    CHECK(fightCoins(true, true, false, false, 0.6f) < fightCoins(true, true, false, false, 1.6f),
          "a stronger boss pays more");
    addCoins(w, SKILL_PRICE[SK_SPECIAL]);
    CHECK(buySkill(w, SK_SPECIAL) && skillOwned(w, SK_SPECIAL) && w.coins == 0, "bought SPECIAL");
    CHECK(!buySkill(w, SK_SPECIAL), "can't buy twice");
  }
  // NORMAL: no weakness, gets through every element
  CHECK(elMult(NORMAL, FIRE) > 1.2f && elMult(NORMAL, DARK) > 1.2f, "NORMAL hits every element");
  for (int e = 0; e < EL_BASIC; e++) CHECK(elMult((Element)e, NORMAL) == 1.0f, "nothing beats NORMAL (%d)", e);

  // buy an egg in the shop: hatches into an L1 larva after 3 seconds
  World w;
  worldInit(w, t);
  HostPlatform p(9);
  p.t = t;
  App a(w, p);
  uint32_t ms = 1000;
  a.begin(ms);
  press(a, p, ms, BTN_B);  // empty tank: B goes to the egg shop
  CHECK(a.scene == SC_NEW, "egg shop, scene=%d", a.scene);
  shot(a, "33_egg_shop");
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);
  CHECK(w.slot[0].stage == EGG && w.slot[0].species == 1, "egg placed, stage=%d", w.slot[0].stage);
  CHECK(elementOf(w, 0) < NORMAL, "shop eggs are never NORMAL");
  press(a, p, ms, BTN_B, 40);  // dismiss the message
  p.t = t + 2;
  press(a, p, ms, 0, 20);
  shot(a, "33_egg_hatching");
  CHECK(w.slot[0].stage == EGG, "still an egg after 2 s");
  p.t = t + 3;
  press(a, p, ms, 0, 3);
  CHECK(w.slot[0].stage == LARVA && larvaInstar(w.slot[0].growth) == 1, "hatched into L1, stage=%d", w.slot[0].stage);

  // separate tank clocks: only the tank on screen lives
  World w2;
  worldInit(w2, t);
  startLarva(w2.slot[0], 0, 1, t);
  startLarva(w2.slot[1], 2, 2, t);
  w2.slot[0].foodLeft = w2.slot[1].foodLeft = 80;
  worldCatchUp(w2, t + 2 * HOUR, 1);
  CHECK(w2.slot[0].growth > 5 && w2.slot[1].growth == 0, "only the active tank grows: %.1f %.1f",
        w2.slot[0].growth, w2.slot[1].growth);
  setActive(w2, 1, t + 2 * HOUR);
  worldCatchUp(w2, t + 4 * HOUR, 1);
  CHECK(w2.slot[1].growth > 5 && fabsf(w2.slot[0].growth - w2.slot[1].growth) < 3,
        "the second tank catches up only when shown: %.1f %.1f", w2.slot[0].growth, w2.slot[1].growth);
  // an adult left alone does not get older
  World w3;
  worldInit(w3, t);
  w3.slot[2].stage = ADULT;
  w3.slot[2].stageAt = t;
  setActive(w3, 2, t);
  setActive(w3, 0, t + HOUR);
  setActive(w3, 2, t + 5 * HOUR);
  CHECK(w3.slot[2].stageAt == t + 4 * HOUR, "the adult's clock skipped the 4 h it waited");

  // dungeon: three tries a day, the rare egg chance grows with every win
  World w4;
  worldInit(w4, t);
  CHECK(dungeonTriesLeft(w4, t) == DUNGEON_TRIES, "fresh tries");
  for (int i = 0; i < DUNGEON_TRIES; i++) dungeonUseTry(w4, t + i * HOUR);
  CHECK(dungeonTriesLeft(w4, t + 4 * HOUR) == 0, "tries used up");
  CHECK(dungeonTriesLeft(w4, t + DAY) == DUNGEON_TRIES, "new tries the next day");
  int r0 = rareEggRate(w4), firstRare = -1, eggs = 0;
  for (int i = 0; i < 200 && firstRare < 0; i++) {
    int before = rareEggRate(w4);
    Loot l = dungeonLoot(w4, 777u + i * 7919u);
    CHECK(l.n >= 1 && l.tier[0] == 0, "always a common prize");
    for (int k = 0; k < l.n; k++) {
      if (l.kind[k] == LOOT_RARE) firstRare = i + 1;
      if (l.kind[k] == LOOT_EGG) eggs++;
    }
    if (firstRare < 0) CHECK(rareEggRate(w4) > before || before >= 500, "rate grows without a rare egg");
  }
  CHECK(r0 <= 10, "rare egg starts very rare: %d", r0);
  CHECK(firstRare > 1 && w4.rareEggs == 1 && w4.pity == 0, "rare egg after %d wins, pity reset", firstRare);
  printf("dungeon: rare egg after %d boss wins, %d normal eggs on the way\n", firstRare, eggs);
  // hatch the rare egg: NORMAL element
  CHECK(useEgg(w4, true, t, 4242) >= 0 && elementOf(w4, w4.active) == NORMAL, "rare egg hatches NORMAL");
  for (int i = 0; i < 20; i++) {
    w4.eggs = 1;
    int s = useEgg(w4, false, t, 100 + i);
    if (s < 0) break;
    CHECK(elementOf(w4, s) != NORMAL, "normal eggs never give NORMAL");
    w4.slot[s].stage = EMPTY;
  }

  // a boss fight from the menu, then the prize screen
  World w5;
  uint32_t t5 = t;
  threeAdults(w5, t5, 4, 6, 8);
  HostPlatform p5(31);
  p5.t = t5;
  App a5(w5, p5);
  ms = 1000;
  a5.begin(ms);
  press(a5, p5, ms, BTN_A);
  toMenu(a5, p5, ms, M_DUNGEON, true);
  shot(a5, "34_menu_dungeon");
  press(a5, p5, ms, BTN_B);
  CHECK(a5.scene == SC_DUNGEON, "dungeon opens, scene=%d", a5.scene);
  shot(a5, "34_dungeon");
  int won = 0, fights = 0;
  bool shotBoss = false;
  // a champion team for the screenshots, so the first fight is a win
  for (int i = 0; i < 3; i++) w5.slot[i].hp = 250, w5.slot[i].atk = 120, w5.slot[i].def = 90, w5.slot[i].spd = 60;
  for (int f = 0; f < DUNGEON_TRIES; f++) {
    press(a5, p5, ms, BTN_B);
    if (a5.scene != SC_BATTLE) break;
    fights++;
    int steps = 0;
    while (a5.scene == SC_BATTLE && steps < 20000) {
      static const uint8_t K[3] = {BTN_A, BTN_B, BTN_C};
      uint8_t b = (steps % 3 == 1) ? K[(steps / 3 * 7) % 3] : 0;
      ms += 33;
      a5.update(ms, b);
      if (!shotBoss && steps == 60) {
        shot(a5, "35_boss_fight");
        shotBoss = true;
      }
      steps++;
    }
    press(a5, p5, ms, 0, 30);
    press(a5, p5, ms, BTN_B);
    if (a5.scene == SC_LOOT) {
      won++;
      if (won == 1) shot(a5, "36_loot");
      press(a5, p5, ms, 0, 30);
      press(a5, p5, ms, BTN_B);
    }
    for (int i = 0; i < 3; i++) w5.slot[i].injury = 0;  // healed between tries
    press(a5, p5, ms, BTN_A);
    toMenu(a5, p5, ms, M_DUNGEON, true);
    press(a5, p5, ms, BTN_B);
  }
  CHECK(fights == DUNGEON_TRIES, "three boss fights a day: %d", fights);
  press(a5, p5, ms, BTN_B);
  CHECK(a5.scene == SC_DUNGEON, "no fourth try today");
  shot(a5, "34_dungeon_done");
  press(a5, p5, ms, BTN_C, 3);  // closes the message
  for (int i = 0; i < 3; i++) CHECK(w5.slot[i].stage == ADULT, "the dungeon never kills");
  printf("dungeon: won %d of %d boss fights\n", won, fights);
  // the bag with eggs
  w5.eggs = 2;
  w5.rareEggs = 1;
  w5.items[IT_FOOD] = 1;  // the bag opens on the first item you have
  w5.slot[3].stage = EMPTY;
  press(a5, p5, ms, BTN_C);
  press(a5, p5, ms, BTN_A);
  toMenu(a5, p5, ms, M_BAG, true);
  press(a5, p5, ms, BTN_B);
  for (int i = 0; i < IT_COUNT + 1; i++) press(a5, p5, ms, BTN_A);
  shot(a5, "37_bag_eggs");
  press(a5, p5, ms, BTN_B);
  CHECK(w5.slot[3].stage == EGG && elementOf(w5, 3) == NORMAL && w5.active == 3, "rare egg from the bag: st=%d el=%d act=%d scene=%d eggs=%d", w5.slot[3].stage, elementOf(w5, 3), w5.active, a5.scene, w5.rareEggs);
  press(a5, p5, ms, BTN_B, 30);
  shot(a5, "37_rare_egg");
}

// Story mode, ranks, and death from fighting hurt.
static void testStory() {
  // balance: a well-raised team of three against stages 1, 10, 25, 40 and 50
  const int ST[10] = {0, 7, 9, 19, 24, 29, 34, 39, 44, 49};
  int prev = 101;
  printf("story win rate (raised team of 3):");
  for (int k = 0; k < 10; k++) {
    int s = ST[k], wins = 0;
    for (int game = 0; game < 300; game++) {
      Battle bt;
      battleStart(bt, 900 + game * 31 + s);
      for (int i = 0; i < TEAM; i++) {
        Beetle be;
        memset(&be, 0, sizeof(be));
        be.species = (game + i) % SPECIES_COUNT;
        const Species &sp = SPECIES[be.species];
        be.hp = sp.hp * 1.12f;
        be.atk = sp.atk * 1.1f;
        be.def = sp.def * 1.1f;
        be.spd = sp.spd * 1.1f;
        bt.t[0][i] = fighterFromBeetle(be, -1, (uint8_t)((game + i) % EL_BASIC));
        bt.t[1][i] = storyFighter(s, i, 3);
        if (i >= storyEnemies(s)) bt.t[1][i].hp = 0, bt.t[1][i].maxHp = 1;
      }
      Symbol r0[REEL], r1[REEL];
      int guard = 0;
      while (bt.winner < 0 && guard++ < 300) {
        makeReel(bt.t[0][bt.act[0]], r0);
        makeReel(bt.t[1][bt.act[1]], r1);
        battleRound(bt, r0[battleRand(bt) % REEL], r1[battleRand(bt) % REEL]);
      }
      if (bt.winner == 0) wins++;
    }
    int pct = wins / 3;
    printf(" S%d=%d%%", s + 1, pct);
    if (!storyBoss(s)) {
      CHECK(pct <= prev + 5, "later stages are harder (stage %d)", s + 1);
      prev = pct;
    }
  }
  printf("\n");

  // drops: items more often than the skill, missing drops get easier, the third clear gives the skill
  uint32_t t = makeTime(2026, 12, 17, 9, 0);
  World w;
  worldInit(w, t);
  CHECK(storyRate(w, 0, 0) > storyRate(w, 0, 2) && storyRate(w, 0, 1) > storyRate(w, 0, 2), "items drop more than skills");
  int r1 = storyRate(w, 3, 1);
  int got = 0, clearsToSkill = 0;
  for (int c = 0; c < 3; c++) {
    Loot l = storyLoot(w, 3, 5u + c * 977u);
    for (int i = 0; i < l.n; i++)
      if (l.kind[i] >= LOOT_SKILL) got++, clearsToSkill = c + 1;
    if (c == 0 && !(w.storyGot[3] & 2)) CHECK(storyRate(w, 3, 1) > r1, "a missing item gets easier");
  }
  CHECK(got == 1 && skillOwned(w, SK_ST0), "the stage's skill comes by the third clear (clear %d)", clearsToSkill);
  CHECK(storyRate(w, 3, 2) == 0, "nothing more to find once owned");
  CHECK(w.storyDone == 0, "a replay of a later stage does not move progress");
  storyLoot(w, 0, 1);
  CHECK(w.storyDone == 1, "stage 1 cleared opens stage 2");
  // rank
  CHECK(rankOf(w) == 0, "rookie at first");
  CHECK(addRankPts(w, 30) && rankOf(w) == 1, "bronze at 30 points");
  CHECK(!addRankPts(w, 10), "no new rank yet");

  // the story screen and a stage fight from the menu
  World w5;
  uint32_t t5 = t;
  threeAdults(w5, t5, 2, 5, 7);
  w5.storyDone = 12;
  w5.rankPts = 90;
  for (int i = 0; i < 3; i++) w5.lv[i] = (uint8_t)(12 + i);  // the best is Lv.14: stage 13 needs Lv.13
  w5.storyClears[12] = 1;
  w5.storyGot[12] = 1;
  HostPlatform p5(77);
  p5.t = t5;
  App a5(w5, p5);
  uint32_t ms = 1000;
  a5.begin(ms);
  press(a5, p5, ms, BTN_A);
  toMenu(a5, p5, ms, M_STORY, true);
  shot(a5, "38_menu_story");
  press(a5, p5, ms, BTN_B);
  CHECK(a5.scene == SC_STORY, "story opens, scene=%d", a5.scene);
  shot(a5, "38_story");
  // a champion team for the screenshots, cleared twice before: the third clear gives the skill
  for (int i = 0; i < 3; i++) w5.slot[i].hp = 250, w5.slot[i].atk = 150, w5.slot[i].def = 120, w5.slot[i].spd = 80;
  w5.storyClears[12] = 2;
  press(a5, p5, ms, BTN_B);
  CHECK(a5.scene == SC_BATTLE, "stage fight starts, scene=%d", a5.scene);
  int steps = 0;
  while (a5.scene == SC_BATTLE && steps < 20000) {
    static const uint8_t K[3] = {BTN_A, BTN_B, BTN_C};
    ms += 33;
    a5.update(ms, (steps % 3 == 1) ? K[(steps / 3 * 7) % 3] : 0);
    if (steps == 60) shot(a5, "39_story_fight");
    steps++;
  }
  press(a5, p5, ms, 0, 30);
  shot(a5, "39_story_end");
  press(a5, p5, ms, BTN_B);
  CHECK(a5.scene == SC_LOOT, "story loot, scene=%d", a5.scene);
  shot(a5, "40_story_loot");
  CHECK(skillOwned(w5, SK_ST0 + 2), "won VENOM BITE on the third clear of stage 13");
  CHECK(w5.storyDone == 13, "stage 13 cleared");
  press(a5, p5, ms, 0, 30);
  press(a5, p5, ms, BTN_B);
  // the library shows story skills: owned one, and the locked ones with their stages
  press(a5, p5, ms, BTN_A);
  toMenu(a5, p5, ms, M_SKILL, true);
  press(a5, p5, ms, BTN_B);
  press(a5, p5, ms, BTN_B);
  for (int i = 0; i < SK_ST0 + 2; i++) press(a5, p5, ms, BTN_A);
  shot(a5, "41_skills_story");
  press(a5, p5, ms, BTN_C);
  press(a5, p5, ms, BTN_C);

  // levels: exp from fights and training, capped at 50, stronger fighters
  {
    World wl;
    uint32_t tl = t;
    threeAdults(wl, tl, 0, 1, 2);
    CHECK(levelOf(wl, 0) == 1, "adults start at Lv.1");
    CHECK(addExp(wl, 0, expNeed(1)) == 1 && levelOf(wl, 0) == 2, "level up");
    addExp(wl, 0, 60000);
    CHECK(levelOf(wl, 0) == LV_MAX && wl.exp[0] == 0, "capped at 50");
    CHECK(addExp(wl, 3, 100) == 0, "no exp for an empty tank");
    Fighter a = fighterFromBeetle(wl.slot[1], 1), b2 = a;
    applyLevel(b2, 50);
    CHECK(b2.atk > a.atk && b2.maxHp > a.maxHp, "Lv.50 fights stronger");
    int total = 0;
    for (int l = 1; l < LV_MAX; l++) total += expNeed(l);
    printf("levels: %d exp from Lv.1 to Lv.50; a stage-25 win gives %d\n", total, 20 + 4 * 24);
  }
  // a replay of a cleared stage: FIGHT or AUTO, three a day
  {
    CHECK(a5.scene == SC_HOME, "back home, scene=%d", a5.scene);
    for (int i = 0; i < 3; i++) w5.slot[i].injury = 0;
    w5.storyClears[12] = 3;
    int autoWins = 0;
    for (int r = 0; r < REPLAYS_PER_DAY + 1; r++) {
      press(a5, p5, ms, BTN_A);
      toMenu(a5, p5, ms, M_STORY, true);
      press(a5, p5, ms, BTN_B);            // stage select opens on stage 14 (the next one)
      for (int i = 0; i < 13; i++) press(a5, p5, ms, BTN_A);  // wrap round to stage 13
      press(a5, p5, ms, BTN_B);            // cleared stage: FIGHT / AUTO
      if (r == REPLAYS_PER_DAY) {
        CHECK(a5.scene == SC_STORY, "no fourth replay today, scene=%d", a5.scene);
        shot(a5, "44_story_no_replays");
        press(a5, p5, ms, 0, 80);
        press(a5, p5, ms, BTN_C);
        break;
      }
      press(a5, p5, ms, BTN_A);            // AUTO
      if (r == 0) shot(a5, "44_story_auto");
      press(a5, p5, ms, BTN_B);
      CHECK(a5.scene == SC_BATTLE, "auto replay starts, scene=%d", a5.scene);
      int st = 0;
      while (a5.scene == SC_BATTLE && st++ < 20000) {
        ms += 33;
        a5.update(ms, 0);  // nobody touches a button
      }
      CHECK(a5.scene == SC_BATTLE_END, "the auto fight finishes by itself, scene=%d", a5.scene);
      if (r == 0) shot(a5, "44_auto_end");
      autoWins += w5.slot[0].wins;
      press(a5, p5, ms, 0, 30);
      press(a5, p5, ms, BTN_B);
      if (a5.scene == SC_LOOT) {
        press(a5, p5, ms, 0, 30);
        press(a5, p5, ms, BTN_B);
      }
      for (int i = 0; i < 3; i++) w5.slot[i].injury = 0;
    }
    CHECK(replaysLeft(w5, 12, p5.t) == 0 && replaysLeft(w5, 12, p5.t + DAY) == REPLAYS_PER_DAY,
          "three replays a day, fresh the next day");
    CHECK(levelOf(w5, 0) > 12, "fights give exp: Lv.%d", levelOf(w5, 0));
  }
  // one picture of each chapter's place to fight
  for (int ch = 0; ch < 5; ch++) {
    World wb;
    uint32_t tb = t;
    threeAdults(wb, tb, (uint8_t)ch, (uint8_t)(ch + 2), (uint8_t)(ch + 4));
    wb.storyDone = (uint8_t)(ch * 10);
    for (int i = 0; i < 3; i++) wb.lv[i] = 50;
    HostPlatform pb(40 + ch);
    pb.t = tb;
    App ab(wb, pb);
    uint32_t mb = 1000;
    ab.begin(mb);
    press(ab, pb, mb, BTN_A);
    toMenu(ab, pb, mb, M_STORY, true);
    press(ab, pb, mb, BTN_B);
    press(ab, pb, mb, BTN_B);
    CHECK(ab.scene == SC_BATTLE, "chapter %d fight, scene=%d", ch + 1, ab.scene);
    press(ab, pb, mb, BTN_B, 4);
    char nm[24];
    snprintf(nm, sizeof(nm), "45_chapter_%d", ch + 1);
    shot(ab, nm);
  }

  // fighting hurt: a beetle that is sent in hurt and knocked out may die
  int died = 0, diedHealthy = 0;
  for (int trial = 0; trial < 40; trial++) {
    for (int hurt = 0; hurt < 2; hurt++) {
      World w6;
      uint32_t t6 = t;
      threeAdults(w6, t6, 1, 3, 4);
      for (int i = 0; i < 3; i++) {
        w6.slot[i].hp = 20, w6.slot[i].atk = 5, w6.slot[i].def = 5;  // weak: sure to be knocked out
        w6.slot[i].injury = hurt ? 60 : 0;
      }
      HostPlatform p6(100 + trial);
      p6.t = t6;
      App a6(w6, p6);
      uint32_t m6 = 1000;
      a6.begin(m6);
      press(a6, p6, m6, BTN_A);
      toMenu(a6, p6, m6, M_STORY, true);
      press(a6, p6, m6, BTN_B);
      press(a6, p6, m6, BTN_B);
      int st = 0;
      while (a6.scene == SC_BATTLE && st++ < 20000) {
        m6 += 33;
        a6.update(m6, (st % 3 == 1) ? (uint8_t)(1 << ((st / 3 * 7) % 3)) : 0);
      }
      if (trial == 0 && hurt) shot(a6, "42_died_hurt");
      for (int i = 0; i < 3; i++)
        if (w6.slot[i].stage == DEAD) {
          CHECK(w6.slot[i].cause == C_HURT, "died of wounds");
          (hurt ? died : diedHealthy)++;
        }
    }
  }
  printf("fighting hurt: %d deaths in 120 hurt knock-outs, %d when healed\n", died, diedHealthy);
  CHECK(died > 20 && diedHealthy == 0, "hurt beetles can die, healed ones don't (story)");
  // the hurt icon on the home screen and the tanks
  World w7;
  uint32_t t7 = t;
  threeAdults(w7, t7, 0, 4, 6);
  w7.slot[0].injury = 55;
  w7.slot[1].injury = 40;
  HostPlatform p7(5);
  p7.t = t7;
  App a7(w7, p7);
  ms = 1000;
  a7.begin(ms);
  press(a7, p7, ms, 0, 10);
  shot(a7, "43_hurt_home");
  press(a7, p7, ms, BTN_A);
  toMenu(a7, p7, ms, M_TANK, true);
  press(a7, p7, ms, BTN_B);
  shot(a7, "43_hurt_tanks");
}

// Trading over the link: a beetle for a skill, then a refused trade.
static void testTrade() {
  uint32_t t = makeTime(2026, 12, 19, 18, 0);
  World w1, w2;
  uint32_t t1 = t, t2 = t;
  threeAdults(w1, t1, 2, 3, 6);  // A has three adults and an empty tank
  worldInit(w2, t2);             // B: only a larva, but a story skill and items
  startLarva(w2.slot[0], 1, 3, t2);
  w2.storyOwned = 1 << 5;        // IRON PIERCE
  w2.items[IT_TIME] = 2;
  w1.lv[1] = 17;
  HostPlatform p1(61), p2(62);
  p1.t = p2.t = t;
  Pipe a2b, b2a;
  p1.out = &a2b;
  p1.in = &b2a;
  p2.out = &b2a;
  p2.in = &a2b;
  App A(w1, p1), B(w2, p2);
  uint32_t ms = 1000;
  A.begin(ms);
  B.begin(ms);
  auto open = [&](App &x, HostPlatform &p, bool host) {
    press(x, p, ms, BTN_A);
    toMenu(x, p, ms, M_LINK, true);
    press(x, p, ms, BTN_B);
    press(x, p, ms, BTN_A);  // TRADE
    if (&x == &A) shot(x, "47_link_mode");
    press(x, p, ms, BTN_B);
    if (!host) press(x, p, ms, BTN_A);
    press(x, p, ms, BTN_B);
  };
  open(A, p1, true);
  open(B, p2, false);
  auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      ms += 33;
      A.update(ms, 0);
      B.update(ms, 0);
    }
  };
  run(30);
  CHECK(A.scene == SC_TRADE && B.scene == SC_TRADE, "both in trade, A=%d B=%d", A.scene, B.scene);
  // A offers the beetle in tank 2 (Lv.17): its options are NOTHING and the three beetles
  uint8_t givenSpecies = w1.slot[1].species;
  press(A, p1, ms, BTN_A);
  press(A, p1, ms, BTN_A);
  shot(A, "47_trade_pick");
  press(A, p1, ms, BTN_B);  // offer beetle in tank 2 (index 1)
  // B offers IRON PIERCE: options [NOTHING, TIME BOOST, IRON PIERCE]
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_B);
  run(40);
  // OK can't be pressed before both offers have been looked at for 5 s
  press(A, p1, ms, BTN_A);  // CHAT -> OK
  press(A, p1, ms, BTN_B);
  CHECK(A.tradeMyOk() == 0 && A.tradeWaitLeft() > 0, "too early to say OK (%d s left)", A.tradeWaitLeft());
  run(10);
  shot(A, "47_trade_offers");
  // B says thanks with a face
  press(B, p2, ms, BTN_B);  // CHAT
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_A);
  shot(B, "47_trade_chat");
  press(B, p2, ms, BTN_B);
  run(10);
  CHECK(A.tradeTheirEmote() == 4, "A sees B's THANKS face (%d)", A.tradeTheirEmote());
  shot(A, "47_trade_emote");
  run(160);
  press(A, p1, ms, BTN_B);  // OK
  run(10);
  CHECK(A.tradeMyOk() == 1, "A said OK after looking");
  // B changes its mind: TIME BOOST instead. A's OK is gone and the clock restarts
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_A);  // CHANGE
  press(B, p2, ms, BTN_B);
  press(B, p2, ms, BTN_A);
  press(B, p2, ms, BTN_A);  // NOTHING -> TIME BOOST
  press(B, p2, ms, BTN_B);
  run(10);
  CHECK(A.tradeMyOk() == 0 && A.tradeWaitLeft() > 0, "a changed offer cancels A's OK and restarts the countdown");
  CHECK(w1.slot[1].stage == ADULT, "nothing traded yet");
  shot(A, "47_trade_changed");
  run(170);
  press(A, p1, ms, BTN_B);  // OK again
  run(20);
  shot(B, "47_trade_they_said_yes");
  press(B, p2, ms, BTN_A);  // CHAT -> OK
  press(B, p2, ms, BTN_B);
  run(60);
  CHECK(A.scene == SC_TRADE && B.scene == SC_TRADE, "still on the result screen");
  shot(B, "47_trade_done");
  CHECK(w1.slot[1].stage == EMPTY, "A gave the beetle away");
  CHECK(w1.items[IT_TIME] >= 1 && w2.items[IT_TIME] == 1 && skillOwned(w2, SK_ST0 + 5), "the time boost moved to A");
  int got = -1;
  for (int i = 0; i < SLOTS; i++)
    if (w2.slot[i].stage == ADULT) got = i;
  CHECK(got >= 0 && levelOf(w2, got) == 17 && w2.slot[got].species == givenSpecies,
        "B got the Lv.17 beetle (slot %d)", got);
  press(A, p1, ms, BTN_B, 10);
  press(B, p2, ms, BTN_B, 10);
  CHECK(A.scene == SC_HOME && B.scene == SC_HOME, "both home");
  // a refused trade changes nothing
  uint8_t timeBefore = w2.items[IT_TIME];
  open(A, p1, true);
  open(B, p2, false);
  run(30);
  press(A, p1, ms, BTN_B);  // A offers nothing
  press(B, p2, ms, BTN_A);  // B: TIME BOOST
  press(B, p2, ms, BTN_B);
  run(40);
  press(A, p1, ms, BTN_C);  // QUIT
  press(A, p1, ms, BTN_B);
  run(40);
  CHECK(B.scene == SC_TRADE && w2.items[IT_TIME] == timeBefore, "quitting means no trade");
  shot(B, "47_trade_refused");
  run(50);
  press(A, p1, ms, BTN_B, 60);
  press(B, p2, ms, BTN_B, 60);
  CHECK(A.scene == SC_HOME && B.scene == SC_HOME, "both home again A=%d B=%d", A.scene, B.scene);
}

// The grown beetle roams a 3D tank floor: walks, turns to every side, flies.
static void testRoam() {
  uint32_t t = makeTime(2026, 12, 18, 10, 0);
  World w;
  uint32_t tt = t;
  threeAdults(w, tt, 3, 0, 0);
  HostPlatform p(5);
  p.t = tt;
  App a(w, p);
  uint32_t ms = 1000;
  a.begin(ms);
  char nm[40];
  for (int i = 0; i < 300; i++) {  // 60 s, a frame every 200 ms
    ms += 200;
    a.update(ms, 0);
    if (i % 6 == 0) {
      snprintf(nm, sizeof(nm), "49_roam_%02d", i / 6);
      shot(a, nm);
    }
  }
  CHECK(a.scene == SC_HOME, "still home");
  // within a few minutes it climbs the log and walks along the top
  bool perched = false;
  for (int i = 0; i < 900 && !perched; i++) {
    ms += 200;
    a.update(ms, 0);
    perched = a.roamPerched();
  }
  CHECK(perched, "the beetle climbs onto the log");
  for (int i = 0; i < 24; i++) {
    ms += 200;
    a.update(ms, 0);
    if (i % 6 == 0) {
      snprintf(nm, sizeof(nm), "56_perch_%d", i / 6);
      shot(a, nm);
    }
  }
  // every species on the log in the tank
  for (int sp = 0; sp < SPECIES_COUNT; sp++) {
    World ws;
    uint32_t ts = t;
    threeAdults(ws, ts, (uint8_t)sp, 0, 0);
    ws.slot[0].sizeMm = SPECIES[sp].mmMax;
    ws.slot[0].redEye = sp == 13;
    HostPlatform ps(7);
    ps.t = ts;
    App as(ws, ps);
    uint32_t m2 = 1000;
    as.begin(m2);
    for (int i = 0; i < 3; i++) m2 += 200, as.update(m2, 0);
    as.forcePerch(0.1f, 0.5f);
    m2 += 50;
    as.update(m2, 0);
    as.forcePerch(0.1f, 0.5f);
    snprintf(nm, sizeof(nm), "57_log_%02d", sp);
    shot(as, nm);
  }
  // every species from eight sides, and flying
  static HostGfx g;
  for (int sp = 0; sp < SPECIES_COUNT; sp++) {
    g.fill(C_LEAF);
    for (int k = 0; k < 8; k++) {
      float yaw = -k * 3.14159f / 4;
      drawBeetle3D(g, (uint8_t)sp, SPECIES[sp].mmMax, 40 + (k % 4) * 54, k < 4 ? 90 : 160, 0.9f, yaw, 0.42f, 0, -1, 0);
    }
    drawBeetle3D(g, (uint8_t)sp, SPECIES[sp].mmMax, CENTER, 225, 0.9f, -0.5f, 0.42f, 0, 0.8f, 10);
    g.text(CENTER, 10, SPECIES[sp].name, C_INK, 1, MIDDLE);
    snprintf(nm, sizeof(nm), "50_sides_%d", sp);
    g.savePPM(outDir + nm + ".ppm");
  }
}

// Red eyes: about one egg in 40, a little stronger as an adult; old saves
// clear the byte that used to be padding; a trade carries them.
static void testRedEye() {
  uint32_t t = makeTime(2026, 12, 20, 9, 0);
  World w;
  worldInit(w, t);
  int red = 0;
  const int N = 8000;
  for (int i = 0; i < N; i++) {
    placeEgg(w, 0, (uint8_t)(i % SPECIES_COUNT), 0, 0, t, (uint32_t)i * 2654435761u + 99);
    red += w.slot[0].redEye;
  }
  float pc = 100.0f * red / N;
  printf("red eyes: %.2f%% of %d eggs (aim %.1f%%)\n", pc, N, 100.0f / RED_EYE_ODDS);
  CHECK(pc > 1.5f && pc < 3.6f, "red eyes are rare: %.2f%%", pc);
  // same care, red eyes or not: the red-eyed adult is stronger at everything
  uint32_t ta = t, tb = t;
  World wa, wb;
  worldInit(wa, ta);
  worldInit(wb, tb);
  placeEgg(wa, 0, 3, 0, 0, ta, 1);
  placeEgg(wb, 0, 3, 0, 0, tb, 1);
  wa.slot[0].redEye = 0;
  wb.slot[0].redEye = 1;
  ta += 10, tb += 10;
  hatchEggs(wa, ta);
  hatchEggs(wb, tb);
  CHECK(wb.slot[0].redEye == 1 && wb.slot[0].stage == LARVA, "hatching keeps red eyes");
  for (int h = 0; h < 24 * 3 && (wa.slot[0].stage != ADULT || wb.slot[0].stage != ADULT); h += 4) {
    ta += 4 * HOUR, tb += 4 * HOUR;
    worldCatchUp(wa, ta, 42);
    worldCatchUp(wb, tb, 42);
    careWell(wa, wa.slot[0]);
    careWell(wb, wb.slot[0]);
  }
  const Beetle &na = wa.slot[0], &rb = wb.slot[0];
  printf("red eyes: normal %d/%d/%d/%d, red %d/%d/%d/%d\n", na.hp, na.atk, na.def, na.spd, rb.hp, rb.atk, rb.def, rb.spd);
  CHECK(na.stage == ADULT && rb.stage == ADULT, "both grew up %d %d", na.stage, rb.stage);
  CHECK(rb.hp > na.hp && rb.atk > na.atk && rb.def >= na.def && rb.spd >= na.spd && rb.hp < na.hp * 1.12f,
        "red eyes: a little higher stats");
  // a version 13 save: the padding byte may hold junk, it loads as no red eyes
  World old = wb;
  old.magic = SAVE_MAGIC_V13;
  old.slot[0].redEye = 0x5a;
  CHECK(worldLoad(old, sizeof(World)) && old.magic == SAVE_MAGIC && old.slot[0].redEye == 0 &&
            old.rareQ[0] == wb.rareQ[0] && old.pityLoss == wb.pityLoss,
        "a version 13 save loads without red eyes");
  // a red-eyed beetle in a fight keeps its red eyes
  Fighter f = fighterFromBeetle(rb, 0, 1);
  CHECK(f.redEye == 1, "fighters keep red eyes");
  // a picture: the tank with a red-eyed beetle, and one in a fight
  HostPlatform p(3);
  p.t = tb;
  wb.lastSim = tb;
  App a(wb, p);
  uint32_t ms = 1000;
  a.begin(ms);
  for (int i = 0; i < 5; i++) ms += 200, a.update(ms, 0);
  a.forcePerch(0.0f, -0.3f);
  shot(a, "58_red_eye");
}

// Element skills: 2x on a weak element; fire may burn (10 HP a round for 3
// rounds), thunder may stun (skip a move), water may make the rival dizzy.
static void testStackDamage() {
  // a base hit, then 1, 2 and 3 landed slider presses: x0.5, x2, x3
  int dmg[4];
  for (int st = 0; st < 4; st++) {
    Battle b;
    memset(&b, 0, sizeof(b));
    battleStart(b, 77);
    for (int s = 0; s < 2; s++)
      for (int j = 0; j < TEAM; j++) {
        Fighter &f = b.t[s][j];
        f.species = 0, f.maxHp = f.hp = 900, f.atk = 30, f.def = 20, f.spd = s ? 10 : 30, f.defMult = 1;
        f.el = EARTH;
        f.slot = -1;
      }
    battleRound(b, S_TACKLE, S_GUARD, 60, 0, (uint8_t)st, 0);
    dmg[st] = 900 - b.t[1][0].hp;
  }
  printf("stacked damage: base %d, 1 hit %d, 2 hits %d, 3 hits %d\n", dmg[0], dmg[1], dmg[2], dmg[3]);
  CHECK(dmg[1] * 2 >= dmg[0] - 1 && dmg[1] * 2 <= dmg[0] + 1, "1 hit does half");
  CHECK(dmg[2] >= dmg[0] * 2 - 1 && dmg[2] <= dmg[0] * 2 + 1, "2 hits do double");
  CHECK(dmg[3] >= dmg[0] * 3 - 1 && dmg[3] <= dmg[0] * 3 + 1, "3 hits do triple");
}

static void testElementEffects() {
  CHECK(elMult(FIRE, WIND) == 2.0f && elMult(WATER, FIRE) == 2.0f && elMult(LIGHT, DARK) == 2.0f,
        "a weak element takes double from element skills");
  CHECK(weakTo(THUNDER) == EARTH && weakTo(FIRE) == WATER, "weakTo");
  int got[3] = {0, 0, 0};
  const Element E[3] = {FIRE, THUNDER, WATER};
  const int N = 3000;
  for (int k = 0; k < 3; k++)
    for (int i = 0; i < N; i++) {
      Battle b;
      memset(&b, 0, sizeof(b));
      battleStart(b, (uint32_t)(i * 7919 + k * 31 + 1));
      for (int s = 0; s < 2; s++)
        for (int j = 0; j < TEAM; j++) {
          Fighter &f = b.t[s][j];
          f.species = 0, f.maxHp = f.hp = 250, f.atk = 20, f.def = 20, f.spd = s ? 10 : 30, f.defMult = 1;
          f.el = s ? EARTH : E[k];
          f.slot = -1;
        }
      battleRound(b, S_ELEM1, S_TACKLE, 0, 0);
      const Fighter &d = b.t[1][0];
      bool hitBack = false;  // a stunned rival (it moves second here) loses this move
      for (int e = 0; e < b.evN; e++) hitBack |= b.ev[e].side == 1 && b.ev[e].dmg > 0;
      got[k] += k == 0 ? d.burn > 0 : k == 1 ? !hitBack : d.dizzy > 0;
    }
  printf("element effects: burn %.1f%% stun %.1f%% dizzy %.1f%%\n", 100.0f * got[0] / N, 100.0f * got[1] / N,
         100.0f * got[2] / N);
  CHECK(got[0] > N * 0.35f && got[0] < N * 0.45f, "fire burns about 40%%");
  CHECK(got[1] > N * 0.16f && got[1] < N * 0.24f, "thunder stuns about 20%%");
  CHECK(got[2] > N * 0.26f && got[2] < N * 0.34f, "water makes dizzy about 30%%");
  // burning: 10 HP at the end of each of 3 rounds; dizzy lasts one round
  Battle b;
  memset(&b, 0, sizeof(b));
  battleStart(b, 5);
  for (int s = 0; s < 2; s++)
    for (int j = 0; j < TEAM; j++) {
      Fighter &f = b.t[s][j];
      f.maxHp = f.hp = 200, f.atk = 20, f.def = 20, f.spd = 20, f.defMult = 1, f.slot = -1;
    }
  b.t[1][0].burn = BURN_ROUNDS;
  b.t[1][0].dizzy = 2;
  int hp0 = b.t[1][0].hp;
  battleRound(b, S_GUARD, S_GUARD, 0, 0);
  CHECK(b.t[1][0].hp == hp0 - BURN_HP && b.t[1][0].dizzy == 1, "burn ticks, dizzy for the next round");
  battleRound(b, S_GUARD, S_GUARD, 0, 0);
  battleRound(b, S_GUARD, S_GUARD, 0, 0);
  battleRound(b, S_GUARD, S_GUARD, 0, 0);
  CHECK(b.t[1][0].hp == hp0 - 3 * BURN_HP && b.t[1][0].burn == 0 && b.t[1][0].dizzy == 0, "burn for 3 rounds");
}

// Settings, the keeper's name and birthday, and the birthday party.
static void testKeeper() {
  uint32_t t = makeTime(2026, 12, 18, 9, 0);
  World w;
  worldInit(w, t);
  HostPlatform p(9);
  p.t = t;
  p.askOwner = true;
  App a(w, p);
  uint32_t ms = 1000;
  a.begin(ms);
  CHECK(a.scene == SC_OWNER, "a new game asks the keeper's name, scene=%d", a.scene);
  auto letter = [&](char c) {
    for (int i = 0; i <= c - 'A'; i++) press(a, p, ms, BTN_A);
    press(a, p, ms, BTN_B);
  };
  letter('K');
  letter('H');
  letter('I');
  letter('N');
  shot(a, "51_keeper_name");
  for (int i = 0; i < 27; i++) press(a, p, ms, BTN_A);  // past Z to the tick: done
  press(a, p, ms, BTN_B);
  for (int i = 0; i < 17; i++) press(a, p, ms, BTN_A);  // day 18
  press(a, p, ms, BTN_B);
  for (int i = 0; i < 11; i++) press(a, p, ms, BTN_A);  // December
  shot(a, "51_keeper_birthday");
  int coins = w.coins, eggs = w.eggs;
  press(a, p, ms, BTN_B);
  CHECK(!strcmp(w.owner, "KHIN") && w.bdDay == 18 && w.bdMonth == 12, "keeper %s %d/%d", w.owner, w.bdDay, w.bdMonth);
  press(a, p, ms, 0, 3);
  CHECK(a.scene == SC_BIRTHDAY, "today is the keeper's birthday, scene=%d", a.scene);
  CHECK(w.coins == coins + 300 && w.eggs == eggs + 1 && w.items[IT_TIME] >= 1, "birthday gifts in the bag");
  press(a, p, ms, 0, 40);
  CHECK(a.scene == SC_BIRTHDAY, "the song plays on until a button");
  shot(a, "52_birthday");
  press(a, p, ms, BTN_B);
  press(a, p, ms, 0, 3);
  CHECK(a.scene == SC_HOME, "back home, scene=%d", a.scene);
  // the next day the clock is turned back to the birthday: song, no gifts
  p.t += DAY;
  w.wallOffset = -(int32_t)DAY;
  coins = w.coins;
  press(a, p, ms, 0, 3);
  CHECK(a.scene == SC_BIRTHDAY && w.coins == coins, "a turned-back clock: the party but no gifts scene=%d coins %d %d", a.scene, w.coins, coins);
  press(a, p, ms, 0, 20);
  shot(a, "52_birthday_no_gifts");
  press(a, p, ms, BTN_B);
  press(a, p, ms, 0, 3);
  CHECK(a.scene == SC_HOME, "and only once for that date");
  // setting the clock a year ahead moves only what is shown
  uint32_t simBefore = w.lastSim;
  press(a, p, ms, BTN_A);
  toMenu(a, p, ms, M_CLOCK, true);
  press(a, p, ms, BTN_B);
  CHECK(a.scene == SC_CLOCK, "clock screen");
  press(a, p, ms, BTN_A);  // next year
  for (int i = 0; i < 5; i++) press(a, p, ms, BTN_B);
  CHECK(a.scene == SC_HOME && w.wallOffset > 360 * (int32_t)DAY && p.t < makeTime(2027, 1, 1, 0, 0) &&
            w.lastSim <= p.t && simBefore <= p.t,
        "a new date changes no progress (offset %d)", w.wallOffset);
  press(a, p, ms, 0, 3);
  CHECK(a.scene == SC_HOME && w.coins == coins, "no birthday gifts from a moved clock");
  w.wallOffset = 0;
  // the setup menu
  press(a, p, ms, BTN_A, 1);
  press(a, p, ms, 0, 70);  // let the message go
  press(a, p, ms, BTN_A);
  toMenu(a, p, ms, M_SETUP, true);
  press(a, p, ms, BTN_B);
  CHECK(a.scene == SC_SETUP, "setup opens, scene=%d", a.scene);
  press(a, p, ms, BTN_B);  // brightness 5 -> 1
  CHECK(brightLevel(w) == 1 && p.bright == 1, "dimmer screen");
  press(a, p, ms, BTN_B);
  press(a, p, ms, BTN_B);  // 3
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);  // sound 3 -> 0 (off)
  CHECK(volumeLevel(w) == 0 && p.vol == 0, "sound off");
  press(a, p, ms, BTN_B);
  press(a, p, ms, BTN_B);  // 2
  shot(a, "53_setup");
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);  // DELETE SAVE
  press(a, p, ms, BTN_B);  // NO
  CHECK(a.scene == SC_SETUP && w.owner[0], "NO keeps the save");
  press(a, p, ms, BTN_B);
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);  // DELETE
  shot(a, "53_delete_really");
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_B);  // DELETE again
  CHECK(!w.owner[0] && a.scene == SC_OWNER && volumeLevel(w) == 2, "save deleted, settings kept, a new keeper");
}

// The dungeon boss of each day is a venomous creature; A shows today's prize.
static void testBosses() {
  uint32_t t0 = makeTime(2026, 12, 20, 10, 0);
  bool seen[CREATURES] = {};
  for (int d = 0; d < CREATURES; d++) {
    uint32_t t = t0 + d * DAY;
    World w;
    uint32_t tt = t;
    threeAdults(w, tt, 3, 5, 0);
    HostPlatform p(70 + d);
    p.t = tt;
    App a(w, p);
    uint32_t ms = 1000;
    a.begin(ms);
    uint8_t k = bossKind(p.t);
    seen[k] = true;
    press(a, p, ms, BTN_A);
    toMenu(a, p, ms, M_DUNGEON, true);
    press(a, p, ms, BTN_B);
    CHECK(a.scene == SC_DUNGEON, "dungeon opens");
    char nm[40];
    snprintf(nm, sizeof(nm), "54_boss_%d", k);
    shot(a, nm);
    if (d == 0) {
      w.pity = 3;
      w.pityLoss = 2;
      press(a, p, ms, BTN_A);
      shot(a, "54_prize");
      CHECK(rareEggRate(w) == RARE_BASE + 3 * RARE_PER_WIN + 2 * RARE_PER_LOSS, "rate grows with wins and losses");
    }
    press(a, p, ms, BTN_B);
    press(a, p, ms, 0, 80);
    snprintf(nm, sizeof(nm), "55_boss_fight_%d", k);
    shot(a, nm);
    if (d == 0) {  // status tags: my beetle burning and dizzy, the boss stunned
      Battle &bb = a.battleState();
      bb.t[0][bb.act[0]].burn = 2;
      bb.t[0][bb.act[0]].dizzy = 1;
      bb.t[1][bb.act[1]].stun = 1;
      shot(a, "59_status_tags");
    }
  }
  int nSeen = 0;
  for (int i = 0; i < CREATURES; i++) nSeen += seen[i];
  CHECK(nSeen == CREATURES, "every creature over %d days, saw %d", CREATURES, nSeen);
  // a rare egg remembers the day's prize species
  World w;
  uint32_t t = t0;
  worldInit(w, t);
  Loot l;
  int got = 0;
  for (int i = 0; i < 400 && !got; i++) {
    l = dungeonLoot(w, 1234 + i * 7919, t0);
    got = w.rareEggs;
  }
  CHECK(got == 1 && w.rareQ[0] == bossPrize(t0) + 1 && w.pity == 0, "rare egg of the prize species");
  int slot = useEgg(w, true, t0, 99);
  CHECK(slot >= 0 && w.slot[slot].species == bossPrize(t0) && w.rareEggs == 0, "it hatches that species");
}

// Home scenes unlock with story chapters; old saves still load.
static void testScenes() {
  uint32_t t = makeTime(2026, 12, 18, 9, 0);
  World w;
  uint32_t tt = t;
  threeAdults(w, tt, 3, 5, 0);
  startLarva(w.slot[3], 4, 2, t - 3 * HOUR);
  CHECK(sceneOpen(w, 0) && sceneOpen(w, 1) && !sceneOpen(w, 2), "only the first chapter's scene at first");
  w.storyDone = 40;
  CHECK(sceneOpen(w, 5), "all five once chapter 5 is reached");
  HostPlatform p(3);
  p.t = tt;
  App a(w, p);
  uint32_t ms = 1000;
  a.begin(ms);
  w.storyDone = 12;  // chapters 1 and 2 reached
  press(a, p, ms, BTN_A);
  toMenu(a, p, ms, M_SCENE, true);
  press(a, p, ms, BTN_B);
  CHECK(a.scene == SC_SCENE, "scene picker, scene=%d", a.scene);
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_A);
  press(a, p, ms, BTN_A);
  shot(a, "46_scene_locked");
  press(a, p, ms, BTN_B);
  CHECK(w.homeBg == 0, "a locked scene can't be used");
  press(a, p, ms, 0, 70);
  w.storyDone = 40;
  const char *nm[5] = {"46_home_wood", "46_home_river", "46_home_fire", "46_home_sky", "46_home_king"};
  for (int c = 1; c <= 5; c++) {
    w.homeBg = (uint8_t)c;
    w.active = (uint8_t)(c % 2 ? 0 : 3);  // adults and a larva
    if (a.scene != SC_HOME) press(a, p, ms, BTN_C);
    press(a, p, ms, 0, 4);
    shot(a, nm[c - 1]);
  }
  // the sky follows the device clock: morning, evening and night
  const int HR[3] = {9, 17, 22};
  const char *sk[2][3] = {{"48_sky_day", "48_sky_evening", "48_sky_night"},
                          {"48_river_day", "48_river_evening", "48_river_night"}};
  w.active = 0;
  for (int k = 0; k < 3; k++) {
    p.t = tt + (uint32_t)(HR[k] - 9) * HOUR;
    for (int j = 0; j < 2; j++) {
      w.homeBg = (uint8_t)(j ? 2 : 0);
      press(a, p, ms, 0, 4);
      shot(a, sk[j][k]);
    }
  }
  w.homeBg = 0;
  // an old save (version 7, padded at the end) still loads
  World old = w;
  old.magic = SAVE_MAGIC_V7;
  uint32_t n = (uint32_t)((offsetof(World, storyOwned) + 3) & ~3u);
  CHECK(worldLoad(old, n) && old.magic == SAVE_MAGIC && old.storyDone == 0 && old.coins == w.coins,
        "a version 7 save loads");
  World v9 = w;
  v9.magic = SAVE_MAGIC_V9;
  n = (uint32_t)((offsetof(World, homeBg) + 3) & ~3u);
  CHECK(worldLoad(v9, n) && v9.homeBg == 0 && v9.storyDone == w.storyDone, "a version 9 save loads");
}

// Every species' grub at L1, L2 and L3 (start and end) on one real-size scale.
static void larvaScale() {
  const int W = 900, H = 110 + SPECIES_COUNT * 104;
  std::vector<uint16_t> img(W * H, C_LEAF);
  struct Big : Gfx {
    std::vector<uint16_t> &im;
    int w, h;
    Big(std::vector<uint16_t> &i, int w_, int h_) : im(i), w(w_), h(h_) {}
    void fillRect(int x, int y, int ww, int hh, uint16_t c) override {
      for (int yy = y; yy < y + hh; yy++)
        for (int xx = x; xx < x + ww; xx++)
          if (xx >= 0 && yy >= 0 && xx < w && yy < h) im[yy * w + xx] = c;
    }
  } g(img, W, H);
  static uint16_t buf[LARVA_W * LARVA_H];
  static const float G[5] = {8, 25, 36, 70, 100};
  static const char *const LB[5] = {"L1", "L2", "L3 START", "L3", "L3 FULL"};
  g.text(W / 2, 12, "GRUBS AT REAL SCALE (BIG MALES)", C_INK, 2, MIDDLE);
  for (int j = 0; j < 5; j++) g.text(250 + j * 140, 48, LB[j], C_INK, 2, MIDDLE);
  for (int i = 0; i < SPECIES_COUNT; i++) {
    int y = 130 + i * 104;
    g.fillRect(0, y + 50, W, 1, C_LEAF2);
    g.text(12, y - 14, SPECIES[i].name, C_INK, 2);
    char t[32];
    snprintf(t, sizeof(t), "L3 %dMM %dG", GRUB[i].lenMm, GRUB[i].weightG);
    g.text(12, y + 8, t, C_INK, 1);
    for (int j = 0; j < 5; j++) {
      Px p(LARVA_W, LARVA_H, buf);
      larvaModel(p, i, G[j], SPR_OK, false, 0);
      p.blit(g, 250 + j * 140 - LARVA_W, y - LARVA_H, 2);
      float len, wt, rad, head;
      larvaSize(i, G[j], len, wt, rad, head);
      if (wt < 1) snprintf(t, sizeof(t), "%.1fG", wt);
      else snprintf(t, sizeof(t), "%.0fG", wt);
      g.text(250 + j * 140, y + 44, t, C_INK, 1, MIDDLE);
    }
  }
  FILE *f = fopen((outDir + "27_larva_scale.ppm").c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", W, H);
  for (uint16_t c : img) {
    uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63),
                      (uint8_t)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

// Records the hit animations of arena fights as numbered frames (for a GIF).
static void recordFights(const char *dir) {
  static const uint8_t teams[2][3] = {{0, 1, 3}, {5, 2, 8}};
  int n = 0;
  static HostGfx g;
  for (auto &tm : teams) {
    uint32_t t = makeTime(2026, 12, 15, 20, 49);
    World w;
    threeAdults(w, t, tm[0], tm[1], tm[2]);
    w.league = 2;
    HostPlatform p(5 + n);
    p.t = t;
    App a(w, p);
    uint32_t ms = 1000;
    a.begin(ms);
    press(a, p, ms, BTN_A);
    toMenu(a, p, ms, M_ARENA, true);
    press(a, p, ms, BTN_B);
    press(a, p, ms, BTN_B);
    int hits = 0, guard = 0;
    bool was = false;
    while (a.scene == SC_BATTLE && hits < 7 && guard++ < 20000) {
      ms += 33;
      p.shakes += (guard % 3 == 0);
      static const uint8_t K[3] = {BTN_A, BTN_B, BTN_C};
      a.update(ms, guard % 4 == 0 ? K[guard / 4 % 3] : 0);
      bool now = a.showingHit();
      if (now && !was) hits++;
      if (now && guard % 2 == 0) {
        a.draw(g);
        char name[256];
        snprintf(name, sizeof(name), "%s/f%04d.ppm", dir, n++);
        g.savePPM(name);
      }
      was = now;
    }
  }
  printf("recorded %d frames\n", n);
}

int main(int argc, char **argv) {
  if (argc > 2 && std::string(argv[1]) == "--record") {
    recordFights(argv[2]);
    return 0;
  }
  if (argc > 1) outDir = std::string(argv[1]) + "/";
  testRaising();
  testTraining();
  testArenaBalance();
  testLinkBattle();
  screenshots();
  testZipItems();
  screenshotsNew();
  testEggsDungeon();
  testStory();
  testScenes();
  testRoam();
  testRedEye();
  testElementEffects();
  testStackDamage();
  testKeeper();
  testBosses();
  testTrade();
  larvaScale();
  printf(fails ? "%d CHECK(S) FAILED\n" : "ALL CHECKS PASSED\n", fails);
  return fails ? 1 : 0;
}
