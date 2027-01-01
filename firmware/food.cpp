#include "food.h"
#include "flow.h"
#include "gfx.h"
#include <math.h>

struct Pellet { float x, y, vy, ph, wait, rest; };
static const int   MAX_FOOD  = 18;
static const float FOOD_TOP  = 17.0f;            // just under the surface
static const float FOOD_BED  = FB_H - 15.0f;     // inside the lit 220x220
static const float FOOD_REST = 8.0f;             // seconds on the bed, then gone
static Pellet gFood[MAX_FOOD];
static int gN = 0, gEaten = 0;

static inline float rndf(float a, float b) {
  return a + (b - a) * ((float)esp_random() / 4294967296.0f);
}

void foodDrop(int n) {
  const float cx = rndf(80.0f, 160.0f);
  for (int i = 0; i < n && gN < MAX_FOOD; i++)
    gFood[gN++] = { cx + rndf(-45.0f, 45.0f), FOOD_TOP, rndf(13.0f, 21.0f),
                    rndf(0.0f, 6.28f), rndf(0.0f, 0.9f), 0.0f };
}

void foodStep(float dt) {
  for (int i = gN - 1; i >= 0; i--) {
    Pellet& p = gFood[i];
    if (p.wait > 0.0f) { p.wait -= dt; continue; }
    if (p.y < FOOD_BED) {
      p.ph += dt * 2.6f;
      p.x += sinf(p.ph) * 7.0f * dt;
      p.y += p.vy * dt;
      p.x += flowAt(p.x, p.y) * 0.9f * dt;
    } else {
      p.x += flowAt(p.x, p.y) * 0.5f * dt;       // rolls along the bed
      p.rest += dt;
      if (p.rest > FOOD_REST) gFood[i] = gFood[--gN];
    }
  }
}

void foodDraw() {
  const uint16_t body = rgb565(255, 150, 50), hi = rgb565(255, 225, 150);
  for (int i = 0; i < gN; i++) {
    const Pellet& p = gFood[i];
    if (p.wait > 0.0f) continue;
    const float left = FOOD_REST - p.rest;
    const int a = left < 1.0f ? (int)(32.0f * left) : 32;
    const int x = (int)lroundf(p.x), y = (int)lroundf(p.y);
    for (int j = 0; j < 3; j++)
      for (int k = 0; k < 3; k++) {
        const bool corner = (j != 1) && (k != 1);
        px_blend(x - 1 + k, y - 1 + j, body, corner ? a / 3 : a);
      }
    px_blend(x, y - 1, hi, a);
  }
}

int foodCount() { return gN; }
int foodEaten() { return gEaten; }

bool foodNearest(float x, float y, float yLo, float yHi, float* fx, float* fy) {
  float best = 1e9f;
  for (int i = 0; i < gN; i++) {
    const Pellet& p = gFood[i];
    if (p.wait > 0.0f || p.y < yLo || p.y > yHi) continue;
    const float dx = p.x - x, dy = p.y - y, d = dx * dx + dy * dy;
    if (d < best) { best = d; *fx = p.x; *fy = p.y; }
  }
  return best < 1e9f;
}

bool foodBite(float x, float y, float r) {
  for (int i = 0; i < gN; i++) {
    const Pellet& p = gFood[i];
    if (p.wait > 0.0f) continue;
    const float dx = p.x - x, dy = p.y - y;
    if (dx * dx + dy * dy < r * r) { gFood[i] = gFood[--gN]; gEaten++; return true; }
  }
  return false;
}
