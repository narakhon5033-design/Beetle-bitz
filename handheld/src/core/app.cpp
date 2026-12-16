#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sprites.h"
#include "icons.h"
#include "models.h"
#include "creatures.h"

namespace bb {

static const char *const MENU_NAME[M_COUNT] = {"STATUS", "FEED", "WATER", "CLEAN", "HEAL",
                                               "ZIP",    "PLAY", "BAG",   "SKILL", "TRAIN",
                                               "STORY", "ARENA",  "DUNGEON", "LINK", "BOOK",  "TANK",  "SCENE", "CLOCK", "SETUP",
                                               "POWER", "SPEED", "GAME"};
static const Icon MENU_ICON[M_COUNT] = {IC_STATUS, IC_FEED, IC_WATER, IC_CLEAN, IC_HEAL,
                                        IC_ZIP,    IC_PLAY, IC_BAG,   IC_SKILL, IC_TRAIN,
                                        IC_STORY, IC_ARENA,  IC_DUNGEON, IC_LINK, IC_BOOK,  IC_TANK,  IC_SCENE, IC_CLOCK, IC_SETUP,
                                        IC_POWER, IC_SPEED, IC_GAME};
// The main menus, in ring order, and what each one opens.
struct MenuGroup {
  const char *name;
  Icon icon;
  uint8_t n;
  MenuItem items[5];
};
static const MenuGroup GROUPS[App::GROUP_N] = {
    {"TANK", IC_TANK, 1, {M_TANK}},
    {"STATUS", IC_STATUS, 1, {M_STATUS}},
    {"CARE", IC_CARE, 5, {M_FEED, M_WATER, M_CLEAN, M_HEAL, M_ZIP}},
    {"ITEMS", IC_ITEMS, 2, {M_BAG, M_SKILL}},
    {"TRAIN", IC_TRAIN, 3, {M_POWER, M_SPEED, M_GAME}},
    {"BATTLE", IC_BATTLE, 3, {M_STORY, M_DUNGEON, M_ARENA}},
    {"LINK", IC_LINK, 1, {M_LINK}},
    {"HOME", IC_HOME, 4, {M_SCENE, M_BOOK, M_CLOCK, M_SETUP}},
};

void App::menuPath(MenuItem m, int &g, int &s) {
  g = s = -1;
  for (int i = 0; i < GROUP_N; i++)
    for (int j = 0; j < GROUPS[i].n; j++)
      if (GROUPS[i].items[j] == m) {
        g = i;
        s = GROUPS[i].n > 1 ? j : -1;
        return;
      }
}
static const Icon ITEM_ICON[IT_COUNT] = {IC_IT_FOOD, IC_IT_WATER, IC_IT_VITA, IC_IT_SKIN, IC_IT_TIME};
static const char *const ITEM_HELP[IT_COUNT] = {"FULL FOOD / NOT HUNGRY", "BEST SOIL / STAMINA +1",
                                                "ALL STATS UP", "NEW COLOUR", "LARVA AND PUPA GROW FAST"};
static const char *const STAT_NAME[4] = {"HP", "ATK", "DEF", "SPD"};
static const char *const STAGE_NAME[] = {"EMPTY", "LARVA", "PUPA", "ADULT", "DEAD", "EGG"};
// The bag holds the five items and then the two kinds of egg.
constexpr int BAG_N = IT_COUNT + 2;
// Every choice menu has two options.
static const Food FOOD_MENU[2] = {SOIL, KINSHI};
static const char *const COURSE_NAME[2] = {"POWER", "SPEED"};
static const char *const LEAGUE_NAME[5] = {"VILLAGE", "MARKET", "JUNGLE", "NORTH", "GOLD RING"};

// ---- link packets: [0xB7, type, round, len, data..., checksum] ----
enum : uint8_t { PK_HELLO = 1, PK_PICK = 2, PK_TRADE = 3 };
constexpr uint8_t PK_START = 0xB7;
// battle challenges: 3 s each (rock-paper-scissors has no time limit)
constexpr uint32_t CHARGE_MS = 3000;
constexpr int SHAKE_PER_PULSE = 5;    // 20 shake pulses fill the meter
constexpr uint8_t RPS_BASE = 100;     // PICK packets carry 100 + hand in RPS rounds
constexpr uint32_t RESULT_MS = 550;   // HIT / MISS flash before the attack
constexpr uint32_t EVENT_MS = 1500;  // one attack cut-scene
// cut-scene beats (fractions of EVENT_MS)
constexpr float CUT_HIT = 0.45f;     // the flying ram connects
constexpr float CUT_SENSE = 0.28f;   // the defender senses it coming (dodge)
// mini game
constexpr uint32_t GAME_MS = 30000;
constexpr uint32_t PRIZE_WAIT = 3600;   // seconds between prize games
constexpr int LANE_X[3] = {CENTER - 60, CENTER, CENTER + 60};
constexpr int CATCH_Y = 186;

// ---------------------------------------------------------------- dates
static int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}

void dateOf(uint32_t t, int &y, int &mo, int &d, int &h, int &mi) {
  int64_t z = t / 86400 + 719468;
  uint32_t secs = t % 86400;
  h = secs / 3600;
  mi = (secs / 60) % 60;
  int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int yy = (int)(yoe + era * 400);
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  mo = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = yy + (mo <= 2);
}

uint32_t makeTime(int y, int mo, int d, int h, int mi) {
  return (uint32_t)(daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60);
}

static void fmtDate(char *out, uint32_t t) {
  int y, mo, d, h, mi;
  dateOf(t, y, mo, d, h, mi);
  sprintf(out, "%04d-%02d-%02d", y, mo, d);
}

static bool clockSet(uint32_t t) { return t > makeTime(2024, 1, 1, 0, 0); }

// ---------------------------------------------------------------- core
void App::begin(uint32_t now) {
  ms = lastInput = sceneAt = now;
  simNow();
  applySettings();
  if (!clockSet(p.now())) {
    go(SC_CLOCK);
    say("SET THE CLOCK", "FIRST", 2500);
  } else if (!w.owner[0] && p.firstRun()) {
    startOwner(false);
  }
}

void App::applySettings() {
  p.setBrightness((uint8_t)brightLevel(w));
  p.setVolume((uint8_t)volumeLevel(w));
}

// First the keeper's name (A-Z), then the birthday (day, month).
void App::startOwner(bool fromSetup) {
  ownerFromSetup = fromSetup;
  go(SC_OWNER);
  memset(ownerBuf, 0, sizeof(ownerBuf));
  memcpy(ownerBuf, w.owner, 8);
  ownerPos = (uint8_t)strlen(ownerBuf);
  if (ownerPos > 7) ownerPos = 7;
  ownerStep = 0;
  bdD = w.bdDay ? w.bdDay : 1;
  bdM = w.bdMonth ? w.bdMonth : 1;
}

// On the keeper's birthday (once a year): gifts into the bag and the party.
bool App::birthdayCheck() {
  uint32_t g = p.now();
  if (!w.owner[0] || !w.bdDay || !clockSet(g)) return false;
  uint32_t t = wall();
  int y, mo, d, h, mi;
  dateOf(t, y, mo, d, h, mi);
  uint32_t day = g / 86400 + 1;
  if (d != w.bdDay || mo != w.bdMonth || w.partyDay == day) return false;
  w.partyDay = day;  // the party shows at most once a (real) day
  go(SC_BIRTHDAY);
  msgUntil = 0;  // the party fills the screen
  tune = 0;
  tuneAt = ms + 600;
  // gifts only once a year of real play time, counted from the last gifts,
  // so turning the clock back to the birthday gives the song but no items
  giftsNow = !w.bdGiftAt || g - w.bdGiftAt >= 360u * 86400u;
  if (!giftsNow) {
    p.save(w);
    return true;
  }
  w.bdGiftAt = g;
  w.items[IT_FOOD] = (uint8_t)(w.items[IT_FOOD] + 3 > 99 ? 99 : w.items[IT_FOOD] + 3);
  w.items[IT_VITA] = (uint8_t)(w.items[IT_VITA] + 1 > 99 ? 99 : w.items[IT_VITA] + 1);
  w.items[IT_TIME] = (uint8_t)(w.items[IT_TIME] + 1 > 99 ? 99 : w.items[IT_TIME] + 1);
  w.eggs = (uint8_t)(w.eggs + 1 > 99 ? 99 : w.eggs + 1);
  addCoins(w, 300);
  p.save(w);
  return true;
}

void App::go(Scene s) {
  scene = s;
  sel = 0;
  page = 0;
  sceneAt = ms;
}

void App::say(const char *a, const char *b, uint32_t dur) {
  snprintf(msg[0], sizeof(msg[0]), "%s", a);
  snprintf(msg[1], sizeof(msg[1]), "%s", b);
  msgUntil = ms + dur;
}

void App::simNow() {
  uint8_t ev = worldCatchUp(w, p.now(), p.random32());
  alerts = ev;
  if (ev & AL_DIED) tone(330, 400);
  else if (ev & AL_EVOLVE) tone(1760, 200);
}

void App::notify(uint8_t a) {
  alerts = a;
  lastInput = ms;
}

bool App::idle(uint32_t now) const {
  if (scene == SC_BATTLE || scene == SC_LINK_WAIT || scene == SC_TRAIN) return false;
  return now - lastInput > 30000;
}

void App::tone(uint16_t freq, uint16_t dur) {
  if (volumeLevel(w) == 0) return;  // sound off
  int f = freq * 45 / 100;  // deeper than the classic toy beep
  p.beep((uint16_t)(f < 120 ? 120 : f), dur);
}

void App::update(uint32_t now, uint8_t pressed) {
  ms = now;
  if (pressed) {
    lastInput = ms;
    // key click: each button has its own pitch
    tone(pressed & BTN_B ? 1600 : pressed & BTN_A ? 1200 : 900, 35);
    if (pressed & BTN_A) aAt = ms;
    if (pressed & BTN_C) cAt = ms;
  }
  // A and C pressed together (within a moment of each other)
  bool chord = (pressed & (BTN_A | BTN_C)) && aAt && cAt &&
               (aAt > cAt ? aAt - cAt : cAt - aAt) < 350;
  if (ms - lastSim > 5000) {  // keep the world ticking while the screen is on
    lastSim = ms;
    simNow();
  }
  {
    int h = hatchEggs(w, p.now());
    if (h >= 0) {
      p.save(w);
      if (scene == SC_HOME && h == w.active) {
        say("HATCHED!", NAMES[w.slot[h].nameIdx], 1800);
        tone(1760, 150);
      }
    }
  }
  if (msgUntil > ms && pressed && scene != SC_BATTLE && scene != SC_TRAIN) {
    msgUntil = 0;  // any button dismisses a message
    return;
  }
  Beetle &b = cur();

  switch (scene) {
    case SC_HOME:
      if (menu < 0 && birthdayCheck()) break;
      if (b.stage == ADULT && !zipped(w, w.active)) roamStep();  // the beetle keeps roaming its tank
      if (b.stage == DEAD && menu < 0) {
        // at the grave: A+C clears it and picks a new larva; B still opens the menu
        if (chord) {
          aAt = cAt = 0;
          archiveDead(w, w.active);
          p.save(w);
          tone(700, 120);
          go(SC_NEW);
        } else if (pressed & BTN_B) {
          menu = 0;
        }
        break;
      }
      if (menu < 0 && w.ext2[w.active].dis && (pressed & BTN_B) && !zipped(w, w.active)) {
        // a disaster on screen: B deals with it
        const char *what = DISASTER_NAME[w.ext2[w.active].dis];
        fixDisaster(w, w.active);
        p.save(w);
        say("SAVED!", what, 1800);
        tone(1900, 150);
        break;
      }
      if (pressed & BTN_A) {
        if (menu >= 0 && sub >= 0) sub = (sub + 1) % GROUPS[menu].n;
        else menu = (menu + 1) % GROUP_N;
      }
      if (pressed & BTN_B) {
        if (menu < 0 && cur().stage == EMPTY) go(SC_NEW);  // empty tank: B picks a larva
        else if (menu < 0) menu = 0;
        else if (sub < 0 && GROUPS[menu].n > 1) sub = 0;  // into the sub menu
        else {
          MenuItem it = GROUPS[menu].items[sub < 0 ? 0 : sub];
          int8_t m0 = menu, s0 = sub;
          bool ok = menuOk(it);
          doMenu(it);
          // a grey item only says why; the sub menu stays open
          if (!ok && scene == SC_HOME && s0 >= 0) {
            menu = m0;
            sub = s0;
          }
        }
      }
      if ((pressed & BTN_C) && menu >= 0) {  // C goes back one level
        if (sub >= 0) sub = -1;
        else menu = -1;
      }
      break;

    case SC_STATUS:
      if (pressed & BTN_A) page = (page + 1) % 2;
      if (pressed & (BTN_B | BTN_C)) go(SC_HOME);
      break;

    case SC_FOOD:
      if (pressed & BTN_A) sel = (sel + 1) % 2;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        feedLarva(b, FOOD_MENU[sel]);
        p.save(w);
        go(SC_HOME);
        say("FED", FOODS[FOOD_MENU[sel]].name);
        tone(1500, 60);
      }
      break;

    case SC_TRAIN_PICK:
      if (pressed & BTN_A) sel = (sel + 1) % 2;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        trainStat = sel;
        startTraining();
      }
      break;

    case SC_TRAIN: {
      float speed = 0.012f + trainRound * 0.003f + (trainStat == 1 ? 0.003f : 0);
      trainPos += trainDir * speed * 1.6f;
      if (trainPos > 1) { trainPos = 1; trainDir = -1; }
      if (trainPos < 0) { trainPos = 0; trainDir = 1; }
      if ((pressed & BTN_B) && ms > trainFlashUntil) {
        trainLastHit = fabsf(trainPos - trainZone) <= trainZoneW / 2;
        if (trainLastHit) {
          trainHits++;
          tone(1800, 50);
        } else {
          tone(300, 80);
        }
        trainFlashUntil = ms + 500;
        trainRound++;
        trainZone = 0.2f + (p.random32() % 60) / 100.0f;
        trainZoneW = 0.22f - trainRound * 0.025f;
        if (trainRound >= 5) {
          int g1, g2;
          applyCourse(b, trainStat, trainHits, g1, g2);
          trainGain = (uint8_t)g1;
          trainGain2 = (uint8_t)g2;
          coinsGot = (int16_t)trainCoins(trainHits);  // training pays a little
          addCoins(w, coinsGot);
          expGot = (int16_t)(10 + trainHits * 4);
          lvGain = (uint8_t)addExp(w, w.active, expGot);
          p.save(w);
          go(SC_TRAIN_DONE);
        }
      }
      if (pressed & BTN_C) go(SC_HOME);  // giving up still costs nothing
      break;
    }

    case SC_TRAIN_DONE:
      if (pressed) go(SC_HOME);
      break;

    case SC_ARENA:
      if (pressed & BTN_A) sel = (sel + 1) % 2;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        dungeon = false;
        story = -1;
        autoFight = false;
        practice = sel == 1;
        league = practice ? 0 : (w.league < 5 ? w.league : 4);
        cpuOk = (uint8_t)(45 + league * 10);
        startBattle(false, false, p.random32(), nullptr);
      }
      break;

    case SC_LINK_MODE:
      if (pressed & BTN_A) sel = (sel + 1) % 2;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        uint8_t ready[SLOTS];
        if (sel == 0 && readyAdults(w, ready) < TEAM) {
          say("NEED 3 ADULTS", "READY TO FIGHT", 2200);
        } else {
          trading = sel == 1;
          go(SC_LINK_ROLE);
        }
      }
      break;

    case SC_LINK_ROLE:
      if (pressed & BTN_A) sel = (sel + 1) % 2;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        host = sel == 0;
        wireless = true;
        p.linkBegin(host, wireless);
        rxN = 0;
        gotHello = false;
        lastRx = ms;
        battleSeed = p.random32() | 1;
        // a fresh trade: nothing offered, nothing said yet
        myLocked = theirLocked = tradeApplied = false;
        myAcc = theirAcc = 0;
        tradeMode = 1;
        roomSel = emoSel = 0;
        myVer = theirVer = myAckVer = theirAckVer = 0;
        myEmo = myEmoSeq = theirEmo = theirEmoSeq = 0;
        offerChangedAt = myEmoAt = theirEmoAt = 0;
        tradeDoneAt = 0;
        memset(&myOff, 0, sizeof(myOff));
        memset(&theirOff, 0, sizeof(theirOff));
        go(SC_LINK_WAIT);
      }
      break;

    case SC_LINK_WAIT:
      linkPoll();
      if (scene != SC_LINK_WAIT) break;
      if (trading) {
        if (ms - lastTradeTx > 250) sendTrade();  // "I'm here to trade"
      } else if (host && ms - lastTx > 300) sendHello();
      if (pressed & BTN_C) {
        p.linkEnd();
        go(SC_HOME);
      }
      break;

    case SC_BATTLE:
      updateBattle(pressed);
      break;

    case SC_BATTLE_END:
      if (pressed && ms - sceneAt > 800) {
        if (haveLoot) go(SC_LOOT);
        else go(SC_HOME);
      }
      break;

    case SC_DUNGEON:
      if (pressed & BTN_A) page = !page;  // the boss / today's top prize and its chance
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        uint8_t ready[SLOTS];
        if (dungeonTriesLeft(w, p.now()) <= 0) {
          say("NO TRIES LEFT", "TOMORROW!", 2200);
        } else if (readyAdults(w, ready) < 1) {
          say("TOO HURT", "HEAL FIRST", 2000);
        } else {
          dungeonUseTry(w, p.now());
          p.save(w);
          practice = false;
          dungeon = true;
          story = -1;
          autoFight = false;
          league = 3;  // the boss handles its moves well
          cpuOk = 75;
          startBattle(false, false, p.random32(), nullptr);
        }
      }
      break;

    case SC_STORY: {
      int last = w.storyDone < STORY_STAGES ? w.storyDone : STORY_STAGES - 1;  // stages open so far
      bool replay = sel < w.storyDone;  // cleared before: limited a day, can fight on its own
      if (page == 1) {  // FIGHT or AUTO for a replay
        if (pressed & BTN_A) stChoice = !stChoice;
        if (pressed & BTN_C) page = 0;
        if (!(pressed & BTN_B)) break;
      } else {
        if (pressed & BTN_A) sel = sel >= last ? 0 : sel + 1;
        if (pressed & BTN_C) go(SC_HOME);
        if (!(pressed & BTN_B)) break;
      }
      uint8_t ready[SLOTS];
      int n = readyAdults(w, ready), best = 0;
      for (int i = 0; i < n; i++) best = levelOf(w, ready[i]) > best ? levelOf(w, ready[i]) : best;
      if (n < 1) {
        say("NEED AN ADULT", "READY TO FIGHT", 2000);
      } else if (best < storyLvNeed(sel)) {
        char need[20];
        snprintf(need, sizeof(need), "NEED LV.%d", storyLvNeed(sel));
        say(need, "TRAIN AND FIGHT", 2000);
      } else if (replay && replaysLeft(w, sel, p.now()) <= 0) {
        say("NO REPLAYS LEFT", "TOMORROW!", 2000);
      } else if (replay && page == 0) {
        page = 1;  // ask: fight it yourself, or let it fight on its own
        stChoice = 0;
      } else {
        if (replay) useReplay(w, sel, p.now());
        autoFight = replay && stChoice == 1;
        page = 0;
        practice = dungeon = false;
        story = (int8_t)sel;
        league = 0;
        cpuOk = (uint8_t)(sel + 35 > 85 ? 85 : sel + 35);  // rivals play better stage by stage
        startBattle(false, false, p.random32(), nullptr);
      }
      break;
    }

    case SC_TRADE: {
      linkPoll();
      if (scene != SC_TRADE) break;
      if (ms - lastTradeTx > 250) sendTrade();  // keep saying where we are, packets get lost
      bool over = tradeApplied || myAcc == 2 || theirAcc == 2;
      if (!over && ms - lastRx > 10000) {  // nothing heard for a while
        p.linkEnd();
        go(SC_HOME);
        say("LINK LOST", "NOTHING TRADED", 2000);
        break;
      }
      // both said OK to the very same pair of offers: swap
      if (myAcc == 1 && theirAcc == 1 && myAckVer == theirVer && theirAckVer == myVer && !tradeApplied) {
        applyTrade();
        tradeApplied = true;
        tradeDoneAt = ms;
        p.save(w);
        tone(2100, 300);
      }
      if (over) {
        if (pressed && ms - (tradeDoneAt ? tradeDoneAt : sceneAt) > 1500) {
          p.linkEnd();
          go(SC_HOME);
        }
        if (!tradeDoneAt) tradeDoneAt = ms;
        break;
      }
      if (tradeMode == 1) {  // pick what to give
        if (pressed & BTN_A) sel = (sel + 1) % optN;
        if (pressed & BTN_C) tradeMode = 0;
        if (pressed & BTN_B) {
          memset(&myOff, 0, sizeof(myOff));
          myOff.kind = optKind[sel];
          myOff.id = optId[sel];
          if (myOff.kind == TK_ITEM && myOff.id == IT_COUNT + 1) myOff.pay[0] = w.rareQ[0];  // the oldest rare egg
          if (myOff.kind == TK_BEETLE) {
            // a grown beetle travels as 20 bytes
            const Beetle &b = w.slot[myOff.id];
            uint32_t ageH = p.now() > b.stageAt ? (p.now() - b.stageAt) / HOUR : 0;
            uint8_t *d = myOff.pay;
            d[0] = b.species; d[1] = b.nameIdx; d[2] = b.hp; d[3] = b.atk; d[4] = b.def; d[5] = b.spd;
            d[6] = b.sizeMm; d[7] = (uint8_t)elementOf(w, myOff.id); d[8] = (uint8_t)levelOf(w, myOff.id);
            d[9] = (uint8_t)(w.ext[myOff.id].skin | (b.redEye ? 0x80 : 0));  // top bit: red eyes
            d[10] = (uint8_t)(ageH > 255 ? 255 : ageH); d[11] = (uint8_t)b.injury;
            d[12] = (uint8_t)(b.wins & 255); d[13] = (uint8_t)(b.wins >> 8);
            d[14] = (uint8_t)(b.losses & 255); d[15] = (uint8_t)(b.losses >> 8);
            memcpy(d + 16, w.ext2[myOff.id].equip, 4);
          }
          myLocked = true;
          myVer = (uint8_t)(myVer % 250 + 1);  // a new offer: everyone looks again
          myAcc = 0;
          offerChangedAt = ms;
          tradeMode = 0;
          roomSel = 1;
          sendTrade();
        }
      } else if (tradeMode == 2) {  // chat: four faces
        if (pressed & BTN_A) emoSel = (emoSel + 1) % 4;
        if (pressed & BTN_C) tradeMode = 0;
        if ((pressed & BTN_B) && ms - myEmoAt > 800) {
          myEmo = (uint8_t)(emoSel + 1);
          myEmoSeq++;
          myEmoAt = ms;
          tradeMode = 0;
          sendTrade();
        }
      } else {  // the room: CHANGE  CHAT  OK  QUIT
        if (pressed & BTN_A) roomSel = (roomSel + 1) % 4;
        if (pressed & BTN_C) roomSel = 3;
        if (pressed & BTN_B) {
          if (roomSel == 0) {
            if (myAcc == 1) say("YOU SAID OK", "WAIT FOR THEM", 1500);
            else tradeMode = 1;
          } else if (roomSel == 1) {
            tradeMode = 2;
          } else if (roomSel == 2) {
            if (myAcc == 1) {
            } else if (!myLocked || !theirLocked) say("NO OFFER YET", "", 1200);
            else if (tradeWait() > 0) say("LOOK FIRST", "", 1000);
            else if (!canTake(theirOff)) say("NO EMPTY TANK", "FREE A TANK FIRST", 2000);
            else {
              myAcc = 1;
              myAckVer = theirVer;
              tone(1600, 80);
              sendTrade();
            }
          } else {
            myAcc = 2;
            sendTrade();
          }
        }
      }
      break;
    }

    case SC_SETUP:  // BRIGHT, SOUND, KEEPER, DELETE SAVE
      if (pressed & BTN_A) sel = (sel + 1) % 4;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        if (sel == 0) {
          w.brightSet = (uint8_t)(brightLevel(w) % 5 + 1);
          applySettings();
          p.save(w);
        } else if (sel == 1) {
          w.volSet = (uint8_t)((volumeLevel(w) + 1) % 4 + 1);
          applySettings();
          p.save(w);
          tone(1600, 120);  // hear the new loudness
        } else if (sel == 2) {
          startOwner(true);
        } else {
          go(SC_ERASE);
        }
      }
      break;

    case SC_ERASE:  // two steps, NO is the default both times
      if (pressed & BTN_A) sel = !sel;
      if (pressed & BTN_C) go(SC_SETUP), sel = 3;
      if (pressed & BTN_B) {
        if (!sel) {
          go(SC_SETUP);
          sel = 3;
        } else if (page == 0) {
          page = 1;
          sel = 0;
        } else {
          uint32_t t = p.now();
          uint8_t bs = w.brightSet, vs = w.volSet;
          worldInit(w, t);
          w.brightSet = bs, w.volSet = vs;  // the settings stay
          p.save(w);
          go(SC_HOME);
          say("SAVE DELETED", "A NEW START", 2000);
          if (p.firstRun()) startOwner(false);
        }
      }
      break;

    case SC_OWNER:
      if (ownerStep == 0) {  // the name: A next letter, B keep it, C back
        static const char LET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        char &c = ownerBuf[ownerPos];
        if (pressed & BTN_A) {
          // letters, then END (shown as a tick) when there is a name already
          if (!c) c = 'A';
          else if (c == 'Z') c = ownerPos ? '.' : 'A';
          else if (c == '.') c = 'A';
          else c = LET[(c - 'A' + 1) % 26];
        }
        if (pressed & BTN_B) {
          if (!c) c = 'A';
          if (c == '.' || ownerPos == 7) {
            if (c == '.') c = 0;
            ownerStep = 1;
          } else {
            ownerPos++;
          }
        }
        if (pressed & BTN_C) {
          if (ownerPos > 0) {
            ownerBuf[ownerPos] = 0;
            ownerPos--;
          } else if (ownerFromSetup) go(SC_SETUP), sel = 2;
        }
      } else {  // the birthday: A +1, B next, C back
        static const uint8_t DAYS[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (pressed & BTN_A) {
          if (ownerStep == 1) bdD = (uint8_t)(bdD % DAYS[(bdM + 11) % 12] + 1);
          else {
            bdM = (uint8_t)(bdM % 12 + 1);
            if (bdD > DAYS[bdM - 1]) bdD = DAYS[bdM - 1];
          }
        }
        if (pressed & BTN_C) {
          if (ownerStep == 2) ownerStep = 1;
          else {
            ownerStep = 0;
            if (ownerBuf[ownerPos] == 0 && ownerPos) ownerPos--;
          }
        }
        if (pressed & BTN_B) {
          if (ownerStep == 1) ownerStep = 2;
          else {
            memset(w.owner, 0, sizeof(w.owner));
            memcpy(w.owner, ownerBuf, 8);
            bool changed = w.bdDay != bdD || w.bdMonth != bdM;
            w.bdDay = bdD;
            w.bdMonth = bdM;
            if (changed) w.partyDay = 0;  // the party may show again (gifts still once a year)
            p.save(w);
            bool back = ownerFromSetup;
            go(back ? SC_SETUP : SC_HOME);
            if (back) sel = 2;
            snprintf(ownerBuf, sizeof(ownerBuf), "%s", w.owner);
            say("HELLO", w.owner, 1800);
          }
        }
      }
      break;

    case SC_BIRTHDAY: {
      // Happy Birthday on the buzzer, again and again until a button
      static const uint16_t NOTE[25] = {392, 392, 440, 392, 523, 494, 392, 392, 440, 392, 587, 523, 392,
                                        392, 784, 659, 523, 494, 440, 698, 698, 659, 523, 587, 523};
      static const uint8_t LEN[25] = {3, 1, 4, 4, 4, 8, 3, 1, 4, 4, 4, 8, 3, 1, 4, 4, 4, 4, 8, 3, 1, 4, 4, 4, 8};
      if (pressed && ms - sceneAt > 400) {
        go(SC_HOME);
        if (giftsNow) say("GIFTS ARE", "IN YOUR BAG", 2000);
        break;
      }
      if ((int32_t)(ms - tuneAt) >= 0) {
        uint32_t d = LEN[tune] * 110;
        tone((uint16_t)(NOTE[tune] * 2), (uint16_t)(d * 85 / 100));
        tuneAt = ms + d;
        tune++;
        if (tune >= 25) tune = 0, tuneAt += 1200;  // a short rest, then again
      }
      break;
    }

    case SC_SCENE:
      if (pressed & BTN_A) sel = (sel + 1) % 6;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        if (!sceneOpen(w, sel)) {
          char need[20];
          snprintf(need, sizeof(need), "STAGE %d", (sel - 1) * 10 + 1);
          say("REACH STORY", need, 1800);
        } else {
          w.homeBg = sel;
          p.save(w);
          go(SC_HOME);
          tone(1800, 80);
        }
      }
      break;

    case SC_LOOT:
      if (pressed && ms - sceneAt > 800) {
        haveLoot = false;
        go(SC_HOME);
      }
      break;

    case SC_BOOK:
      if (pressed & BTN_A && w.bookCount) sel = (sel + 1) % w.bookCount;
      if (pressed & (BTN_B | BTN_C)) go(SC_HOME);
      break;

    case SC_TANK:
      if (pressed & BTN_A) sel = (sel + 1) % SLOTS;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        Beetle &t = w.slot[sel];
        if (t.stage == EMPTY) {
          setActive(w, sel, p.now());
          go(SC_NEW);
        } else if (t.stage == DEAD) {
          archiveDead(w, sel);  // already written in the book when it died
          p.save(w);
          say("LAID TO REST", "SEE BOOK");
        } else {
          setActive(w, sel, p.now());
          go(SC_HOME);
        }
      }
      break;

    case SC_NEW:
      if (pressed & BTN_A) sel = (sel + 1) % SPECIES_COUNT;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        // buy an egg of this species: the element inside is a surprise
        placeEgg(w, w.active, sel, (uint8_t)(p.random32() % EL_BASIC), p.random32() % NAME_COUNT, p.now(),
                 p.random32());
        p.save(w);
        go(SC_HOME);
        say("NEW EGG!", "WAIT A MOMENT", 1200);
        tone(1760, 120);
      }
      break;

    case SC_CLOCK:
      if (page == 0 && sel == 0 && ms - sceneAt < 50) {
        int y, mo, d, h, mi;
        uint32_t t = clockSet(p.now()) ? wall() : 0;
        if (!clockSet(t)) t = makeTime(2026, 1, 1, 12, 0);
        dateOf(t, y, mo, d, h, mi);
        clk[0] = y; clk[1] = mo; clk[2] = d; clk[3] = h; clk[4] = mi;
        page = 1;
      }
      if (pressed & BTN_A) {
        static const int lo[5] = {2024, 1, 1, 0, 0}, hi[5] = {2099, 12, 31, 23, 59};
        clk[sel]++;
        if (clk[sel] > hi[sel]) clk[sel] = lo[sel];
      }
      if (pressed & BTN_B) {
        if (sel < 4) sel++;
        else {
          uint32_t t = makeTime(clk[0], clk[1], clk[2], clk[3], clk[4]);
          if (!clockSet(p.now())) {
            if (clockSet(w.lastSim)) {
              // the device clock was lost (flat battery): the game carries on
              // from where it stopped, whatever date is picked
              p.setTime(w.lastSim);
              w.wallOffset = (int32_t)(t - w.lastSim);
            } else {
              // the very first time: this is when the game starts
              p.setTime(t);
              w.lastSim = t;
              w.wallOffset = 0;
            }
          } else {
            // later changes only move the shown time: no progress, no new day
            w.wallOffset = (int32_t)(t - p.now());
          }
          p.save(w);
          go(SC_HOME);
          say("CLOCK SET");
          if (!w.owner[0] && p.firstRun()) startOwner(false);
        }
      }
      if (pressed & BTN_C) {
        if (sel > 0) sel--;
        else go(SC_HOME);
      }
      break;

    case SC_PLAY:
      if (pressed & BTN_A) sel = (sel + 1) % 2;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        if (sel == 0) startGame();
        else {
          go(SC_BAG);
          sel = 0;
          for (int i = 0; i < IT_COUNT; i++)
            if (w.items[i]) { sel = i; break; }
        }
      }
      break;

    case SC_GAME:
      updateGame(pressed);
      break;

    case SC_GAME_END:
      if (pressed && ms - sceneAt > 800) go(SC_HOME);
      break;

    case SC_SKILLS: {
      // page 0: pick one of the four equipped slots; page 1: pick the skill
      // from the library to put there. C goes back a step.
      uint8_t *eq = w.ext2[w.active].equip;
      if (page == 0) {
        if (pressed & BTN_A) sel = (sel + 1) % 4;
        if (pressed & BTN_B) {
          skSlot = sel;
          page = 1;
          sel = eq[skSlot] % SK_COUNT;
        }
        if (pressed & BTN_C) {
          p.save(w);
          go(SC_HOME);
        }
      } else {
        if (pressed & BTN_A) sel = (sel + 1) % SK_COUNT;
        if (pressed & BTN_C) {
          page = 0;
          sel = skSlot;
        }
        if ((pressed & BTN_B) && !skillOwned(w, (uint8_t)sel) && sel >= SK_ST0) {
          char where[20];
          snprintf(where, sizeof(where), "STAGE %d-%d", (sel - SK_ST0) * 5 + 1, (sel - SK_ST0) * 5 + 5);
          say("WIN IT IN STORY", where, 1800);
          break;
        }
        if ((pressed & BTN_B) && !skillOwned(w, (uint8_t)sel)) {
          // locked: buy it with coins, then it goes straight into the slot
          if (buySkill(w, (uint8_t)sel)) {
            say("LEARNED!", skillName(b.species, elementOf(w, w.active), (uint8_t)sel, false), 1800);
            tone(2100, 150);
          } else {
            char need[16];
            snprintf(need, sizeof(need), "NEED %d", SKILL_PRICE[sel]);
            say(need, "COINS", 1600);
            break;
          }
        }
        if (pressed & BTN_B) {
          int other = -1;  // already equipped elsewhere? then the two swap places
          for (int i = 0; i < 4; i++)
            if (i != skSlot && eq[i] == sel) other = i;
          if (other >= 0) eq[other] = eq[skSlot];
          eq[skSlot] = (uint8_t)sel;
          tone(1500, 50);
          p.save(w);
          page = 0;
          sel = skSlot;
        }
      }
      break;
    }

    case SC_BAG:
      if (pressed & BTN_A) sel = (sel + 1) % BAG_N;
      if (pressed & BTN_C) go(SC_HOME);
      if ((pressed & BTN_B) && sel >= IT_COUNT) {
        bool rare = sel == IT_COUNT + 1;
        int r = useEgg(w, rare, p.now(), p.random32());
        if (r == -1) say("NO EGGS", "BEAT THE BOSS");
        else if (r == -2) say("NO EMPTY TANK", "");
        else {
          p.save(w);
          go(SC_HOME);
          say(rare ? "RARE EGG!" : "NEW EGG!", "WAIT A MOMENT", 1200);
          tone(2000, 120);
        }
      } else if (pressed & BTN_B) {
        const char *r = useItem(w, w.active, (Item)sel, p.now());
        if (r) {
          p.save(w);
          go(SC_HOME);
          say(ITEM_NAME[sel], r, 2000);
          tone(2000, 90);
        } else if (!w.items[sel]) {
          say("NONE LEFT", "PLAY THE GAME");
        } else {
          say("CAN'T USE NOW", zipped(w, w.active) ? "IT'S IN ZIP BOX" : "");
        }
      }
      break;

    case SC_CONFIRM:
      if (pressed & BTN_A) sel = !sel;
      if (pressed & BTN_C) go(SC_HOME);
      if (pressed & BTN_B) {
        if (sel == 1) {
          bool died = cleanTank(w, b, p.now(), p.random32());
          p.save(w);
          go(SC_HOME);
          if (died) say("OH NO...", CAUSE_NAME[b.cause], 3000);
          else say("CLEANED");
        } else {
          go(SC_HOME);
        }
      }
      break;
  }
}

void App::doMenu(MenuItem m) {
  Beetle &b = cur();
  if (zipped(w, w.active) && (m == M_FEED || m == M_WATER || m == M_CLEAN || m == M_TRAIN || m == M_POWER || m == M_SPEED)) {
    say("IN ZIP BOX", "TAKE IT OUT FIRST");
    menu = -1;
    sub = -1;
    return;
  }
  switch (m) {
    case M_HEAL:
      if (healBeetle(b)) {
        p.save(w);
        say("HEALED", b.injury > 0 ? "HEAL AGAIN LATER" : "ALL BETTER", 1800);
        tone(1700, 120);
      } else say("NOT HURT");
      break;
    case M_BAG:
      go(SC_BAG);
      sel = 0;
      for (int i = 0; i < IT_COUNT; i++)
        if (w.items[i]) { sel = i; break; }
      break;
    case M_SKILL:
      if (b.stage == EMPTY || b.stage == DEAD) say("NO BEETLE");
      else {
        go(SC_SKILLS);
        sel = 0;
      }
      break;
    case M_ZIP:
      if (!zipToggle(w, w.active, p.now())) {
        say("NOTHING TO ZIP");
      } else {
        bool in = zipped(w, w.active);
        p.save(w);
        say(in ? "ZIP! TIME STOP" : "UNZIPPED", in ? "SAFE IN THE BOX" : "TIME RUNS AGAIN", 2000);
        tone(in ? 600 : 1400, 120);
      }
      break;
    case M_PLAY:
      go(SC_PLAY);
      sel = 0;
      break;
    case M_STATUS:
      if (b.stage == EMPTY) say("TANK IS EMPTY", "USE TANK MENU");
      else go(SC_STATUS);
      break;
    case M_FEED:
      if (b.stage == LARVA) {
        go(SC_FOOD);
        sel = b.food;
      } else if (b.stage == ADULT) {
        feedJelly(b);
        p.save(w);
        say("JELLY! YUM", "");
        tone(1500, 60);
      } else say("CAN'T EAT NOW");
      break;
    case M_WATER:
      if (b.stage == LARVA) {
        waterLarva(b);
        p.save(w);
        say("MISTED", b.moist > 88 ? "TOO WET!" : "");
      } else say("NO NEED");
      break;
    case M_CLEAN:
      if (b.stage == LARVA || b.stage == PUPA) {
        go(SC_CONFIRM);
      } else if (b.stage == ADULT) {
        cleanTank(w, b, p.now(), 0);
        p.save(w);
        say("CLEANED");
      } else say("NOTHING TO DO");
      break;
    case M_GAME:
      startGame();
      break;
    case M_POWER:
    case M_SPEED:
    case M_TRAIN:
      if (b.stage != ADULT) say("ADULTS ONLY");
      else if (b.stamina < 1) say("TOO TIRED", "REST A WHILE");
      else if (b.hunger > 85) say("TOO HUNGRY", "FEED JELLY");
      else if (b.injury >= 60) say("TOO HURT", "LET IT HEAL");
      else if (m == M_TRAIN) go(SC_TRAIN_PICK);
      else {
        trainStat = m == M_SPEED;
        startTraining();
      }
      break;
    case M_ARENA:
    case M_STORY:
    case M_DUNGEON:
    case M_LINK: {
      uint8_t ready[SLOTS];
      if (m == M_STORY) {  // story stages also take a team of one to three
        go(SC_STORY);
        sel = w.storyDone < STORY_STAGES ? w.storyDone : STORY_STAGES - 1;
        break;
      }
      if (m == M_LINK) {  // battle or trade: trading needs no adults
        go(SC_LINK_MODE);
        break;
      }
      if (m == M_DUNGEON) {  // the dungeon takes a team of one to three
        if (readyAdults(w, ready) < 1) say("NEED AN ADULT", "READY TO FIGHT", 2200);
        else go(SC_DUNGEON);
        break;
      }
      if (readyAdults(w, ready) < TEAM) {
        say("NEED 3 ADULTS", "READY TO FIGHT", 2200);
        break;
      }
      go(m == M_ARENA ? SC_ARENA : m == M_DUNGEON ? SC_DUNGEON : SC_LINK_ROLE);
      break;
    }
    case M_BOOK:
      if (!w.bookCount) say("BOOK IS EMPTY");
      else {
        go(SC_BOOK);
        sel = w.bookCount - 1;
      }
      break;
    case M_TANK:
      go(SC_TANK);
      sel = w.active;
      break;
    case M_SCENE:
      go(SC_SCENE);
      sel = w.homeBg % 6;
      break;
    case M_CLOCK:
      go(SC_CLOCK);
      break;
    case M_SETUP:
      go(SC_SETUP);
      break;
    default:
      break;
  }
  menu = -1;
  sub = -1;
}

bool App::menuOk(MenuItem m) {
  Beetle &b = cur();
  bool alive = b.stage == LARVA || b.stage == PUPA || b.stage == ADULT;
  bool boxed = zipped(w, w.active);
  uint8_t ready[SLOTS];
  switch (m) {
    case M_STATUS: return b.stage != EMPTY;
    case M_FEED: return !boxed && (b.stage == LARVA || b.stage == ADULT);
    case M_WATER: return !boxed && b.stage == LARVA;
    case M_CLEAN: return !boxed && alive;
    case M_HEAL: return alive && b.injury > 0;
    case M_ZIP: return boxed || alive;
    case M_SKILL: return b.stage != EMPTY && b.stage != DEAD;
    case M_TRAIN:
    case M_POWER:
    case M_SPEED:
      return !boxed && b.stage == ADULT && b.stamina >= 1 && b.hunger <= 85 && b.injury < 60;
    case M_DUNGEON: return readyAdults(w, ready) >= 1;
    case M_ARENA: return readyAdults(w, ready) >= TEAM;
    case M_BOOK: return w.bookCount > 0;
    default: return true;
  }
}

void App::startTraining() {
  trainRound = trainHits = 0;
  trainPos = 0;
  trainDir = 1;
  trainZone = 0.5f;
  trainZoneW = 0.22f;
  trainFlashUntil = 0;
  go(SC_TRAIN);
}

// ---------------------------------------------------------------- battle
void App::startBattle(bool isLink, bool isHost, uint32_t seed, const FighterWire *opp) {
  linked = isLink;
  mySide = isLink && !isHost ? 1 : 0;
  battleStart(bt, seed);
  fightSeed = seed;
  uint8_t ready[SLOTS];
  int nReady = readyAdults(w, ready);
  int team = nReady < TEAM ? nReady : TEAM;
  for (int i = 0; i < TEAM; i++) {
    if (i < team) {
      bt.t[mySide][i] = fighterFromBeetle(w.slot[ready[i]], ready[i], elementOf(w, ready[i]));
      applyLevel(bt.t[mySide][i], levelOf(w, ready[i]));
    } else {  // a short team (dungeon): the empty places are already out
      bt.t[mySide][i] = bt.t[mySide][0];
      bt.t[mySide][i].hp = 0;
      bt.t[mySide][i].maxHp = 1;
      bt.t[mySide][i].slot = -1;
    }
  }
  uint32_t r = seed ^ 0xA5A5A5A5u;
  for (int i = 0; i < TEAM; i++)
    bt.t[1 - mySide][i] = opp ? fighterFromWire(opp[i]) : cpuFighter(r, league);
  if (story >= 0 && !isLink) {
    int n = storyEnemies(story);
    for (int i = 0; i < TEAM; i++) {
      bt.t[1][i] = storyFighter(story, i, team);
      if (i >= n) {
        bt.t[1][i].hp = 0;
        bt.t[1][i].maxHp = 1;
      }
    }
  }
  if (dungeon && !isLink) {
    // the boss of the day: one huge beetle of today's element, the size of
    // three. The other two places stay empty.
    Fighter boss = bossFighter(p.now(), team);
    Fighter none = boss;
    none.hp = 0;
    none.maxHp = 1;
    bt.t[1][0] = boss;
    bt.t[1][1] = none;
    bt.t[1][2] = none;
  }
  lastPickRound = 0;
  resultText = 0;
  go(SC_BATTLE);
  nextBattleRound();
}

void App::nextBattleRound() {
  // pick this round's challenge from the shared seed, so linked devices agree
  uint32_t h = (fightSeed ^ ((uint32_t)(bt.round + 1) * 2654435761u)) * 2246822519u;
  h ^= h >> 15;
  chal = (Challenge)(h % CH_COUNT);
  const Fighter &me = bt.t[mySide][bt.act[mySide]];
  inChal = true;
  chalRes = 0;
  chalAt = ms;
  shakeBase = p.shakeCount();
  fill = 0;
  mashN = 0;
  // faster beetles get it a little easier
  mashGoal = (uint8_t)(me.spd >= 24 ? 10 : me.spd >= 18 ? 12 : 14);
  seqN = me.spd >= 22 ? 3 : 4;
  if (me.dizzy) {  // dizzy (a water skill hit it): every press is harder this round
    mashGoal += 5;
    seqN = 4;
  }
  seqPos = 0;
  for (int i = 0; i < seqN; i++) seq[i] = (uint8_t)(p.random32() % 3);
  myQ = 0;
  power[0] = power[1] = 0;
  stk[0] = stk[1] = 0;
  havePick[0] = havePick[1] = false;
  bt.evN = 0;
  evShown = 0;
  // every round starts by choosing a skill (arena: 3, friend battles: 4)
  inSkill = true;
  skill = 0;
  if (inSkill) skillSel = 0;
}

float App::slidePos() const {
  float ph = (ms - chalAt) / 1000.0f * slideSpd;
  ph -= (int)ph;
  return ph < 0.5f ? ph * 2 : 2 - ph * 2;  // back and forth
}

void App::endChallenge(bool ok) {
  chalRes = ok ? 1 : 2;
  resAt = ms;
  if (chal != CH_RPS) {
    uint32_t el = ms - chalAt;
    myQ = ok ? (uint8_t)(100 - (el > CHARGE_MS ? CHARGE_MS : el) * 50 / CHARGE_MS) : 0;
    tone(ok ? 1900 : 260, ok ? 90 : 160);
  }
}

// Timing zone and slide speed by skill tier (1..4): the stronger the skill,
// the smaller the zone and the faster it slides.
static const float TIER_ZONE[6] = {0, 0.32f, 0.23f, 0.15f, 0.09f, 0.07f};
// a little slower than before: the slider now asks for three presses
static const float TIER_SPEED[6] = {0, 0.72f, 1.0f, 1.36f, 1.84f, 2.16f};
static const uint8_t DEFAULT_EQUIP[4] = {SK_RAM, SK_ELEM1, SK_SPECIAL, SK_ELEM2};

// Picture for each skill in the library.
static Icon skillIcon(uint8_t id, uint8_t el) {
  switch (id) {
    case SK_RAM: return IC_SPEED;
    case SK_GUARD: return IC_SHIELD;
    case SK_GRIP: return IC_POWER;
    case SK_ELEM1:
    case SK_ELEM2: return elementIcon(el);
    case SK_SPECIAL: return IC_STAR;
    case SK_CRUSH: return IC_ARENA;
    default: {
      static const Icon FX[STORY_SKILLS] = {IC_SPEED, IC_SHIELD, IC_EL_FIRE, IC_EL_THUNDER, IC_HEAL,
                                            IC_POWER, IC_SKILL,  IC_QUAKE,   IC_EL_WIND,    IC_BOSS};
      return FX[STORY_SKILL[(id - SK_ST0) % STORY_SKILLS].fx];
    }
  }
}

static Symbol symFor(bool ok, uint8_t q) {
  if (!ok) return S_MISS;
  return q >= 85 ? S_SPECIAL : q >= 65 ? S_GRAB : S_TACKLE;
}

// Who wins rock-paper-scissors: 0 tie, 1 side 0, 2 side 1.
static int rpsWinner(uint8_t h0, uint8_t h1) {
  if (h0 == h1) return 0;
  return (h0 == 0 && h1 == 2) || (h0 == 2 && h1 == 1) || (h0 == 1 && h1 == 0) ? 1 : 2;
}

void App::submitPick() {
  inChal = false;
  int opp = 1 - mySide;
  if (chal == CH_RPS) {
    havePick[mySide] = true;
    if (!linked) {
      hand[opp] = (uint8_t)(p.random32() % 3);
      havePick[opp] = true;
    } else {
      lastPickRound = bt.round + 1;
      lastPickSym = (Symbol)(RPS_BASE + hand[mySide]);
      lastPickPow = 0;
      lastPickStk = 0;
      uint8_t d[2] = {(uint8_t)lastPickSym, 0};
      linkSend(PK_PICK, (uint8_t)lastPickRound, d, 2);
    }
    return;
  }
  // the chosen skill is the move, if the press (or challenge) worked
  pick[mySide] = chalRes == 1 ? SKILLS[skill].sym : S_MISS;
  power[mySide] = myQ;
  havePick[mySide] = true;
  if (!linked) {
    // the CPU handler gets better in higher leagues
    int okChance = cpuOk - (bt.t[opp][bt.act[opp]].dizzy ? 25 : 0);  // a dizzy rival lands less
    bool ok = (int)(p.random32() % 100) < okChance;
    uint8_t q = (uint8_t)(50 + p.random32() % 51);
    pick[opp] = symFor(ok, q);
    if (ok && p.random32() % 3 == 0) pick[opp] = q >= 85 ? S_ELEM2 : S_ELEM1;  // the CPU uses its element too
    power[opp] = ok ? q : 0;
    stk[opp] = ok ? (q >= 85 ? 3 : q >= 65 ? 2 : 1) : 0;  // the CPU stacks presses too
    havePick[opp] = true;
  } else {
    lastPickRound = bt.round + 1;
    lastPickSym = pick[mySide];
    lastPickPow = power[mySide];
    lastPickStk = stk[mySide];
    uint8_t d[3] = {(uint8_t)lastPickSym, lastPickPow, lastPickStk};
    linkSend(PK_PICK, (uint8_t)lastPickRound, d, 3);
  }
}

void App::slidePress(bool ok, float d) {
  slideN++;
  if (ok) {
    slideMask |= (uint8_t)(1 << (slideN - 1));
    slideHits++;
    slideQ += (uint16_t)(100 - d / (zoneW / 2) * 40);  // closer to the middle hits harder
    tone(1300 + 300 * slideHits, 60);
  } else {
    tone(300, 80);
  }
  slideFlashAt = ms;
  if (slideN >= SLIDE_PRESSES) {
    endChallenge(slideHits > 0);
    myQ = slideHits ? (uint8_t)(slideQ / slideHits) : 0;
    stk[mySide] = slideHits;
    return;
  }
  // next press: a new zone and the marker starts again
  zoneC = zoneW / 2 + (p.random32() % 1000) / 1000.0f * (1 - zoneW);
  chalAt = ms;
}

void App::updateBattle(uint8_t pressed) {
  if (linked) linkPoll();
  if (scene != SC_BATTLE) return;
  if (inChal && inSkill && autoFight && ms - chalAt > 700) {
    // AUTO: the beetle picks one of its skills and lands it about as often
    // as a fair player would (strong skills miss more)
    const Fighter &me = bt.t[mySide][bt.act[mySide]];
    const uint8_t *eq = me.slot >= 0 ? w.ext2[me.slot].equip : DEFAULT_EQUIP;
    static const uint8_t OK_BY_TIER[6] = {0, 80, 66, 52, 40, 32};
    skillSel = (uint8_t)(p.random32() % 4);
    skill = eq[skillSel] % SK_COUNT;
    inSkill = false;
    chal = CH_SLIDE;
    chalAt = ms;
    int okPc = OK_BY_TIER[SKILLS[skill].tier] - (me.dizzy ? 20 : 0);
    bool ok = SKILLS[skill].sym == S_GUARD || (int)(p.random32() % 100) < okPc;
    endChallenge(ok);
    myQ = ok ? (uint8_t)(55 + p.random32() % 40) : 0;
    static const uint8_t AUTO_STK[4] = {1, 2, 2, 3};
    stk[mySide] = ok && SKILLS[skill].sym != S_GUARD ? AUTO_STK[p.random32() % 4] : 0;
    return;
  }
  if (inChal && inSkill) {
    const Fighter &me = bt.t[mySide][bt.act[mySide]];
    const uint8_t *eq = me.slot >= 0 ? w.ext2[me.slot].equip : DEFAULT_EQUIP;
    if (pressed & BTN_A) skillSel = (skillSel + 1) % 4;
    if (pressed & BTN_B) {
      inSkill = false;
      skill = eq[skillSel] % SK_COUNT;
      chalAt = ms;  // the clock starts now
      stk[mySide] = 0;
      slideN = slideHits = slideMask = 0;
      slideQ = 0;
      slideFlashAt = 0;
      shakeBase = p.shakeCount();
      const SkillDef &sd = SKILLS[skill];
      if (sd.sym == S_GUARD) {  // guarding always works: no press needed
        chal = CH_SLIDE;
        endChallenge(true);
        myQ = 50;
      } else if (linked || sd.tier > 1) {  // a timing press, harder for stronger skills
        chal = CH_SLIDE;
        zoneW = TIER_ZONE[sd.tier] + (me.spd >= 22 ? 0.02f : 0);  // quick beetles get a little more room
        slideSpd = TIER_SPEED[sd.tier];
        if (me.dizzy) zoneW *= 0.7f, slideSpd *= 1.6f;  // dizzy: a smaller zone and a faster marker
        zoneC = zoneW / 2 + (p.random32() % 1000) / 1000.0f * (1 - zoneW);
      }
      // otherwise (arena, tier 1): the random challenge picked for this round
    }
    return;
  }
  if (inChal) {
    uint8_t btn = pressed & BTN_A ? 0 : pressed & BTN_B ? 1 : pressed & BTN_C ? 2 : 255;
    if (chalRes == 0) {
      uint32_t el = ms - chalAt;
      switch (chal) {
        case CH_SHAKE: {
          int v = (uint16_t)(p.shakeCount() - shakeBase) * SHAKE_PER_PULSE;
          uint8_t before = fill;
          fill = v > 100 ? 100 : (uint8_t)v;
          if (fill / 25 != before / 25) tone(600 + fill * 8, 25);
          if (fill >= 100) endChallenge(true);
          break;
        }
        case CH_MASH:
          if (btn != 255) {
            mashN++;
            fill = (uint8_t)(mashN * 100 / mashGoal > 100 ? 100 : mashN * 100 / mashGoal);
            if (mashN >= mashGoal) endChallenge(true);
          }
          break;
        case CH_ORDER:
          if (btn != 255) {
            if (btn == seq[seqPos]) {
              if (++seqPos >= seqN) endChallenge(true);
            } else {
              endChallenge(false);  // a wrong button misses at once
            }
          }
          break;
        case CH_SLIDE:
          if (btn == 1) {  // only B stops the marker
            float d = fabsf(slidePos() - zoneC);
            slidePress(d <= zoneW / 2, d);
          } else if (el >= CHARGE_MS) {
            slidePress(false, 1);  // too slow counts as a missed press
          }
          break;
        case CH_RPS:
          if (btn != 255) {
            hand[mySide] = btn;
            chalRes = 1;
            resAt = ms;
          }
          break;
        default:
          break;
      }
      if (chalRes == 0 && chal != CH_RPS && chal != CH_SLIDE && el >= CHARGE_MS) endChallenge(false);  // too slow
    } else if (ms - resAt >= (chal == CH_RPS ? 200 : RESULT_MS)) {
      submitPick();
    }
    return;
  }
  if (havePick[0] && havePick[1] && chal == CH_RPS && bt.evN == 0 && evShown == 0) {
    // the winner's attack lands, the loser's misses; a tie is a clash
    int wnr = rpsWinner(hand[0], hand[1]);
    pick[0] = wnr == 2 ? S_MISS : wnr == 1 ? S_GRAB : S_TACKLE;
    pick[1] = wnr == 1 ? S_MISS : wnr == 2 ? S_GRAB : S_TACKLE;
    power[0] = wnr == 1 ? 60 : 0;
    power[1] = wnr == 2 ? 60 : 0;
    if (wnr) tone(wnr - 1 == mySide ? 1900 : 260, 120);
  }
  if (havePick[0] && havePick[1] && bt.evN == 0 && evShown == 0) {
    actBefore[0] = bt.act[0];
    actBefore[1] = bt.act[1];
    battleRound(bt, pick[0], pick[1], power[0], power[1], stk[0], stk[1]);
    evAt = ms - EVENT_MS + 250;  // first cut-scene starts almost at once
    if (bt.evN == 0) evShown = 1;  // nothing happened (both guarded)
  }
  if (!(havePick[0] && havePick[1])) {
    // waiting for the other device: resend our pick now and then
    if (linked && ms - lastTx > 250) {
      uint8_t d[3] = {(uint8_t)lastPickSym, lastPickPow, lastPickStk};
      linkSend(PK_PICK, (uint8_t)lastPickRound, d, 3);
    }
    if (linked && ms - lastRx > 15000) {
      resultText = 3;
      p.linkEnd();
      go(SC_BATTLE_END);
    }
    return;
  }
  // cut-scene sounds: the ram's thud, or the "kiin" of a dodge
  if (evShown > 0 && evShown <= bt.evN) {
    const HitEvent &e = bt.ev[evShown - 1];
    float t = (float)(ms - evAt) / EVENT_MS;
    if (e.dmg > 0 && t >= CUT_HIT && !(evSfx & 1)) {
      evSfx |= 1;
      tone(e.side == mySide ? 900 : 500, 60);
    }
    if (e.dmg <= 0 && t >= CUT_SENSE && !(evSfx & 2)) {
      evSfx |= 2;
      tone(2600, 70);
    }
  }
  // step through hit events
  if (ms - evAt > EVENT_MS) {
    evAt = ms;
    if (evShown < bt.evN) {
      evSfx = 0;
      tone(700, 25);  // take-off
      evShown++;
    } else {
      if (bt.winner >= 0) finishBattle();
      else nextBattleRound();
    }
  }
}

void App::giveExp(int n) {
  expGot = (int16_t)n;
  lvGain = 0;
  for (int i = 0; i < TEAM; i++) {
    const Fighter &f = bt.t[mySide][i];
    if (f.slot < 0) continue;
    int g = addExp(w, f.slot, n);
    if (g > lvGain) lvGain = (uint8_t)g;
  }
}

void App::finishBattle() {
  bool won = bt.winner == mySide;
  resultText = won ? 1 : 2;
  deathN = 0;
  uint32_t now = p.now();
  for (int i = 0; i < TEAM; i++) {
    const Fighter &f = bt.t[mySide][i];
    if (f.slot < 0) continue;
    Beetle &b = w.slot[f.slot];
    if (b.stage != ADULT) continue;
    float lost = 1.0f - (float)(f.hp < 0 ? 0 : f.hp) / (float)f.maxHp;
    float add = f.hp <= 0 ? 45 : lost * 35;
    if (linked) add *= 0.5f;  // friendly link battles are gentler
    b.injury = b.injury + add > 100 ? 100 : b.injury + add;
    b.hunger = b.hunger + 10 > 100 ? 100 : b.hunger + 10;
    if (won) b.wins++;
    else b.losses++;
    // Knock-outs can be fatal. Friendly link battles and practice never kill.
    if (!linked && !practice) {
      int chance = 0;
      Cause why = C_BATTLE;
      if (f.injury >= 25 && f.hp <= 0) {  // sent in hurt without healing first: risky
        chance = 20 + (int)(f.injury / 2);
        why = C_HURT;
      } else if (!dungeon && story < 0 && f.hp <= 0) {
        chance = 8 + (int)(b.injury / 4);  // the arena is dangerous anyway
      }
      if (chance && (int)(p.random32() % 100) < chance) {
        killBeetle(w, b, why, now);
        if (deathN < 3) snprintf(deaths[deathN++], sizeof(deaths[0]), "%s", NAMES[b.nameIdx]);
      }
    }
  }
  if (!linked && !practice && !dungeon && story < 0 && won && league == w.league && w.league < 5) w.league++;
  // exp for every beetle that fought: more for a win and for harder fights
  {
    int e = linked ? 30 : practice ? 12 : dungeon ? 60 : story >= 0 ? 20 + 4 * story : 30 + 8 * league;
    giveExp(won ? e : e / 3);
  }
  // rank points: every win counts, harder fights count more
  {
    int pts = !won ? 1 : linked ? 5 : practice ? 1 : dungeon ? 8 : story >= 0 ? 3 + story / 5 : 6;
    rankUp = addRankPts(w, pts);
  }
  // coins: more for a stronger rival
  {
    float pw[2] = {0, 0};
    for (int s = 0; s < 2; s++)
      for (int i = 0; i < TEAM; i++) {
        const Fighter &f = bt.t[s][i];
        if (f.maxHp > 1) pw[s] += f.maxHp / 4.0f + f.atk + f.def + f.spd;
      }
    float ratio = pw[mySide] > 0 ? pw[1 - mySide] / pw[mySide] : 1;
    coinsGot = (int16_t)fightCoins(won, dungeon, linked, practice, ratio);
    if (story >= 0) coinsGot = (int16_t)(won ? storyCoins(story) : 3);  // later stages pay more
    addCoins(w, coinsGot);
  }
  haveLoot = false;
  if (dungeon && !won) dungeonLost(w);  // a lost fight still raises the rare chance a little
  if (dungeon && won) {
    loot = dungeonLoot(w, p.random32(), p.now());
    lootStage = -1;
    haveLoot = true;
  }
  if (story >= 0 && won) {
    loot = storyLoot(w, story, p.random32());
    lootStage = story;
    haveLoot = true;
  }
  dungeon = false;
  story = -1;
  autoFight = false;
  if (linked) p.linkEnd();
  p.save(w);
  tone(won ? 1760 : 220, won ? 300 : 500);
  go(SC_BATTLE_END);
}

// ---------------------------------------------------------------- link
void App::linkSend(uint8_t type, uint8_t round, const uint8_t *data, uint8_t n) {
  uint8_t buf[40];
  buf[0] = PK_START;
  buf[1] = type;
  buf[2] = round;
  buf[3] = n;
  uint8_t sum = type + round + n;
  for (int i = 0; i < n; i++) {
    buf[4 + i] = data[i];
    sum += data[i];
  }
  buf[4 + n] = sum;
  p.linkWrite(buf, 5 + n);
  lastTx = ms;
}

void App::sendHello() {
  uint8_t d[4 + TEAM * sizeof(FighterWire)];
  memcpy(d, &battleSeed, 4);
  uint8_t ready[SLOTS];
  readyAdults(w, ready);
  for (int i = 0; i < TEAM; i++) {
    Fighter lf = fighterFromBeetle(w.slot[ready[i]], ready[i], elementOf(w, ready[i]));
    applyLevel(lf, levelOf(w, ready[i]));
    FighterWire fw = wireFromFighter(lf);
    memcpy(d + 4 + i * sizeof(FighterWire), &fw, sizeof(FighterWire));
  }
  linkSend(PK_HELLO, 0, d, sizeof(d));
}

// ---------------------------------------------------------------- trade
void App::tradeOptions() {
  optN = 0;
  auto add = [&](uint8_t k, uint8_t id) {
    if (optN < sizeof(optKind)) optKind[optN] = k, optId[optN++] = id;
  };
  add(TK_NONE, 0);  // a gift: give nothing back
  for (int i = 0; i < IT_COUNT; i++)
    if (w.items[i]) add(TK_ITEM, (uint8_t)i);
  if (w.eggs) add(TK_ITEM, IT_COUNT);
  if (w.rareEggs) add(TK_ITEM, IT_COUNT + 1);
  for (int i = 0; i < SK_COUNT; i++)  // the four free skills can't be given away
    if (skillOwned(w, (uint8_t)i) && !(i < SK_ST0 && ((SKILLS_FREE >> i) & 1))) add(TK_SKILL, (uint8_t)i);
  for (int i = 0; i < SLOTS; i++)
    if (w.slot[i].stage == ADULT && !zipped(w, i)) add(TK_BEETLE, (uint8_t)i);
}

void App::sendTrade() {
  uint8_t d[8 + sizeof(Offer)];
  memset(d, 0, sizeof(d));
  d[0] = myLocked;
  d[1] = myAcc;
  d[2] = myVer;
  d[3] = myAckVer;
  d[4] = myEmo;
  d[5] = myEmoSeq;
  memcpy(d + 8, &myOff, sizeof(Offer));
  linkSend(PK_TRADE, 0, d, sizeof(d));
  lastTradeTx = ms;
}

int App::tradeWait() const {
  uint32_t dt = ms - offerChangedAt;
  return dt >= 5000 ? 0 : (int)((5000 - dt + 999) / 1000);
}

bool App::canTake(const Offer &o) const {
  if (o.kind != TK_BEETLE) return true;
  for (int i = 0; i < SLOTS; i++)
    if (w.slot[i].stage == EMPTY) return true;
  return myOff.kind == TK_BEETLE;  // the tank of the beetle I give becomes free
}

void App::applyTrade() {
  // give mine first (it may free a tank), then take theirs
  switch (myOff.kind) {
    case TK_ITEM:
      if (myOff.id < IT_COUNT) { if (w.items[myOff.id]) w.items[myOff.id]--; }
      else if (myOff.id == IT_COUNT) { if (w.eggs) w.eggs--; }
      else if (w.rareEggs) rarePop(w), w.rareEggs--;
      break;
    case TK_SKILL:
      if (myOff.id < SK_ST0) w.skillsOwned &= (uint8_t)~(1 << myOff.id);
      else w.storyOwned &= (uint16_t)~(1 << (myOff.id - SK_ST0));
      for (int i = 0; i < SLOTS; i++)  // anyone who used it falls back to RAM
        for (int k = 0; k < 4; k++)
          if (w.ext2[i].equip[k] == myOff.id) w.ext2[i].equip[k] = SK_RAM;
      break;
    case TK_BEETLE: {
      int i = myOff.id % SLOTS;
      memset(&w.slot[i], 0, sizeof(Beetle));
      memset(&w.ext[i], 0, sizeof(w.ext[i]));
      memset(&w.ext2[i], 0, sizeof(w.ext2[i]));
      w.lv[i] = 0;
      w.exp[i] = 0;
      break;
    }
    default:
      break;
  }
  const Offer &o = theirOff;
  switch (o.kind) {
    case TK_ITEM:
      if (o.id < IT_COUNT) { if (w.items[o.id] < ITEM_MAX) w.items[o.id]++; }
      else if (o.id == IT_COUNT) { if (w.eggs < ITEM_MAX) w.eggs++; }
      else if (w.rareEggs < ITEM_MAX) rarePush(w, o.pay[0]), w.rareEggs++;  // its species travels with it
      break;
    case TK_SKILL:
      if (o.id < SK_ST0) w.skillsOwned |= (uint8_t)(1 << o.id);
      else if (o.id < SK_COUNT) w.storyOwned |= (uint16_t)(1 << (o.id - SK_ST0));
      break;
    case TK_BEETLE: {
      int s = -1;
      for (int i = 0; i < SLOTS && s < 0; i++)
        if (w.slot[i].stage == EMPTY) s = i;
      if (s < 0) break;
      const uint8_t *d = o.pay;
      Beetle &b = w.slot[s];
      memset(&b, 0, sizeof(b));
      memset(&w.ext[s], 0, sizeof(w.ext[s]));
      slotNew(w, s, p.random32());
      b.stage = ADULT;
      b.species = d[0] % SPECIES_COUNT;
      b.nameIdx = d[1] % NAME_COUNT;
      b.hp = d[2]; b.atk = d[3]; b.def = d[4]; b.spd = d[5]; b.sizeMm = d[6];
      w.ext2[s].el = (uint8_t)(d[7] % EL_COUNT + 1);
      w.lv[s] = (uint8_t)(d[8] < 1 ? 1 : d[8] > LV_MAX ? LV_MAX : d[8]);
      w.exp[s] = 0;
      w.ext[s].skin = (d[9] & 0x7f) % SKIN_COUNT;
      b.redEye = d[9] >> 7;
      uint32_t now = p.now();
      b.born = b.stageAt = now - (uint32_t)d[10] * HOUR;  // it keeps its age
      b.injury = d[11] > 100 ? 100 : d[11];
      b.wins = (uint16_t)(d[12] | d[13] << 8);
      b.losses = (uint16_t)(d[14] | d[15] << 8);
      b.stamina = 3;
      for (int k = 0; k < 4; k++) w.ext2[s].equip[k] = d[16 + k] % SK_COUNT;
      w.idleAt[s] = w.active == s ? 0 : now;
      break;
    }
    default:
      break;
  }
}

void App::offerName(const Offer &o, char *out, int n) const {
  switch (o.kind) {
    case TK_ITEM:
      snprintf(out, n, "%s", o.id < IT_COUNT ? ITEM_NAME[o.id] : o.id == IT_COUNT ? "BEETLE EGG" : "RARE EGG");
      break;
    case TK_SKILL: snprintf(out, n, "%s", skillName(0, 0, o.id, false)); break;
    case TK_BEETLE:
      snprintf(out, n, "%s LV.%d", SPECIES[o.pay[0] % SPECIES_COUNT].name, o.pay[8] ? o.pay[8] : 1);
      break;
    default: snprintf(out, n, "NOTHING (GIFT)"); break;
  }
}

void App::linkPoll() {
  uint8_t tmp[32];
  int n;
  while ((n = p.linkRead(tmp, sizeof(tmp))) > 0) {
    for (int i = 0; i < n; i++) {
      if (rxN == 0 && tmp[i] != PK_START) continue;
      if (rxN < sizeof(rx)) rx[rxN++] = tmp[i];
      if (rxN >= 4) {
        uint8_t len = rx[3];
        if (len > sizeof(rx) - 5) {
          rxN = 0;
          continue;
        }
        if (rxN == 5 + len) {
          uint8_t sum = rx[1] + rx[2] + rx[3];
          for (int k = 0; k < len; k++) sum += rx[4 + k];
          if (sum == rx[4 + len]) {
            lastRx = ms;
            onPacket(rx[1], rx[2], rx + 4, len);
          }
          rxN = 0;
        }
      }
    }
  }
}

void App::onPacket(uint8_t type, uint8_t round, const uint8_t *data, uint8_t n) {
  if (type == PK_HELLO && n == 4 + TEAM * sizeof(FighterWire) && !trading) {
    FighterWire opp[TEAM];
    memcpy(opp, data + 4, sizeof(opp));
    if (scene == SC_LINK_WAIT) {
      if (!host) {
        memcpy(&battleSeed, data, 4);  // guest uses the host's seed
        sendHello();
      }
      startBattle(true, host, battleSeed, opp);
    } else if (scene == SC_BATTLE && !host && bt.round == 0) {
      sendHello();  // host missed our hello, say it again
    }
  } else if (type == PK_TRADE && n == 8 + sizeof(Offer) && trading) {
    // their whole trade state: [offered, accept, version, ok'd version, emote, emote no., 0, 0, offer]
    if (scene == SC_LINK_WAIT) {  // the state was cleared when we started waiting
      go(SC_TRADE);
      tradeOptions();
      sendTrade();
    }
    if (scene != SC_TRADE) return;
    if (data[0] && (!theirLocked || data[2] != theirVer)) {  // a new or changed offer
      memcpy(&theirOff, data + 8, sizeof(Offer));
      theirLocked = true;
      theirVer = data[2];
      offerChangedAt = ms;
      if (myAcc == 1) myAcc = 0;  // look again before saying OK
    }
    if (theirAcc != 2) theirAcc = data[1];
    theirAckVer = data[3];
    if (data[5] != theirEmoSeq) {
      theirEmoSeq = data[5];
      theirEmo = data[4];
      theirEmoAt = ms;
      tone(1300, 60);
    }
  } else if (type == PK_PICK && (n == 2 || n == 3) && scene == SC_BATTLE) {
    uint8_t want = (uint8_t)(bt.round + 1);
    if (round == want && !havePick[1 - mySide] && data[0] >= RPS_BASE && data[0] < RPS_BASE + 3) {
      hand[1 - mySide] = (uint8_t)(data[0] - RPS_BASE);  // their rock / paper / scissors
      havePick[1 - mySide] = true;
    } else if (round == want && !havePick[1 - mySide] && data[0] < S_COUNT) {
      pick[1 - mySide] = (Symbol)data[0];
      power[1 - mySide] = data[1] > 100 ? 100 : data[1];
      stk[1 - mySide] = n == 3 ? data[2] & 3 : 0;
      havePick[1 - mySide] = true;
    } else if (round == (uint8_t)lastPickRound && lastPickRound > 0) {
      // the other side may still be waiting for our pick for this round
      uint8_t d[3] = {(uint8_t)lastPickSym, lastPickPow, lastPickStk};
      linkSend(PK_PICK, (uint8_t)lastPickRound, d, 3);
    }
  }
}

// ---------------------------------------------------------------- drawing
static const int FLOOR_Y0 = 108;  // where the 3D tank floor meets the back wall

// Time of day from the device clock: 0 = day, 1 = evening, 2 = night.
// Every scenery sky is tinted by it.
static uint8_t g_tod = 0;
static uint8_t timeOfDay(uint32_t t) {
  if (!clockSet(t)) return 0;
  int h = (int)((t % 86400) / 3600);
  return h >= 5 && h < 16 ? 0 : h >= 16 && h < 19 ? 1 : 2;
}
static uint16_t tod(uint16_t c) {
  if (g_tod == 1) return mix565(c, rgb565(0xff, 0x96, 0x5a), 0.45f);
  if (g_tod == 2) return mix565(c, rgb565(0x3c, 0x4c, 0x8c), 0.5f);
  return c;
}
// Night sky extras: a few stars (above y1) and a moon.
static void nightSky(Gfx &g, int y1, uint32_t t) {
  if (g_tod != 2) return;
  for (int i = 0; i < 12; i++) {
    int x = 40 + (i * 67) % 160, y = 14 + (i * 29) % (y1 > 40 ? y1 - 24 : 16);
    bool tw = ((t / 500) + i) % 5 == 0;
    g.fillRect(x, y, tw ? 3 : 2, tw ? 3 : 2, C_WHITE);
  }
  g.fillCircle(176, 34, 9, rgb565(0xff, 0xf6, 0xd0));
}

static void frame(Gfx &g, uint16_t bg) {
  g.fill(C_BLACK);
  g.fillCircle(CENTER, CENTER, 119, bg);
}

// A beetle egg: cream shell with speckles in its element colour. It rocks
// more and more and cracks just before it hatches (k = 0..1).
static void drawEgg(Gfx &g, int cx, int cy, int r, uint8_t el, float k, uint32_t t) {
  float rock = k > 0.3f ? sinf(t / (k > 0.75f ? 50.0f : 110.0f)) * (2 + 4 * k) : 0;
  cx += (int)rock;
  uint16_t shell = el == NORMAL ? rgb565(0xfa, 0xf0, 0xff) : rgb565(0xf4, 0xea, 0xcc);
  uint16_t spot = EL_COLOR[el % EL_COUNT];
  g.fillEllipse(cx, cy + 1, r * 3 / 4 + 2, r + 2, C_INK);
  g.fillEllipse(cx, cy, r * 3 / 4, r, shell);
  g.fillEllipse(cx - r / 4, cy - r / 2, r / 6 + 1, r / 4 + 1, C_WHITE);  // shine
  static const int8_t SP[6][2] = {{3, -4}, {-4, 2}, {5, 4}, {-1, 7}, {6, -1}, {-5, -3}};
  for (int i = 0; i < 6; i++)
    g.fillCircle(cx + SP[i][0] * r / 12, cy + SP[i][1] * r / 12, r / 10 + 1, el == NORMAL ? EL_COLOR[i % EL_BASIC] : spot);
  if (k > 0.6f) {  // a zig-zag crack across the middle
    int n = k > 0.85f ? 6 : 3;
    for (int i = 0; i < n; i++) {
      int x0 = cx - r * 3 / 4 + 2 + i * r / 4, y0 = cy - 2 + (i & 1) * 4;
      g.line(x0, y0, x0 + r / 4, cy - 2 + ((i + 1) & 1) * 4, 1, C_INK);
    }
  }
}

// "+25" with a coin, centred on x.
static void coinLine(Gfx &g, int x, int y, const char *pre, long n, uint16_t col) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%s%ld", pre, n);
  int tw = Gfx::textWidth(buf, 2);
  drawIcon(g, IC_COIN, x - tw / 2 - 6, y + 7, 1);
  g.text(x + 6, y, buf, col, 2, MIDDLE);
}

// Blacks out rows y0..y1 outside the round screen (scenery may spill there).
static void maskRound(Gfx &g, int y0, int y1) {
  for (int y = y0; y < y1; y++) {
    int d = y - CENTER, dx = d * d < 119 * 119 ? (int)sqrtf((float)(119 * 119 - d * d)) : 0;
    g.hline(0, y, CENTER - dx, C_BLACK);
    g.hline(CENTER + dx, y, SCREEN - CENTER - dx, C_BLACK);
  }
}

// Home scenery behind the tank (sky part only, above ground y = gy). Light
// colours on purpose, so a black beetle still stands out.
static void drawHomeScene(Gfx &g, int c, int gy, uint32_t t) {
  auto sky = [&](uint16_t col) {
    for (int y = 1; y < gy; y++) {
      int dx = (int)sqrtf((float)(119 * 119 - (y - CENTER) * (y - CENTER)));
      g.hline(CENTER - dx, y, dx * 2, tod(col));
    }
  };
  switch (c) {
    case 1: {  // MOSSY WOOD
      sky(rgb565(0xcc, 0xe8, 0xb4));
      static const int16_t TR[4][2] = {{30, 14}, {92, 10}, {158, 16}, {214, 12}};
      for (auto &r : TR) g.fillRect(r[0] - r[1] / 2, 0, r[1], gy, rgb565(0xb4, 0x9c, 0x7a));
      for (int i = 0; i < 6; i++) g.fillCircle(8 + i * 46, 26 + (i & 1) * 12, 28, rgb565(0xae, 0xd8, 0x94));
      for (int i = 0; i < 3; i++) {
        int x = 40 + i * 74;
        g.fillRect(x - 2, gy - 8, 4, 8, rgb565(0xf4, 0xec, 0xd8));
        g.fillEllipse(x, gy - 9, 7, 4, rgb565(0xe8, 0x70, 0x60));
      }
      break;
    }
    case 2: {  // RIVER BANK
      sky(rgb565(0xd4, 0xee, 0xfa));
      if (g_tod != 2) g.fillCircle(56, 40, 14, tod(rgb565(0xff, 0xf6, 0xc8)));
      g.fillRect(0, gy - 16, SCREEN, 16, rgb565(0xa8, 0xd8, 0xf2));
      for (int i = 0; i < 6; i++) {
        int x = (int)((i * 43 + t / 50) % 250) - 5;
        g.fillRect(x, gy - 12 + (i % 3) * 4, 12, 2, C_WHITE);
      }
      for (int i = 0; i < 6; i++) {
        int x = 18 + i * 40;
        g.line(x, gy, x + 2, gy - 30 - (i % 3) * 6, 2, rgb565(0x8c, 0xb8, 0x6a));
        g.fillEllipse(x + 2, gy - 32 - (i % 3) * 6, 2, 6, rgb565(0xb0, 0x88, 0x5c));
      }
      break;
    }
    case 3: {  // FIRE HILL
      sky(rgb565(0xfc, 0xdc, 0xc0));
      for (int y = 40; y < gy; y++) {
        int half = (y - 40) * 3 / 2 + 10;
        g.hline(CENTER - half, y, half * 2, rgb565(0xe4, 0xb4, 0x9c));
      }
      g.fillRect(CENTER - 10, 40, 20, 4, rgb565(0xff, 0xa8, 0x50));
      for (int i = 0; i < 3; i++) g.fillCircle(CENTER - 4 + i * 6, 30 - i * 8 - (int)(t / 300 % 5), 5 + i * 2, rgb565(0xe8, 0xe0, 0xdc));
      for (int i = 0; i < 8; i++) {
        int x = 24 + (i * 53) % 190, y = gy - (int)((t / 35 + i * 31) % (gy - 20));
        g.fillRect(x, y, 2, 2, rgb565(0xff, 0x90, 0x40));
      }
      break;
    }
    case 4: {  // SKY TREE
      sky(rgb565(0xdc, 0xf2, 0xff));
      for (int i = 0; i < 4; i++) {
        int x = (int)((i * 73 + t / 70) % 300) - 40, y = 30 + (i * 29) % (gy > 80 ? gy - 50 : 30);
        g.fillCircle(x, y, 10, C_WHITE);
        g.fillCircle(x + 12, y - 4, 13, C_WHITE);
        g.fillCircle(x + 26, y, 9, C_WHITE);
      }
      for (int i = 0; i < 4; i++) g.fillCircle(i * 80, 0, 26, rgb565(0xa8, 0xd8, 0x8c));
      break;
    }
    case 5: {  // KING'S LOG: a soft lilac evening with gold stars and a pale moon
      sky(rgb565(0xe0, 0xd6, 0xf4));
      for (int i = 0; i < 14; i++) {
        int x = 30 + (i * 71) % 180, y = 16 + (i * 37) % (gy > 60 ? gy - 30 : 30);
        bool tw = ((t / 450) + i) % 4 == 0;
        g.fillRect(x, y, tw ? 3 : 2, tw ? 3 : 2, rgb565(0xd8, 0xa8, 0x30));
      }
      g.fillCircle(176, 44, 13, rgb565(0xff, 0xf8, 0xdc));
      for (int i = 0; i < 2; i++) {  // gold banners
        int x = i ? 196 : 30;
        g.fillRect(x, 30, 14, 26, rgb565(0xe8, 0xc0, 0x50));
        g.fillRect(x + 5, 36, 4, 12, rgb565(0xb0, 0x40, 0x40));
      }
      break;
    }
    default:
      return;
  }
  if (c != 5) nightSky(g, gy, t);
  maskRound(g, 0, gy);
}

static void panel(Gfx &g, const char *a, const char *b) {
  g.roundRect(30, 92, 180, 56, 10, C_PANEL);
  g.text(CENTER, b[0] ? 102 : 113, a, C_TEXT, 2, MIDDLE);
  if (b[0]) g.text(CENTER, 126, b, C_GOLD, 2, MIDDLE);
}

void App::drawList(Gfx &g, const char *title, const char *const *items, int n, int selIdx) {
  frame(g, C_BG);
  g.text(CENTER, 30, title, C_GOLD, 2, MIDDLE);
  int y0 = CENTER - (n * 26) / 2 + 8;
  for (int i = 0; i < n; i++) {
    bool s = i == selIdx;
    if (s) g.roundRect(40, y0 + i * 26 - 5, 160, 24, 6, C_PANEL);
    g.text(CENTER, y0 + i * 26, items[i], s ? C_TEXT : C_DIM, 2, MIDDLE);
  }
  g.text(CENTER, 212, "A:NEXT B:OK", C_DIM, 1, MIDDLE);
}

void App::drawChoice2(Gfx &g, const char *title, uint8_t icon0, const char *label0, uint8_t icon1,
                      const char *label1, int selIdx) {
  frame(g, C_BG);
  g.text(CENTER, 30, title, C_GOLD, 2, MIDDLE);
  const uint8_t ic[2] = {icon0, icon1};
  const char *lb[2] = {label0, label1};
  for (int i = 0; i < 2; i++) {
    int x = CENTER - 88 + i * 92;  // tile left edge
    bool s = i == selIdx;
    if (s) g.roundRect(x - 4, 56, 92, 112, 14, C_GOLD);
    g.roundRect(x, 60, 84, 104, 12, s ? C_LEAF : C_PANEL);
    drawIcon(g, (Icon)ic[i], x + 42, 100, 4);
    g.text(x + 42, 146, lb[i], s ? C_INK : C_DIM, 1, MIDDLE);
  }
  g.text(CENTER, 212, "A:SWAP B:OK", C_DIM, 1, MIDDLE);
}

void App::draw(Gfx &g) {
  // the active beetle wears its skin everywhere except fights and the picker
  setSkin(scene == SC_BATTLE || scene == SC_NEW ? 0 : w.ext[w.active].skin);
  setRedEye(scene != SC_BATTLE && scene != SC_NEW && w.slot[w.active].redEye);
  g_tod = timeOfDay(clockSet(p.now()) ? wall() : 0);
  switch (scene) {
    case SC_PLAY: {
      drawChoice2(g, "PLAY", IC_GAME, "GAME", IC_BAG, "BAG", sel);
      char buf[28];
      if (sel == 0) {
        uint32_t now = p.now();
        uint32_t ready = w.prizeAt + PRIZE_WAIT;
        if (!w.prizeAt || now >= ready || now < w.prizeAt) snprintf(buf, sizeof(buf), "WIN ITEMS!");
        else snprintf(buf, sizeof(buf), "PRIZES IN %dM", (int)((ready - now + 59) / 60));
      } else {
        int n = 0;
        for (int i = 0; i < IT_COUNT; i++) n += w.items[i];
        snprintf(buf, sizeof(buf), "%d ITEMS", n);
      }
      g.text(CENTER, 180, buf, C_GOLD, 1, MIDDLE);
      break;
    }
    case SC_GAME: drawGame(g); break;
    case SC_GAME_END: {
      frame(g, C_BG);
      g.text(CENTER, 40, hearts ? "TIME UP!" : "OUCH! HORNET", C_GOLD, 2, MIDDLE);
      drawIcon(g, IC_STAR, CENTER - 24, 72, 2);
      char buf[16];
      snprintf(buf, sizeof(buf), "%d", score);
      g.text(CENTER + 4, 66, buf, C_TEXT, 2);
      if (prizeN) {
        g.text(CENTER, 98, "YOU GOT", C_GREEN, 1, MIDDLE);
        for (int i = 0; i < prizeN; i++) {
          int x = CENTER - (prizeN - 1) * 32 + i * 64;
          g.roundRect(x - 28, 112, 56, 56, 10, C_PANEL);
          drawIcon(g, ITEM_ICON[prize[i]], x, 140, 3);
        }
        g.text(CENTER, 180, prizeN == 1 ? ITEM_NAME[prize[0]] : "SEE BAG", C_GOLD, 1, MIDDLE);
      } else {
        g.text(CENTER, 130, prizesOn ? "NO PRIZE THIS TIME" : "JUST FOR FUN", C_DIM, 1, MIDDLE);
      }
      break;
    }
    case SC_BAG: drawBag(g); break;
    case SC_SKILLS: drawSkills(g); break;
    case SC_DUNGEON: drawDungeon(g); break;
    case SC_LOOT: drawLoot(g); break;
    case SC_STORY: drawStory(g); break;
    case SC_SCENE: {
      // a big preview of the scene under the cursor; locked ones are dimmed
      static const char *const NM[6] = {"MEADOW", "MOSSY WOOD", "RIVER BANK", "FIRE HILL", "SKY TREE", "KING'S LOG"};
      bool open = sceneOpen(w, sel);
      frame(g, C_LEAF);
      drawHomeScene(g, sel, 150, open ? ms : 0);
      g.fillRect(0, 150, SCREEN, 90, rgb565(0x7a, 0x52, 0x2c));
      if (!open) {
        for (int y = 0; y < 150; y += 2) g.hline(0, y, SCREEN, C_BG);  // dimmed: still locked
        drawIcon(g, IC_LOCK, CENTER, 90, 3);
      }
      g.roundRect(30, 24, 180, 36, 10, C_PANEL);
      g.text(CENTER, 30, "SCENE", C_DIM, 1, MIDDLE);
      g.text(CENTER, 42, NM[sel % 6], w.homeBg == sel ? C_GOLD : C_TEXT, 1, MIDDLE);
      char buf[24];
      if (open) snprintf(buf, sizeof(buf), w.homeBg == sel ? "IN USE" : "B:USE IT");
      else snprintf(buf, sizeof(buf), "STORY STAGE %d", (sel - 1) * 10 + 1);
      g.text(CENTER, 178, buf, open ? C_GOLD : C_TEXT, 1, MIDDLE);
      for (int i = 0; i < 6; i++)
        g.fillCircle(CENTER - 40 + i * 16, 198, i == sel ? 5 : 3, sceneOpen(w, i) ? C_GOLD : C_DIM);
      g.text(CENTER, 212, "A:NEXT C:BACK", C_DIM, 1, MIDDLE);
      break;
    }
    case SC_HOME: drawHome(g); break;
    case SC_STATUS: drawStatus(g); break;
    case SC_FOOD: {
      const char *items[2] = {FOODS[FOOD_MENU[0]].name, FOODS[FOOD_MENU[1]].name};
      drawChoice2(g, "FOOD", IC_MAT, items[0], IC_KINSHI, items[1], sel);
      const char *hint[2] = {"BIG AND TOUGH: +HP", "FAST GROWTH: +ATK"};
      g.text(CENTER, 178, hint[sel], C_GREEN, 1, MIDDLE);
      if (FOOD_MENU[sel] == SPECIES[cur().species].pref) g.text(CENTER, 192, "FAVOURITE", C_GOLD, 1, MIDDLE);
      break;
    }
    case SC_TRAIN_PICK: {
      drawChoice2(g, "TRAIN", IC_POWER, COURSE_NAME[0], IC_SPEED, COURSE_NAME[1], sel);
      char buf[32];
      Beetle &b = cur();
      int s1 = courseStat(sel, 0), s2 = courseStat(sel, 1);
      snprintf(buf, sizeof(buf), "%s +%d/%d  %s +%d/%d", STAT_NAME[s1], b.trained[s1], trainingCap(b, s1),
               STAT_NAME[s2], b.trained[s2], trainingCap(b, s2));
      g.text(CENTER, 178, buf, C_GREEN, 1, MIDDLE);
      snprintf(buf, sizeof(buf), "STAMINA %d", (int)b.stamina);
      g.text(CENTER, 192, buf, C_DIM, 1, MIDDLE);
      break;
    }
    case SC_TRAIN: drawTrain(g); break;
    case SC_TRAIN_DONE: {
      frame(g, C_BG);
      g.fillCircle(CENTER, 84, 62, C_LEAF);
      drawBeetle(g, cur(), CENTER, 84, 2, (ms / 300) & 1);
      char buf[24];
      snprintf(buf, sizeof(buf), "HITS %d/5", trainHits);
      g.text(CENTER, 150, buf, C_TEXT, 2, MIDDLE);
      bool any = trainGain || trainGain2;
      if (any)
        snprintf(buf, sizeof(buf), "%s+%d %s+%d", STAT_NAME[courseStat(trainStat, 0)], trainGain,
                 STAT_NAME[courseStat(trainStat, 1)], trainGain2);
      else snprintf(buf, sizeof(buf), trainHits < 3 ? "NO GAIN" : "MAXED OUT");
      g.text(CENTER, 176, buf, any ? C_GOLD : C_DIM, 2, MIDDLE);
      coinLine(g, CENTER, 196, "+", coinsGot, C_GOLD);
      snprintf(buf, sizeof(buf), lvGain ? "EXP +%d LV UP!" : "EXP +%d", expGot);
      g.text(CENTER, 216, buf, lvGain ? C_GOLD : C_GREEN, 1, MIDDLE);
      break;
    }
    case SC_ARENA: {
      const char *items[2] = {"CHALLENGE", "PRACTICE"};
      drawChoice2(g, "ARENA", IC_ARENA, items[0], IC_PRACTICE, items[1], sel);
      int lg = w.league < 5 ? w.league : 4;
      g.text(CENTER, 180, sel == 0 ? LEAGUE_NAME[lg] : "SAFE, NO RANK", sel == 0 ? C_GOLD : C_GREEN, 1, MIDDLE);
      break;
    }
    case SC_LINK_MODE: {
      const char *items[2] = {"BATTLE", "TRADE"};
      drawChoice2(g, "LINK", IC_ARENA, items[0], IC_TRADE, items[1], sel);
      g.text(CENTER, 178, sel ? "SWAP BEETLES, SKILLS, ITEMS" : "3 VS 3 WITH A FRIEND", C_DIM, 1, MIDDLE);
      g.text(CENTER, 192, "BOTH PICK THE SAME", C_DIM, 1, MIDDLE);
      break;
    }
    case SC_TRADE: drawTrade(g); break;
    case SC_SETUP: drawSetup(g); break;
    case SC_OWNER: drawOwner(g); break;
    case SC_ERASE: drawErase(g); break;
    case SC_BIRTHDAY: drawBirthday(g); break;
    case SC_LINK_ROLE: {
      const char *items[2] = {"HOST", "JOIN"};
      drawChoice2(g, "LINK", IC_HOST, items[0], IC_JOIN, items[1], sel);
      g.text(CENTER, 178, "ONE HOST, ONE JOIN", C_DIM, 1, MIDDLE);
      g.text(CENTER, 192, "RADIO OR CABLE", C_DIM, 1, MIDDLE);
      break;
    }
    case SC_LINK_WAIT: {
      frame(g, C_BG);
      int dots = (ms / 400) % 4;
      g.arc(CENTER, CENTER, 100, 6, dots * 90.0f, dots * 90.0f + 60, C_GOLD);
      g.text(CENTER, 100, host ? "HOSTING" : "JOINING", C_TEXT, 2, MIDDLE);
      g.text(CENTER, 126, "KEEP CLOSE OR PLUG CABLE", C_DIM, 1, MIDDLE);
      g.text(CENTER, 150, "C: CANCEL", C_DIM, 1, MIDDLE);
      break;
    }
    case SC_BATTLE: drawBattle(g); break;
    case SC_BATTLE_END: {
      frame(g, C_BG);
      const char *t = resultText == 1 ? "YOU WIN!" : resultText == 2 ? "YOU LOSE" : "LINK LOST";
      g.text(CENTER, 64, t, resultText == 1 ? C_GOLD : C_RED, 3, MIDDLE);
      if (resultText == 3) {
        g.text(CENTER, 110, "NO HARM DONE", C_DIM, 2, MIDDLE);
      } else {
        for (int i = 0; i < TEAM; i++) {
          const Fighter &f = bt.t[mySide][i];
          char buf[24];
          bool dead = f.slot >= 0 && w.slot[f.slot].stage == DEAD;
          snprintf(buf, sizeof(buf), "%-7s %s", NAMES[f.nameIdx],
                   dead ? "DIED" : f.hp <= 0 ? "HURT" : "OK");
          g.text(CENTER, 108 + i * 22, buf, dead ? C_RED : f.hp <= 0 ? C_GOLD : C_GREEN, 2, MIDDLE);
        }
        char eb[28];
        snprintf(eb, sizeof(eb), lvGain ? "EXP +%d  LEVEL UP!" : "EXP +%d", expGot);
        g.text(CENTER, 174, eb, lvGain ? C_GOLD : C_GREEN, 1, MIDDLE);
        coinLine(g, CENTER, 188, "+", coinsGot, C_GOLD);
      }
      break;
    }
    case SC_BOOK: drawBook(g); break;
    case SC_TANK: drawTank(g); break;
    case SC_NEW: {
      frame(g, C_BG);
      const Species &s = SPECIES[sel];
      g.text(CENTER, 24, "CHOOSE AN EGG", C_DIM, 1, MIDDLE);
      g.roundRect(28, 38, 184, 96, 14, C_LEAF);
      {  // side view at the record size, same scale for every species
        int len = (int)(s.mmMax * 62.0f / 172.0f * 1.5f);
        g.fillRect(36, 122, 168, 4, C_LEAF2);
        drawSidePose(g, sel, s.mmMax, CENTER + len / 2, 122, 1.5f, 0, false, 0, 0);
        drawIcon(g, IC_EGG, 50, 60, 2);  // you buy it as an egg
      }
      g.text(CENTER, 150, s.name, C_TEXT, 2, MIDDLE);
      g.roundRect(CENTER - 40, 170, 80, 16, 6, C_PANEL);  // the element is a surprise
      g.text(CENTER, 175, "ELEMENT ?", C_GOLD, 1, MIDDLE);
      char buf[28];
      snprintf(buf, sizeof(buf), "HP%d A%d D%d S%d", s.hp, s.atk, s.def, s.spd);
      g.text(CENTER, 194, buf, C_DIM, 1, MIDDLE);
      snprintf(buf, sizeof(buf), "RECORD %dMM  LIKES", s.mmMax);
      int tw = Gfx::textWidth(buf, 1);
      g.text(CENTER - 12, 206, buf, C_GREEN, 1, MIDDLE);
      drawIcon(g, s.pref == KINSHI ? IC_KINSHI : IC_MAT, CENTER - 12 + tw / 2 + 12, 209, 1);
      break;
    }
    case SC_CLOCK: {
      frame(g, C_BG);
      g.text(CENTER, 40, "SET CLOCK", C_GOLD, 2, MIDDLE);
      char buf[24];
      snprintf(buf, sizeof(buf), "%04d-%02d-%02d", clk[0], clk[1], clk[2]);
      g.text(CENTER, 92, buf, C_TEXT, 3, MIDDLE);
      snprintf(buf, sizeof(buf), "%02d:%02d", clk[3], clk[4]);
      g.text(CENTER, 132, buf, C_TEXT, 3, MIDDLE);
      // underline the field being edited
      static const int fx[5] = {-87, -15, 39, -42, 12}, fw[5] = {69, 33, 33, 33, 33};
      int fy = sel < 3 ? 116 : 156;
      g.fillRect(CENTER + fx[sel], fy, fw[sel], 3, C_GOLD);
      g.text(CENTER, 184, "A:+1  B:NEXT  C:BACK", C_DIM, 1, MIDDLE);
      break;
    }
    case SC_CONFIRM: {
      frame(g, C_BG);
      bool pupa = cur().stage == PUPA;
      g.text(CENTER, 60, pupa ? "DISTURB PUPA?" : "DIG UP SOIL?", C_GOLD, 2, MIDDLE);
      g.text(CENTER, 86, pupa ? "IT MAY DIE" : "LARVA GETS STRESSED", C_DIM, 1, MIDDLE);
      const char *items[2] = {"NO", "YES"};
      for (int i = 0; i < 2; i++) {
        if (sel == i) g.roundRect(60, 112 + i * 30, 120, 24, 6, C_PANEL);
        g.text(CENTER, 117 + i * 30, items[i], sel == i ? C_TEXT : C_DIM, 2, MIDDLE);
      }
      break;
    }
  }
  if (msgUntil > ms) panel(g, msg[0], msg[1]);
  setSkin(0);
  setRedEye(false);
}

// A small grave: soil mound, headstone with the beetle's name, a flower,
// and the A+C hint to start again.
static void drawGrave(Gfx &g, const Beetle &b, int frameN) {
  const uint16_t stone = rgb565(0x9a, 0x9e, 0xa4), stoneHi = rgb565(0xc4, 0xc8, 0xcc),
                 stoneLo = rgb565(0x6a, 0x6e, 0x74), mound = rgb565(0x7a, 0x52, 0x2e);
  g.fillEllipse(CENTER, 174, 58, 12, mound);
  g.roundRect(CENTER - 30, 92, 60, 82, 26, stoneLo);
  g.roundRect(CENTER - 28, 92, 54, 80, 24, stone);
  g.fillRect(CENTER - 22, 100, 6, 60, stoneHi);
  g.text(CENTER, 112, "RIP", C_INK, 2, MIDDLE);
  g.text(CENTER, 140, NAMES[b.nameIdx], C_INK, 1, MIDDLE);
  // flower
  g.fillRect(CENTER + 44, 152, 2, 18, rgb565(0x3e, 0x86, 0x30));
  uint16_t petal = rgb565(0xf0, 0xd0, 0xe0);
  g.fillCircle(CENTER + 41, 150, 3, petal);
  g.fillCircle(CENTER + 49, 150, 3, petal);
  g.fillCircle(CENTER + 45, 146, 3, petal);
  g.fillCircle(CENTER + 45, 154, 3, petal);
  g.fillCircle(CENTER + 45, 150, 2, C_GOLD);
  // hint: A + C together
  int y = 200;
  uint16_t k = frameN ? C_INK : shade(C_INK, 1.6f);
  g.fillCircle(CENTER - 26, y, 11, rgb565(0xdc, 0xd2, 0xbc));
  g.text(CENTER - 26, y - 5, "A", C_INK, 2, MIDDLE);
  g.text(CENTER, y - 5, "+", k, 2, MIDDLE);
  g.fillCircle(CENTER + 26, y, 11, rgb565(0xdc, 0xd2, 0xbc));
  g.text(CENTER + 26, y - 5, "C", C_INK, 2, MIDDLE);
}

// The element aura: a soft, see-through glow on the ground under the beetle
// only, like light from its element. gy is the ground line, hw the half
// width. Rows above the ground (up) blend with bgTop, rows below with bg.
static void aura(Gfx &g, int cx, int gy, int hw, uint8_t el, uint16_t bgTop, uint16_t bg, int up, uint32_t t) {
  uint16_t c = EL_COLOR[el % EL_COUNT];
  float p = 0.9f + 0.1f * sinf(t / 300.0f);
  int ry = hw / 4 < 4 ? 4 : hw / 4;
  for (int y = gy - up; y <= gy + ry; y++) {
    float f = (float)(y - gy) / ry;
    if (f * f >= 1) continue;
    float half = hw * p * sqrtf(1 - f * f);
    uint16_t b = y < gy ? bgTop : bg;
    static const float W[3] = {1.0f, 0.68f, 0.36f}, A[3] = {0.22f, 0.38f, 0.55f};
    for (int k = 0; k < 3; k++) {
      int h = (int)(half * W[k]);
      if (h > 0) g.hline(cx - h, y, h * 2, mix565(b, c, A[k]));
    }
  }
}

void App::drawDisaster(Gfx &g, uint8_t dis) {
  Beetle &b = cur();
  bool inSoil = b.stage == LARVA || b.stage == PUPA;
  int soilY = inSoil ? 104 : 172;
  int frameN = (ms / 300) & 1;
  if (dis == DZ_FLOOD) {
    // water pouring over the soil
    for (int y = soilY - 16; y < soilY + 12; y++) {
      int dx = (int)sqrtf((float)(119 * 119 - (y - CENTER) * (y - CENTER)));
      g.hline(CENTER - dx, y, dx * 2, y < soilY - 12 ? rgb565(0xb8, 0xe0, 0xff) : rgb565(0x4a, 0x96, 0xe0));
    }
    for (int x = 8; x < 232; x += 16) {
      int o = (int)((ms / 60 + x) % 16);
      g.fillRect(x + o / 2, soilY - 14, 6, 2, C_WHITE);
    }
  } else if (dis == DZ_HEAT) {
    g.fillCircle(46, 86, 16, rgb565(0xff, 0x9a, 0x2a));
    g.fillCircle(46, 86, 11, rgb565(0xff, 0xd8, 0x40));
    for (int i = 0; i < 8; i++) {
      float a = i * 0.785f + ms / 900.0f;
      g.line(46 + (int)(cosf(a) * 20), 86 + (int)(sinf(a) * 20), 46 + (int)(cosf(a) * 27), 86 + (int)(sinf(a) * 27), 2,
             rgb565(0xff, 0x9a, 0x2a));
    }
    for (int k = 0; k < 3; k++) {  // shimmering air
      int x = 90 + k * 40, y = soilY - 10;
      int o = frameN ? 2 : -2;
      g.line(x, y, x + 4 + o, y - 8, 1, rgb565(0xff, 0x7a, 0x40));
      g.line(x + 4 + o, y - 8, x, y - 16, 1, rgb565(0xff, 0x7a, 0x40));
    }
  } else if (dis == DZ_ANTS) {
    for (int i = 0; i < 6; i++) {  // a line of ants marching in
      int x = 20 + (int)((ms / 30 + i * 34) % 200);
      drawIcon(g, IC_ANT, x, soilY - 6 + (i & 1) * 3, 1);
    }
  } else if (dis == DZ_QUAKE) {
    uint16_t crack = rgb565(0x2a, 0x1a, 0x10);
    int j = frameN ? 2 : -2;
    g.line(60 + j, soilY, 74 + j, soilY + 20, 2, crack);
    g.line(74 + j, soilY + 20, 66 + j, soilY + 40, 2, crack);
    g.line(150 - j, soilY, 140 - j, soilY + 18, 2, crack);
    g.line(140 - j, soilY + 18, 154 - j, soilY + 36, 2, crack);
    for (int i = 0; i < 4; i++) g.fillRect(40 + i * 46, soilY - 8 - (int)((ms / 20 + i * 13) % 14), 3, 3, rgb565(0x8a, 0x6a, 0x4a));
  }
  // banner: what is happening and the B button to deal with it
  static const Icon DI[DZ_COUNT] = {IC_STATUS, IC_FLOOD, IC_HEAT, IC_ANT, IC_QUAKE};
  uint16_t red = frameN ? C_RED : shade(C_RED, 0.75f);
  g.roundRect(34, 74, 172, 28, 10, red);
  drawIcon(g, DI[dis % DZ_COUNT], 50, 88, 1);
  g.text(116, 79, DISASTER_NAME[dis % DZ_COUNT], C_WHITE, 1, MIDDLE);
  g.text(116, 91, "B: FIX IT!", rgb565(0xff, 0xf0, 0xa0), 1, MIDDLE);
}

// ---- the grown beetle's 3D tank -----------------------------------------
// The floor is a ground plane seen from above at a slant: world X -1..1 (left
// to right), Z -0.6..0.6 (far to near). A light brown log lies across the back;
// the beetle wanders the floor in front of it, climbs onto it and walks along
// the top, turns to any angle (the 3D model is seen from every side) and now
// and then flies.
static const float ROAM_PITCH = 0.75f;  // camera tilt: high enough to see the beetle's back
static int floorY(float z) { return FLOOR_Y0 + 8 + (int)((z + 0.6f) / 1.2f * 76); }
static int floorX(float x, float z) { return CENTER + (int)(x * (66 + (z + 0.6f) / 1.2f * 30)); }
static float floorZoom(float z) { return 1.75f + (z + 0.6f) / 1.2f * 0.6f; }
static const float LOG_Z = -0.32f;          // the log's middle on the floor
static const float LOG_X = 0.95f;           // it runs from -LOG_X to +LOG_X
static const int LOG_H = 24;                // its height on screen (px)
static const float FRONT_Z = -0.06f;        // the floor walk starts just in front of it
static const float PERCH_X = 0.72f;         // how far along the top the beetle walks

void App::roamStep() {
  if (!roamAt) {
    roamAt = ms;
    roamSeed = ms * 2654435761u + 7;
    rmX = 0, rmZ = 0.1f, ryaw = -0.6f, rtx = 0.4f, rtz = 0.2f;
    rperch = 0;
    rToLog = false;
    rmode = RM_IDLE;
    rmodeAt = ms;
  }
  uint32_t dtm = ms - roamAt;
  roamAt = ms;
  if (dtm > 250) dtm = 250;
  float dt = dtm / 1000.0f;
  auto rnd = [&]() {
    roamSeed = roamSeed * 1664525u + 1013904223u;
    return (float)((roamSeed >> 8) & 0xffff) / 65535.0f;
  };
  auto newTarget = [&](float k) {
    rtx = (rnd() * 2 - 1) * 0.8f * k;
    rtz = FRONT_Z + 0.05f + rnd() * (0.45f - FRONT_Z) * k;
  };
  bool onLog = rmode == RM_PERCH;
  auto steer = [&](float speed, float turn) {
    float dx = rtx - rmX, dz = onLog ? 0 : rtz - rmZ;
    float dist = sqrtf(dx * dx + dz * dz);
    float want = atan2f(dz, dx);  // the heading on the floor: 0 = right, +pi/2 = towards you
    float head = -ryaw;
    float d = want - head;
    while (d > 3.14159f) d -= 6.28318f;
    while (d < -3.14159f) d += 6.28318f;
    float tmax = turn * dt;
    head += d > tmax ? tmax : d < -tmax ? -tmax : d;
    ryaw = -head;
    float go = (d < 0.6f && d > -0.6f) ? speed * dt : speed * dt * 0.2f;
    rmX += cosf(head) * go;
    if (onLog) {  // along the top of the log only
      if (rmX < -PERCH_X) rmX = -PERCH_X;
      if (rmX > PERCH_X) rmX = PERCH_X;
      return dist;
    }
    rmZ += sinf(head) * go;
    if (rmX < -0.85f) rmX = -0.85f;
    if (rmX > 0.85f) rmX = 0.85f;
    if (rmZ < FRONT_Z) rmZ = FRONT_Z;
    if (rmZ > 0.5f) rmZ = 0.5f;
    return dist;
  };
  uint32_t in = ms - rmodeAt;
  switch (rmode) {
    case RM_IDLE:
      rlift = 0;
      if (in > 2500 + (uint32_t)(rnd() * 400)) {
        rmodeAt = ms;
        if (++roamWalks >= 5) {  // every few strolls, a flight
          roamWalks = 0;
          rmode = RM_TAKEOFF;
        } else if (roamWalks == 2 || rnd() < 0.25f) {  // off to the log to climb it
          rToLog = true;
          rtx = (rnd() * 2 - 1) * 0.6f;
          rtz = FRONT_Z;
          rmode = RM_WALK;
        } else {
          newTarget(1);
          rmode = RM_WALK;
        }
      }
      break;
    case RM_WALK: {
      float left = steer(0.16f, 1.8f);
      if (rToLog && (left < 0.05f || in > 12000)) {
        rToLog = false;
        rmode = RM_CLIMB, rmodeAt = ms;
      } else if (!rToLog && (left < 0.04f || in > 12000)) {
        rmode = RM_IDLE, rmodeAt = ms;
      }
      break;
    }
    case RM_CLIMB: {  // turn to face the log and climb up onto the top
      float u = in / 1100.0f;
      if (u > 1) u = 1;
      float want = 1.5708f;  // facing away (yaw = +pi/2: nose to the back)
      ryaw += (want - ryaw) * (dt * 5 > 1 ? 1 : dt * 5);
      rperch = u;
      rmZ = FRONT_Z + (LOG_Z - FRONT_Z) * u;
      if (u >= 1) {
        rmode = RM_PERCH, rmodeAt = ms;
        roamPerchWalks = 0;
        rtx = rmX;
      }
      break;
    }
    case RM_PERCH: {  // on top of the log: rest, stroll along it, rest
      rperch = 1;
      rmZ = LOG_Z;
      float left = steer(0.12f, 2.0f);
      if (left < 0.03f && in > 1800 + (uint32_t)(rnd() * 300)) {
        rmodeAt = ms;
        if (++roamPerchWalks > 3) {
          rmode = RM_DOWN;
        } else {
          rtx = (rnd() * 2 - 1) * PERCH_X;
        }
      }
      break;
    }
    case RM_DOWN: {  // turn towards you and climb down to the floor
      float u = in / 1000.0f;
      if (u > 1) u = 1;
      float want = -1.5708f;
      ryaw += (want - ryaw) * (dt * 5 > 1 ? 1 : dt * 5);
      rperch = 1 - u;
      rmZ = LOG_Z + (FRONT_Z + 0.06f - LOG_Z) * u;
      if (u >= 1) rmode = RM_IDLE, rmodeAt = ms, rperch = 0;
      break;
    }
    case RM_TAKEOFF:
      rlift = 34.0f * (in > 1200 ? 1 : in / 1200.0f);
      if (in > 1200) rmode = RM_FLY, rmodeAt = ms, newTarget(1);
      break;
    case RM_FLY:
      rlift = 34 + 6 * sinf(ms / 400.0f);
      if (steer(0.5f, 3.0f) < 0.1f) newTarget(1);
      if (in > 7000) rmode = RM_LAND, rmodeAt = ms, rtx = rmX * 0.5f, rtz = rmZ * 0.5f;
      break;
    default:  // RM_LAND
      steer(0.25f, 3.0f);
      rlift = 34.0f * (in > 1500 ? 0 : 1 - in / 1500.0f);
      if (in > 1500) rmode = RM_IDLE, rmodeAt = ms, rlift = 0;
      break;
  }
}

// The log: a light, sanded wood (pale enough that dark beetles stand out and
// light ones still show against the brown floor), bark seams, a cut end with
// growth rings on the right and a broken stub on the left.
static void drawTankLog(Gfx &g, uint16_t floorShade) {
  const uint16_t wood = rgb565(0xd8, 0xb4, 0x7e), top = rgb565(0xec, 0xd2, 0xa2),
                 low = rgb565(0xb4, 0x8c, 0x58), seam = rgb565(0xa8, 0x7e, 0x4a),
                 ring = rgb565(0xf4, 0xe2, 0xbc), ringLn = rgb565(0xc8, 0xa0, 0x68);
  int yb = floorY(LOG_Z) + 4, yt = yb - LOG_H;
  int x0 = floorX(-LOG_X, LOG_Z), x1 = floorX(LOG_X, LOG_Z);
  g.fillEllipse((x0 + x1) / 2, yb + 1, (x1 - x0) / 2 + 6, 5, floorShade);  // shadow on the floor
  g.fillRect(x0, yt, x1 - x0, LOG_H, wood);
  g.fillRect(x0, yt, x1 - x0, 8, top);        // the top catches the light
  g.fillRect(x0, yb - 6, x1 - x0, 6, low);    // the underside in shade
  for (int i = 0; i < 9; i++) {               // bark seams along the log
    int sx = x0 + 6 + (i * 37) % (x1 - x0 - 24), sy = yt + 10 + (i * 5) % 9;
    g.hline(sx, sy, 10 + (i * 7) % 14, seam);
  }
  g.fillEllipse(x0 + 40, yt + 14, 4, 3, seam);  // a knot
  g.fillEllipse(x0 + 40, yt + 14, 2, 1, low);
  // left: a rough broken end
  g.fillEllipse(x0, yt + LOG_H / 2, 6, LOG_H / 2, low);
  g.fillEllipse(x0 + 1, yt + LOG_H / 2 - 1, 4, LOG_H / 2 - 3, wood);
  // right: the sawn end with its rings
  g.fillEllipse(x1, yt + LOG_H / 2, 8, LOG_H / 2, ringLn);
  g.fillEllipse(x1, yt + LOG_H / 2, 7, LOG_H / 2 - 1, ring);
  g.fillEllipse(x1, yt + LOG_H / 2, 4, LOG_H / 2 - 5, ringLn);
  g.fillEllipse(x1, yt + LOG_H / 2, 3, LOG_H / 2 - 6, ring);
  g.fillCircle(x1, yt + LOG_H / 2, 1, ringLn);
}

void App::drawRoam(Gfx &g, const Beetle &b, bool box, uint16_t soilCol, uint16_t soilTop) {
  if (box && roamAt) roamAt = ms;  // time stands still in the ZIP box
  // a light log across the back, a few leaves, a jelly cup at the front
  drawTankLog(g, shade(soilCol, 0.72f));
  static const float LEAF[4][2] = {{0.55f, 0.0f}, {-0.4f, 0.1f}, {0.2f, 0.45f}, {0.8f, 0.3f}};
  for (auto &l : LEAF) {
    int x = floorX(l[0], l[1]), y = floorY(l[1]);
    float k = floorZoom(l[1]);
    g.fillEllipse(x, y, (int)(6 * k), (int)(2.5f * k), rgb565(0xc8, 0x8a, 0x3a));
    g.hline(x - (int)(5 * k), y, (int)(10 * k), rgb565(0x8e, 0x5a, 0x26));
  }
  const float CUP_X = -0.72f, CUP_Z = 0.38f;
  auto cup = [&]() {
    int x = floorX(CUP_X, CUP_Z), y = floorY(CUP_Z);
    g.fillEllipse(x, y, 12, 5, shade(soilCol, 0.7f));
    g.fillRect(x - 11, y - 12, 22, 12, rgb565(0xf4, 0xf0, 0xe6));
    g.fillEllipse(x, y - 12, 11, 5, b.hunger > 60 ? rgb565(0x90, 0x70, 0x60) : rgb565(0xe8, 0x50, 0x40));
  };
  if (rmZ > CUP_Z) cup();
  // on the log the feet stand on its top, otherwise on the floor
  int x = floorX(rmX, rmZ), y = floorY(rmZ) - (int)(rperch * (LOG_H - 6));
  float zoom = floorZoom(rmZ);
  float len = b.sizeMm * 62.0f / 172.0f * zoom;
  int lift = (int)rlift;
  if (lift > 0) {  // the shadow stays on the ground
    float k = 1 - lift / 90.0f;
    g.fillEllipse(x, y, (int)(len * 0.4f * k), (int)(len * 0.13f * k) + 1, shade(soilCol, 0.72f));
  }
  uint16_t under = rperch > 0.5f ? rgb565(0xec, 0xd2, 0xa2) : soilCol;  // the log top or the floor
  aura(g, x, y, (int)(len * 0.38f), elementOf(w, w.active), under, under, (int)(len * 0.1f), box ? 0 : ms);
  bool flying = rmode == RM_TAKEOFF || rmode == RM_FLY || rmode == RM_LAND;
  float flap = flying && !box ? 0.5f + 0.5f * sinf(ms / 22.0f) : -1;
  bool moving = rmode == RM_WALK || rmode == RM_CLIMB || rmode == RM_DOWN || (rmode == RM_PERCH && fabsf(rtx - rmX) > 0.03f);
  int walkFrame = !box && moving ? (int)((ms / 200) & 1) : 0;
  drawBeetle3D(g, b.species, b.sizeMm, x, y, zoom, ryaw, ROAM_PITCH, walkFrame, flap, lift);
  if (rmZ <= CUP_Z) cup();
}

void App::drawHome(Gfx &g) {
  Beetle &b = cur();
  int frameN = (ms / 500) & 1;
  g_tod = timeOfDay(clockSet(p.now()) ? wall() : 0);
  frame(g, tod(C_LEAF));
  // Side view into the tank: soil cross-section below, air above.
  bool inSoil = b.stage == LARVA || b.stage == PUPA || b.stage == EGG;
  bool roam = b.stage == ADULT;  // a grown beetle roams a 3D tank floor
  int soilY = inSoil ? 104 : roam ? FLOOR_Y0 : 172;
  if (w.homeBg && sceneOpen(w, w.homeBg)) drawHomeScene(g, w.homeBg % 6, soilY, zipped(w, w.active) ? 0 : ms);
  else nightSky(g, soilY, ms);
  // Soil colour shows the moisture in three steps: wet = dark, dry = light.
  static const uint16_t SOIL_COL[3] = {rgb565(0xa8, 0x84, 0x56), rgb565(0x7a, 0x52, 0x2c), rgb565(0x4a, 0x2e, 0x16)};
  static const uint16_t SOIL_TOP[3] = {rgb565(0xc4, 0xa0, 0x70), rgb565(0x96, 0x6a, 0x3c), rgb565(0x66, 0x44, 0x24)};
  int wet = 1;
  if (inSoil) wet = b.moist >= 66 ? 2 : b.moist >= 33 ? 1 : 0;
  bool box = zipped(w, w.active);
  uint32_t t0 = box ? 0 : ms;  // in the ZIP box nothing moves
  // A kinshi (fungus) bottle for stag larvae: a cream block of white mould
  // instead of soil. Moisture shades it the same three steps.
  bool kinshi = inSoil && b.food == KINSHI;
  static const uint16_t KIN_COL[3] = {rgb565(0xf4, 0xee, 0xdc), rgb565(0xe4, 0xda, 0xbe), rgb565(0xcc, 0xbc, 0x96)};
  uint16_t soilCol = kinshi ? KIN_COL[wet] : SOIL_COL[wet];
  uint16_t soilTop = kinshi ? C_WHITE : SOIL_TOP[wet];
  for (int y = soilY; y < 240; y++) {
    int dx = (int)sqrtf((float)(119 * 119 - (y - CENTER) * (y - CENTER)));
    uint16_t c = y < soilY + 3 ? soilTop : soilCol;
    if (roam && y >= soilY + 3) c = mix565(soilTop, soilCol, y - soilY > 50 ? 1.0f : (y - soilY) / 50.0f);  // far = hazy
    g.hline(CENTER - dx, y, dx * 2, c);
  }
  auto inCircle = [](int x, int y, int r) { return (x - CENTER) * (x - CENTER) + (y - CENTER) * (y - CENTER) < r * r; };
  if (kinshi) {
    // fluffy white mould on top, eaten brown patches growing as the food runs out
    for (int x = 4; x < 236; x += 7) {
      int bump = 2 + (x * 7) % 3;
      if (inCircle(x, soilY - 1, 118)) g.fillCircle(x, soilY + 1, bump, C_WHITE);
    }
    const uint16_t eaten = rgb565(0xa8, 0x76, 0x3c), frass = rgb565(0x6e, 0x46, 0x22);
    int patches = (int)((100 - b.foodLeft) * 22 / 100 + 0.5f);
    for (int i = 0; i < patches; i++) {
      int x = 30 + (i * 71) % 180, y = soilY + 14 + (i * 43) % (224 - soilY);
      if (!inCircle(x, y, 104)) continue;
      int rx = 7 + (i * 5) % 7, ry = 4 + (i * 3) % 4;
      g.fillEllipse(x, y, rx, ry, eaten);
      g.fillRect(x - 2, y, 2, 2, frass);
      g.fillRect(x + 3, y - 1, 2, 2, frass);
    }
    for (int i = 0; i < 30; i++) {  // white mould threads
      int x = 20 + (i * 53) % 200, y = soilY + 8 + (i * 37) % (230 - soilY);
      if (inCircle(x, y, 112)) g.fillRect(x, y, 5, 1, rgb565(0xff, 0xff, 0xf6));
    }
  } else {
    for (int i = 0; i < 40; i++) {  // fixed soil specks
      int x = 20 + (i * 53) % 200, y = soilY + 6 + (i * 37) % (236 - soilY);
      if (inCircle(x, y, 112)) g.fillRect(x, y, 2, 2, soilTop);
    }
    if (inSoil) {
      // leaf-mould crumbs: as many as there is food left, so an empty tank shows
      const uint16_t crumb[3] = {rgb565(0xf0, 0xc0, 0x50), rgb565(0x9c, 0xa8, 0x3c), rgb565(0xd8, 0x84, 0x3a)};
      int n = (int)(b.foodLeft * 44 / 100 + 0.5f);
      for (int i = 0; i < n; i++) {
        uint32_t hsh = (uint32_t)(i + 1) * 2654435761u;  // scattered, but the same every frame
        int x = 24 + (int)((hsh >> 8) % 192), y = soilY + 8 + (int)((hsh >> 20) % (226 - soilY));
        if (!inCircle(x, y, 108)) continue;
        uint16_t c = crumb[i % 3];
        if (i & 1) {  // a flat flake of leaf
          g.fillRect(x, y, 6, 3, c);
          g.fillRect(x + 1, y + 1, 4, 1, shade(c, 0.75f));
        } else {
          g.fillRect(x, y, 3, 4, c);
        }
      }
    }
  }
  if (b.stage == EMPTY) {
    g.text(CENTER, 96, "EMPTY TANK", C_INK, 2, MIDDLE);
    // a larva picture and the B button: press B to start
    Beetle tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.stage = LARVA;
    tmp.growth = 60;
    drawBeetle(g, tmp, CENTER - 24, 150, 1, frameN);
    g.fillCircle(CENTER + 26, 136, 13, frameN ? C_GOLD : shade(C_GOLD, 0.8f));
    g.text(CENTER + 26, 131, "B", C_INK, 2, MIDDLE);
  } else if (b.stage == DEAD) {
    drawGrave(g, b, frameN);
  } else if (inSoil) {
    uint16_t cell = kinshi ? rgb565(0x8e, 0x62, 0x34) : shade(soilCol, 0.6f);
    uint16_t tunnel = kinshi ? rgb565(0xb4, 0x84, 0x4c) : shade(soilCol, 0.78f);
    if (b.stage == EGG) {
      uint32_t now = p.now();
      float k = now > b.stageAt ? (float)(now - b.stageAt) / EGG_HATCH_S : 0;
      k += (float)(ms % 1000) / 1000.0f / EGG_HATCH_S;
      if (k > 1) k = 1;
      g.fillEllipse(CENTER, 166, 30, 22, cell);
      aura(g, CENTER, 180, 18, elementOf(w, w.active), cell, cell, 2, ms);
      drawEgg(g, CENTER, 164, 16, elementOf(w, w.active), k, ms);
    } else if (b.stage == LARVA) {
      // the larva rests in its chamber, then now and then digs to a new spot
      static const int SPOT[4][2] = {{CENTER - 38, 162}, {CENTER + 8, 150}, {CENTER + 40, 168}, {CENTER - 2, 176}};
      const uint32_t CYCLE = 24000, REST = 16000;
      int i = (int)((t0 / CYCLE) % 4), j = (i + 1) % 4;
      uint32_t ph = t0 % CYCLE;
      float u = ph < REST ? 0 : (float)(ph - REST) / (CYCLE - REST);
      int x = SPOT[i][0] + (int)((SPOT[j][0] - SPOT[i][0]) * u), y = SPOT[i][1] + (int)((SPOT[j][1] - SPOT[i][1]) * u);
      int from = SPOT[i][0], fy = SPOT[i][1];
      g.fillEllipse(from, fy, 40, 26, tunnel);  // the old chamber stays as a tunnel
      for (int k = 0; k <= 8; k++) {
        float v = u * k / 8;
        g.fillEllipse(from + (int)((SPOT[j][0] - from) * v), fy + (int)((SPOT[j][1] - fy) * v), 22, 16, tunnel);
      }
      bool moving = u > 0 && u < 1;
      int lr = larvaRadius(b.species, b.growth, 2);  // the chamber fits the grub
      int crx = lr + 8 < 16 ? 16 : lr + 8, cry = crx * 2 / 3 + 2;
      if (moving) crx = crx * 3 / 4, cry = cry * 3 / 4;
      g.fillEllipse(x, y, crx, cry, cell);
      int wig = box ? 0 : moving ? (int)((t0 / 150) & 1) : frameN;
      aura(g, x, y + lr * 3 / 5, lr + 4, elementOf(w, w.active), cell, cell, 2, t0);
      drawBeetle(g, b, x, y, 2, wig);
    } else {
      g.fillEllipse(CENTER, 160, 46, 30, cell);
      aura(g, CENTER, 176, 32, elementOf(w, w.active), cell, cell, 2, t0);
      drawSidePose(g, b.species, b.sizeMm ? b.sizeMm : 0, CENTER + 36, 176, 1.5f, 0, false, 0, 0, SPR_PUPA);
    }
  } else {
    drawRoam(g, b, box, soilCol, soilTop);
  }
  if (w.ext2[w.active].dis && !box && b.stage != DEAD && b.stage != EMPTY && menu < 0) drawDisaster(g, w.ext2[w.active].dis);
  if (box) {
    // the ZIP box: a clear lid with a zipper around the beetle, time stopped
    int bx0 = 34, bx1 = 206, by0 = inSoil ? 112 : 104, by1 = inSoil ? 220 : 196;
    const uint16_t glass = rgb565(0x9c, 0xd8, 0xf0), glassHi = rgb565(0xe0, 0xf6, 0xff);
    g.line(bx0, by0, bx0, by1, 3, glass);
    g.line(bx1, by0, bx1, by1, 3, glass);
    g.line(bx0, by1, bx1, by1, 3, glass);
    g.fillRect(bx0 - 2, by0 - 8, bx1 - bx0 + 5, 10, glass);
    for (int x = bx0 + 2; x < bx1; x += 6) g.fillRect(x, by0 - 5, 3, 4, x % 12 < 6 ? C_GOLD : shade(C_GOLD, 0.7f));
    g.line(bx0 + 14, by0 + 10, bx0 + 34, by0 + 30, 2, glassHi);  // shine on the plastic
    g.line(bx1 - 40, by1 - 30, bx1 - 22, by1 - 12, 2, glassHi);
    g.roundRect(CENTER - 36, by0 - 26, 72, 20, 8, C_PANEL);
    drawIcon(g, IC_ZIP, CENTER - 22, by0 - 16, 1);
    g.text(CENTER + 8, by0 - 22, "ZIP", C_TEXT, 2, MIDDLE);
  }
  // growth gauge: how far the larva is to pupating / the pupa to hatching
  if (inSoil && menu < 0) {
    float v = b.stage == LARVA ? b.growth / 100 : 0;
    if (b.stage == EGG) {
      uint32_t now = p.now();
      v = now > b.stageAt ? (float)(now - b.stageAt) / EGG_HATCH_S : 0;
      if (v > 1) v = 1;
    }
    if (b.stage == PUPA) {
      uint32_t now = box ? w.ext[w.active].zipAt : p.now();
      uint32_t done = now > b.stageAt ? now - b.stageAt : 0;
      v = done >= PUPA_TIME ? 1.0f : (float)done / PUPA_TIME;
    }
    char pb[8];
    snprintf(pb, sizeof(pb), "%d%%", (int)(v * 100));
    int gy = box ? 82 : 80;
    g.text(CENTER - 44, gy, b.stage == LARVA ? "GROW" : "HATCH", C_INK, 1, RIGHT);
    g.roundRect(CENTER - 39, gy - 2, 82, 11, 4, C_INK);
    g.bar(CENTER - 38, gy - 1, 80, 9, v, box ? rgb565(0x9c, 0xd8, 0xf0) : C_GOLD, rgb565(0xe8, 0xf2, 0xd8));
    g.text(CENTER + 48, gy, pb, C_INK, 1);
  }
  // top: clock + battery
  uint32_t t = clockSet(p.now()) ? wall() : 0;
  char buf[24];
  if (clockSet(t)) {
    int y, mo, d, h, mi;
    dateOf(t, y, mo, d, h, mi);
    snprintf(buf, sizeof(buf), "%02d:%02d", h, mi);
  } else snprintf(buf, sizeof(buf), "--:--");
  g.text(CENTER, 14, buf, C_INK, 2, MIDDLE);
  int bat = p.batteryPercent();
  if (bat >= 0) {
    g.fillRect(CENTER - 11, 34, 20, 8, C_INK);
    g.fillRect(CENTER + 9, 36, 2, 4, C_INK);
    g.fillRect(CENTER - 10, 35, (18 * bat) / 100, 6, bat < 20 ? C_RED : p.charging() ? C_GOLD : C_GREEN);
  }
  // left / right side: slot and name
  snprintf(buf, sizeof(buf), "%d/%d", w.active + 1, SLOTS);
  g.text(20, 90, buf, C_INK, 1);
  if (b.stage != EMPTY) {
    if (b.stage == LARVA)
      snprintf(buf, sizeof(buf), "%s LARVA L%d", NAMES[b.nameIdx], larvaInstar(b.growth));
    else if (b.stage == ADULT) snprintf(buf, sizeof(buf), "%s LV.%d", NAMES[b.nameIdx], levelOf(w, w.active));
    else snprintf(buf, sizeof(buf), "%s %s", NAMES[b.nameIdx], STAGE_NAME[b.stage]);
    g.text(CENTER, 50, buf, C_INK, 1, MIDDLE);
    // species and element under the name
    const char *sn = SPECIES[b.species % SPECIES_COUNT].name;
    int tw = Gfx::textWidth(sn, 1), x0 = CENTER - (tw + 18) / 2;
    drawIcon(g, elementIcon(elementOf(w, w.active)), x0 + 7, 65, 1);
    g.text(x0 + 18, 62, sn, C_INK, 1, LEFT);
    if (b.redEye) {  // rare red eyes: a pair of red eyes after the species name
      int ex = x0 + 18 + tw + 6;
      for (int k = 0; k < 2; k++) {
        g.fillCircle(ex + k * 7, 65, 3, C_INK);
        g.fillCircle(ex + k * 7, 65, 2, rgb565(0xff, 0x1e, 0x1e));
      }
    }
  }
  // alerts
  uint8_t a = alertsFor(b);
  // alerts as picture badges: what to do next, no reading needed
  uint8_t al[6];
  int an = 0;
  if (a & AL_FOOD) al[an++] = IC_FEED;
  if (a & AL_WATER) al[an++] = IC_WATER;
  if (a & AL_DIRTY) al[an++] = IC_CLEAN;
  if (a & AL_SICK) al[an++] = IC_STATUS;
  if (a & AL_HUNGRY) al[an++] = IC_FEED;
  if (needsHeal(b)) al[an++] = IC_HURT;
  // hurt: a bandage and a red wound bar under the name, whatever is on screen
  if ((b.stage == LARVA || b.stage == PUPA || b.stage == ADULT) && b.injury >= 10 && menu < 0) {
    bool bad = b.injury >= 25;
    if (!bad || frameN) drawIcon(g, IC_HURT, 52, 76, 1);
    g.roundRect(40, 86, 26, 6, 2, C_INK);
    g.bar(41, 87, 24, 4, b.injury / 100.0f, C_RED, rgb565(0xe8, 0xf2, 0xd8));
  }
  if (b.stage != DEAD) {
    int ax = CENTER - (an * 34) / 2;
    for (int i = 0; i < an && menu < 0; i++) {
      uint16_t c = frameN ? C_RED : shade(C_RED, 0.7f);
      g.roundRect(ax + i * 34, 186, 30, 26, 7, c);
      g.roundRect(ax + i * 34 + 3, 189, 24, 20, 5, C_WHITE);
      drawIcon(g, (Icon)al[i], ax + i * 34 + 15, 199, 1);
    }
  }
  // menu
  if (menu >= 0) {
    const MenuGroup &G = GROUPS[menu];
    // up in the middle of the sky, clear of the larva and the beetle
    if (sub < 0) {
      bool ok = false;
      for (int j = 0; j < G.n; j++) ok |= menuOk(G.items[j]);
      g.roundRect(40, 62, 160, 46, 12, C_PANEL);
      if (ok) drawIcon(g, G.icon, 66, 85, 2);
      else drawIconFaded(g, G.icon, 66, 85, 2, 0.55f, C_PANEL);
      g.text(140, 78, G.name, ok ? C_TEXT : C_DIM, 2, MIDDLE);
      if (G.n > 1) {  // dots: how many sub menus wait inside
        for (int j = 0; j < G.n; j++) g.fillCircle(140 - (G.n - 1) * 4 + j * 8, 100, 2, C_DIM);
      }
      // every main menu as a faint icon round the bottom rim, like a pocket pet:
      // the one you are on lights up, its neighbours are half lit
      for (int i = 0; i < GROUP_N; i++) {
        float ang = (112 + i * (136.0f / (GROUP_N - 1))) * 3.14159f / 180;
        int x = CENTER - (int)(sinf(ang) * 104), y = CENTER - (int)(cosf(ang) * 104);  // left to right
        int d = i > menu ? i - menu : menu - i;
        bool on = d == 0;
        g.fillCircle(x, y, on ? 12 : 10, on ? C_GOLD : C_PANEL);
        if (on) drawIcon(g, GROUPS[i].icon, x, y, 1);
        else drawIconFaded(g, GROUPS[i].icon, x, y, 1, d == 1 ? 0.45f : 0.72f, C_PANEL);
      }
    } else {
      MenuItem it = G.items[sub];
      bool ok = menuOk(it);
      g.roundRect(40, 62, 160, 46, 12, C_PANEL);
      if (ok) drawIcon(g, MENU_ICON[it], 66, 85, 2);
      else drawIconFaded(g, MENU_ICON[it], 66, 85, 2, 0.55f, C_PANEL);
      g.text(140, 74, MENU_NAME[it], ok ? C_TEXT : C_DIM, 2, MIDDLE);
      g.text(140, 96, G.name, C_GOLD, 1, MIDDLE);  // the main menu it sits in
      // the sub menus on the rim, centred at the bottom; greyed when not usable now
      float step = 24.0f, a0 = 180 - step * (G.n - 1) / 2;
      for (int j = 0; j < G.n; j++) {
        float ang = (a0 + j * step) * 3.14159f / 180;
        int x = CENTER - (int)(sinf(ang) * 104), y = CENTER - (int)(cosf(ang) * 104);
        bool on = j == sub, can = menuOk(G.items[j]);
        int d = j > sub ? j - sub : sub - j;
        g.fillCircle(x, y, on ? 12 : 10, on ? (can ? C_GOLD : C_DIM) : C_PANEL);
        float fade = on ? (can ? 0 : 0.45f) : (can ? (d == 1 ? 0.45f : 0.72f) : 0.85f);
        if (fade == 0) drawIcon(g, MENU_ICON[G.items[j]], x, y, 1);
        else drawIconFaded(g, MENU_ICON[G.items[j]], x, y, 1, fade, on ? C_DIM : C_PANEL);
      }
    }
  }
}

void App::drawStatus(Gfx &g) {
  Beetle &b = cur();
  frame(g, C_BG);
  const Species &s = SPECIES[b.species];
  char buf[32];
  g.text(CENTER, 26, NAMES[b.nameIdx], C_GOLD, 2, MIDDLE);
  g.text(CENTER, 43, s.name, C_DIM, 1, MIDDLE);
  {
    Element el = elementOf(w, w.active);
    g.roundRect(CENTER - 34, 53, 68, 13, 5, EL_COLOR[el]);
    g.text(CENTER + 4, 56, EL_NAME[el], C_BLACK, 1, MIDDLE);
    drawIcon(g, elementIcon(el), CENTER - 44, 59, 1);
  }
  auto row = [&](int y, const char *label, float v, uint16_t c, const char *val) {
    g.text(46, y, label, C_TEXT, 1);
    g.bar(96, y, 70, 7, v, c, C_PANEL);
    g.text(196, y, val, C_DIM, 1, RIGHT);
  };
  uint32_t now = p.now();
  if (b.stage == LARVA || (b.stage == PUPA && page == 1)) {
    snprintf(buf, sizeof(buf), "%d", (int)b.foodLeft);
    row(84, "FOOD", b.foodLeft / 100, C_GREEN, buf);
    snprintf(buf, sizeof(buf), "%d", (int)b.moist);
    row(100, "MOIST", b.moist / 100, (b.moist < 30 || b.moist > 85) ? C_RED : C_BLUE, buf);
    snprintf(buf, sizeof(buf), "%d", (int)b.dirt);
    row(116, "DIRT", b.dirt / 100, b.dirt > 60 ? C_RED : C_DIM, buf);
    snprintf(buf, sizeof(buf), "%d", (int)b.heat);
    row(132, "HEAT", b.heat / 100, b.heat > 50 ? C_RED : C_GOLD, buf);
    snprintf(buf, sizeof(buf), "%d%%", (int)b.growth);
    row(148, "GROW", b.growth / 100, C_GOLD, buf);
    snprintf(buf, sizeof(buf), "%d%%", (int)(careQuality(b) * 100));
    row(164, "CARE", careQuality(b), C_GREEN, buf);
    if (b.stage == LARVA) {
      float len, wt, rad, head;
      larvaSize(b.species, b.growth, len, wt, rad, head);
      snprintf(buf, sizeof(buf), "L%d %dMM %dG  %s", larvaInstar(b.growth), (int)(len + 0.5f), (int)(wt + 0.5f),
               FOODS[b.food].name);
    } else snprintf(buf, sizeof(buf), "FOOD: %s", FOODS[b.food].name);
    g.text(CENTER, 184, buf, C_DIM, 1, MIDDLE);
    snprintf(buf, sizeof(buf), "+HP%d +A%d +D%d +S%d", (int)b.gHp, (int)b.gAtk, (int)b.gDef, (int)b.gSpd);
    g.text(CENTER, 198, buf, C_GREEN, 1, MIDDLE);
  } else if (b.stage == PUPA) {
    uint32_t left = b.stageAt + PUPA_TIME > now ? b.stageAt + PUPA_TIME - now : 0;
    snprintf(buf, sizeof(buf), "HATCH IN %dH %02dM", (int)(left / 3600), (int)(left / 60 % 60));
    g.text(CENTER, 110, buf, C_TEXT, 2, MIDDLE);
    g.text(CENTER, 140, "DON'T DISTURB!", C_RED, 1, MIDDLE);
  } else if (b.stage == ADULT) {
    {  // level and the exp bar to the next one
      int lv = levelOf(w, w.active);
      char lb[10];
      snprintf(lb, sizeof(lb), "LV.%d", lv);
      if (lv >= LV_MAX) snprintf(buf, sizeof(buf), "MAX");
      else snprintf(buf, sizeof(buf), "%d/%d", w.exp[w.active], expNeed(lv));
      row(70, lb, lv >= LV_MAX ? 1 : (float)w.exp[w.active] / expNeed(lv), C_GOLD, buf);
    }
    uint8_t v[4] = {b.hp, b.atk, b.def, b.spd};
    uint8_t base[4] = {s.hp, s.atk, s.def, s.spd};
    for (int i = 0; i < 4; i++) {
      snprintf(buf, sizeof(buf), "%d", v[i]);
      row(82 + i * 15, STAT_NAME[i], v[i] / (base[i] * 1.7f), v[i] >= base[i] ? C_GOLD : C_DIM, buf);
    }
    snprintf(buf, sizeof(buf), "%d", (int)b.hunger);
    row(146, "HUNGER", b.hunger / 100, b.hunger > 70 ? C_RED : C_GREEN, buf);
    snprintf(buf, sizeof(buf), "%d", (int)b.injury);
    row(161, "INJURY", b.injury / 100, C_RED, buf);
    snprintf(buf, sizeof(buf), "%d", (int)b.stamina);
    row(176, "STAMINA", b.stamina / 3, C_BLUE, buf);
    uint32_t age = (now - b.stageAt) / DAY;
    snprintf(buf, sizeof(buf), "%dMM  DAY %d/%d  W%d L%d", b.sizeMm, (int)age + 1, s.lifeDays, b.wins, b.losses);
    g.text(CENTER, 196, buf, C_DIM, 1, MIDDLE);
  } else if (b.stage == DEAD) {
    g.text(CENTER, 110, CAUSE_NAME[b.cause], C_RED, 2, MIDDLE);
  }
}

void App::drawTrain(Gfx &g) {
  frame(g, C_BG);
  Beetle &b = cur();
  static const char *const T[2] = {"LOG PULL", "DASH"};
  drawIcon(g, trainStat ? IC_SPEED : IC_POWER, CENTER - 62, 34, 1);
  g.text(CENTER + 8, 30, T[trainStat & 1], C_GOLD, 2, MIDDLE);
  char buf[16];
  snprintf(buf, sizeof(buf), "%d/5", trainRound + 1 > 5 ? 5 : trainRound + 1);
  g.text(CENTER, 52, buf, C_DIM, 1, MIDDLE);
  g.fillCircle(CENTER, 92, 30, C_LEAF);
  drawBeetle(g, b, CENTER, 94, 1, (ms / 120) & 1);
  // timing bar
  int x0 = 40, wdt = 160, y = 150;
  g.roundRect(x0 - 4, y - 4, wdt + 8, 22, 6, C_PANEL);
  g.fillRect(x0 + (int)((trainZone - trainZoneW / 2) * wdt), y, (int)(trainZoneW * wdt), 14, C_GREEN);
  int mx = x0 + (int)(trainPos * wdt);
  g.fillRect(mx - 2, y - 6, 4, 26, C_TEXT);
  for (int i = 0; i < 5; i++)
    g.fillCircle(CENTER - 32 + i * 16, 188, 5, i < trainHits ? C_GOLD : (i < trainRound ? C_RED : C_PANEL));
  if (ms < trainFlashUntil) g.text(CENTER, 128, trainLastHit ? "GOOD!" : "MISS", trainLastHit ? C_GOLD : C_RED, 2, MIDDLE);
  else g.text(CENTER, 132, "PRESS B", C_DIM, 1, MIDDLE);
}

// How each species fights, from descriptions of real contests:
// Japanese rhino slides its forked horn under the rival and prises it up;
// Thai kwang locks horns and shoves the rival back along the log (as in
// northern Thai beetle matches); Hercules, Neptune and Caucasus clamp the rival
// between their horns, lift it high and slam it down; stag beetles rear up on
// their back legs, grip with the jaws and toss the rival over.
enum FightStyle : uint8_t { FS_PRY, FS_SHOVE, FS_CLAMP, FS_TOSS };
// Added species: the Eupatorus pair and the Dragon horn prise like the Japanese
// rhino, Actaeon and Goliath shove with their weight, Atlas and Grant clamp.
static const FightStyle STYLE[SPECIES_COUNT] = {FS_PRY,  FS_SHOVE, FS_CLAMP, FS_CLAMP, FS_CLAMP, FS_TOSS, FS_TOSS,
                                                FS_TOSS, FS_TOSS,  FS_PRY,   FS_SHOVE, FS_PRY,   FS_CLAMP, FS_TOSS,
                                                FS_TOSS, FS_SHOVE, FS_TOSS,  FS_PRY,   FS_CLAMP, FS_TOSS};
struct Pose {
  float dx = 0;    // towards the rival (attacker) or pushed back (defender)
  float tilt = 0;  // radians, nose up
  float lift = 0;  // pixels off the log
  float depth = 0; // sidestep: -1 away from us, +1 towards us
  bool wings = false;
};

static float ease(float t) { return t <= 0 ? 0 : (t >= 1 ? 1 : t * t * (3 - 2 * t)); }
static float seg(float t, float a, float b) { return ease((t - a) / (b - a)); }

// Flying ram: the attacker hops back, opens its wings and flies at the rival.
// Up to CUT_HIT. Returns true while it is in the air.
static void flyIn(float t, Pose &a) {
  float hop = seg(t, 0, 0.14f), fly = seg(t, 0.14f, CUT_HIT);
  a.dx = -30 * hop * (1 - fly);
  a.lift = 20 * hop * (1 - fly) + 10 * sinf(3.14159f * fly);
  a.tilt = 0.25f * hop * (1 - fly) - 0.12f * fly * (1 - fly) * 4;
  a.wings = t > 0.06f && t < CUT_HIT;
}

// A miss: the defender feels it coming (a "newtype" flash), sidesteps towards
// or away from us, and the attacker flies on past and comes back.
static void dodgePose(float t, int side, Pose &a, Pose &d) {
  if (t < CUT_HIT - 0.08f) flyIn(t, a);
  else {
    float past = seg(t, CUT_HIT - 0.08f, 0.62f), back = seg(t, 0.62f, 0.92f);
    a.dx = 72 * past * (1 - back);
    a.lift = (10 + 12 * sinf(3.14159f * past)) * (1 - back);
    a.wings = t < 0.8f;
    a.tilt = -0.05f * (1 - back);
  }
  float step = seg(t, CUT_SENSE + 0.05f, CUT_SENSE + 0.16f) * (1 - seg(t, 0.72f, 0.95f));
  d.depth = side ? step : -step;
  d.lift = 6 * sinf(3.14159f * seg(t, CUT_SENSE + 0.05f, CUT_SENSE + 0.2f));
}

// Poses of attacker and defender at time t (0..1) of one hit.
static void fightPose(FightStyle st, bool landed, float t, Pose &a, Pose &d, bool &impact) {
  impact = false;
  if (!landed) {  // guard or miss: a short lunge and back
    float k = t < 0.4f ? seg(t, 0, 0.4f) : 1 - seg(t, 0.4f, 0.8f);
    a.dx = 5 * k;
    return;
  }
  float back = 1 - seg(t, 0.75f, 1.0f);  // everything settles at the end
  switch (st) {
    case FS_PRY: {
      float in = seg(t, 0, 0.3f), up = seg(t, 0.3f, 0.6f);
      a.dx = 6 * in * back;
      a.tilt = (-0.12f * in + 0.34f * up) * back;
      d.tilt = 0.45f * up * back;
      d.lift = 8 * up * back;
      impact = t > 0.28f && t < 0.45f;
      break;
    }
    case FS_SHOVE: {
      float in = seg(t, 0, 0.2f), push = seg(t, 0.2f, 0.6f);
      a.dx = (4 * in + 14 * push) * back;
      d.dx = 14 * push * back;
      d.tilt = 0.08f * push * back;
      impact = t > 0.18f && t < 0.6f;
      break;
    }
    case FS_CLAMP: {
      float in = seg(t, 0, 0.25f), up = seg(t, 0.25f, 0.5f), slam = seg(t, 0.5f, 0.6f);
      a.dx = 8 * in * back;
      a.tilt = 0.3f * up * (1 - slam) * back - 0.08f * slam * back;
      d.lift = 22 * up * (1 - slam);
      d.tilt = 0.55f * up * (1 - slam);
      d.dx = 4 * slam * back;
      impact = (t > 0.22f && t < 0.32f) || (t > 0.58f && t < 0.7f);
      break;
    }
    case FS_TOSS: {
      float rear = seg(t, 0, 0.25f), grip = seg(t, 0.25f, 0.45f), toss = seg(t, 0.45f, 0.7f);
      a.dx = 5 * rear * back;
      a.tilt = 0.35f * rear * back;
      d.lift = (16 * grip + 6 * toss) * (1 - seg(t, 0.7f, 0.85f));
      d.tilt = (0.5f * grip + 0.9f * toss) * (1 - seg(t, 0.7f, 0.85f));
      d.dx = 22 * toss * back;
      impact = t > 0.25f && t < 0.4f;
      break;
    }
  }
}

// The arena: a big round slab of sawn oak seen from a little above, with
// growth rings, a pale sapwood rim, bark round the side and its thickness
// showing in front. `top` is where the fighters' feet stand.
static void drawLog(Gfx &g, int top, uint16_t ground = rgb565(0x5a, 0x7a, 0x3c), bool gold = false) {
  const int cx = CENTER, cy = top + 10, rx = 116, ry = 30, thick = 20;
  g.fillRect(0, cy - 8, SCREEN, SCREEN - cy + 8, ground);
  g.fillEllipse(cx + 6, cy + thick + 8, rx - 4, ry - 4, shade(ground, 0.7f));  // its shadow on the ground
  const uint16_t bark = gold ? rgb565(0x7a, 0x52, 0x12) : rgb565(0x4e, 0x34, 0x1e),
                 barkDk = gold ? rgb565(0x5a, 0x3a, 0x0a) : rgb565(0x34, 0x22, 0x12),
                 sap = gold ? rgb565(0xf6, 0xd8, 0x70) : rgb565(0xe8, 0xcc, 0x98),
                 ringA = gold ? rgb565(0xe8, 0xb8, 0x40) : rgb565(0xd2, 0xa4, 0x68),
                 ringB = gold ? rgb565(0xd4, 0x9c, 0x2c) : rgb565(0xbe, 0x8c, 0x52),
                 crack = gold ? rgb565(0x8a, 0x5a, 0x12) : rgb565(0x7a, 0x52, 0x2c);
  // the side: bark, with the front half showing its thickness
  g.fillEllipse(cx, cy + thick, rx, ry, barkDk);
  g.fillRect(cx - rx, cy, rx * 2 + 1, thick, bark);
  for (int i = 0; i < 26; i++) {  // grooves in the bark, closer together towards the edges
    float a = -1.45f + i * (2.9f / 25);
    int x = cx + (int)(sinf(a) * rx);
    int y0 = cy + (int)(cosf(a) * ry * 0.98f), y1 = cy + thick + (int)(cosf(a) * ry);
    g.line(x, y0, x, y1, 1, i & 1 ? barkDk : shade(bark, 1.25f));
  }
  // the sawn face: bark rim, pale sapwood, then the rings round an off-centre heart
  g.fillEllipse(cx, cy, rx, ry, bark);
  g.fillEllipse(cx, cy, rx - 4, ry - 2, sap);
  const int N = 11;
  for (int k = 0; k < N; k++) {
    float f = 1 - (k + 1) / (float)(N + 1);
    int ox = (int)(-10 * (1 - f)), oy = (int)(-3 * (1 - f));
    g.fillEllipse(cx + ox, cy + oy, (int)((rx - 12) * f), (int)((ry - 5) * f), k & 1 ? ringB : ringA);
  }
  g.fillEllipse(cx - 10, cy - 3, 4, 2, crack);  // the pith
  // a few drying cracks running out from the heart
  g.line(cx - 10, cy - 3, cx + 46, cy + 12, 1, crack);
  g.line(cx - 10, cy - 3, cx - 70, cy + 6, 1, crack);
  g.line(cx - 10, cy - 3, cx + 20, cy - 22, 1, crack);
  // light catching the near edge of the face
  g.line(cx - 70, cy + ry - 6, cx + 70, cy + ry - 6, 1, shade(sap, 1.1f));
}

// The five story chapters each have their own place to fight in.
// Returns the sky colour (used for wing tints).
static uint16_t drawChapterBg(Gfx &g, int ch, int LOG, uint32_t ms) {
  switch (ch) {
    case 0: {  // MOSSY WOOD: dark trunks, moss and toadstools
      uint16_t sky = tod(rgb565(0x5e, 0x9a, 0x52));
      frame(g, sky);
      static const int16_t TR[4][2] = {{22, 16}, {84, 12}, {150, 18}, {214, 14}};
      for (auto &t : TR) g.fillRect(t[0] - t[1] / 2, 0, t[1], LOG, rgb565(0x3a, 0x2a, 0x1a));
      for (int i = 0; i < 6; i++) g.fillCircle(10 + i * 44, 40 + (i & 1) * 14, 30, rgb565(0x3e, 0x7a, 0x34));
      static const int16_t BU[5][3] = {{30, 118, 22}, {72, 112, 18}, {124, 108, 22}, {172, 114, 20}, {214, 120, 22}};
      for (auto &b : BU) g.fillCircle(b[0], b[1], b[2], rgb565(0x4c, 0x8a, 0x3e));
      static const int16_t MU[3] = {44, 118, 196};
      for (int x : MU) {
        g.fillRect(x - 2, LOG - 10, 4, 10, rgb565(0xf0, 0xe8, 0xd0));
        g.fillEllipse(x, LOG - 11, 8, 5, rgb565(0xd8, 0x40, 0x30));
        g.fillCircle(x - 3, LOG - 12, 1, C_WHITE);
        g.fillCircle(x + 3, LOG - 13, 1, C_WHITE);
      }
      drawLog(g, LOG, rgb565(0x3e, 0x6a, 0x2c));
      return sky;
    }
    case 1: {  // RIVER BANK: sky, a flowing river behind the log, reeds
      uint16_t sky = tod(rgb565(0x9c, 0xd4, 0xf0));
      frame(g, sky);
      g.fillCircle(60, 40, 18, rgb565(0xf8, 0xf0, 0xc0));
      g.fillRect(0, 96, SCREEN, LOG - 96, rgb565(0x3a, 0x8a, 0xc8));
      for (int i = 0; i < 8; i++) {  // ripples drift along
        int x = (int)((i * 37 + ms / 40) % 260) - 10, y = 104 + (i * 11) % 36;
        g.fillRect(x, y, 14, 2, rgb565(0xb8, 0xe4, 0xf8));
      }
      for (int i = 0; i < 7; i++) {
        int x = 14 + i * 34 + (i & 1) * 8;
        g.line(x, LOG, x + 2, LOG - 34 - (i % 3) * 8, 2, rgb565(0x5a, 0x8a, 0x34));
        g.fillEllipse(x + 2, LOG - 36 - (i % 3) * 8, 3, 7, rgb565(0x7a, 0x50, 0x2a));
      }
      drawLog(g, LOG, rgb565(0xd8, 0xc0, 0x86));
      return sky;
    }
    case 2: {  // FIRE HILL: a red sky, a smoking volcano, embers
      uint16_t sky = tod(rgb565(0xe0, 0x7a, 0x44));
      frame(g, sky);
      for (int y = 0; y < 60; y += 6) g.fillRect(0, y, SCREEN, 6, mix565(rgb565(0x8a, 0x2a, 0x30), sky, y / 60.0f));
      for (int y = 52; y < LOG; y++) {  // the volcano
        int half = (y - 52) * 3 / 2 + 12;
        g.hline(CENTER - half, y, half * 2, rgb565(0x4a, 0x2a, 0x26));
      }
      g.fillRect(CENTER - 12, 52, 24, 6, rgb565(0xff, 0xc0, 0x30));
      for (int i = 0; i < 3; i++) g.fillCircle(CENTER - 6 + i * 8, 40 - i * 10 - (int)(ms / 300 % 6), 7 + i * 2,
                                               rgb565(0x8a, 0x80, 0x80));
      g.line(CENTER - 6, 58, CENTER - 30, 110, 3, rgb565(0xff, 0x8a, 0x20));  // lava runs
      g.line(CENTER + 6, 58, CENTER + 36, 120, 3, rgb565(0xff, 0x8a, 0x20));
      for (int i = 0; i < 10; i++) {
        int x = 20 + (i * 53) % 200, y = LOG - (int)((ms / 30 + i * 37) % 110);
        g.fillRect(x, y, 2, 2, rgb565(0xff, 0xd0, 0x40));
      }
      drawLog(g, LOG, rgb565(0x3a, 0x2a, 0x2a));
      return sky;
    }
    case 3: {  // SKY TREE: high up, clouds drift under and around the branch
      uint16_t sky = tod(rgb565(0x7c, 0xc4, 0xff));
      frame(g, sky);
      for (int i = 0; i < 5; i++) {
        int x = (int)((i * 61 + ms / 60) % 300) - 30, y = 50 + (i * 23) % 60;
        g.fillCircle(x, y, 12, C_WHITE);
        g.fillCircle(x + 14, y - 5, 15, C_WHITE);
        g.fillCircle(x + 30, y, 11, C_WHITE);
      }
      for (int i = 0; i < 4; i++) g.fillCircle(i * 80, 0, 34, rgb565(0x4a, 0x9a, 0x3a));  // leaves above
      drawLog(g, LOG, rgb565(0xe8, 0xf4, 0xff));
      for (int i = 0; i < 6; i++) g.fillCircle(i * 48 - 10, LOG + 40, 20, C_WHITE);  // a sea of cloud below
      return sky;
    }
    default: {  // KING'S LOG: night, stars and the moon, a golden log
      uint16_t sky = tod(rgb565(0x2a, 0x22, 0x4a));
      frame(g, sky);
      for (int i = 0; i < 24; i++) {
        int x = 20 + (i * 71) % 200, y = 20 + (i * 37) % 110;
        bool tw = ((ms / 400) + i) % 5 == 0;
        g.fillRect(x, y, tw ? 3 : 2, tw ? 3 : 2, tw ? C_GOLD : C_WHITE);
      }
      g.fillCircle(176, 50, 20, rgb565(0xff, 0xf2, 0xc0));
      g.fillCircle(186, 44, 18, sky);  // crescent
      for (int i = 0; i < 4; i++) g.fillRect(16 + i * 60, LOG - 30, 6, 30, rgb565(0x4a, 0x3a, 0x6a));  // torches
      for (int i = 0; i < 4; i++) g.fillCircle(19 + i * 60, LOG - 34 + (int)((ms / 120 + i) % 3), 5, rgb565(0xff, 0x9a, 0x30));
      drawLog(g, LOG, rgb565(0x3a, 0x2a, 0x52), true);
      return sky;
    }
  }
}

static void starBurst(Gfx &g, int x, int y, int r, uint16_t c) {
  g.line(x - r, y, x + r, y, 2, c);
  g.line(x, y - r, x, y + r, 2, c);
  g.line(x - r * 2 / 3, y - r * 2 / 3, x + r * 2 / 3, y + r * 2 / 3, 1, c);
  g.line(x - r * 2 / 3, y + r * 2 / 3, x + r * 2 / 3, y - r * 2 / 3, 1, c);
  g.fillCircle(x, y, r / 3, C_TEXT);
}

int App::shownHp(int side, int idx) const {
  const Fighter &f = bt.t[side][idx];
  float v = f.hp < 0 ? 0 : f.hp;
  if (scene == SC_BATTLE && !inChal && bt.evN && evShown <= bt.evN && idx == actBefore[side]) {
    // add back the damage of hits on this fighter that have not landed yet
    for (int k = (evShown ? evShown - 1 : 0); k < bt.evN; k++) {
      const HitEvent &e = bt.ev[k];
      if (e.side == side || e.dmg <= 0) continue;
      float done = 0;
      if (evShown && k == evShown - 1) done = seg((float)(ms - evAt) / EVENT_MS, CUT_HIT, 0.9f);
      v += e.dmg * (1 - done);
    }
  }
  if (v > f.maxHp) v = (float)f.maxHp;
  return (int)(v + 0.5f);
}

void App::drawBattle(Gfx &g) {
  const int LOG = 150;       // top of the log = where the feet stand
  // Both beetles share one zoom, so they keep their real relative size; the
  // bigger one is drawn about 100 px long.
  int bigMm = 0;
  for (int s = 0; s < 2; s++) {
    const Fighter &ft = bt.t[s][bt.act[s]];
    int mm = ft.sizeMm ? ft.sizeMm : (SPECIES[ft.species].mmMin + SPECIES[ft.species].mmMax) / 2;
    if (mm > bigMm) bigMm = mm;
  }
  float ZOOM = 100.0f / (bigMm * 62.0f / 172.0f);
  g_tod = timeOfDay(clockSet(p.now()) ? wall() : 0);
  if (ZOOM > 2.2f) ZOOM = 2.2f;
  if (story >= 0) {
    drawChapterBg(g, story / 10, LOG, ms);  // each story chapter has its own scenery
    if (story / 10 < 4) nightSky(g, 90, ms);
  } else {
    frame(g, tod(C_LEAF));
    nightSky(g, 90, ms);
    // leafy background
    static const int16_t bush[][3] = {{30, 110, 22}, {70, 100, 18}, {120, 96, 24}, {170, 102, 20}, {212, 112, 22}};
    for (auto &b : bush) g.fillCircle(b[0], b[1], b[2], C_LEAF2);
    drawLog(g, LOG);
  }

  int opp = 1 - mySide;
  bool playing = evShown > 0 && evShown <= bt.evN;  // show who was fighting this round
  const Fighter &me = bt.t[mySide][playing ? actBefore[mySide] : bt.act[mySide]];
  const Fighter &en = bt.t[opp][playing ? actBefore[opp] : bt.act[opp]];
  Pose pm, pe;
  bool impact = false;
  const HitEvent *ev = nullptr;
  float t = 0;
  if (evShown > 0 && evShown <= bt.evN) {
    ev = &bt.ev[evShown - 1];
    t = (float)(ms - evAt) / EVENT_MS;
    if (t > 1) t = 1;
    const Fighter &att = bt.t[ev->side][actBefore[ev->side]];
    bool landed = ev->dmg > 0;
    Pose &pa = ev->side == mySide ? pm : pe, &pd = ev->side == mySide ? pe : pm;
    if (landed) {
      // fly in and ram, then the species' own move follows through
      if (t < CUT_HIT) flyIn(t, pa);
      else fightPose(STYLE[att.species], true, (t - CUT_HIT) / (1 - CUT_HIT), pa, pd, impact);
      if (t >= CUT_HIT && t < CUT_HIT + 0.08f) impact = true;
    } else {
      uint32_t h = (fightSeed ^ (bt.round * 2654435761u) ^ (evShown * 40503u)) * 2246822519u;
      dodgePose(t, (h >> 13) & 1, pa, pd);
    }
  }
  int f = (ms / 400) & 1;
  if (inChal && (chal == CH_SHAKE || chal == CH_MASH) && fill > 0) {  // glow grows with the meter
    int r = 10 + fill / 3;
    g.fillCircle(CENTER - 40, LOG - 14, r, mix565(C_LEAF, C_GOLD, 0.35f + fill / 250.0f));
  }
  // my beetle on the left facing right, rival on the right facing left;
  // horn tips overlap a little so they look locked together
  int shake = impact ? (((ms / 40) & 1) ? 2 : -2) : 0;
  bool meAtt = ev && ev->side == mySide;
  // attacker moves towards the rival, defender is pushed away from it
  int meX = CENTER + 4 + (int)(meAtt ? pm.dx : -pm.dx) + (ev && !meAtt ? shake : 0);
  int enX = CENTER - 4 + (int)(meAtt ? pe.dx : -pe.dx) + (meAtt ? shake : 0);
  // the newtype flash: lightning lines from the defender who senses the attack
  bool dodge = ev && ev->dmg <= 0;
  if (dodge && t > CUT_SENSE && t < CUT_SENSE + 0.14f) {
    int dx0 = meAtt ? enX + 26 : meX - 26;
    int hy = LOG - 34;
    uint16_t c1 = ((ms / 50) & 1) ? C_WHITE : rgb565(0x9c, 0xe8, 0xff);
    for (int k = -1; k <= 1; k += 2) {
      g.line(dx0, hy, dx0 + 16 * k, hy - 18, 3, c1);
      g.line(dx0 + 16 * k, hy - 18, dx0 + 6 * k, hy - 26, 3, c1);
      g.line(dx0 + 6 * k, hy - 26, dx0 + 30 * k, hy - 50, 3, c1);
    }
    g.ring(dx0, hy, 10 + (int)((t - CUT_SENSE) * 120), 2, rgb565(0xe8, 0xfa, 0xff));
  }
  // draw back to front: whoever sidestepped away goes first, the near one last
  auto wingsAt = [&](const Fighter &ft, const Pose &po, int tipX, bool faceLeft, float z) {
    if (!po.wings || ft.boss) return;
    int mm = ft.sizeMm ? ft.sizeMm : (SPECIES[ft.species].mmMin + SPECIES[ft.species].mmMax) / 2;
    float len = mm * 62.0f / 172.0f * z;
    int dir = faceLeft ? -1 : 1;
    int wx = tipX - dir * (int)(len * 0.62f), wy = LOG - (int)po.lift - (int)(len * 0.42f);
    int flap = ((ms / 45) & 1) ? 1 : 0;
    uint16_t wc = mix565(C_LEAF, C_WHITE, 0.55f), wc2 = mix565(C_LEAF, rgb565(0xc8, 0xb0, 0x80), 0.6f);
    g.fillEllipse(wx - dir * (int)(len * 0.18f), wy - (flap ? 10 : 2), (int)(len * 0.34f), flap ? 6 : 10, wc);
    g.fillEllipse(wx + dir * (int)(len * 0.05f), wy - (flap ? 4 : 8), (int)(len * 0.28f), flap ? 8 : 5, wc2);
  };
  struct Draw { const Fighter *ft; Pose *po; int x; bool left; float depth; };
  Draw dr[2] = {{&en, &pe, enX, true, pe.depth - (meAtt ? 0.01f : 0)},
                {&me, &pm, meX, false, pm.depth - (meAtt ? 0 : 0.01f)}};
  if (dr[0].depth > dr[1].depth) { Draw tmp = dr[0]; dr[0] = dr[1]; dr[1] = tmp; }
  for (auto &d : dr) {
    if (!(d.ft->hp > 0 || (ev && evShown <= bt.evN && t < 1))) continue;
    float z = ZOOM * (1 + d.depth * 0.14f);
    int foot = LOG + (int)(d.depth * 14);
    wingsAt(*d.ft, *d.po, d.x, d.left, z);
    if (d.ft->boss)  // a dungeon boss: a venomous creature
      drawCreature(g, (uint8_t)(d.ft->boss - 1), d.ft->sizeMm, d.x, foot, z, f, d.left, (int)d.po->lift);
    else {
      setRedEye(d.ft->redEye);
      drawSidePose(g, d.ft->species, d.ft->sizeMm, d.x, foot, z, f, d.left, d.po->tilt, (int)d.po->lift);
      setRedEye(false);
    }
  }
  if (dodge && t > CUT_SENSE + 0.1f && t < 0.9f) {
    int x = meAtt ? enX + 20 : meX - 20;
    g.text(x, LOG - 74, "DODGE!", rgb565(0x2a, 0x70, 0xb8), 1, MIDDLE);
  }
  if (impact) starBurst(g, (meX + enX) / 2, LOG - 22, 9, C_GOLD);
  if (ev && ev->dmg > 0 && t > CUT_HIT) {
    char buf[12];
    snprintf(buf, sizeof(buf), "-%d%s", ev->dmg, ev->effective ? "!" : "");
    int x = ev->side == mySide ? CENTER + 50 : CENTER - 50;
    g.text(x, LOG - 70 - (int)((t - CUT_HIT) * 24), buf, ev->side == mySide ? C_GOLD : C_RED, 2, MIDDLE);
  }

  maskRound(g, 0, SCREEN);  // the scenery stays inside the round screen
  // top panel: names, HP, team dots
  // in a fight a beetle shows its species and element, not its pet name
  g.roundRect(40, 16, 160, 46, 10, C_PANEL);
  const char *meName = SPECIES[me.species % SPECIES_COUNT].name;
  const char *enName = en.boss ? CREATURE_NAME[(en.boss - 1) % CREATURES] : SPECIES[en.species % SPECIES_COUNT].name;
  g.text(48, 21, meName, C_GOLD, 1, LEFT);
  g.text(192 - Gfx::textWidth(enName, 1), 21, enName, C_RED, 1, LEFT);
  drawIcon(g, elementIcon(me.el), 84, 48, 1);
  drawIcon(g, elementIcon(en.el), 156, 48, 1);
  if (me.injury >= 25) drawIcon(g, IC_HURT, 104, 48, 1);  // came in hurt
  if (dungeon || (story >= 0 && storyBoss(story))) drawIcon(g, IC_BOSS, 136, 48, 1);
  auto hp = [&](int side, const Fighter &ft, int x) {
    int idx = (int)(&ft - &bt.t[side][0]);
    int v = shownHp(side, idx);
    g.bar(x, 32, 70, 6, (float)v / ft.maxHp, v * 3 < ft.maxHp ? C_RED : C_GREEN, C_BG);
  };
  hp(mySide, me, 48);
  hp(opp, en, 122);
  // burning, stunned, dizzy: a small tag under the panel on that side
  auto tags = [&](const Fighter &ft, int x, bool right) {
    const char *nm[3] = {"BURN", "STUN", "DIZZY"};
    const uint16_t col[3] = {EL_COLOR[FIRE], EL_COLOR[THUNDER], EL_COLOR[WATER]};
    bool on[3] = {ft.burn > 0, ft.stun > 0, ft.dizzy > 0};
    for (int k = 0; k < 3; k++) {
      if (!on[k] || ft.hp <= 0) continue;
      int tw = Gfx::textWidth(nm[k], 1) + 6;
      int bx = right ? x - tw : x;
      g.roundRect(bx, 64, tw, 11, 4, col[k]);
      g.text(bx + 3, 66, nm[k], C_BLACK, 1, LEFT);
      x += right ? -(tw + 2) : tw + 2;
    }
  };
  tags(me, 44, false);
  tags(en, 196, true);
  for (int i = 0; i < TEAM; i++) {
    const Fighter &a = bt.t[mySide][i], &b = bt.t[opp][i];
    g.fillCircle(52 + i * 8, 48, 2, a.hp > 0 ? EL_COLOR[a.el] : C_BG);
    g.fillCircle(188 - i * 8, 48, 2, b.hp > 0 ? EL_COLOR[b.el] : C_BG);
  }

  // bottom panel: this round's challenge, then the move name
  if (inChal && inSkill) {
    // the four equipped skills; the dots show how strong (and hard) each is
    g.roundRect(14, 156, 212, 66, 12, C_PANEL);
    const uint8_t *eq = me.slot >= 0 ? w.ext2[me.slot].equip : DEFAULT_EQUIP;
    for (int i = 0; i < 4; i++) {
      int x = CENTER - 75 + i * 50, cw = 46;
      uint8_t id = eq[i] % SK_COUNT;
      bool s = i == skillSel;
      if (s) g.roundRect(x - cw / 2 - 2, 159, cw + 4, 52, 8, C_GOLD);
      g.roundRect(x - cw / 2, 161, cw, 48, 7, s ? C_LEAF : C_BG);
      drawIcon(g, skillIcon(id, me.el), x, 176, 1);
      int t = SKILLS[id].tier;
      for (int k = 0; k < t; k++) g.fillCircle(x - (t - 1) * 3 + k * 6, 190, 2, s ? C_RED : C_DIM);
      g.text(x, 197, skillName(me.species, me.el, id, true), s ? C_INK : C_DIM, 1, MIDDLE);
    }
    g.text(CENTER, 213, skillName(me.species, me.el, eq[skillSel] % SK_COUNT, false), C_GOLD, 1, MIDDLE);
    return;
  }
  if (inChal && chal == CH_SLIDE) {
    // timing bar like training: stop the marker inside the gold zone
    g.roundRect(26, 158, 188, 64, 12, C_PANEL);
    const char *nm = skillName(me.species, me.el, skill, false);
    g.text(CENTER, 166, nm, C_GOLD, 1, MIDDLE);
    int bx = 40, bw = 160, by = 182;
    g.fillRect(bx, by, bw, 14, C_BG);
    // the zone shows how much power is stacked: none, then red, yellow, purple
    static const uint16_t STK_COL[4] = {C_GREEN, C_RED, C_GOLD, rgb565(0xa8, 0x55, 0xf0)};
    uint16_t zc = STK_COL[slideHits & 3];
    g.fillRect(bx + (int)((zoneC - zoneW / 2) * bw), by, (int)(zoneW * bw), 14, zc);
    g.fillRect(bx + (int)(zoneC * bw) - 1, by, 2, 14, rgb565(0xff, 0xf0, 0xa0));
    bool flash = ms - slideFlashAt < 220 && slideFlashAt;
    float pos = chalRes ? 0 : slidePos();
    if (!chalRes && !flash) g.fillRect(bx + (int)(pos * bw) - 2, by - 4, 4, 22, C_WHITE);
    // one dot per press: lit in its stack colour when it landed
    for (int i = 0; i < SLIDE_PRESSES; i++) {
      int x = CENTER - 16 + i * 16;
      int got = 0;
      for (int k = 0; k <= i; k++) got += (slideMask >> k) & 1;
      if (i >= slideN) g.fillCircle(x, 204, 3, C_BG);
      else if (slideMask & (1 << i)) g.fillCircle(x, 204, 4, STK_COL[got]);
      else g.fillCircle(x, 204, 3, C_DIM);
    }
    float left = chalRes ? 0 : 1 - (float)(ms - chalAt) / CHARGE_MS;
    g.bar(44, 212, 152, 4, left, left < 0.34f ? C_RED : C_GOLD, C_BG);
    if (chalRes) {
      static const char *const RES[4] = {"MISS!", "WEAK x0.5", "HIT x2!", "HIT x3!"};
      int h = chalRes == 1 ? stk[mySide] & 3 : 0;
      g.roundRect(CENTER - 62, 60, 124, 24, 8, chalRes == 1 ? STK_COL[h] : C_RED);
      g.text(CENTER, 64, RES[h], h == 2 ? C_BLACK : C_WHITE, 2, MIDDLE);
    }
    return;
  }
  if (inChal) {
    g.roundRect(26, 158, 188, 64, 12, C_PANEL);
    static const Icon CI[CH_COUNT] = {IC_SHAKE, IC_TAP, IC_PRACTICE, IC_ROCK};
    static const char *const CT[CH_COUNT] = {"SHAKE!", "TAP FAST!", "PRESS IN ORDER", "ROCK PAPER SCISSORS"};
    bool blink = (ms / 200) & 1;
    if (chal != CH_RPS) {
      int jig = chal == CH_SHAKE && chalRes == 0 ? (blink ? 2 : -2) : 0;
      drawIcon(g, CI[chal], 48 + jig, 186, 2);
      g.text(CENTER + 10, 170, CT[chal], blink && chalRes == 0 ? C_GOLD : C_TEXT, 1, MIDDLE);
      // time left: only a shrinking bar, no number
      float left = chalRes ? 0 : 1 - (float)(ms - chalAt) / CHARGE_MS;
      g.bar(44, 212, 152, 4, left, left < 0.34f ? C_RED : C_GOLD, C_BG);
    }
    if (chal == CH_SHAKE || chal == CH_MASH) {
      g.bar(72, 188, 120, 10, fill / 100.0f, C_GREEN, C_BG);
    } else if (chal == CH_ORDER) {
      for (int i = 0; i < seqN; i++) {
        int x = CENTER + 14 - (seqN - 1) * 15 + i * 30;
        bool done = i < seqPos, now = i == seqPos && chalRes == 0;
        g.fillCircle(x, 194, 11, done ? C_GREEN : now ? C_GOLD : rgb565(0xdc, 0xd2, 0xbc));
        static const char *const K[3] = {"A", "B", "C"};
        g.text(x, 190, K[seq[i]], C_INK, 1, MIDDLE);
      }
    } else {  // rock (A), paper (B), scissors (C)
      g.text(CENTER, 164, CT[CH_RPS], C_TEXT, 1, MIDDLE);
      static const Icon H[3] = {IC_ROCK, IC_PAPER, IC_SCISSORS};
      static const char *const K[3] = {"A", "B", "C"};
      for (int i = 0; i < 3; i++) {
        int x = CENTER - 56 + i * 56;
        bool picked = chalRes && hand[mySide] == i;
        if (picked) g.roundRect(x - 22, 175, 44, 42, 8, C_GOLD);
        drawIcon(g, H[i], x, 192, 2);
        g.text(x, 210, K[i], picked ? C_INK : C_DIM, 1, MIDDLE);
      }
    }
    if (chalRes && chal != CH_RPS) {  // HIT or MISS, up under the HP panel, clear of the beetles
      g.roundRect(CENTER - 40, 60, 80, 24, 8, chalRes == 1 ? C_GREEN : C_RED);
      g.text(CENTER, 64, chalRes == 1 ? "HIT!" : "MISS!", C_WHITE, 2, MIDDLE);
    }
    return;
  }
  g.roundRect(34, 186, 172, 32, 10, C_PANEL);
  if (chal == CH_RPS && havePick[0] && havePick[1]) {  // show both hands over the fight
    static const Icon H[3] = {IC_ROCK, IC_PAPER, IC_SCISSORS};
    g.roundRect(CENTER - 52, 62, 104, 40, 10, C_PANEL);
    drawIcon(g, H[hand[mySide]], CENTER - 26, 82, 2);
    g.text(CENTER, 78, "VS", C_DIM, 1, MIDDLE);
    drawIcon(g, H[hand[opp]], CENTER + 26, 82, 2);
  }
  if (!(havePick[0] && havePick[1])) {
    g.text(CENTER, 199, "WAITING...", C_DIM, 1, MIDDLE);
  } else if (ev) {
    const Fighter &att = bt.t[ev->side][bt.act[ev->side]];
    const char *name = ev->sym == S_SPECIAL ? (att.boss ? CREATURE_SKILL[(att.boss - 1) % CREATURES] : SPECIES[att.species].skill)
                       : ev->sym == S_ELEM1 ? EL_SKILL1[att.el]
                       : ev->sym == S_ELEM2 ? EL_SKILL2[att.el] : SYMBOL_NAME[ev->sym];
    int sc = Gfx::textWidth(name, 2) > 140 ? 1 : 2;
    g.text(CENTER, sc == 2 ? 196 : 199, name, ev->side == mySide ? C_GOLD : C_RED, sc, MIDDLE);
  }
}

void App::drawBook(Gfx &g) {
  frame(g, rgb565(0x2a, 0x22, 0x18));
  const BookEntry &e = w.book[sel];
  char buf[32];
  snprintf(buf, sizeof(buf), "BOOK %d/%d", sel + 1, w.bookCount);
  g.text(CENTER, 18, buf, C_DIM, 1, MIDDLE);
  g.fillCircle(CENTER, 68, 34, C_LEAF);
  if (e.reachedAdult) drawSpecies(g, e.species, e.sizeMm, CENTER, 70, 1, 0, false, false);
  else {
    Beetle tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.stage = DEAD;
    tmp.species = e.species;
    tmp.growth = 60;
    drawBeetle(g, tmp, CENTER, 70, 1, 0);
  }
  g.text(CENTER, 104, NAMES[e.nameIdx], C_GOLD, 2, MIDDLE);
  g.text(CENTER, 124, SPECIES[e.species].name, C_TEXT, 1, MIDDLE);
  fmtDate(buf, e.born);
  char b2[40];
  snprintf(b2, sizeof(b2), "BORN %s", buf);
  g.text(CENTER, 140, b2, C_DIM, 1, MIDDLE);
  fmtDate(buf, e.died);
  snprintf(b2, sizeof(b2), "DIED %s", buf);
  g.text(CENTER, 152, b2, C_DIM, 1, MIDDLE);
  g.text(CENTER, 166, CAUSE_NAME[e.cause], C_RED, 1, MIDDLE);
  if (e.reachedAdult) {
    snprintf(b2, sizeof(b2), "HP%d A%d D%d S%d", e.hp, e.atk, e.def, e.spd);
    g.text(CENTER, 182, b2, C_TEXT, 1, MIDDLE);
    snprintf(b2, sizeof(b2), "%dMM  W%d L%d", e.sizeMm, e.wins, e.losses);
    g.text(CENTER, 196, b2, C_GOLD, 1, MIDDLE);
  } else {
    g.text(CENTER, 182, "DIED AS A LARVA", C_DIM, 1, MIDDLE);
  }
}

void App::drawTank(Gfx &g) {
  frame(g, C_BG);
  g.text(CENTER, 22, "TANKS", C_GOLD, 2, MIDDLE);
  static const int px[4] = {-50, 50, -50, 50}, py[4] = {-28, -28, 52, 52};
  for (int i = 0; i < SLOTS; i++) {
    int x = CENTER + px[i], y = CENTER + py[i];
    if (sel == i) g.roundRect(x - 46, y - 40, 92, 80, 12, C_GOLD);
    g.roundRect(x - 43, y - 37, 86, 74, 10, C_LEAF);
    const Beetle &b = w.slot[i];
    if (b.stage == EMPTY) {
      g.text(x, y - 4, "+NEW", C_INK, 1, MIDDLE);
    } else if (b.stage == EGG) {
      drawEgg(g, x, y - 6, 14, elementOf(w, i), 0.5f, ms);
      g.text(x, y + 26, "EGG", C_INK, 1, MIDDLE);
    } else {
      drawBeetle(g, b, x, y - 6, 1, 0);
      g.text(x, y + 26, STAGE_NAME[b.stage], b.stage == DEAD ? rgb565(0xb0, 0x20, 0x20) : C_INK, 1, MIDDLE);
      if (needsHeal(b)) drawIcon(g, IC_HURT, x + 30, y - 26, 1);  // hurt: heal before a fight
    }
  }
}

// ---------------------------------------------------------------- mini game
void App::startGame() {
  dropN = 0;
  lane = 1;
  hearts = 3;
  score = 0;
  prizeN = 0;
  uint32_t now = p.now();
  prizesOn = !w.prizeAt || now >= w.prizeAt + PRIZE_WAIT || now < w.prizeAt;
  gameAt = gameLast = ms;
  nextDropAt = ms + 700;
  catchFlashAt = 0;
  go(SC_GAME);
}

void App::updateGame(uint8_t pressed) {
  // one button per lane: A left, B middle, C right
  if (pressed & BTN_A) lane = 0;
  if (pressed & BTN_B) lane = 1;
  if (pressed & BTN_C) lane = 2;
  uint32_t dt = ms - gameLast;
  if (dt > 100) dt = 100;
  gameLast = ms;
  uint32_t el = ms - gameAt;
  if (ms >= nextDropAt && dropN < DROPS) {
    Drop &d = drops[dropN++];
    uint32_t r = p.random32();
    int roll = r % 100;
    d.lane = (uint8_t)((r >> 8) % 3);
    d.y = 34;
    d.item = 0;
    if (el > 3000 && roll < 22) d.kind = 1;
    else if (prizesOn && roll >= 82) {
      d.kind = 2;
      static const uint8_t W[IT_COUNT] = {25, 25, 18, 12, 20};  // food, water, vitamin, skin, time
      int q = (r >> 16) % 100;
      d.item = 0;
      while (d.item < IT_COUNT - 1 && q >= W[d.item]) q -= W[d.item++];
    } else d.kind = 0;
    uint32_t gap = 820 - el / 50;
    nextDropAt = ms + (gap < 380 ? 380 : gap);
  }
  float speed = 70 + el / 1000.0f * 3;  // pixels per second, a little faster each second
  for (int i = 0; i < dropN;) {
    Drop &d = drops[i];
    float before = d.y;
    d.y += speed * dt / 1000.0f;
    bool gone = d.y > 216;
    if (before < CATCH_Y && d.y >= CATCH_Y && d.lane == lane) {
      gone = true;
      catchFlashAt = ms;
      catchFlashKind = d.kind;
      if (d.kind == 0) {
        score++;
        tone(1900, 30);
      } else if (d.kind == 1) {
        if (hearts) hearts--;
        tone(260, 140);
      } else {
        if (prizeN < 3) prize[prizeN++] = d.item;
        else score += 3;
        tone(2300, 90);
      }
    }
    if (gone) drops[i] = drops[--dropN];
    else i++;
  }
  if (el >= GAME_MS || hearts == 0) finishGame();
}

void App::finishGame() {
  for (int i = 0; i < prizeN; i++)
    if (w.items[prize[i]] < ITEM_MAX) w.items[prize[i]]++;
  if (prizeN) w.prizeAt = p.now();
  p.save(w);
  tone(prizeN ? 1800 : 700, 160);
  go(SC_GAME_END);
}

void App::drawGame(Gfx &g) {
  // up in the sky: our beetle flies under the falling things and catches them
  frame(g, rgb565(0x9c, 0xd4, 0xf4));
  for (int y = 0; y < 240; y += 4) {  // a soft sky: deeper blue at the top
    float k = y / 240.0f;
    uint16_t c = mix565(rgb565(0x6c, 0xb4, 0xec), rgb565(0xd8, 0xf0, 0xfc), k);
    int dy = y + 2 - CENTER, dx = (int)sqrtf((float)(119 * 119 - (dy * dy < 119 * 119 ? dy * dy : 119 * 119)));
    g.fillRect(CENTER - dx, y, dx * 2, 4, c);
  }
  // faint clouds drift down past us, so the beetle seems to climb
  for (int i = 0; i < 6; i++) {
    int cx = 20 + (i * 83) % 200;
    int cy = (int)((i * 61 + (ms - gameAt) / 28) % 300) - 30;
    uint16_t cc = rgb565(0xee, 0xf8, 0xff);
    int r = 9 + (i * 5) % 7;
    g.fillCircle(cx, cy, r, cc);
    g.fillCircle(cx + r, cy + 3, r - 2, cc);
    g.fillCircle(cx - r, cy + 4, r - 3, cc);
    g.fillEllipse(cx, cy + 6, r * 2, r / 2 + 2, cc);
  }
  // the lane we are in, very faint
  g.fillRect(LANE_X[lane] - 22, 60, 44, 150, rgb565(0xb4, 0xde, 0xf8));
  // timer, score, hearts
  uint32_t el = ms - gameAt;
  g.bar(CENTER - 50, 12, 100, 6, 1 - (float)el / GAME_MS, C_GOLD, C_PANEL);
  for (int i = 0; i < 3; i++) g.fillCircle(CENTER - 70 + i * 12, 40, 4, i < hearts ? C_RED : C_PANEL);
  char buf[12];
  snprintf(buf, sizeof(buf), "%d", score);
  drawIcon(g, IC_STAR, CENTER + 50, 40, 1);
  g.text(CENTER + 60, 34, buf, C_INK, 2);
  for (int i = 0; i < prizeN; i++) drawIcon(g, ITEM_ICON[prize[i]], CENTER - 16 + i * 18, 40, 1);
  if (!prizesOn) g.text(CENTER, 54, "JUST FOR FUN", C_INK, 1, MIDDLE);
  for (int i = 0; i < dropN; i++) {
    const Drop &d = drops[i];
    Icon ic = d.kind == 0 ? IC_STAR : d.kind == 1 ? IC_HORNET : ITEM_ICON[d.item];
    if (d.kind == 2) g.fillCircle(LANE_X[d.lane], (int)d.y, 18, C_WHITE);
    drawIcon(g, ic, LANE_X[d.lane], (int)d.y, 2);
  }
  // the catcher: our own beetle, flying, gliding over to the chosen lane
  float tx = (float)LANE_X[lane];
  if (flyX < 1) flyX = tx;
  flyX += (tx - flyX) * 0.35f;
  int x = (int)flyX;
  bool flash = ms - catchFlashAt < 200;
  if (flash) g.fillCircle(x, CATCH_Y, 26, catchFlashKind == 1 ? rgb565(0xff, 0x8a, 0x8a) : rgb565(0xff, 0xf0, 0xa0));
  const Beetle &b = cur();
  uint8_t sp = b.stage == EMPTY ? 0 : b.species;
  uint8_t mm = b.sizeMm ? b.sizeMm : SPECIES[sp].mmMax;
  float zoom = 60.0f / (mm * 62.0f / 172.0f);  // the same size on screen whatever the species
  float bob = sinf(ms / 160.0f) * 2;
  float tilt = (tx - flyX) * 0.01f;            // leans into the turn
  drawBeetle3D(g, sp, mm, x, CATCH_Y + 18 + (int)bob, zoom, 1.5708f + tilt, 0.9f, 0,
               0.5f + 0.5f * sinf(ms / 22.0f), 14);
  for (int l = 0; l < 3; l++) {
    static const char *const K[3] = {"A", "B", "C"};
    g.text(LANE_X[l], 214, K[l], l == lane ? C_INK : C_DIM, 1, MIDDLE);
  }
}

void App::drawBag(Gfx &g) {
  // the whole bag at a glance: every item in a grid with how many you have
  frame(g, rgb565(0x3a, 0x2a, 0x1c));
  g.roundRect(30, 20, 180, 30, 12, rgb565(0x8a, 0x5a, 0x30));
  drawIcon(g, IC_BAG, 56, 35, 1);
  g.text(CENTER - 4, 29, "BAG", C_GOLD, 2, MIDDLE);
  {
    char cb[10];
    snprintf(cb, sizeof(cb), "%lu", (unsigned long)w.coins);
    drawIcon(g, IC_COIN, 150, 35, 1);
    g.text(160, 31, cb, C_GOLD, 1);
  }
  static const char *const EGG_NAME[2] = {"BEETLE EGG", "RARE EGG"};
  static const char *const EGG_HELP[2] = {"RANDOM BEETLE + ELEMENT", "NORMAL: NO WEAKNESS"};
  if (sel >= BAG_N) sel = 0;
  for (int i = 0; i < BAG_N; i++) {
    int col = i < 4 ? i : i - 4, row = i < 4 ? 0 : 1;
    int x = row == 0 ? CENTER - 78 + col * 52 : CENTER - 52 + col * 52, y = 82 + row * 54;
    bool s = i == sel;
    int n = i < IT_COUNT ? w.items[i] : i == IT_COUNT ? w.eggs : w.rareEggs;
    Icon ic = i < IT_COUNT ? ITEM_ICON[i] : i == IT_COUNT ? IC_EGG : IC_RARE_EGG;
    uint16_t off = rgb565(0x5a, 0x48, 0x38);
    if (s) g.roundRect(x - 25, y - 25, 50, 50, 10, C_GOLD);
    g.roundRect(x - 23, y - 23, 46, 46, 9, n ? rgb565(0xe8, 0xd8, 0xb0) : off);
    if (n) drawIcon(g, ic, x, y - 3, 2);
    else drawIconFaded(g, ic, x, y - 3, 2, 0.65f, off);
    char buf[6];
    snprintf(buf, sizeof(buf), "x%d", n);
    g.text(x + 20, y + 12, buf, n ? C_INK : C_DIM, 1, RIGHT);
  }
  int have = sel < IT_COUNT ? w.items[sel] : sel == IT_COUNT ? w.eggs : w.rareEggs;
  g.text(CENTER, 172, sel < IT_COUNT ? ITEM_NAME[sel] : EGG_NAME[sel - IT_COUNT], have ? C_TEXT : C_DIM, 1, MIDDLE);
  g.text(CENTER, 186, sel < IT_COUNT ? ITEM_HELP[sel] : EGG_HELP[sel - IT_COUNT], C_GREEN, 1, MIDDLE);
  g.text(CENTER, 210, "A:NEXT B:USE C:BACK", C_DIM, 1, MIDDLE);
}

void App::drawDungeon(Gfx &g) {
  uint32_t now = p.now();
  Element el = bossElement(now);
  uint8_t kind = bossKind(now), prize = bossPrize(now);
  frame(g, rgb565(0x24, 0x1e, 0x2c));
  char buf[28];
  if (page == 1) {  // today's prize and its chance
    drawIcon(g, IC_RARE_EGG, CENTER - 62, 26, 1);
    g.text(CENTER + 8, 20, "TOP PRIZE", rgb565(0xf0, 0xa8, 0xe0), 2, MIDDLE);
    g.text(CENTER, 42, "TODAY'S RARE BEETLE", C_DIM, 1, MIDDLE);
    const Species &s = SPECIES[prize];
    g.roundRect(28, 54, 184, 66, 12, rgb565(0x3a, 0x32, 0x44));
    for (int i = 0; i < 6; i++) {  // sparkles round the prize
      float a = ms / 700.0f + i * 1.047f;
      int sx = CENTER + (int)(cosf(a) * 78), sy = 86 + (int)(sinf(a) * 26);
      g.fillRect(sx, sy, 2, 2, (i + ms / 200) % 3 ? C_GOLD : C_WHITE);
    }
    float z = 80.0f / (s.mmMax * 62.0f / 172.0f);
    if (z > 1.6f) z = 1.6f;
    drawBeetle3D(g, prize, s.mmMax, CENTER, 108, z, -0.45f + 0.25f * sinf(ms / 900.0f), 0.35f, 0, -1, 0);
    snprintf(buf, sizeof(buf), "%s", s.name);
    g.text(CENTER, 124, buf, C_TEXT, 1, MIDDLE);
    g.roundRect(CENTER - 34, 136, 68, 14, 5, EL_COLOR[NORMAL]);
    g.text(CENTER, 139, "NORMAL", C_BLACK, 1, MIDDLE);
    int r = rareEggRate(w);
    snprintf(buf, sizeof(buf), "START %d.%d%%", RARE_BASE / 10, RARE_BASE % 10);
    g.text(CENTER - 4, 158, buf, C_DIM, 1, RIGHT);
    snprintf(buf, sizeof(buf), "NOW %d.%d%%", r / 10, r % 10);
    g.text(CENTER + 4, 158, buf, rgb565(0xf0, 0xa8, 0xe0), 1, LEFT);
    g.roundRect(46, 170, 148, 8, 3, C_INK);
    g.bar(47, 171, 146, 6, (float)r / RARE_MAX, rgb565(0xf0, 0xa8, 0xe0), rgb565(0x4a, 0x42, 0x50));
    snprintf(buf, sizeof(buf), "WIN +%d.%d%%  LOSE +%d.%d%%", RARE_PER_WIN / 10, RARE_PER_WIN % 10,
             RARE_PER_LOSS / 10, RARE_PER_LOSS % 10);
    g.text(CENTER, 184, buf, C_DIM, 1, MIDDLE);
    g.text(CENTER, 204, "A:BOSS  B:FIGHT  C:BACK", C_DIM, 1, MIDDLE);
    return;
  }
  drawIcon(g, IC_DUNGEON, CENTER - 58, 26, 1);
  g.text(CENTER + 8, 20, "DUNGEON", C_GOLD, 2, MIDDLE);
  g.text(CENTER, 42, "BOSS OF THE DAY", C_DIM, 1, MIDDLE);
  // the boss, a venomous creature, on a stone floor in its element's glow
  int mm = CREATURE_MM[kind];
  int len = (int)(mm * 62.0f / 172.0f * 1.15f);
  g.roundRect(28, 54, 184, 76, 12, rgb565(0x3a, 0x32, 0x44));
  g.fillRect(36, 118, 168, 4, rgb565(0x5a, 0x50, 0x66));
  aura(g, CENTER, 119, len / 2 + 4, el, rgb565(0x5a, 0x50, 0x66), rgb565(0x3a, 0x32, 0x44), 0, ms);
  drawCreature(g, kind, (uint8_t)mm, CENTER + len / 2, 118, 1.15f, (ms / 400) & 1, false);
  drawIcon(g, IC_BOSS, 46, 68, 1);
  // its weak element, so the player knows which beetle to bring
  Element wk = weakTo(el);
  g.text(190, 60, "WEAK TO", C_DIM, 1, MIDDLE);
  g.fillCircle(190, 80, 10, EL_COLOR[wk]);
  drawIcon(g, elementIcon(wk), 190, 80, 1);
  g.text(190, 94, EL_NAME[wk], EL_COLOR[wk], 1, MIDDLE);
  g.roundRect(CENTER - 60, 134, 120, 16, 6, EL_COLOR[el]);
  drawIcon(g, elementIcon(el), CENTER - 50, 142, 1);
  g.text(CENTER + 8, 138, CREATURE_NAME[kind], C_BLACK, 1, MIDDLE);
  // tries left today, as three dots
  int left = dungeonTriesLeft(w, now);
  g.text(CENTER - 30, 158, "TRIES", C_TEXT, 1, RIGHT);
  for (int i = 0; i < DUNGEON_TRIES; i++) {
    int x = CENTER - 14 + i * 16;
    g.fillCircle(x, 161, 6, C_INK);
    g.fillCircle(x, 161, 5, i < left ? C_GOLD : rgb565(0x4a, 0x42, 0x50));
  }
  // the top prize and its chance now (A shows more)
  int r = rareEggRate(w);
  snprintf(buf, sizeof(buf), "%d.%d%%", r / 10, r % 10);
  drawIcon(g, IC_RARE_EGG, CENTER - 50, 182, 1);
  g.text(CENTER - 38, 177, SPECIES[prize].name, C_TEXT, 1);
  g.text(CENTER + 62, 177, buf, rgb565(0xf0, 0xa8, 0xe0), 1, MIDDLE);
  g.text(CENTER, 204, left ? "A:PRIZE B:FIGHT C:BACK" : "COME BACK TOMORROW", C_DIM, 1, MIDDLE);
}

void App::drawLoot(Gfx &g) {
  frame(g, rgb565(0x24, 0x1e, 0x2c));
  char title[24];
  if (lootStage >= 0) snprintf(title, sizeof(title), "STAGE %d CLEAR!", lootStage + 1);
  else snprintf(title, sizeof(title), "BOSS DOWN!");
  g.text(CENTER, 30, title, C_GOLD, 2, MIDDLE);
  g.text(CENTER, 50, loot.n ? "YOU GOT" : "NO DROP THIS TIME", C_DIM, 1, MIDDLE);
  const char *const TIER[4] = {"COMMON", "GOOD", lootStage >= 0 ? "GOOD" : "BIG", lootStage >= 0 ? "NEW SKILL!" : "RARE!"};
  const uint16_t TCOL[4] = {C_DIM, C_GREEN, C_GOLD, rgb565(0xf0, 0xa8, 0xe0)};
  for (int i = 0; i < loot.n; i++) {
    int y = 74 + i * 32;
    uint8_t k = loot.kind[i], t = loot.tier[i] & 3;
    bool skillDrop = k >= LOOT_SKILL && k < LOOT_SKILL + STORY_SKILLS;
    bool rare = k == LOOT_RARE || skillDrop;
    Icon ic = k == LOOT_EGG ? IC_EGG : k == LOOT_RARE ? IC_RARE_EGG
              : skillDrop ? skillIcon((uint8_t)(SK_ST0 + k - LOOT_SKILL), 0) : ITEM_ICON[k % IT_COUNT];
    const char *nm = k == LOOT_EGG ? "BEETLE EGG" : k == LOOT_RARE ? "RARE EGG"
                     : skillDrop ? STORY_SKILL[k - LOOT_SKILL].name : ITEM_NAME[k % IT_COUNT];
    if (rare && ((ms / 200) & 1)) g.roundRect(38, y - 2, 164, 30, 8, TCOL[3]);
    g.roundRect(40, y, 160, 26, 7, C_PANEL);
    drawIcon(g, ic, 58, y + 13, 1);
    g.text(76, y + 4, nm, C_TEXT, 1);
    g.text(76, y + 15, TIER[t], TCOL[t], 1);
  }
  char buf[28];
  coinLine(g, CENTER, 178, "+", coinsGot, C_GOLD);
  if (rankUp) {
    snprintf(buf, sizeof(buf), "RANK UP! %s", RANK_NAME[rankOf(w)]);
    g.text(CENTER, 204, buf, RANK_COLOR[rankOf(w)], 1, MIDDLE);
  } else if (lootStage < 0) {
    snprintf(buf, sizeof(buf), "RARE EGG NEXT %d.%d%%", rareEggRate(w) / 10, rareEggRate(w) % 10);
    g.text(CENTER, 204, buf, C_DIM, 1, MIDDLE);
  }
}

// Trade chat: four faces anyone can read. 0 happy, 1 not happy, 2 sorry, 3 thanks.
static const char *const EMOTE_NAME[4] = {"GOOD", "NO", "SORRY", "THANKS"};
static void drawEmote(Gfx &g, uint8_t e, int cx, int cy, bool bubble) {
  static const uint16_t COL[4] = {rgb565(0xff, 0xd8, 0x40), rgb565(0xff, 0x8a, 0x6a), rgb565(0x9c, 0xc8, 0xff),
                                  rgb565(0xff, 0xa8, 0xc8)};
  if (bubble) {  // a speech bubble round the face
    g.fillCircle(cx, cy, 16, C_WHITE);
    g.fillRect(cx - 2, cy + 12, 6, 8, C_WHITE);
  }
  g.fillCircle(cx, cy, 11, C_INK);
  g.fillCircle(cx, cy, 10, COL[e & 3]);
  if (e == 2) {  // sorry: closed eyes, a sweat drop
    g.hline(cx - 6, cy - 2, 4, C_INK);
    g.hline(cx + 2, cy - 2, 4, C_INK);
    g.fillCircle(cx + 9, cy - 6, 2, rgb565(0x3a, 0x8a, 0xe0));
  } else {
    g.fillRect(cx - 5, cy - 4, 2, 3, C_INK);
    g.fillRect(cx + 3, cy - 4, 2, 3, C_INK);
  }
  if (e == 0 || e == 3) {  // smile
    g.hline(cx - 5, cy + 3, 10, C_INK);
    g.hline(cx - 4, cy + 4, 8, C_INK);
    g.hline(cx - 2, cy + 5, 4, C_INK);
  } else if (e == 1) {  // frown
    g.hline(cx - 2, cy + 3, 4, C_INK);
    g.hline(cx - 4, cy + 4, 8, C_INK);
    g.hline(cx - 5, cy + 5, 10, C_INK);
  } else {  // a small o
    g.fillRect(cx - 1, cy + 3, 3, 3, C_INK);
  }
  if (e == 3) {  // thanks: a little heart
    g.fillCircle(cx + 7, cy - 9, 2, C_RED);
    g.fillCircle(cx + 10, cy - 9, 2, C_RED);
    g.fillRect(cx + 7, cy - 8, 4, 3, C_RED);
  }
}

void App::drawOffer(Gfx &g, const Offer &o, int cx, int cy) const {
  g.roundRect(cx - 44, cy - 30, 88, 60, 10, C_PANEL);
  switch (o.kind) {
    case TK_ITEM:
      drawIcon(g, o.id < IT_COUNT ? ITEM_ICON[o.id] : o.id == IT_COUNT ? IC_EGG : IC_RARE_EGG, cx, cy - 4, 2);
      break;
    case TK_SKILL: drawIcon(g, skillIcon(o.id, 0), cx, cy - 4, 2); break;
    case TK_BEETLE: {
      const Species &s = SPECIES[o.pay[0] % SPECIES_COUNT];
      int len = (int)(o.pay[6] * 62.0f / 172.0f * 0.8f);
      drawSidePose(g, o.pay[0] % SPECIES_COUNT, o.pay[6] ? o.pay[6] : s.mmMax, cx + len / 2, cy + 8, 0.8f, 0, false, 0, 0);
      break;
    }
    default: g.text(cx, cy - 8, "-", C_DIM, 2, MIDDLE); break;
  }
  char buf[24];
  offerName(o, buf, sizeof(buf));
  g.text(cx, cy + 18, buf, C_TEXT, 1, MIDDLE);
}

void App::drawTrade(Gfx &g) {
  frame(g, C_BG);
  drawIcon(g, IC_TRADE, CENTER - 40, 26, 1);
  g.text(CENTER + 8, 20, "TRADE", C_GOLD, 2, MIDDLE);
  char buf[28];
  if (tradeApplied || myAcc == 2 || theirAcc == 2) {
    bool ok = tradeApplied;
    g.text(CENTER, 56, ok ? "TRADED!" : "NO TRADE", ok ? C_GOLD : C_RED, 2, MIDDLE);
    if (ok) {
      g.text(CENTER - 50, 80, "GAVE", C_DIM, 1, MIDDLE);
      g.text(CENTER + 50, 80, "GOT", C_DIM, 1, MIDDLE);
      drawOffer(g, myOff, CENTER - 50, 122);
      drawOffer(g, theirOff, CENTER + 50, 122);
    } else {
      g.text(CENTER, 110, myAcc == 2 ? "YOU LEFT THE ROOM" : "YOUR FRIEND LEFT", C_TEXT, 1, MIDDLE);
      g.text(CENTER, 126, "NOTHING CHANGED", C_DIM, 1, MIDDLE);
    }
    g.text(CENTER, 200, "ANY BUTTON", C_DIM, 1, MIDDLE);
    return;
  }
  if (tradeMode == 1) {  // pick what to give
    g.text(CENTER, 48, "WHAT WILL YOU GIVE?", C_TEXT, 1, MIDDLE);
    Offer o;
    memset(&o, 0, sizeof(o));
    o.kind = optKind[sel % optN];
    o.id = optId[sel % optN];
    if (o.kind == TK_BEETLE) {  // a preview of the beetle
      const Beetle &b = w.slot[o.id];
      o.pay[0] = b.species;
      o.pay[6] = b.sizeMm;
      o.pay[8] = (uint8_t)levelOf(w, o.id);
    }
    drawOffer(g, o, CENTER, 108);
    if (o.kind == TK_ITEM) {
      int have = o.id < IT_COUNT ? w.items[o.id] : o.id == IT_COUNT ? w.eggs : w.rareEggs;
      snprintf(buf, sizeof(buf), "YOU HAVE %d", have);
      g.text(CENTER, 146, buf, C_DIM, 1, MIDDLE);
    } else if (o.kind == TK_SKILL) {
      g.text(CENTER, 146, "YOU WILL LOSE IT", C_RED, 1, MIDDLE);
    } else if (o.kind == TK_BEETLE) {
      g.text(CENTER, 146, "IT MOVES TO THEIR TANK", C_RED, 1, MIDDLE);
    }
    snprintf(buf, sizeof(buf), "%d / %d", sel % optN + 1, optN);
    g.text(CENTER, 166, buf, C_GOLD, 1, MIDDLE);
    g.text(CENTER, 200, "A:NEXT B:OFFER C:BACK", C_DIM, 1, MIDDLE);
    return;
  }
  // the room: both offers side by side, each side's OK and last emote
  g.text(CENTER - 50, 44, "YOU GIVE", C_DIM, 1, MIDDLE);
  g.text(CENTER + 50, 44, "YOU GET", C_DIM, 1, MIDDLE);
  auto waiting = [&](int cx) {
    g.roundRect(cx - 44, 56, 88, 60, 10, C_PANEL);
    int dots = (int)(ms / 400 % 4);
    for (int i = 0; i < 3; i++) g.fillCircle(cx - 14 + i * 14, 84, 3, i < dots ? C_GOLD : C_DIM);
  };
  if (myLocked) drawOffer(g, myOff, CENTER - 50, 86);
  else waiting(CENTER - 50);
  if (theirLocked) drawOffer(g, theirOff, CENTER + 50, 86);
  else waiting(CENTER + 50);
  // who has said OK
  for (int s = 0; s < 2; s++) {
    bool ok = s ? theirAcc == 1 && theirAckVer == myVer : myAcc == 1;
    int cx = s ? CENTER + 50 : CENTER - 50;
    if (ok) {
      g.roundRect(cx - 18, 120, 36, 14, 6, C_GREEN);
      g.text(cx, 123, "OK", C_BLACK, 1, MIDDLE);
    }
  }
  // the look-first countdown between the offers
  int wait = myLocked && theirLocked ? tradeWait() : -1;
  if (wait > 0) {
    g.fillCircle(CENTER, 86, 11, C_GOLD);
    snprintf(buf, sizeof(buf), "%d", wait);
    g.text(CENTER, 79, buf, C_BLACK, 2, MIDDLE);
  } else if (wait == 0) {
    drawIcon(g, IC_TRADE, CENTER, 86, 1);
  }
  // emotes pop up over the side that sent them for 3 s
  if (myEmo && ms - myEmoAt < 3000) drawEmote(g, myEmo - 1, CENTER - 70, 64, true);
  if (theirEmo && ms - theirEmoAt < 3000) drawEmote(g, theirEmo - 1, CENTER + 70, 64, true);
  if (tradeMode == 2) {  // pick a face
    for (int i = 0; i < 4; i++) {
      int x = CENTER - 75 + i * 50;
      if (i == emoSel) g.roundRect(x - 22, 140, 44, 50, 8, C_GOLD);
      g.roundRect(x - 20, 142, 40, 46, 7, C_PANEL);
      drawEmote(g, (uint8_t)i, x, 158, false);
      g.text(x, 176, EMOTE_NAME[i], i == emoSel ? C_GOLD : C_TEXT, 1, MIDDLE);
    }
    g.text(CENTER, 200, "A:NEXT B:SEND C:BACK", C_DIM, 1, MIDDLE);
    return;
  }
  static const char *const ACT[4] = {"CHANGE", "CHAT", "OK", "QUIT"};
  for (int i = 0; i < 4; i++) {
    int x = CENTER - 75 + i * 50;
    bool s = i == roomSel;
    bool off = i == 2 && (myAcc == 1 || wait != 0);
    if (s) g.roundRect(x - 24, 144, 48, 24, 8, C_GOLD);
    g.roundRect(x - 22, 146, 44, 20, 7, i == 2 && !off ? rgb565(0x2a, 0x6a, 0x34) : C_PANEL);
    if (i == 2 && wait > 0) snprintf(buf, sizeof(buf), "OK %d", wait);
    else snprintf(buf, sizeof(buf), "%s", ACT[i]);
    g.text(x, 152, buf, off ? C_DIM : s ? C_GOLD : C_TEXT, 1, MIDDLE);
  }
  const char *msg = !myLocked ? "CHOOSE WHAT TO GIVE"
                    : !theirLocked ? "WAITING FOR THEIR OFFER"
                    : wait > 0 ? "LOOK AT BOTH FIRST"
                    : !canTake(theirOff) ? "NO EMPTY TANK FOR IT"
                    : myAcc == 1 ? "WAITING FOR THEIR OK"
                    : theirAcc == 1 && theirAckVer == myVer ? "THEY SAID OK" : "BOTH MUST SAY OK";
  g.text(CENTER, 178, msg, !canTake(theirOff) && theirLocked ? C_RED : C_TEXT, 1, MIDDLE);
  g.text(CENTER, 200, "A:MOVE B:SELECT", C_DIM, 1, MIDDLE);
}

void App::drawSetup(Gfx &g) {
  frame(g, C_BG);
  drawIcon(g, IC_SETUP, CENTER - 40, 26, 1);
  g.text(CENTER + 8, 20, "SETUP", C_GOLD, 2, MIDDLE);
  static const char *const ROW[4] = {"BRIGHT", "SOUND", "KEEPER", "DELETE SAVE"};
  char buf[24];
  for (int i = 0; i < 4; i++) {
    int y = 52 + i * 34;
    bool s = sel == i;
    if (s) g.roundRect(30, y - 2, 180, 28, 8, C_GOLD);
    g.roundRect(32, y, 176, 24, 7, i == 3 ? rgb565(0x5a, 0x22, 0x22) : C_PANEL);
    g.text(42, y + 8, ROW[i], s ? C_GOLD : C_TEXT, 1, LEFT);
    if (i == 0 || i == 1) {  // level blocks
      int n = i == 0 ? 5 : 3, v = i == 0 ? brightLevel(w) : volumeLevel(w);
      for (int k = 0; k < n; k++)
        g.roundRect(116 + k * (i == 0 ? 17 : 28), y + 6, i == 0 ? 13 : 24, 12, 3, k < v ? C_GOLD : C_BG);
      if (i == 1 && v == 0) g.text(150, y + 8, "OFF", C_RED, 1, MIDDLE);
    } else if (i == 2) {
      if (w.bdDay) snprintf(buf, sizeof(buf), "%s %d/%d", w.owner, w.bdDay, w.bdMonth);
      else snprintf(buf, sizeof(buf), "%s", w.owner);
      g.text(200, y + 8, buf, C_TEXT, 1, RIGHT);
    }
  }
  g.text(CENTER, 200, "A:MOVE B:CHANGE C:BACK", C_DIM, 1, MIDDLE);
}

void App::drawErase(Gfx &g) {
  frame(g, rgb565(0x2a, 0x12, 0x12));
  g.text(CENTER, 40, "DELETE SAVE", C_RED, 2, MIDDLE);
  g.text(CENTER, 80, page ? "REALLY? NO UNDO!" : "ALL BEETLES, ITEMS,", C_TEXT, 1, MIDDLE);
  g.text(CENTER, 96, page ? "EVERYTHING IS LOST" : "COINS AND STORY GO", C_TEXT, 1, MIDDLE);
  const char *yn[2] = {"NO", "DELETE"};
  for (int i = 0; i < 2; i++) {
    int x = CENTER - 44 + i * 88;
    if (sel == i) g.roundRect(x - 40, 128, 80, 28, 8, i ? C_RED : C_GOLD);
    g.roundRect(x - 38, 130, 76, 24, 7, C_PANEL);
    g.text(x, 138, yn[i], i ? C_RED : C_TEXT, 1, MIDDLE);
  }
  g.text(CENTER, 200, "A:SWITCH B:OK", C_DIM, 1, MIDDLE);
}

void App::drawOwner(Gfx &g) {
  frame(g, C_LEAF);
  g.text(CENTER, 30, ownerStep == 0 ? "YOUR NAME" : "YOUR BIRTHDAY", C_INK, 2, MIDDLE);
  g.text(CENTER, 52, "BEETLE KEEPER", C_INK, 1, MIDDLE);
  char buf[24];
  if (ownerStep == 0) {
    // eight letter boxes, the one being set blinks
    for (int i = 0; i < 8; i++) {
      int x = CENTER - 84 + i * 24;
      bool cur = i == ownerPos;
      g.roundRect(x - 10, 84, 20, 26, 4, cur ? C_GOLD : C_PANEL);
      char c = ownerBuf[i];
      if (c == '.') {  // END: a tick
        g.line(x - 5, 97, x - 1, 102, 2, C_GREEN);
        g.line(x - 1, 102, x + 6, 90, 2, C_GREEN);
      } else if (c) {
        buf[0] = c, buf[1] = 0;
        g.text(x, 90, buf, cur ? C_BLACK : C_TEXT, 2, MIDDLE);
      } else if (cur && (ms / 400) & 1) {
        g.fillRect(x - 6, 104, 12, 2, C_BLACK);
      }
    }
    g.text(CENTER, 134, "A:LETTER B:NEXT C:BACK", C_INK, 1, MIDDLE);
    g.text(CENTER, 150, "THE TICK AFTER Z ENDS", C_INK, 1, MIDDLE);
  } else {
    static const char *const MON[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    g.text(CENTER, 72, ownerBuf, C_INK, 2, MIDDLE);
    for (int i = 0; i < 2; i++) {
      int x = CENTER - 40 + i * 80;
      bool cur = ownerStep == i + 1;
      g.text(x, 98, i ? "MONTH" : "DAY", C_INK, 1, MIDDLE);
      g.roundRect(x - 32, 110, 64, 34, 8, cur ? C_GOLD : C_PANEL);
      if (i) snprintf(buf, sizeof(buf), "%s", MON[(bdM + 11) % 12]);
      else snprintf(buf, sizeof(buf), "%d", bdD);
      g.text(x, 119, buf, cur ? C_BLACK : C_TEXT, 2, MIDDLE);
    }
    drawIcon(g, IC_CAKE, CENTER, 170, 1);
    g.text(CENTER, 196, "A:+1 B:NEXT C:BACK", C_INK, 1, MIDDLE);
  }
}

void App::drawBirthday(Gfx &g) {
  frame(g, rgb565(0xff, 0xe4, 0xec));
  // confetti falling
  static const uint16_t CF[5] = {rgb565(0xff, 0x50, 0x70), rgb565(0x40, 0xa8, 0xff), rgb565(0xff, 0xc8, 0x30),
                                 rgb565(0x50, 0xc8, 0x70), rgb565(0xb0, 0x70, 0xf0)};
  for (int i = 0; i < 26; i++) {
    int x = 20 + (i * 67) % 200 + (int)(4 * sinf(ms / 300.0f + i));
    int y = (int)((ms / (18 + i % 5) + i * 41) % 240);
    g.fillRect(x, y, 3, 4, CF[i % 5]);
  }
  maskRound(g, 0, SCREEN);
  g.text(CENTER, 36, "HAPPY BIRTHDAY", rgb565(0xd8, 0x30, 0x60), 2, MIDDLE);
  g.text(CENTER, 56, w.owner, C_INK, 2, MIDDLE);
  // the cake: plate, two tiers, cream, berries and candles
  const uint16_t cream = rgb565(0xff, 0xf8, 0xf0), pink = rgb565(0xff, 0x9c, 0xbc), sponge = rgb565(0xf0, 0xc8, 0x8c);
  g.fillEllipse(CENTER, 168, 70, 10, rgb565(0xd8, 0xd8, 0xe0));
  g.fillRect(CENTER - 56, 132, 112, 34, sponge);
  g.fillEllipse(CENTER, 166, 56, 6, sponge);
  g.fillRect(CENTER - 56, 132, 112, 8, pink);
  for (int i = 0; i < 8; i++) g.fillCircle(CENTER - 49 + i * 14, 141, 4, pink);  // dripping cream
  g.fillEllipse(CENTER, 132, 56, 7, cream);
  g.fillRect(CENTER - 36, 104, 72, 28, sponge);
  g.fillRect(CENTER - 36, 104, 72, 6, pink);
  for (int i = 0; i < 6; i++) g.fillCircle(CENTER - 30 + i * 12, 111, 3, pink);
  g.fillEllipse(CENTER, 104, 36, 5, cream);
  for (int i = 0; i < 5; i++) g.fillCircle(CENTER - 44 + i * 22, 130, 4, rgb565(0xe0, 0x20, 0x40));  // berries
  for (int i = 0; i < 3; i++) {  // candles with flickering flames
    int x = CENTER - 20 + i * 20;
    g.fillRect(x - 2, 84, 5, 20, i == 1 ? rgb565(0x60, 0xb0, 0xff) : rgb565(0xff, 0xd0, 0x50));
    int f = (int)((ms / 90 + i * 3) % 3);
    g.fillEllipse(x, 78 - f, 3, 6 + f, rgb565(0xff, 0x90, 0x20));
    g.fillEllipse(x, 79, 1, 3, rgb565(0xff, 0xf0, 0xa0));
  }
  // the gifts that went into the bag (none if they were given this year already)
  if (!giftsNow) {
    if ((ms / 600) & 1) g.text(CENTER, 200, "ANY BUTTON", C_INK, 1, MIDDLE);
    return;
  }
  g.roundRect(CENTER - 80, 182, 160, 26, 8, C_PANEL);
  drawIcon(g, IC_GIFT, CENTER - 64, 195, 1);
  drawIcon(g, IC_IT_FOOD, CENTER - 40, 195, 1);
  drawIcon(g, IC_IT_VITA, CENTER - 18, 195, 1);
  drawIcon(g, IC_IT_TIME, CENTER + 4, 195, 1);
  drawIcon(g, IC_EGG, CENTER + 26, 195, 1);
  drawIcon(g, IC_COIN, CENTER + 48, 195, 1);
  g.text(CENTER + 68, 191, "+", C_GOLD, 1, MIDDLE);
  if ((ms / 600) & 1) g.text(CENTER, 218, "ANY BUTTON", C_INK, 1, MIDDLE);
}

void App::drawStory(Gfx &g) {
  int s = sel % STORY_STAGES;
  int ch = s / 10;
  static const uint16_t CH_COL[5] = {rgb565(0x24, 0x3a, 0x22), rgb565(0x1c, 0x30, 0x40), rgb565(0x42, 0x22, 0x18),
                                     rgb565(0x22, 0x30, 0x44), rgb565(0x3a, 0x2e, 0x14)};
  frame(g, CH_COL[ch]);
  // rank badge
  int rk = rankOf(w);
  drawIcon(g, IC_RANK, CENTER - 40, 22, 1);
  g.text(CENTER - 28, 18, RANK_NAME[rk], RANK_COLOR[rk], 1);
  char buf[32];
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)w.coins);
  drawIcon(g, IC_COIN, CENTER + 30, 22, 1);
  g.text(CENTER + 40, 18, buf, C_GOLD, 1);
  // stage and chapter
  snprintf(buf, sizeof(buf), "STAGE %d", s + 1);
  g.text(CENTER, 36, buf, C_GOLD, 2, MIDDLE);
  g.text(CENTER, 56, CHAPTER_NAME[ch], C_TEXT, 1, MIDDLE);
  // rivals: one picture each, a crown for the boss; difficulty stars
  int n = storyEnemies(s);
  for (int i = 0; i < n; i++) {
    int x = CENTER - (n - 1) * 22 + i * 44;
    drawIcon(g, storyBoss(s) ? IC_BOSS : IC_ARENA, x, 78, storyBoss(s) ? 2 : 1);
  }
  int stars = 1 + s / 10;
  for (int i = 0; i < 5; i++) {
    int x = CENTER - 36 + i * 18;
    drawIconFaded(g, IC_STAR, x, 102, 1, i < stars ? 0 : 0.7f, CH_COL[ch]);
  }
  // the three drops with their chances
  uint8_t kind[3];
  storyDrops(s, kind);
  for (int k = 0; k < 3; k++) {
    int y = 116 + k * 17;
    bool sk = k == 2;
    uint8_t sid = (uint8_t)(SK_ST0 + kind[2] - LOOT_SKILL);
    bool got = sk ? skillOwned(w, sid) : (w.storyGot[s] >> k) & 1;
    g.roundRect(34, y, 172, 15, 5, sk ? rgb565(0x4a, 0x2a, 0x4a) : C_PANEL);
    drawIcon(g, sk ? skillIcon(sid, 0) : ITEM_ICON[kind[k] % IT_COUNT], 44, y + 7, 1);
    g.text(56, y + 4, sk ? STORY_SKILL[kind[2] - LOOT_SKILL].name : ITEM_NAME[kind[k] % IT_COUNT],
           sk ? rgb565(0xf0, 0xa8, 0xe0) : C_TEXT, 1);
    if (sk && got) snprintf(buf, sizeof(buf), "OWNED");
    else snprintf(buf, sizeof(buf), "%d%%", storyRate(w, s, k));
    g.text(200, y + 4, buf, got ? C_GREEN : C_GOLD, 1, RIGHT);
  }
  // how many clears so far and the promise of the third
  int c = w.storyClears[s];
  if (c >= 2 || skillOwned(w, (uint8_t)(SK_ST0 + kind[2] - LOOT_SKILL)))
    snprintf(buf, sizeof(buf), "CLEARED %d", c);
  else snprintf(buf, sizeof(buf), "CLEARED %d  3RD = SKILL!", c);
  g.text(CENTER, 172, buf, C_DIM, 1, MIDDLE);
  uint8_t ready[SLOTS];
  int n2 = readyAdults(w, ready), best = 0;
  for (int i = 0; i < n2; i++) best = levelOf(w, ready[i]) > best ? levelOf(w, ready[i]) : best;
  bool replay = s < w.storyDone;
  if (best < storyLvNeed(s)) {
    snprintf(buf, sizeof(buf), "NEED LV.%d (YOU LV.%d)", storyLvNeed(s), best);
    g.text(CENTER, 188, buf, C_RED, 1, MIDDLE);
  } else if (replay) {
    int left = replaysLeft(w, s, p.now());
    snprintf(buf, sizeof(buf), "REPLAYS TODAY %d/%d", left, REPLAYS_PER_DAY);
    g.text(CENTER, 188, buf, left ? C_GOLD : C_RED, 1, MIDDLE);
  } else {
    snprintf(buf, sizeof(buf), "WIN: +%d", storyCoins(s));
    g.text(CENTER - 4, 188, buf, C_GOLD, 1, MIDDLE);
    drawIcon(g, IC_COIN, CENTER + 38, 191, 1);
  }
  g.text(CENTER, 206, "A:NEXT B:FIGHT C:BACK", C_DIM, 1, MIDDLE);
  if (page == 1) {  // a replay: fight it yourself, or let it fight on its own
    g.roundRect(30, 70, 180, 100, 14, C_PANEL);
    const char *opt[2] = {"FIGHT", "AUTO"};
    const Icon oi[2] = {IC_ARENA, IC_PLAY};
    for (int i = 0; i < 2; i++) {
      int x = CENTER - 42 + i * 84;
      if (stChoice == i) g.roundRect(x - 36, 80, 72, 70, 10, C_GOLD);
      g.roundRect(x - 34, 82, 68, 66, 9, C_BG);
      drawIcon(g, oi[i], x, 104, 2);
      g.text(x, 132, opt[i], stChoice == i ? C_GOLD : C_TEXT, 1, MIDDLE);
    }
    g.text(CENTER, 156, stChoice ? "IT FIGHTS ON ITS OWN" : "YOU PRESS THE MOVES", C_DIM, 1, MIDDLE);
  }
}

void App::drawSkills(Gfx &g) {
  Beetle &b = cur();
  Element el = elementOf(w, w.active);
  const uint8_t *eq = w.ext2[w.active].equip;
  frame(g, C_BG);
  g.text(CENTER, 18, "SKILLS", C_GOLD, 2, MIDDLE);
  {  // coins in the purse, top right
    char cb[10];
    snprintf(cb, sizeof(cb), "%lu", (unsigned long)w.coins);
    drawIcon(g, IC_COIN, 166, 41, 1);
    g.text(176, 37, cb, C_GOLD, 1);
  }
  // element badge
  g.roundRect(CENTER - 36, 38, 72, 14, 6, EL_COLOR[el]);
  g.text(CENTER, 41, EL_NAME[el], C_BLACK, 1, MIDDLE);
  // the four equipped skills
  for (int i = 0; i < 4; i++) {
    int x = CENTER - 75 + i * 50;
    uint8_t id = eq[i] % SK_COUNT;
    bool s = page == 0 ? i == sel : i == skSlot;
    if (s) g.roundRect(x - 25, 56, 50, 48, 8, page == 0 ? C_GOLD : C_DIM);
    g.roundRect(x - 23, 58, 46, 44, 7, C_PANEL);
    drawIcon(g, skillIcon(id, el), x, 72, 1);
    int t = SKILLS[id].tier;
    for (int k = 0; k < t; k++) g.fillCircle(x - (t - 1) * 3 + k * 6, 86, 2, C_RED);
    g.text(x, 92, skillName(b.species, el, id, true), C_TEXT, 1, MIDDLE);
  }
  if (page == 0) {
    g.text(CENTER, 120, "PICK A SLOT TO CHANGE", C_DIM, 1, MIDDLE);
    g.text(CENTER, 134, skillName(b.species, el, eq[sel] % SK_COUNT, false), C_GOLD, 2, MIDDLE);
    g.text(CENTER, 200, "A:NEXT B:CHANGE C:DONE", C_DIM, 1, MIDDLE);
    return;
  }
  // the library, seven rows at a time around the cursor
  int top = sel - 3;
  if (top > SK_COUNT - 7) top = SK_COUNT - 7;
  if (top < 0) top = 0;
  for (int i = top; i < top + 7 && i < SK_COUNT; i++) {
    int y = 112 + (i - top) * 13;
    bool s = i == sel;
    bool on = false;
    for (int k = 0; k < 4; k++) on |= eq[k] == i;
    bool own = skillOwned(w, (uint8_t)i);
    if (s) g.roundRect(38, y - 2, 164, 12, 4, C_PANEL);
    if (own) drawIconFaded(g, skillIcon(i, el), 48, y + 4, 1, s ? 0 : 0.4f, s ? C_PANEL : C_BG);
    else drawIconFaded(g, IC_LOCK, 48, y + 4, 1, s ? 0 : 0.3f, s ? C_PANEL : C_BG);
    g.text(60, y, skillName(b.species, el, i, false), s ? C_GOLD : on ? C_TEXT : C_DIM, 1);
    if (own) {
      int t = SKILLS[i].tier;
      for (int k = 0; k < t; k++) g.fillCircle(170 + k * 6, y + 3, 2, on ? C_RED : C_DIM);
    } else if (i >= SK_ST0) {
      char pb[8];  // story skills: found in this stage group
      snprintf(pb, sizeof(pb), "ST%d", (i - SK_ST0) * 5 + 1);
      g.text(198, y, pb, rgb565(0xf0, 0xa8, 0xe0), 1, RIGHT);
    } else {
      char pb[8];
      snprintf(pb, sizeof(pb), "%d", SKILL_PRICE[i]);
      g.text(198, y, pb, w.coins >= SKILL_PRICE[i] ? C_GOLD : rgb565(0x9a, 0x70, 0x30), 1, RIGHT);
    }
  }
  g.text(CENTER, 206, skillOwned(w, (uint8_t)sel) ? "B:PUT IN C:BACK" : sel >= SK_ST0 ? "FROM STORY  C:BACK" : "B:BUY C:BACK",
         C_DIM, 1, MIDDLE);
}

}  // namespace bb
