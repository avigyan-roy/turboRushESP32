// game.h - TURBO RUSH: a pseudo-3D night racing game for a 128x64 mono OLED.
//
// Pure C++ (no Arduino calls) so the exact same code runs on the ESP32 and in
// the PC simulator in tools/sim. The platform feeds game::update() with input
// and calls game::render() to draw into gfx::fb.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"

namespace game {

// ============================================================== tuning =====
static const float SEG_LEN       = 200.0f;     // world units per road segment
static const int   RUMBLE_LEN    = 3;          // segments per colour band
static const float ROAD_W        = 1700.0f;    // half road width
static const float CAM_H         = 1000.0f;    // camera height above road
static const int   HORIZON       = 27;         // screen row of the flat horizon
static const float BASE_FOCAL    = 54.0f;      // projection focal length (px)
static const int   DRAW_DIST     = 110;        // segments drawn
static const int   SPRITE_DIST   = 70;         // segments with sprites drawn
static const float MAX_SPEED     = SEG_LEN * 60.0f;
static const float ACCEL         = MAX_SPEED / 4.5f;
static const float BRAKING       = -MAX_SPEED * 1.1f;
static const float DECEL         = -MAX_SPEED / 5.0f;
static const float OFFROAD_DECEL = -MAX_SPEED / 1.6f;
static const float OFFROAD_LIMIT = MAX_SPEED / 4.0f;
static const float CENTRIFUGAL   = 0.3f;
static const float NITRO_MULT    = 1.35f;
static const float START_TIME    = 35.0f;
static const float PLAYER_W      = 32.0f * 28.0f / ROAD_W;   // normalised width
static const float kPI           = 3.14159265f;

// ============================================================ public API ====
struct Input {
  float steer = 0;        // -1 (left) .. +1 (right)
  float gas = 0;          // 0 .. 1
  bool brake = false;
  bool nitro = false;
  bool startPressed = false;   // one-shot: start/pause button pressed this frame
  bool connected = false;      // a controller is talking to us
};

enum State : uint8_t { ST_TITLE, ST_COUNTDOWN, ST_RACE, ST_PAUSED, ST_GAMEOVER };

enum Event : uint16_t {
  EV_CRASH = 1, EV_CHECKPOINT = 2, EV_PICKUP = 4, EV_NEARMISS = 8, EV_PASS = 16,
  EV_GAMEOVER = 32, EV_BEEP = 64, EV_GO = 128, EV_RECORD = 256, EV_LAP = 512, EV_BUMP = 1024
};

static void (*onNewBest)(uint32_t best) = nullptr;   // platform hook (save to flash)

// ============================================================== helpers =====
static uint32_t rngState = 0x1234567u;
static inline uint32_t rnd() {                   // xorshift32
  rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5;
  return rngState;
}
static inline float rndf() { return (rnd() & 0xFFFFFF) / 16777216.0f; }        // 0..1
static inline float rndr(float a, float b) { return a + (b - a) * rndf(); }
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline int   imin(int a, int b) { return a < b ? a : b; }
static inline int   imax(int a, int b) { return a > b ? a : b; }
static inline float easeIn(float a, float b, float p) { return a + (b - a) * p * p; }
static inline float easeInOut(float a, float b, float p) { return a + (b - a) * (0.5f - cosf(p * kPI) * 0.5f); }

// ================================================================ track =====
enum Zone : uint8_t { Z_COAST, Z_FOREST, Z_CITY, Z_CANYON, Z_COUNT };
static const char* const ZONE_NAMES[Z_COUNT] = {"COAST", "FOREST", "CITY", "CANYON"};
// ground dither levels per zone for the two alternating bands
static const uint8_t GROUND[Z_COUNT][2] = {{1, 3}, {2, 5}, {4, 1}, {2, 4}};

enum SegFlag : uint8_t { SF_CHECKPOINT = 1, SF_START = 2 };
static const uint8_t SPR_FLIP = 0x80;

struct Segment {
  float curve;
  float y;          // world height at the start of the segment
  uint8_t spr[2];   // sprite ids (| SPR_FLIP)
  int8_t sprX[2];   // sprite offsets in tenths of a half road width
  uint8_t flags;
  uint8_t zone;
};

static const int MAX_SEGS = 2400;
static Segment segs[MAX_SEGS];
static int nSegs = 0;
static float trackLen = 0;
static uint8_t buildZone = 0;
static const int START_SEG = 14;

static inline int segIndex(float z) {
  int i = (int)floorf(z / SEG_LEN) % nSegs;
  return i < 0 ? i + nSegs : i;
}
static inline float wrapZ(float z) {
  while (z >= trackLen) z -= trackLen;
  while (z < 0) z += trackLen;
  return z;
}
// signed shortest distance a->b along the loop
static inline float loopDelta(float from, float to) {
  float d = to - from;
  while (d > trackLen * 0.5f) d -= trackLen;
  while (d < -trackLen * 0.5f) d += trackLen;
  return d;
}

static float lastY() { return nSegs ? segs[nSegs - 1].y : 0.0f; }

static void addSeg(float curve, float y) {
  if (nSegs >= MAX_SEGS) return;
  Segment& s = segs[nSegs++];
  s.curve = curve; s.y = y;
  s.spr[0] = s.spr[1] = 0; s.sprX[0] = s.sprX[1] = 0;
  s.flags = 0; s.zone = buildZone;
}

// enter/hold/leave lengths, curve strength, hill height (in segment lengths)
static void addRoad(int enter, int hold, int leave, float curve, float hill) {
  float y0 = lastY(), y1 = y0 + hill * SEG_LEN;
  int total = enter + hold + leave;
  for (int n = 0; n < enter; n++) addSeg(easeIn(0, curve, (float)n / enter), easeInOut(y0, y1, (float)n / total));
  for (int n = 0; n < hold; n++)  addSeg(curve, easeInOut(y0, y1, (float)(enter + n) / total));
  for (int n = 0; n < leave; n++) addSeg(easeInOut(curve, 0, (float)n / leave), easeInOut(y0, y1, (float)(enter + hold + n) / total));
}

enum { L_SHORT = 25, L_MED = 50, L_LONG = 100 };
static const float C_EASY = 2, C_MED = 3.5f, C_HARD = 5.5f;
static const float H_LOW = 8, H_MED = 16, H_HIGH = 26;

static void straight(int n) { addRoad(n, n, n, 0, 0); }
static void hill(int n, float h) { addRoad(n, n, n, 0, h); }
static void curve(int n, float c, float h = 0) { addRoad(n, n, n, c, h); }
static void bumps() {
  addRoad(8, 8, 8, 0, 3); addRoad(8, 8, 8, 0, -2); addRoad(8, 8, 8, 0, -3);
  addRoad(8, 8, 8, 0, 4); addRoad(8, 8, 8, 0, 3); addRoad(8, 8, 8, 0, -4);
}
static void downhillToEnd(int n) { addRoad(n, n, n, -C_EASY, -lastY() / SEG_LEN); }

static void setSprite(int i, int slot, uint8_t id, float off, bool flip = false) {
  if (i < 0 || i >= nSegs) return;
  segs[i].spr[slot] = id | (flip ? SPR_FLIP : 0);
  segs[i].sprX[slot] = (int8_t)clampf(off * 10.0f, -120, 120);
}

static void decorate(int from, int to) {
  for (int i = from; i < to; i++) {
    const uint8_t z = segs[i].zone;
    for (int side = 0; side < 2; side++) {
      const float sgn = side ? 1.0f : -1.0f;
      uint8_t id = 0; float off = 0;
      switch (z) {
        case Z_COAST:
          if (i % 5 == 0)       { id = (rnd() % 4) ? SPR_PALM : SPR_ROCK; off = rndr(1.25f, 2.2f); }
          else if (i % 7 == 3)  { id = SPR_BUSH; off = rndr(1.2f, 3.5f); }
          break;
        case Z_FOREST:
          if (i % 4 == side * 2){ id = SPR_PINE; off = rndr(1.3f, 3.0f); }
          else if (i % 11 == 5) { id = SPR_BUSH; off = rndr(1.15f, 2.0f); }
          break;
        case Z_CITY:
          if (i % 8 == 0)       { id = SPR_LAMP; off = 1.12f; }
          else if (i % 6 == 3)  { id = SPR_TOWER; off = rndr(1.6f, 2.4f); }
          else if (i % 47 == 20){ id = SPR_BILLBOARD; off = 1.3f; }
          break;
        case Z_CANYON:
          if (i % 6 == side * 3){ id = (rnd() % 3) ? SPR_ROCK : SPR_CACTUS; off = rndr(1.2f, 2.8f); }
          else if (i % 13 == 7) { id = SPR_CACTUS; off = rndr(1.3f, 2.2f); }
          break;
      }
      if (id) setSprite(i, side, id, off * sgn, id == SPR_LAMP && side == 1);
    }
    // curve warning chevrons on the outside of sharper bends
    float c = segs[i].curve;
    if (fabsf(c) >= 3.0f && i % 4 == 0) {
      if (c > 0) setSprite(i, 0, SPR_SIGN_R, -1.15f, false);
      else       setSprite(i, 1, SPR_SIGN_R, 1.15f, true);
    }
  }
}

static int zoneStart[Z_COUNT + 1];

static void buildTrack() {
  nSegs = 0;
  rngState = 0xC0FFEEu;
  // ---- coast: rolling hills by the sea
  buildZone = Z_COAST; zoneStart[Z_COAST] = 0;
  straight(20);
  addRoad(15, 15, 15, 0, H_LOW / 2);
  addRoad(15, 15, 15, 0, -H_LOW);
  addRoad(15, 15, 15, C_EASY, H_LOW);
  addRoad(15, 15, 15, -C_EASY, -H_LOW / 2);
  curve(30, C_MED, 0);
  addRoad(20, 20, 20, -C_MED, 0);
  addRoad(20, 20, 20, C_MED, 0);
  bumps();
  curve(20, -C_EASY, -H_LOW / 2);
  // ---- forest: steep hills and hairpins
  buildZone = Z_FOREST; zoneStart[Z_FOREST] = nSegs;
  straight(10);
  hill(30, H_HIGH);
  curve(30, C_HARD, 0);
  curve(20, -C_MED, -H_MED);
  addRoad(15, 20, 15, -C_HARD, H_LOW);
  curve(25, C_MED, -H_MED);
  addRoad(20, 30, 20, -C_EASY, H_MED / 2);
  addRoad(20, 20, 20, C_HARD * 0.8f, 0);
  // ---- city: fast straights, a chicane, street lights
  buildZone = Z_CITY; zoneStart[Z_CITY] = nSegs;
  straight(30);
  curve(30, C_EASY, H_LOW / 2);
  addRoad(12, 12, 12, -C_HARD, 0);
  addRoad(12, 12, 12, C_HARD, 0);
  straight(30);
  bumps();
  curve(30, -C_MED, -H_LOW / 2);
  // ---- canyon: twisty, then a long downhill home
  buildZone = Z_CANYON; zoneStart[Z_CANYON] = nSegs;
  curve(20, C_MED, H_MED);
  curve(15, -C_HARD, 0);
  curve(15, C_HARD, -H_LOW);
  hill(20, H_MED);
  curve(30, -C_MED, 0);
  addRoad(20, 20, 20, C_MED, -H_LOW);
  downhillToEnd(30);
  straight(10);
  zoneStart[Z_COUNT] = nSegs;
  trackLen = nSegs * SEG_LEN;

  decorate(0, nSegs);
  // billboards near the start, start line and zone checkpoints
  for (int i = 0; i < START_SEG + 4; i++) segs[i].spr[0] = segs[i].spr[1] = 0;
  setSprite(START_SEG - 8, 0, SPR_BILLBOARD, -1.3f);
  setSprite(START_SEG + 30, 1, SPR_BILLBOARD, 1.3f);
  segs[START_SEG].flags |= SF_START | SF_CHECKPOINT;
  for (int zz = 1; zz < Z_COUNT; zz++) {
    int i = zoneStart[zz];
    segs[i].flags |= SF_CHECKPOINT;
    segs[i].spr[0] = segs[i].spr[1] = 0;
    setSprite(i - 6, 0, SPR_BILLBOARD, -1.3f);
  }
}

// ======================================================== traffic & items ===
struct Car {
  float z, x, speed, targetX, baseSpeed;
  uint8_t sprite;
  int8_t ahead;        // was ahead of the player last frame (+1) / behind (-1)
  float brakeT, laneT;
};
static const int N_CARS = 20;
static Car cars[N_CARS];
static const float LANES[3] = {-0.62f, 0.0f, 0.62f};

struct Pickup { int16_t seg; int8_t x10; uint8_t taken; };
static const int N_PICKUPS = 14;
static Pickup pickups[N_PICKUPS];

struct Particle { float x, y, vx, vy, life; uint8_t kind; };
enum { PK_DUST, PK_SPARK, PK_SMOKE };
static const int N_PART = 40;
static Particle parts[N_PART];

// ================================================================ state =====
static State state = ST_TITLE;
static float position = 0;     // camera z
static float playerX = 0;      // -1..1 is the road
static float speed = 0;
static float steerSm = 0;
static float playerZ = 0;      // distance camera -> player car
static float nitro = 1.0f;
static bool  nitroOn = false, braking = false, offroad = false;
static float timeLeft = START_TIME;
static uint32_t score = 0, best = 0;
static float scoreF = 0;
static int   lap = 0, cpCount = 0, combo = 0, passes = 0, crashes = 0;
static float countdown = 0, stateT = 0, animT = 0;
static float shakeT = 0, flashT = 0, bgOff = 0, nitroBlend = 0;
static bool  newRecord = false, pausedByDisconnect = false, padConnected = false;
static uint16_t events = 0;
static int   curZone = 0, prevSeg = 0;
static float distance = 0;
static bool  prevGas = false;
static uint32_t frameNo = 0;
static char  info[40] = "";
static char  msg1[32] = "", msg2[32] = "";
static float msgT = 0;
static char  pop[32] = "";
static float popT = 0;
static float apTarget = 0;    // autopilot lane
static int   timeBonus = 0;   // "+16" shown next to the TIME counter
static float timeBonusT = 0;
// Road edges (incl. rumble strips) on each screen row of the last frame, so
// messages can be placed on whichever side of the road is empty.
static int16_t roadL[SCR_H], roadR[SCR_H];
static int8_t  toastSide = 0;  // -1 = left, +1 = right, 0 = pick fresh

static uint8_t mtn[256];
static uint8_t nearLayer[Z_COUNT][256];

static void setInfo(const char* s) { strncpy(info, s, sizeof(info) - 1); info[sizeof(info) - 1] = 0; }
static void setBest(uint32_t b) { best = b; }
static uint16_t takeEvents() { uint16_t e = events; events = 0; return e; }
static int kmh() { return (int)(speed / MAX_SPEED * 240.0f + 0.5f); }

static void message(const char* a, const char* b, float t) {
  strncpy(msg1, a, sizeof(msg1) - 1); strncpy(msg2, b, sizeof(msg2) - 1); msgT = t;
}
static void popup(const char* a) { strncpy(pop, a, sizeof(pop) - 1); popT = 1.0f; }

static void spawn(float x, float y, float vx, float vy, float life, uint8_t kind) {
  for (int i = 0; i < N_PART; i++) {
    if (parts[i].life <= 0) { parts[i] = {x, y, vx, vy, life, kind}; return; }
  }
}

static void resetCars(float fromZ, float spread) {
  for (int i = 0; i < N_CARS; i++) {
    Car& c = cars[i];
    uint32_t r = rnd() % 100;
    c.sprite = r < 30 ? SPR_CAR_SPORT : r < 65 ? SPR_CAR_HATCH : r < 85 ? SPR_CAR_VAN : SPR_CAR_TRUCK;
    c.z = wrapZ(fromZ + (i + rndf() * 0.6f) * spread);
    c.x = c.targetX = LANES[rnd() % 3];
    float lo = c.sprite == SPR_CAR_TRUCK ? 0.28f : 0.34f;
    float hi = c.sprite == SPR_CAR_SPORT ? 0.68f : 0.58f;
    c.baseSpeed = MAX_SPEED * rndr(lo, hi);
    c.speed = c.baseSpeed;
    c.ahead = 1; c.brakeT = 0; c.laneT = rndr(2, 8);
  }
}

static void resetPickups() {
  for (int i = 0; i < N_PICKUPS; i++) {
    pickups[i].seg = (int16_t)((START_SEG + 120 + (long)i * (nSegs - 200) / N_PICKUPS) % nSegs);
    pickups[i].x10 = (int8_t)(LANES[(i * 7 + 1) % 3] * 10);
    pickups[i].taken = 0;
  }
}

static void buildBackground() {
  for (int i = 0; i < 256; i++) {
    float a = i * 2.0f * kPI / 256.0f;
    float h = 9 + 4.0f * sinf(a * 2) + 3.0f * sinf(a * 5 + 1) + 2.0f * sinf(a * 11 + 2) + 1.0f * sinf(a * 23);
    mtn[i] = (uint8_t)clampf(h, 2, 18);
  }
  uint32_t save = rngState; rngState = 0xBADA55u;
  // coast: low dunes
  for (int i = 0; i < 256; i++) {
    float a = i * 2.0f * kPI / 256.0f;
    nearLayer[Z_COAST][i] = (uint8_t)clampf(2 + 1.5f * sinf(a * 4) + sinf(a * 9 + 2), 0, 6);
  }
  // forest: jagged tree line
  for (int i = 0; i < 256;) {
    int w = 3 + rnd() % 4, h = 4 + rnd() % 6;
    for (int k = 0; k < w * 2 && i < 256; k++, i++) {
      int d = k < w ? k : 2 * w - k;
      nearLayer[Z_FOREST][i] = (uint8_t)imax(2, h * d / w + 1);
    }
  }
  // city: skyline
  for (int i = 0; i < 256;) {
    int w = 4 + rnd() % 9, h = 4 + rnd() % 12;
    for (int k = 0; k < w && i < 256; k++, i++) nearLayer[Z_CITY][i] = (uint8_t)h;
    if (i < 256) nearLayer[Z_CITY][i++] = 2;
  }
  // canyon: mesas
  for (int i = 0; i < 256;) {
    int w = 8 + rnd() % 20, h = 3 + rnd() % 9;
    for (int k = 0; k < w && i < 256; k++, i++) {
      int e = imin(k, w - 1 - k);
      nearLayer[Z_CANYON][i] = (uint8_t)(e < 2 ? imax(1, h * (e + 1) / 3) : h);
    }
  }
  rngState = save;
}

static void resetRace() {
  position = wrapZ(START_SEG * SEG_LEN - playerZ - 6 * SEG_LEN);
  speed = 0; playerX = 0; steerSm = 0;
  nitro = 1.0f; timeLeft = START_TIME;
  score = 0; scoreF = 0; lap = 0; cpCount = 0; combo = 0; passes = 0; crashes = 0;
  distance = 0; newRecord = false; nitroBlend = 0;
  msgT = 0; popT = 0; shakeT = 0; flashT = 0;
  prevSeg = segIndex(position + playerZ);
  curZone = segs[prevSeg].zone;
  resetCars(position + playerZ + 18 * SEG_LEN, 9 * SEG_LEN);
  resetPickups();
  for (int i = 0; i < N_PART; i++) parts[i].life = 0;
}

static void beginCountdown() {
  resetRace();
  state = ST_COUNTDOWN;
  countdown = 3.0f; stateT = 0;
  events |= EV_BEEP;
}

static void toTitle() {
  state = ST_TITLE; stateT = 0;
  position = wrapZ(rndf() * trackLen);
  speed = MAX_SPEED * 0.6f; playerX = 0; nitro = 1;
  resetCars(position + 25 * SEG_LEN, 10 * SEG_LEN);
  resetPickups();
}

static void init() {
  buildTrack();
  buildBackground();
  playerZ = CAM_H * BASE_FOCAL / (61 - HORIZON);
  rngState = 0x9E3779B9u;
  toTitle();
}

// ============================================================== physics =====
static float roadHeightAt(float z) {
  int i = segIndex(z);
  float p = (z - floorf(z / SEG_LEN) * SEG_LEN) / SEG_LEN;
  return lerpf(segs[i].y, segs[(i + 1) % nSegs].y, p);
}

static void crash(float newSpeed, float fx) {
  speed = newSpeed;
  shakeT = 0.45f; flashT = 0.07f;
  combo = 0; crashes++;
  events |= EV_CRASH;
  for (int k = 0; k < 12; k++) spawn(64 + fx, 50, rndr(-60, 60), rndr(-70, -10), rndr(0.3f, 0.6f), PK_SPARK);
}

static void updateCars(float dt, bool interactive) {
  const float pz = position + playerZ;
  const float trafficBoost = 1.0f + 0.06f * (lap > 0 ? lap - 1 : 0);
  for (int i = 0; i < N_CARS; i++) {
    Car& c = cars[i];
    float want = c.baseSpeed * trafficBoost;
    // keep distance from the car in front in the same lane
    for (int j = 0; j < N_CARS; j++) {
      if (j == i) continue;
      float d = loopDelta(c.z, cars[j].z);
      if (d > 0 && d < SEG_LEN * 4 && fabsf(cars[j].x - c.x) < 0.45f && cars[j].speed < want) {
        want = cars[j].speed;
        if (c.laneT > 1.0f) c.laneT = 1.0f;     // try changing lanes soon
      }
    }
    // don't drive into the player from behind
    float dp = loopDelta(c.z, pz);
    if (dp > 0 && dp < SEG_LEN * 3 && fabsf(playerX - c.x) < 0.5f && speed < want) want = speed * 0.9f;
    c.brakeT = (want < c.speed - 30.0f) ? 0.25f : c.brakeT - dt;
    c.speed += clampf(want - c.speed, -MAX_SPEED * dt, MAX_SPEED * 0.2f * dt);
    c.z = wrapZ(c.z + c.speed * dt);
    // lane changes
    c.laneT -= dt;
    if (c.laneT <= 0) {
      c.laneT = rndr(3, 9);
      int lane = rnd() % 3;
      // occasionally cut in front of an approaching player (spicy!)
      float behind = loopDelta(pz, c.z);
      if (interactive && behind > SEG_LEN * 6 && behind < SEG_LEN * 18 && rnd() % 3 == 0) {
        float bestD = 9; for (int l = 0; l < 3; l++) if (fabsf(LANES[l] - playerX) < bestD) { bestD = fabsf(LANES[l] - playerX); lane = l; }
      }
      c.targetX = LANES[lane];
    }
    float mv = 0.55f * dt;
    c.x += clampf(c.targetX - c.x, -mv, mv);
  }
}

static void checkCars(bool interactive) {
  const float pz = position + playerZ;
  for (int i = 0; i < N_CARS; i++) {
    Car& c = cars[i];
    const Sprite& s = SPRITES[c.sprite];
    float carW = s.w * s.unit / ROAD_W;
    float dz = loopDelta(pz, c.z);
    float dx = fabsf(playerX - c.x);
    bool overlap = dx < (PLAYER_W + carW) * 0.5f * 0.82f;
    if (dz > -SEG_LEN * 0.3f && dz < SEG_LEN * 0.7f && overlap && speed > c.speed) {
      crash(c.speed * 0.7f, (c.x - playerX) * 40);
      position = wrapZ(c.z - playerZ - SEG_LEN * 0.8f);
      c.ahead = 1;
      if (interactive) popup("CRASH");
      continue;
    }
    int8_t nowAhead = dz > 0 ? 1 : -1;
    if (interactive && c.ahead > 0 && nowAhead < 0 && dz > -SEG_LEN * 3) {
      passes++; combo++;
      uint32_t pts = 50 * (uint32_t)imin(combo, 9);
      bool near = dx < (PLAYER_W + carW) * 0.5f + 0.18f && speed > MAX_SPEED * 0.5f;
      char b[24];
      if (near) { pts += 250; events |= EV_NEARMISS; snprintf(b, sizeof(b), "NEAR+%u", (unsigned)pts); }
      else      { events |= EV_PASS; snprintf(b, sizeof(b), "+%u X%d", (unsigned)pts, imin(combo, 9)); }
      scoreF += pts;
      popup(b);
    }
    c.ahead = nowAhead;
  }
}

static void crossSegment(int idx, bool interactive) {
  const Segment& s = segs[idx];
  if (!interactive) return;
  if (s.zone != curZone) curZone = s.zone;
  if (!(s.flags & SF_CHECKPOINT)) return;
  if (s.flags & SF_START) {
    lap++;
    if (lap == 1) return;                     // first crossing of the start line
  }
  int bonus = imax(6, 17 - (cpCount * 3) / 2);
  cpCount++;
  timeLeft += bonus;
  timeBonus = bonus; timeBonusT = 2.0f;
  char a[16], b[16];
  if (s.flags & SF_START) {
    snprintf(a, sizeof(a), "LAP %d", lap); snprintf(b, sizeof(b), "+%dS", bonus);
    message(a, b, 2.0f); events |= EV_LAP;
  } else {
    snprintf(a, sizeof(a), "CP +%dS", bonus);
    message(a, ZONE_NAMES[s.zone], 2.0f);
  }
  events |= EV_CHECKPOINT;
  scoreF += 500;
}

static void updatePlayer(float dt, const Input& in, bool interactive) {
  const int pIdx = segIndex(position + playerZ);
  const Segment& ps = segs[pIdx];
  float speedPct = speed / MAX_SPEED;
  float dxs = dt * 2.0f * speedPct;

  steerSm += (in.steer - steerSm) * clampf(dt * 12.0f, 0, 1);
  playerX += steerSm * dxs * 1.15f;
  playerX -= dxs * speedPct * ps.curve * CENTRIFUGAL;

  nitroOn = in.nitro && nitro > 0.0f && state == ST_RACE;
  if (nitroOn) { nitro -= dt * 0.33f; if (nitro < 0) nitro = 0; }
  nitroBlend += ((nitroOn ? 1.0f : 0.0f) - nitroBlend) * clampf(dt * 4, 0, 1);
  float gas = nitroOn ? 1.0f : in.gas;
  braking = in.brake && speed > 0;
  float maxS = MAX_SPEED * (nitroOn ? NITRO_MULT : 1.0f);
  if (braking)                         speed += BRAKING * dt;
  else if (gas > 0.05f && speed < maxS) speed = fminf(maxS, speed + ACCEL * gas * (nitroOn ? 1.8f : 1.0f) * dt);
  else if (gas <= 0.05f)               speed += DECEL * dt;
  if (speed > maxS) speed += (maxS - speed) * clampf(dt * 1.5f, 0, 1);   // bleed off nitro overspeed

  offroad = fabsf(playerX) > 1.0f;
  if (offroad) {
    if (speed > OFFROAD_LIMIT) speed += OFFROAD_DECEL * dt;
    if (speed > MAX_SPEED * 0.1f && (frameNo & 1)) {
      spawn(64 + rndr(-14, 14), 61, rndr(-30, 30), rndr(-25, -8), rndr(0.25f, 0.5f), PK_DUST);
    }
    // roadside obstacles
    for (int k = 0; k < 2; k++) {
      uint8_t id = ps.spr[k] & 0x7F;
      if (!id || !SPRITES[id].solid) continue;
      float off = ps.sprX[k] / 10.0f;
      float w = SPRITES[id].w * SPRITES[id].unit / ROAD_W;
      float cx = off + (off > 0 ? w * 0.5f : -w * 0.5f);
      if (fabsf(playerX - cx) < (PLAYER_W + w) * 0.5f * 0.7f) {
        if (speed > MAX_SPEED * 0.25f) {
          crash(MAX_SPEED / 6, (cx - playerX) * 40);
          if (interactive) popup("OUCH");
        } else {
          speed = MAX_SPEED / 8;
        }
        position = wrapZ(pIdx * SEG_LEN - playerZ - 1.0f);
        break;
      }
    }
  }
  if (braking && speed > MAX_SPEED * 0.55f && (frameNo % 3 == 0))
    spawn(64 + (rnd() & 1 ? 11 : -11), 61, rndr(-8, 8), rndr(-20, -10), 0.5f, PK_SMOKE);

  playerX = clampf(playerX, -2.4f, 2.4f);
  speed = clampf(speed, 0, MAX_SPEED * NITRO_MULT);

  position = wrapZ(position + speed * dt);
  float moved = speed * dt;
  distance += moved;
  if (interactive) scoreF += moved * 0.01f;

  // pickups
  if (interactive) {
    const float pz = position + playerZ;
    for (int i = 0; i < N_PICKUPS; i++) {
      Pickup& p = pickups[i];
      if (p.taken) continue;
      float dz = loopDelta(pz, p.seg * SEG_LEN + SEG_LEN * 0.5f);
      if (fabsf(dz) < SEG_LEN * 0.8f && fabsf(playerX - p.x10 / 10.0f) < 0.45f) {
        p.taken = 1;
        nitro = clampf(nitro + 0.4f, 0, 1);
        scoreF += 100;
        events |= EV_PICKUP;
        popup("+NITRO");
      }
    }
  }

  // segments crossed this frame (checkpoints / zones)
  int nowSeg = segIndex(position + playerZ);
  int guard = 0;
  while (prevSeg != nowSeg && guard++ < 50) {
    prevSeg = (prevSeg + 1) % nSegs;
    crossSegment(prevSeg, interactive);
    if (prevSeg == START_SEG && interactive) resetPickups();
  }
  prevSeg = nowSeg;

  if (interactive) score = (uint32_t)scoreF;
}

static void autopilot(Input& in) {
  // pick a lane free of traffic ahead, steer towards it, lift in sharp bends
  const float pz = position + playerZ;
  for (int i = 0; i < N_CARS; i++) {
    float d = loopDelta(pz, cars[i].z);
    if (d > 0 && d < SEG_LEN * 10 && fabsf(cars[i].x - apTarget) < 0.5f) {
      apTarget = LANES[(rnd() % 3)];
    }
  }
  const Segment& s = segs[segIndex(pz + SEG_LEN * 4)];
  float err = apTarget - playerX + s.curve * 0.12f;
  in.steer = clampf(err * 3.0f, -1, 1);
  in.gas = (fabsf(s.curve) > 4.5f && speed > MAX_SPEED * 0.75f) ? 0.0f : 0.85f;
  in.brake = false; in.nitro = false;
}

static void gameOver() {
  state = ST_GAMEOVER; stateT = 0;
  events |= EV_GAMEOVER;
  if (score > best) {
    best = score; newRecord = true;
    events |= EV_RECORD;
    if (onNewBest) onNewBest(best);
  }
}

static void update(float dt, const Input& inRaw) {
  if (dt > 0.05f) dt = 0.05f;
  frameNo++;
  animT += dt; stateT += dt;
  Input in = inRaw;
  padConnected = in.connected;
  bool gasEdge = in.gas > 0.5f && !prevGas;
  prevGas = in.gas > 0.5f;

  switch (state) {
    case ST_TITLE: {
      Input ap; autopilot(ap);
      updatePlayer(dt, ap, false);
      updateCars(dt, false);
      checkCars(false);
      if ((in.startPressed || gasEdge) && stateT > 0.5f) beginCountdown();
      break;
    }
    case ST_COUNTDOWN: {
      int before = (int)ceilf(countdown);
      countdown -= dt;
      int after = (int)ceilf(countdown);
      updateCars(dt, false);
      if (after != before && after > 0) events |= EV_BEEP;
      if (countdown <= 0) { state = ST_RACE; stateT = 0; events |= EV_GO; message("GO!", ZONE_NAMES[curZone], 1.5f); }
      break;
    }
    case ST_RACE: {
      if (in.startPressed) { state = ST_PAUSED; pausedByDisconnect = false; break; }
      if (!in.connected) { state = ST_PAUSED; pausedByDisconnect = true; break; }
      updatePlayer(dt, in, true);
      updateCars(dt, true);
      checkCars(true);
      timeLeft -= dt;
      if (timeLeft <= 0) { timeLeft = 0; gameOver(); }
      break;
    }
    case ST_PAUSED:
      if (in.connected && (in.startPressed || (pausedByDisconnect && gasEdge))) { state = ST_RACE; }
      break;
    case ST_GAMEOVER: {
      Input coast; coast.steer = 0; coast.gas = 0; coast.brake = speed > 0;
      updatePlayer(dt, coast, false);
      updateCars(dt, false);
      if (stateT > 1.5f && (in.startPressed || gasEdge)) beginCountdown();
      if (stateT > 30.0f) toTitle();
      break;
    }
  }

  // effects
  if (state != ST_PAUSED) {
    if (shakeT > 0) shakeT -= dt;
    if (flashT > 0) flashT -= dt;
    if (msgT > 0) msgT -= dt;
    if (timeBonusT > 0) timeBonusT -= dt;
    if (popT > 0) popT -= dt;
    float segsMoved = speed * dt / SEG_LEN;
    bgOff += segs[segIndex(position + playerZ)].curve * segsMoved * 0.12f;
    for (int i = 0; i < N_PART; i++) {
      Particle& p = parts[i];
      if (p.life <= 0) continue;
      p.life -= dt; p.x += p.vx * dt; p.y += p.vy * dt;
      if (p.kind == PK_SPARK) p.vy += 220 * dt;
    }
  }
}

// ============================================================ rendering =====
struct SegScr { float x1, y1, s1, x2, y2, s2; int16_t clip; uint8_t vis; };
static SegScr scr[DRAW_DIST];

static void drawBackground() {
  // stars
  const int so = (int)(bgOff * 0.25f);
  static const uint8_t STARS[][2] = {
    {3, 4}, {17, 12}, {29, 2}, {41, 9}, {55, 5}, {70, 14}, {83, 3}, {97, 10}, {110, 6}, {121, 15},
    {135, 4}, {149, 11}, {160, 2}, {172, 8}, {188, 13}, {199, 3}, {214, 9}, {226, 5}, {240, 12}, {251, 7},
    {9, 17}, {64, 18}, {128, 17}, {180, 18}, {232, 16}, {47, 1}, {104, 1}, {158, 16}};
  for (unsigned i = 0; i < sizeof(STARS) / 2; i++) {
    if (((i + (frameNo >> 3)) % 11) == 0) continue;      // twinkle
    int x = (STARS[i][0] - so) & 255;
    if (x < SCR_W) gfx::pset(x, STARS[i][1]);
  }
  // crescent moon
  int mx = (200 - so) & 255;
  if (mx < SCR_W + 8) {
    int x = mx > 200 ? mx - 256 : mx;
    gfx::disc(x, 8, 5, 16);
    gfx::disc(x + 3, 6, 5, 0);
  }
  // far mountains with snowy tops
  const int mo = (int)(bgOff * 0.5f);
  for (int x = 0; x < SCR_W; x++) {
    int h = mtn[(x + mo) & 255];
    int top = HORIZON - h;
    for (int y = top + 1; y < HORIZON; y++) gfx::pput(x, y, gfx::dith(x, y, (y - top < 2 && h > 13) ? 6 : 2));
    gfx::pset(x, top);
  }
  // near layer depends on the zone we're in
  const int no = (int)bgOff;
  const uint8_t* L = nearLayer[curZone];
  int prevTop = -1;
  for (int x = 0; x < SCR_W; x++) {
    int i = (x + no) & 255;
    int h = L[i];
    int top = HORIZON - h;
    for (int y = top; y < HORIZON; y++) gfx::pclr(x, y);
    gfx::pset(x, top);
    if (prevTop >= 0 && prevTop != top) gfx::vline(x - (prevTop < top ? 1 : 0), imin(prevTop, top), imax(prevTop, top));
    prevTop = top;
    if (curZone == Z_CITY) {
      for (int y = top + 2; y < HORIZON - 1; y += 2)
        if ((i & 1) && ((i * 7 + y * 13) % 5) == 0) gfx::pset(x, y);   // lit windows
    }
  }
}

static void drawRoadRow(int y, float cx, float w, int segIdx) {
  const Segment& s = segs[segIdx];
  const int band = (segIdx / RUMBLE_LEN) & 1;
  const int ground = GROUND[s.zone][band];
  const float r = w * 0.14f + 0.5f;
  const int l0 = (int)(cx - w), r0 = (int)(cx + w);
  if ((unsigned)y < SCR_H) { roadL[y] = (int16_t)(l0 - (int)r); roadR[y] = (int16_t)(r0 + (int)r); }
  gfx::hspan(0, l0 - (int)r - 1, y, ground);
  gfx::hspan(r0 + (int)r + 1, SCR_W - 1, y, ground);
  // rumble strips
  gfx::hspan(l0 - (int)r, l0 - 1, y, band ? 16 : 7);
  gfx::hspan(r0 + 1, r0 + (int)r, y, band ? 16 : 7);
  // asphalt
  if (s.flags & SF_START) {
    // chequered start line
    int sq = imax(1, (int)(w / 6));
    for (int x = imax(0, l0); x <= imin(SCR_W - 1, r0); x++)
      gfx::pput(x, y, (((x - l0) / sq) + (y / imax(1, sq / 2))) & 1);
    return;
  }
  gfx::hspan(l0, r0, y, 0);
  if (!band) {
    float lw = w / 26.0f;
    int half = (int)(lw * 0.5f);
    for (int k = -1; k <= 1; k += 2) {
      int lx = (int)(cx + k * w / 3.0f);
      gfx::hspan(lx - half, lx + half, y, 16);
    }
  }
}

static void drawBanner(const SegScr& o, const Segment& s) {
  const float sc = o.s1;
  const int xl = (int)(o.x1 - sc * 1.25f * ROAD_W);
  const int xr = (int)(o.x1 + sc * 1.25f * ROAD_W);
  const int yg = (int)o.y1;
  const int yt = (int)(o.y1 - sc * 1700.0f);
  const int yb = (int)(o.y1 - sc * 1150.0f);
  const int pw = imax(1, (int)(sc * 120.0f));
  const int clip = o.clip;
  for (int y = imax(0, yt); y < imin(yg, clip); y++) {
    gfx::hspan(xl - pw, xl, y, 16);
    gfx::hspan(xr, xr + pw, y, 16);
  }
  for (int y = imax(0, yt); y < imin(yb, clip); y++) {
    bool edge = (y == yt || y == yb - 1);
    if (edge) { gfx::hspan(xl, xr, y, 16); continue; }
    gfx::hspan(xl + 1, xr - 1, y, 0);
    if (s.flags & SF_START) {
      int sq = imax(1, (yb - yt) / 3);
      for (int x = imax(0, xl + 1); x < imin(SCR_W, xr); x++)
        if ((((x - xl) / sq) + ((y - yt) / sq)) & 1) gfx::pset(x, y);
    }
  }
  if (!(s.flags & SF_START) && yb - yt >= 8 && yb < clip) {
    const char* t = (xr - xl > 44) ? "CHECKPOINT" : "CP";
    int tw = gfx::textWidth(t);
    if (tw < xr - xl - 2) gfx::text((xl + xr - tw) / 2, (yt + yb) / 2 - 2, t);
  }
}

static void drawCarSprite(const Car& c, float relZ, const SegScr& o, float pct, float focal) {
  const Sprite& s = SPRITES[c.sprite];
  float sc = focal / relZ;
  float x = lerpf(o.x1, o.x2, pct) + sc * c.x * ROAD_W;
  float y = lerpf(o.y1, o.y2, pct);
  int w = (int)(s.w * s.unit * sc + 0.5f), h = (int)(s.h * s.unit * sc + 0.5f);
  if (w < 2 || h < 1) return;
  gfx::lightsOn = c.brakeT > 0 ? 1 : 0;
  gfx::blitScaled(s, (int)(x - w * 0.5f), (int)(y - h + 0.5f), w, h, o.clip);
}

static void renderWorld(float focal) {
  const int baseIdx = segIndex(position);
  const float basePct = (position - floorf(position / SEG_LEN) * SEG_LEN) / SEG_LEN;
  const float camY = roadHeightAt(position + playerZ) + CAM_H;
  const float camX = playerX * ROAD_W;
  float x = 0, dx = -(segs[baseIdx].curve * basePct);
  int maxy = SCR_H;
  for (int y = 0; y < SCR_H; y++) { roadL[y] = SCR_W; roadR[y] = -1; }

  // fill below the horizon with ground so dips never show holes
  for (int y = HORIZON; y < SCR_H; y++) gfx::hspan(0, SCR_W - 1, y, GROUND[curZone][0]);

  for (int n = 0; n < DRAW_DIST; n++) {
    const int i = (baseIdx + n) % nSegs;
    const Segment& s = segs[i];
    const Segment& s2 = segs[(i + 1) % nSegs];
    SegScr& o = scr[n];
    const float z1 = (n - basePct) * SEG_LEN, z2 = z1 + SEG_LEN;
    o.clip = (int16_t)maxy;
    o.vis = 0;
    if (z1 < 60.0f) { x += dx; dx += s.curve; continue; }
    o.s1 = focal / z1; o.s2 = focal / z2;
    o.x1 = 64.0f + o.s1 * (x - camX);
    o.x2 = 64.0f + o.s2 * (x + dx - camX);
    o.y1 = HORIZON - o.s1 * (s.y - camY);
    o.y2 = HORIZON - o.s2 * (s2.y - camY);
    o.vis = 1;
    x += dx; dx += s.curve;

    int ya = (int)ceilf(o.y2), yb = (int)ceilf(o.y1) - 1;
    if (yb >= maxy) yb = maxy - 1;
    if (ya < 0) ya = 0;
    if (ya > yb) continue;
    const float dy = o.y1 - o.y2;
    for (int y = ya; y <= yb; y++) {
      float t = dy > 0.001f ? (y - o.y2) / dy : 1.0f;
      float cx = o.x2 + (o.x1 - o.x2) * t;
      float w = (o.s2 + (o.s1 - o.s2) * t) * ROAD_W;
      drawRoadRow(y, cx, w, i);
    }
    if (ya < maxy) maxy = ya;
  }

  // ---- sprites, far to near
  struct CarRef { int8_t n; uint8_t idx; float relZ, pct; };
  CarRef refs[N_CARS];
  int nRefs = 0;
  for (int i = 0; i < N_CARS; i++) {
    float relZ = loopDelta(position, cars[i].z);
    if (relZ < 250.0f || relZ >= (SPRITE_DIST - 1) * SEG_LEN) continue;
    float f = relZ / SEG_LEN + basePct;
    int n = (int)f;
    refs[nRefs++] = {(int8_t)n, (uint8_t)i, relZ, f - n};
  }
  const int pBase = baseIdx;
  for (int n = SPRITE_DIST - 1; n >= 1; n--) {
    const SegScr& o = scr[n];
    if (!o.vis) continue;
    const int i = (pBase + n) % nSegs;
    const Segment& s = segs[i];
    for (int k = 0; k < 2; k++) {
      uint8_t raw = s.spr[k];
      uint8_t id = raw & 0x7F;
      if (!id) continue;
      const Sprite& sp = SPRITES[id];
      float off = s.sprX[k] / 10.0f;
      float sx = o.x1 + o.s1 * off * ROAD_W;
      int w = (int)(sp.w * sp.unit * o.s1 + 0.5f), h = (int)(sp.h * sp.unit * o.s1 + 0.5f);
      if (w < 1 || h < 2) continue;
      int left = off < 0 ? (int)(sx - w) : (int)sx;
      if (left > SCR_W || left + w < 0) continue;
      gfx::lightsOn = 1;
      gfx::blitScaled(sp, left, (int)(o.y1 - h + 0.5f), w, h, o.clip, raw & SPR_FLIP);
    }
    if (s.flags & SF_CHECKPOINT) drawBanner(o, s);
    for (int p = 0; p < N_PICKUPS; p++) {
      if (pickups[p].taken || pickups[p].seg != i) continue;
      const Sprite& sp = SPRITES[SPR_NITRO];
      int w = (int)(sp.w * sp.unit * o.s1 + 0.5f), h = (int)(sp.h * sp.unit * o.s1 + 0.5f);
      if (w < 2) continue;
      float sx = o.x1 + o.s1 * (pickups[p].x10 / 10.0f) * ROAD_W;
      int bob = (int)(sinf(animT * 6 + p) * h * 0.15f);
      gfx::blitScaled(sp, (int)(sx - w * 0.5f), (int)(o.y1 - h * 1.3f) + bob, w, h, o.clip);
    }
    for (int r = 0; r < nRefs; r++) {
      if (refs[r].n != n) continue;
      drawCarSprite(cars[refs[r].idx], refs[r].relZ, o, refs[r].pct, focal);
    }
  }
}

static void drawPlayer() {
  const Sprite& s = SPRITES[SPR_CAR_SPORT];
  float speedPct = speed / MAX_SPEED;
  int bounce = 0;
  if (state == ST_RACE || state == ST_TITLE) {
    if (offroad && speed > 100) bounce = (frameNo & 1);
    else if (speedPct > 0.3f && (rnd() % 100) < 12) bounce = 1;
  }
  gfx::lightsOn = braking ? 1 : 0;
  gfx::treadPhase = (uint8_t)((int)(distance / 90.0f) & 1);
  int x = 64 - s.w / 2;
  int y = SCR_H - s.h - bounce;
  gfx::blit(s, x, y, steerSm * 2.5f);
  if (nitroOn) {
    for (int k = -1; k <= 1; k += 2) {
      int ex = 64 + k * 5, ey = y + s.h - 3;
      int r = 1 + (int)(rnd() % 2);
      gfx::disc(ex, ey + 1, r + 1, 0);
      gfx::disc(ex, ey + 1, r, 16);
      if (rnd() & 1) gfx::pset(ex + (int)(rnd() % 3) - 1, ey + 3);
    }
  }
}

static void drawParticles() {
  for (int i = 0; i < N_PART; i++) {
    const Particle& p = parts[i];
    if (p.life <= 0) continue;
    int x = (int)p.x, y = (int)p.y;
    switch (p.kind) {
      case PK_SPARK: gfx::pset(x, y); gfx::pset(x + 1, y); break;
      case PK_DUST:  gfx::pput(x, y, true); gfx::pput(x + 1, y + 1, true); gfx::pclr(x + 1, y); break;
      case PK_SMOKE: {
        int r = p.life > 0.35f ? 1 : 2;
        for (int yy = -r; yy <= r; yy++)
          for (int xx = -r; xx <= r; xx++)
            if (xx * xx + yy * yy <= r * r && ((x + xx + y + yy) & 1)) gfx::pset(x + xx, y + yy);
        break;
      }
    }
  }
}

static void drawSpeedLines() {
  float k = nitroBlend;
  if (speed > MAX_SPEED * 0.92f) k = k > 0.4f ? k : 0.4f;
  if (k < 0.15f) return;
  int n = (int)(k * 7);
  for (int i = 0; i < n; i++) {
    float a = rndf() * 2 * kPI;
    float ca = cosf(a), sa = sinf(a) * 0.6f;
    if (sa > 0.05f && fabsf(ca) < 0.85f) continue;       // keep clear of the road and car
    float r0 = rndr(40, 60), r1 = r0 + rndr(10, 22);
    gfx::line((int)(64 + ca * r0), (int)(HORIZON + sa * r0), (int)(64 + ca * r1), (int)(HORIZON + sa * r1), true);
  }
}

static void drawHud() {
  char b[24];
  // time
  gfx::textOutlined(2, 1, "TIME", 1);
  int t = (int)ceilf(timeLeft);
  snprintf(b, sizeof(b), "%d", t);
  if (!(timeLeft < 10 && state == ST_RACE && ((frameNo >> 2) & 1))) gfx::textOutlined(2, 8, b, 2);
  if (timeBonusT > 0) {                       // checkpoint time bonus, next to the clock
    char tb[8];
    snprintf(tb, sizeof(tb), "+%d", timeBonus);
    gfx::textOutlined(4 + gfx::textWidth(b, 2), 11, tb, 1);
  }
  // speed
  snprintf(b, sizeof(b), "%d", kmh());
  gfx::textRight(126, 1, b, 2);
  gfx::textRight(126, 13, "KM/H", 1);
  // score
  snprintf(b, sizeof(b), "%06u", (unsigned)score);
  gfx::textCentered(1, b, 1);
  // nitro gauge
  const int gx = 44, gy = 8, gw = 40;
  gfx::fillRect(gx - 1, gy - 1, gw + 2, 6, 0);
  gfx::rect(gx, gy, gw, 4);
  int fill = (int)((gw - 2) * nitro + 0.5f);
  if (fill > 0) gfx::fillRect(gx + 1, gy + 1, fill, 2, nitroOn && (frameNo & 1) ? 8 : 16);
}

// Text on a solid black plate - readable over any scenery.
static void plate(int y, const char* t, int scale) {
  int w = gfx::textWidth(t, scale);
  int x = (SCR_W - w) / 2;
  gfx::fillRect(x - 3, y - 2, w + 6, 5 * scale + 4, 0);
  gfx::hspan(x - 2, x + w + 1, y - 2, 16);
  gfx::hspan(x - 2, x + w + 1, y + 5 * scale + 1, 16);
  gfx::text(x, y, t, scale);
}

// Free pixels between the screen edge and the road over rows y0..y1.
static int freeLeft(int y0, int y1) {
  int m = SCR_W;
  for (int y = y0; y <= y1 && y < SCR_H; y++) m = imin(m, roadL[y]);
  return imax(0, m);
}
static int freeRight(int y0, int y1) {
  int m = SCR_W;
  for (int y = y0; y <= y1 && y < SCR_H; y++) m = imin(m, SCR_W - 1 - roadR[y]);
  return imax(0, m);
}

// Short in-race messages, drawn as small labels beside the road (never over it).
// The side is picked from where the road actually is on screen this frame.
static void drawToasts() {
  const char* lines[3];
  bool inv[3];
  int n = 0;
  if (msgT > 0 && msg1[0]) {
    lines[n] = msg1; inv[n++] = true;               // headline: white label
    if (msg2[0]) { lines[n] = msg2; inv[n++] = false; }
  }
  if (popT > 0 && pop[0]) { lines[n] = pop; inv[n++] = false; }
  if (!n) { toastSide = 0; return; }

  const int Y0 = 21, STEP = 9, MARGIN = 3;
  auto need = [&](int count) -> int {
    int w = 0;
    for (int i = 0; i < count; i++) w = imax(w, gfx::textWidth(lines[i]) + 6);
    return w + MARGIN;
  };
  auto room = [&](int side, int count) -> int {
    int y0 = Y0 - 2, y1 = Y0 - 2 + count * STEP - 1;
    return side < 0 ? freeLeft(y0, y1) : freeRight(y0, y1);
  };

  // stay on the current side while it fits; otherwise move to the roomier side
  int fl = room(-1, n), fr = room(1, n);
  if (toastSide == 0) toastSide = fl >= fr ? -1 : 1;
  else {
    int cur = toastSide < 0 ? fl : fr, oth = toastSide < 0 ? fr : fl;
    if (cur < need(n) && oth > cur + 4) toastSide = -toastSide;
  }
  // too tight (wide road / hill crest)? drop the least important lines
  while (n > 1 && room(toastSide, n) < need(n)) {
    if (n == 3) { lines[1] = lines[2]; inv[1] = inv[2]; }   // keep headline + popup
    n--;
  }

  for (int i = 0; i < n; i++) {
    const int w = gfx::textWidth(lines[i]) + 6;
    const int x = toastSide < 0 ? 1 : SCR_W - 1 - w;
    const int y = Y0 + i * STEP;
    if (inv[i]) {
      gfx::fillRect(x, y - 2, w, 9, 16);
      gfx::text(x + 3, y, lines[i], 1, false);
    } else {
      gfx::fillRect(x, y - 2, w, 9, 0);
      gfx::rect(x, y - 2, w, 9);
      gfx::text(x + 3, y, lines[i], 1, true);
    }
  }
}

static void drawBox(int y, int h) {
  gfx::fillRect(10, y, 108, h, 0);
  gfx::rect(10, y, 108, h);
  gfx::rect(12, y + 2, 104, h - 4);
}

static void render() {
  gfx::clear();
  const float focal = BASE_FOCAL * (1.0f - 0.1f * nitroBlend);
  drawBackground();
  renderWorld(focal);
  drawParticles();
  drawPlayer();
  if (state == ST_RACE) drawSpeedLines();

  if (shakeT > 0 && state != ST_PAUSED) {
    int a = shakeT > 0.25f ? 2 : 1;
    gfx::shift((int)(rnd() % (2 * a + 1)) - a, (int)(rnd() % 3) - 1);
  } else if (offroad && speed > MAX_SPEED * 0.15f && state == ST_RACE) {
    gfx::shift(0, (frameNo & 1) ? 1 : 0);
  }
  if (flashT > 0) gfx::invert();

  char b[48];
  switch (state) {
    case ST_TITLE: {
      // logo plate with speed stripes
      gfx::fillRect(8, 1, 112, 36, 0);
      gfx::rect(8, 1, 112, 36);
      for (int k = 0; k < 3; k++) {
        gfx::hspan(11 + k * 4, 30 - k * 2, 24 + k * 4, 16);
        gfx::hspan(98 + k * 2, 116 - k * 4, 24 + k * 4, 16);
      }
      gfx::text((SCR_W - gfx::textWidth("TURBO", 3)) / 2, 4, "TURBO", 3);
      gfx::text((SCR_W - gfx::textWidth("RUSH", 3)) / 2, 20, "RUSH", 3);
      int phase = ((int)(stateT / 2.5f)) % 3;
      const char* line = b;
      if (phase == 0) line = ((frameNo >> 3) & 1) ? "PRESS GAS TO START" : "";
      else if (phase == 1) snprintf(b, sizeof(b), "BEST %06u", (unsigned)best);
      else if (info[0]) snprintf(b, sizeof(b), "%s", info);
      else line = "PRESS GAS TO START";
      if (line[0]) plate(43, line, 1);
      break;
    }
    case ST_COUNTDOWN: {
      drawHud();
      int c = (int)ceilf(countdown);
      snprintf(b, sizeof(b), "%d", c);
      gfx::textCentered(18, b, 4);
      break;
    }
    case ST_RACE:
      drawHud();
      break;
    case ST_PAUSED:
      drawHud();
      drawBox(18, 24);
      if (pausedByDisconnect) {
        if (padConnected) {
          gfx::textCentered(22, "PAD CONNECTED", 1);
          gfx::textCentered(31, "PRESS GAS TO GO", 1);
        } else {
          gfx::textCentered(22, "NO CONTROLLER", 1);
          gfx::textCentered(31, info[0] ? info : "CONNECT A PAD", 1);
        }
      } else {
        gfx::textCentered(22, "PAUSED", 2);
        gfx::textCentered(34, "START = RESUME", 1);
      }
      break;
    case ST_GAMEOVER: {
      drawBox(10, 47);
      gfx::textCentered(15, "TIME UP!", 2);
      snprintf(b, sizeof(b), "SCORE %06u", (unsigned)score);
      gfx::textCentered(29, b, 1);
      if (newRecord) { if ((frameNo >> 2) & 1) gfx::textCentered(37, "NEW RECORD!", 1); }
      else { snprintf(b, sizeof(b), "BEST  %06u", (unsigned)best); gfx::textCentered(37, b, 1); }
      if (stateT > 1.5f && ((frameNo >> 3) & 1)) gfx::textCentered(47, "GAS = RETRY", 1);
      break;
    }
  }

  if (state == ST_RACE) drawToasts();
}

// ============================================================ telemetry =====
// "t,<kmh>,<time x10>,<score>,<nitro %>,<state>,<lap>,<flags>"
static int telemetry(char* buf, int n) {
  int flags = (nitroOn ? 1 : 0) | (braking ? 2 : 0) | (offroad ? 4 : 0) | (newRecord ? 8 : 0);
  return snprintf(buf, n, "t,%d,%d,%u,%d,%d,%d,%d,%u", kmh(), (int)(timeLeft * 10), (unsigned)score,
                  (int)(nitro * 100), (int)state, lap, flags, (unsigned)best);
}

}  // namespace game
