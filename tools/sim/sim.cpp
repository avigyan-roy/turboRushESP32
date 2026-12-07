// PC simulator for TURBO RUSH: runs the real game code with a scripted
// driver and writes raw 1-bit frames that frames2png.py turns into PNG/GIF.
//   g++ -O2 -std=c++17 -o sim sim.cpp && ./sim frames.bin [seconds]
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include "../../game.h"

static uint8_t buffer[1024];

int main(int argc, char** argv) {
  const char* out = argc > 1 ? argv[1] : "frames.bin";
  float seconds = argc > 2 ? (float)atof(argv[2]) : 40.0f;
  FILE* f = fopen(out, "wb");
  if (!f) return 1;
  gfx::fb = buffer;
  game::setInfo("192.168.1.42");
  game::setBest(12345);
  game::init();
  const float dt = 1.0f / 30.0f;
  int frames = (int)(seconds / dt);
  game::Input in;
  in.connected = true;
  int evCount[16] = {0};
  for (int i = 0; i < frames; i++) {
    float t = i * dt;
    in.startPressed = false;
    in.gas = 0; in.brake = false; in.nitro = false; in.steer = 0;
    if (t > 2.0f && t < 2.1f) in.gas = 1;                 // start from title
    if (t > 6.0f) {
      // a simple driver: follow the road, dodge cars, use nitro on straights
      in.gas = 1;
      const float pz = game::position + game::playerZ;
      const game::Segment& s = game::segs[game::segIndex(pz + game::SEG_LEN * 3)];
      static float lane = 0;
      for (int c = 0; c < game::N_CARS; c++) {
        float d = game::loopDelta(pz, game::cars[c].z);
        if (d > 0 && d < game::SEG_LEN * 9 && fabsf(game::cars[c].x - lane) < 0.55f)
          lane = game::cars[c].x > 0 ? -0.62f : 0.62f;
      }
      float err = lane - game::playerX + s.curve * 0.1f;
      in.steer = game::clampf(err * 3.0f, -1, 1);
      in.nitro = (t > 12 && t < 15) || (t > 30 && t < 33);
      if (t > 20 && t < 21) in.brake = true, in.gas = 0;
      if (t > 24 && t < 26) in.steer = 1;                 // drive off-road on purpose
      if (t > 40 && t < 40.05f) in.startPressed = true;   // pause
      if (t > 42 && t < 42.05f) in.startPressed = true;   // resume
    }
    game::update(dt, in);
    uint16_t ev = game::takeEvents();
    for (int b = 0; b < 16; b++) if (ev & (1 << b)) evCount[b]++;
    game::render();
    fwrite(buffer, 1, 1024, f);
  }
  fclose(f);
  char tel[96];
  game::telemetry(tel, sizeof(tel));
  printf("frames=%d segs=%d trackLen=%.0f telemetry=%s\n", frames, game::nSegs, game::trackLen, tel);
  const char* names[] = {"crash", "checkpoint", "pickup", "nearmiss", "pass", "gameover", "beep", "go", "record", "lap", "bump"};
  for (int b = 0; b < 11; b++) printf("  %s=%d", names[b], evCount[b]);
  printf("\n");
  return 0;
}
