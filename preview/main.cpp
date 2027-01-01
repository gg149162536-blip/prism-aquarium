// Runs the firmware's own simulation and renderer on a PC.
//   preview <seed> stats        feed ten times, print how much gets eaten
//   preview <seed> scare        how far the fish get when startled
//   preview <seed> extras       an hour of bubbles, golden guests and arrivals
//   preview <seed> enter.raw    power-up: the fish swim in; then the golden guest
//   preview <seed> button       bubble bursts, and visitors called one after another
//   preview <seed> button.raw   25 s of both
//   preview <seed> flow         run the current both ways, report where things go
//   preview <seed> tilt.raw     20 s with the tank tilted right, level, left, level
//   preview <seed> <out.raw>    20 s of RGB565 frames with one feed and one scare
#include "Arduino.h"
#include "../firmware/gfx.h"
#include "../firmware/rig.h"
#include "../firmware/sim.h"
#include "../firmware/renderer.h"
#include "../firmware/bubbles.h"
#include "../firmware/plants.h"
#include "../firmware/clione.h"
#include "../firmware/critters.h"
#include "../firmware/visitors.h"
#include "../firmware/fastmath.h"
#include "../firmware/food.h"
#include "../firmware/flow.h"
#include "../firmware/glow.h"
uint32_t gSimUs = 0;
static uint32_t rs = 1;
uint32_t esp_random() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static Sim sim;
static const float DT = 1.0f / 20;

static void step() {
  gSimUs += 50000;
  flowStep(DT); foodStep(DT); bubblesStep(DT); plantsStep(DT); clioneStep(DT);
  glowStep(DT); crittersStep(DT); visitorsStep(DT); stepSim(sim, DT);
}
static void draw() {
  clownfishLure(sim);
  renderBack(0, SCR_H);
  flowDraw(); glowDraw(); clioneDraw(); crittersDraw(); visitorsDraw();
  renderBand(sim, 0, SCR_H, false);
  foodDraw();
  for (int y = 0; y < FB_H; y++) for (int x = 0; x < FB_W; x++)
    if (x < 10 || y < 10 || x >= FB_W - 10 || y >= FB_H - 10) FB[y * FB_W + x] = 0;
}
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  rs = (uint32_t)atoi(argv[1]) * 2654435761u + 1;
  fastMathInit(); allocArtRam(); fbDirtyAll();
  bubblesInit(); plantsInit(); clioneInit(); crittersInit(); glowInit(); visitorsInit();
  if (!buildRigs()) return 3;
  makeSim(sim);
  const bool enter = strstr(argv[2], "enter") != nullptr;
  if (enter || !strcmp(argv[2], "extras")) {
    enterTank(sim, 0);
    FILE* f = enter ? fopen(argv[2], "wb") : nullptr;
    int lastIn = 0, puffs = 0, bad = 0, guests = 0, outside = 0, maxN = 0, prevN = sim.n; float longest = 0, at = 0;
    for (int i = 0; i < (enter ? 1000 : 72000); i++) {
      if (enter && i == 300) callGuest(sim);
      if (enter && i == 700) sendGuest(sim);
      const float p = sim.puffIn;
      step();
      puffs += sim.puffIn > p + 0.25f && sim.puffIn != 0.5f;
      if (sim.n > prevN) { guests++; at = i * DT; }
      if (sim.n < prevN) longest = fmaxf(longest, i * DT - at);
      prevN = sim.n; maxN = sim.n > maxN ? sim.n : maxN;
      for (int j = 0; j < sim.n; j++) {
        const Fish& q = sim.fish[j];
        if (!isfinite(q.x) || !isfinite(q.y) || q.x < -70 || q.x > 310) bad++;
        if (!q.cross && q.enterIn <= 0 && (q.x < 7 || q.x > 233)) outside++;
        if (i < 600 && (q.cross || q.enterIn > 0) && q.cfg != &GOLDEN) lastIn = i;
      }
      if (f) { draw(); if (i % 2 == 0) fwrite(FB, 2, FB_W * FB_H, f); }
    }
    if (f) fclose(f);
    printf("seed %s: all in after %.1f s, %d mouth bubbles, %d golden guests (longest stay %.0f s), at most %d fish, %d at the end, outside %d, bad %d\n",
           argv[1], lastIn * DT, puffs, guests, longest, maxN, sim.n, outside, bad);
    return 0;
  }
  for (int i = 0; i < 200; i++) step();
  if (strstr(argv[2], "button")) {
    FILE* f = strstr(argv[2], ".raw") ? fopen(argv[2], "wb") : nullptr;
    int bad = 0, turn = 0, seen = 0, was = -1; float jump = 0, top = 1e9f, wait = 0, longest = 0;
    float py[MAX_FISH];
    for (int i = 0; i < (f ? 500 : 12000); i++) {
      if (i % 400 == 20) bubbleBurst();
      if (f ? i == 100 || i == 260 || i == 400 : i % 300 == 100) { visitorsCall(turn + 1); turn = (turn + 1) % 3; wait = 0; }
      for (int j = 0; j < sim.n; j++) py[j] = sim.fish[j].y;
      const int n0 = sim.n;
      step();
      wait += DT;
      const int k = visitorState() == 1 ? turn : -1;
      if (k >= 0 && was < 0) { seen++; longest = fmaxf(longest, wait); }
      was = k;
      for (int j = 0; j < sim.n && sim.n == n0; j++) {
        const Fish& q = sim.fish[j];
        if (!isfinite(q.x) || !isfinite(q.y) || q.x < -70 || q.x > 310 || q.y < 0 || q.y > 240) bad++;
        jump = fmaxf(jump, fabsf(q.y - py[j])); top = fminf(top, q.y);
      }
      if (f) { draw(); if (i % 2 == 0) fwrite(FB, 2, FB_W * FB_H, f); }
    }
    if (f) fclose(f);
    printf("seed %s: %d visitors came in, at most %.1f s after the call; fish at most %.1f px up or down a frame, highest at row %.0f, bad %d\n",
           argv[1], seen, longest, jump, top, bad);
    return 0;
  }
  if (!strcmp(argv[2], "stats")) {
    int bad = 0;
    for (int k = 0; k < 10; k++) {
      feedTank(sim, 6);
      for (int i = 0; i < 600; i++) {
        step();
        for (int j = 0; j < sim.n; j++)
          if (!isfinite(sim.fish[j].x) || !isfinite(sim.fish[j].y)) bad++;
      }
    }
    printf("seed %s: fish %d, eaten %d/60, left %d, bad positions %d\n",
           argv[1], sim.n, foodEaten(), foodCount(), bad);
    return 0;
  }
  if (!strcmp(argv[2], "scare")) {
    const char* const NAME[3] = {"left alone", "one tap   ", "two knocks"};
    for (int m = 0; m < 3; m++) {
      // mean speed (px/s) over each 0.2 s, the largest change of any fish's
      // speed from one frame to the next, and how far they have got
      float v[15] = {0}, jump = 0, d06 = 0, d2 = 0; int cnt = 0, bad = 0, still = 0, big = 0;
      for (int k = 0; k < 20; k++) {
        float x0[MAX_FISH], y0[MAX_FISH], px[MAX_FISH], py[MAX_FISH], pv[MAX_FISH], far[MAX_FISH];
        for (int j = 0; j < sim.n; j++) {
          x0[j] = px[j] = sim.fish[j].x; y0[j] = py[j] = sim.fish[j].y; pv[j] = -1; far[j] = 0;
        }
        if (m == 1) tapWater(sim, 20 + (esp_random() % 200), 110);
        if (m == 2) scatterTank(sim);
        for (int i = 0; i < 200; i++) {
          step();
          for (int j = 0; j < sim.n; j++) {
            const Fish& q = sim.fish[j];
            if (!isfinite(q.x) || !isfinite(q.y) || q.x < 0 || q.x > 240) bad++;
            const float s = hypotf(q.x - px[j], q.y - py[j]) / DT, d = hypotf(q.x - x0[j], q.y - y0[j]);
            if (i < 60) {
              v[i / 4] += s / 4; far[j] = fmaxf(far[j], d);
              if (pv[j] >= 0) { const float dv = fabsf(s - pv[j]); jump = fmaxf(jump, dv); big += dv > 40; }
            }
            if (i == 11) d06 += d;
            if (i == 39) d2 += d;
            pv[j] = s; px[j] = q.x; py[j] = q.y;
          }
        }
        for (int j = 0; j < sim.n; j++) { cnt++; still += far[j] < 15; }
      }
      printf("seed %s %s: %.0f px in 0.6 s, %.0f in 2 s, %d%% under 15 px, biggest speed step %.0f (%.2f%% of steps over 40), bad %d\n   px/s:",
             argv[1], NAME[m], d06 / cnt, d2 / cnt, still * 100 / cnt, jump, big * 100.0f / (cnt * 59), bad);
      for (int i = 0; i < 15; i++) printf(" %.0f", v[i] / cnt);
      printf("\n");
    }
    return 0;
  }
  if (!strcmp(argv[2], "flow")) {
    int bad = 0; float lo = 1e9f, hi = -1e9f, mean[3] = {0, 0, 0}; const int e0 = foodEaten();
    for (int k = 0; k < 3; k++) {                 // right, left, and left alone again
      if (k < 2) { flowForce(k ? -1.0f : 1.0f, 20.0f); feedTank(sim, 6); }
      for (int i = 0; i < 400; i++) {
        step(); draw();
        for (int j = 0; j < sim.n; j++) {
          const Fish& q = sim.fish[j];
          if (!isfinite(q.x) || !isfinite(q.y)) bad++;
          lo = fminf(lo, q.x); hi = fmaxf(hi, q.x);
          if (i >= 100) mean[k] += q.x / sim.n / 300;
        }
      }
    }
    printf("seed %s: mean x right %.0f left %.0f calm %.0f, range %.0f..%.0f, eaten %d/12, left %d, flow now %.3f, bad %d\n",
           argv[1], mean[0], mean[1], mean[2], lo, hi, foodEaten() - e0, foodCount(), flowLevel(), bad);
    return 0;
  }
  const bool tilt = strstr(argv[2], "tilt") != nullptr;
  FILE* f = fopen(argv[2], "wb");
  if (!f) return 4;
  for (int i = 0; i < 400; i++) {
    if (tilt && i == 30) flowForce(1.0f, 6.0f);
    if (tilt && i == 210) flowForce(-1.0f, 6.0f);
    if (i == 40) feedTank(sim, 6);
    if (!tilt && i == 330) scatterTank(sim);
    step(); draw();
    if (i % 2 == 0) fwrite(FB, 2, FB_W * FB_H, f);
  }
  fclose(f);
  printf("eaten %d of 6\n", foodEaten());
}
