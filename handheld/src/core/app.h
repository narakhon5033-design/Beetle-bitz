// Screens and controls. Three buttons:
//   A (left)  = next / move
//   B (middle)= OK / stop the reel
//   C (right) = back
#pragma once
#include <stdint.h>
#include "battle.h"
#include "game.h"
#include "gfx.h"
#include "platform.h"

namespace bb {

enum Scene : uint8_t {
  SC_HOME, SC_STATUS, SC_FOOD, SC_TRAIN_PICK, SC_TRAIN, SC_TRAIN_DONE, SC_ARENA,
  SC_LINK_ROLE, SC_LINK_WAIT, SC_BATTLE, SC_BATTLE_END, SC_BOOK, SC_TANK, SC_NEW,
  SC_CLOCK, SC_CONFIRM, SC_PLAY, SC_GAME, SC_GAME_END, SC_BAG, SC_SKILLS, SC_DUNGEON, SC_LOOT, SC_STORY, SC_SCENE, SC_LINK_MODE, SC_TRADE,
  SC_SETUP, SC_OWNER, SC_ERASE, SC_BIRTHDAY
};

enum MenuItem : uint8_t {
  M_STATUS, M_FEED, M_WATER, M_CLEAN, M_HEAL, M_ZIP, M_PLAY, M_BAG, M_SKILL, M_TRAIN, M_STORY, M_ARENA, M_DUNGEON, M_LINK, M_BOOK, M_TANK, M_SCENE, M_CLOCK, M_SETUP,
  M_POWER, M_SPEED, M_GAME, M_COUNT
};

class App {
 public:
  App(World &w, Platform &p) : w(w), p(p) {}
  void begin(uint32_t ms);
  // Call every frame with millis() and the buttons pressed since last call.
  void update(uint32_t ms, uint8_t pressed);
  void draw(Gfx &g);
  // True when nothing is going on and the device may deep sleep.
  bool idle(uint32_t ms) const;
  // Called after waking from deep sleep with the alerts from catch-up.
  void notify(uint8_t alerts);

  Scene scene = SC_HOME;
  // The home menu: 8 main menus, most open a row of sub menus.
  static constexpr int GROUP_N = 8;
  // where menu item m sits: main menu g, sub menu s (-1 if g has only m)
  static void menuPath(MenuItem m, int &g, int &s);
  int8_t menuGroup() const { return menu; }
  int8_t menuSub() const { return sub; }
  // tests: land (or miss) the next skill-slider press; presses landed so far
  void testSlide(bool ok) { slidePress(ok, 0); }
  uint8_t slideStack() const { return slideHits; }
  uint8_t slidePresses() const { return slideN; }
  uint8_t myStack() const { return stk[mySide]; }
  // trade room state, for tests
  uint8_t tradeMyOk() const { return myAcc; }
  uint8_t tradeTheirEmote() const { return theirEmo; }
  int tradeWaitLeft() const { return tradeWait(); }

 private:
  World &w;
  Platform &p;
  uint32_t ms = 0, lastInput = 0, lastSim = 0, sceneAt = 0;
  int8_t menu = -1;  // main menu on screen, -1 = none
  int8_t sub = -1;   // its sub menu item, -1 = still on the main ring
  bool menuOk(MenuItem m);  // can be used right now (else shown grey)
  uint8_t sel = 0, page = 0;
  char msg[2][24] = {{0}, {0}};
  uint32_t msgUntil = 0;
  uint8_t alerts = 0;

  // training
  uint8_t trainStat = 0, trainRound = 0, trainHits = 0, trainGain = 0, trainGain2 = 0;
  float trainPos = 0, trainDir = 1, trainZone = 0.5f, trainZoneW = 0.2f;
  uint32_t trainFlashUntil = 0;
  bool trainLastHit = false;

  // clock
  int clk[5] = {2026, 1, 1, 12, 0};

  // battle
  Battle bt;
  bool linked = false, host = false, wireless = true;
  uint8_t mySide = 0, league = 0;
  bool practice = false;  // practice fights: easiest league, never fatal
  bool dungeon = false;   // boss fight in the daily dungeon: never fatal
  Loot loot;              // prizes from the last boss win
  bool haveLoot = false;
  int16_t coinsGot = 0;   // coins from the last fight or training
  int8_t story = -1;      // story stage being fought, -1 if none
  int8_t lootStage = -1;  // loot screen: story stage, -1 = the dungeon
  bool rankUp = false;
  uint8_t cpuOk = 55;     // how often the CPU lands its move (percent)
  bool autoFight = false; // story replays: the beetle fights on its own
  uint8_t stChoice = 0;   // story: 0 fight yourself, 1 auto
  int16_t expGot = 0;     // exp each beetle got from the last fight / training
  uint8_t lvGain = 0;     // most levels any of them gained
  void giveExp(int n);    // to every beetle of my team in the last fight
  bool havePick[2] = {false, false};
  Symbol pick[2];
  uint8_t power[2] = {0, 0};
  // Each round a random challenge decides if my attack lands:
  //   SHAKE  shake the device until the meter is full
  //   MASH   press buttons as fast as you can
  //   ORDER  press the shown A/B/C buttons in order (a wrong one misses)
  //   RPS    rock (A), paper (B), scissors (C) against the rival, no timer
  // The first three have 3 seconds, shown only as a shrinking bar.
  enum Challenge : uint8_t { CH_SHAKE, CH_MASH, CH_ORDER, CH_RPS, CH_COUNT, CH_SLIDE = CH_COUNT };
  // Arena: pick a skill first. RAM plays the random challenge above; the
  // strong skills (GRAB, the species' special) need a timing press on a
  // sliding marker instead: the stronger the skill, the smaller and faster.
  bool inSkill = false;
  uint8_t skillSel = 0, skill = 0;  // card picked (0..3) and its SkillId
  uint8_t skSlot = 0;               // SKILL menu: which equipped slot is being changed
  float zoneC = 0.5f, zoneW = 0.25f, slideSpd = 1.0f;
  // The skill slider gives 3 presses; each one that lands stacks power
  // (1 = half, 2 = double, 3 = triple damage) and recolours the zone.
  static constexpr int SLIDE_PRESSES = 3;
  uint8_t slideN = 0, slideHits = 0, slideMask = 0;  // presses made, landed, which ones landed
  uint16_t slideQ = 0;                                // summed quality of the landed presses
  uint32_t slideFlashAt = 0;
  uint8_t stk[2] = {0, 0};                            // presses landed this round, each side
  uint8_t lastPickStk = 0;
  float flyX = 0;  // catch game: where our flying beetle is now
  void slidePress(bool ok, float d);
  float slidePos() const;
  Challenge chal = CH_SHAKE;
  bool inChal = false;
  uint8_t chalRes = 0;     // 0 playing, 1 done (hit / hand picked), 2 failed
  uint32_t chalAt = 0, resAt = 0;
  uint16_t shakeBase = 0;
  uint8_t fill = 0;        // shake / mash meter 0..100
  uint8_t mashN = 0, mashGoal = 12;
  uint8_t seq[4], seqN = 4, seqPos = 0;
  uint8_t hand[2] = {0, 0};  // rock 0, paper 1, scissors 2
  uint8_t myQ = 0;         // how well the challenge went, 0..100
  uint32_t fightSeed = 0;
  void endChallenge(bool ok);
  void submitPick();
  int shownHp(int side, int idx) const;  // HP bar drains as the hits land
  uint8_t evShown = 0;
  uint32_t evAt = 0;
  uint8_t evSfx = 0;          // cut-scene sounds already played for this event
  uint8_t actBefore[2] = {0, 0};  // fighters on the log while this round plays
  uint32_t battleSeed = 0;
  int8_t resultText = 0;  // 0 none, 1 win, 2 lose, 3 link lost
  char deaths[3][14];
  uint8_t deathN = 0;

  // settings, the keeper's name and birthday, the birthday party
  char ownerBuf[9];
  uint8_t ownerPos = 0, ownerStep = 0, bdD = 1, bdM = 1;
  bool ownerFromSetup = false;
  uint8_t tune = 0;          // note playing in the birthday song
  bool giftsNow = false;     // this party came with gifts
  uint32_t tuneAt = 0;
  void startOwner(bool fromSetup);
  void applySettings();
  // the time shown on screen (sky, clock, birthday): the game clock moved by
  // the player's clock setting
  uint32_t wall() const { return p.now() + (uint32_t)w.wallOffset; }
  bool birthdayCheck();
  void drawSetup(Gfx &g);
  void drawOwner(Gfx &g);
  void drawErase(Gfx &g);
  void drawBirthday(Gfx &g);

  // the grown beetle roaming its 3D tank (not saved)
  // CLIMB / PERCH / DOWN: up onto the log at the back, along it, and down again
  enum : uint8_t { RM_IDLE, RM_WALK, RM_TAKEOFF, RM_FLY, RM_LAND, RM_CLIMB, RM_PERCH, RM_DOWN };
  float rmX = 0, rmZ = 0, ryaw = 0, rtx = 0, rtz = 0, rlift = 0;
  float rperch = 0;  // 0 = on the floor, 1 = standing on top of the log
  bool rToLog = false;
  uint8_t rmode = 0, roamWalks = 0, roamPerchWalks = 0;
  uint32_t roamAt = 0, rmodeAt = 0, roamSeed = 1;
  void roamStep();
  void drawRoam(Gfx &g, const Beetle &b, bool box, uint16_t soilCol, uint16_t soilTop);

  // trade over the link: each side offers one thing, both say yes, then swap
  enum : uint8_t { TK_NONE, TK_ITEM, TK_SKILL, TK_BEETLE };
  struct Offer {
    uint8_t kind, id;
    uint8_t pay[20];  // a beetle travels as these bytes
  };
  bool trading = false;
  Offer myOff, theirOff;
  bool myLocked = false, theirLocked = false, tradeApplied = false;
  uint8_t myAcc = 0, theirAcc = 0;  // 0 not yet, 1 yes, 2 no
  // the trade room: offers can change until both say OK; every change
  // restarts a 5 s look-before-you-agree countdown. Chat is four emotes.
  uint8_t tradeMode = 0;            // 0 room, 1 picking what to give, 2 chat
  uint8_t roomSel = 0, emoSel = 0;
  uint8_t myVer = 0, theirVer = 0;  // bumps on every new offer
  uint8_t myAckVer = 0, theirAckVer = 0;  // the other side's offer version that was OK'd
  uint8_t myEmo = 0, myEmoSeq = 0, theirEmo = 0, theirEmoSeq = 0;
  uint32_t offerChangedAt = 0, myEmoAt = 0, theirEmoAt = 0;
  int tradeWait() const;  // seconds left before OK can be pressed (0 = ready)
  uint8_t optKind[24], optId[24], optN = 0;
  uint32_t lastTradeTx = 0, tradeDoneAt = 0;
  void tradeOptions();
  void sendTrade();
  void applyTrade();
  bool canTake(const Offer &o) const;
  void offerName(const Offer &o, char *out, int n) const;
  void drawOffer(Gfx &g, const Offer &o, int cx, int cy) const;
  void drawTrade(Gfx &g);

  // link
  uint8_t rx[64];
  uint8_t rxN = 0;
  uint32_t lastTx = 0, lastRx = 0;
  bool gotHello = false;
  uint16_t lastPickRound = 0;
  Symbol lastPickSym = S_MISS;
  uint8_t lastPickPow = 0;

  // mini game: catch what falls in three lanes (A = left, B = middle, C = right)
  struct Drop {
    uint8_t kind;   // 0 star (points), 1 ant (avoid), 2 prize item
    uint8_t lane, item;
    float y;
  };
  static constexpr int DROPS = 6;
  Drop drops[DROPS];
  uint8_t dropN = 0, lane = 1, hearts = 3, score = 0, prizeN = 0;
  uint8_t prize[3];
  bool prizesOn = true;  // false while the prize cool-down runs
  uint32_t gameAt = 0, gameLast = 0, nextDropAt = 0, catchFlashAt = 0;
  uint8_t catchFlashKind = 0;
  void startGame();
  void updateGame(uint8_t pressed);
  void finishGame();
  void drawGame(Gfx &g);

  uint32_t aAt = 0, cAt = 0;  // when A and C were last pressed (for A+C)
  Beetle &cur() { return w.slot[w.active]; }
  // All game sounds go through here: short square-wave "pi" beeps like a
  // pocket pet toy, pitched down for a deeper tone.
  void tone(uint16_t freq, uint16_t dur);

 public:
  // true while a hit is being animated (used by the desktop demo recorder)
  bool showingHit() const { return scene == SC_BATTLE && evShown > 0 && evShown <= bt.evN; }
  // desktop tests: restart this round's challenge as a given kind
  void forceChallenge(uint8_t c) {
    nextBattleRound();
    inSkill = false;
    skill = 0;
    chal = (Challenge)(c % CH_COUNT);
  }
  bool inChallenge() const { return scene == SC_BATTLE && inChal; }
  void restartRound() { nextBattleRound(); }
  // desktop tests: the fight going on
  Battle &battleState() { return bt; }
  // desktop tests: the tank beetle on the log
  bool roamPerched() const { return rmode == RM_PERCH; }
  void forcePerch(float x, float yaw) {
    rmode = RM_PERCH, rperch = 1, rmZ = -0.32f, rmX = rtx = x, ryaw = yaw, rlift = 0;
  }

 private:
  void go(Scene s);
  void say(const char *a, const char *b = "", uint32_t dur = 1500);
  void simNow();
  void doMenu(MenuItem m);
  void startTraining();
  void startBattle(bool isLink, bool isHost, uint32_t seed, const FighterWire *opp);
  void nextBattleRound();
  void finishBattle();
  void updateBattle(uint8_t pressed);
  void linkSend(uint8_t type, uint8_t round, const uint8_t *data, uint8_t n);
  void linkPoll();
  void onPacket(uint8_t type, uint8_t round, const uint8_t *data, uint8_t n);
  void sendHello();

  void drawHome(Gfx &g);
  void drawStatus(Gfx &g);
  void drawBattle(Gfx &g);
  void drawBook(Gfx &g);
  void drawTank(Gfx &g);
  void drawTrain(Gfx &g);
  void drawBag(Gfx &g);
  void drawSkills(Gfx &g);
  void drawDungeon(Gfx &g);
  void drawLoot(Gfx &g);
  void drawStory(Gfx &g);
  void drawDisaster(Gfx &g, uint8_t dis);
  void drawList(Gfx &g, const char *title, const char *const *items, int n, int selIdx);
  // Two big picture tiles side by side; the picked one is framed in gold.
  void drawChoice2(Gfx &g, const char *title, uint8_t icon0, const char *label0, uint8_t icon1,
                   const char *label1, int selIdx);
};

// date helpers (local time)
void dateOf(uint32_t t, int &y, int &mo, int &d, int &h, int &mi);
uint32_t makeTime(int y, int mo, int d, int h, int mi);

}  // namespace bb
