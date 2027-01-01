#pragma GCC optimize("O3")
#include "glow.h"
#include "gfx.h"
#include "flow.h"
#include "fastmath.h"

static inline float rnd01() { return (float)esp_random() / 4294967296.0f; }
static inline float rnd(float a, float b) { return a + rnd01() * (b - a); }

struct Fly {
  float x, y, vx, vy;
  float t, dur;                   // t < 0: dark, waiting its turn
  uint8_t peak, hue;
};
struct Spark { float x, y, t, dur; };

static const int N_FLY = 14, N_SPARK = 16;
static Fly   fly[N_FLY];
static Spark spark[N_SPARK];
static int   nextSpark = 0;

// the water inside the black rim, above the bed
static const float X0 = 14.0f, X1 = 226.0f, Y0 = 26.0f, Y1 = 196.0f;

static void light(Fly& f) {
  f.x = rnd(X0, X1);
  f.y = rnd(Y0, Y1);
  f.vx = rnd(-2.5f, 2.5f);
  f.vy = rnd(-2.2f, 1.0f);        // more of them rise than sink
  f.dur = rnd(3.5f, 7.5f);
  f.t = -rnd(0.0f, 3.5f);
  f.peak = (uint8_t)rnd(20, 33);  // of 32
  f.hue = (uint8_t)(esp_random() % 3);
}

void glowInit() {
  for (int i = 0; i < N_FLY; i++) {
    light(fly[i]);
    fly[i].t = rnd(-4.0f, 3.0f);  // not all at once
  }
  for (int i = 0; i < N_SPARK; i++) spark[i].dur = 0;
}

void glowSpark(float x, float y) {
  spark[nextSpark] = { x, y, 0.0f, rnd(0.6f, 1.1f) };
  nextSpark = (nextSpark + 1) % N_SPARK;
}

void glowStep(float dt) {
  for (int i = 0; i < N_FLY; i++) {
    Fly& f = fly[i];
    f.t += dt;
    if (f.t < 0) continue;
    if (f.t >= f.dur) { light(f); continue; }
    f.x += (f.vx + flowAt(f.x, f.y)) * dt;
    f.y += f.vy * dt;
  }
  for (int i = 0; i < N_SPARK; i++) {
    Spark& s = spark[i];
    if (s.dur <= 0) continue;
    s.t += dt;
    s.y += 5.0f * dt;
    s.x += flowAt(s.x, s.y) * dt;
    if (s.t >= s.dur) s.dur = 0;
  }
}

// A soft dot about 4 px across, placed to 1/16 px so that it glides instead of
// stepping from pixel to pixel. Integers: it runs per pixel.
static void dot(float fx, float fy, uint16_t c, int peak) {
  if (peak <= 0) return;
  const int cx = (int)(fx * 16.0f), cy = (int)(fy * 16.0f);
  const int R2 = 42 * 42;
  for (int y = (cy >> 4) - 3; y <= (cy >> 4) + 3; y++)
    for (int x = (cx >> 4) - 3; x <= (cx >> 4) + 3; x++) {
      const int dx = x * 16 + 8 - cx, dy = y * 16 + 8 - cy;
      const int w = R2 - dx * dx - dy * dy;
      if (w <= 0) continue;
      const int k = w * 256 / R2;                 // 0..256
      px_blend(x, y, c, (peak * ((k * k) >> 8)) >> 8);
    }
}

void glowDraw() {
  static const uint16_t HUE[3] = { rgb565(200, 255, 120), rgb565(120, 255, 200), rgb565(140, 220, 255) };
  for (int i = 0; i < N_FLY; i++) {
    const Fly& f = fly[i];
    if (f.t <= 0) continue;
    const float s = fsin(f.t / f.dur * (float)M_PI);
    dot(f.x, f.y, HUE[f.hue], (int)(f.peak * s * s + 0.5f));
  }
  static const uint16_t gold = rgb565(255, 214, 90);
  for (int i = 0; i < N_SPARK; i++) {
    const Spark& s = spark[i];
    if (s.dur > 0) dot(s.x, s.y, gold, (int)(32.0f * (1.0f - s.t / s.dur) + 0.5f));
  }
}
