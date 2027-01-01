#include "flow.h"
#include "gfx.h"
#include <math.h>

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float rnd01() { return (float)esp_random() / 4294967296.0f; }

// --- tilt -------------------------------------------------------------------
static const float DEAD = 0.04f;       // g: 2.3 degrees, more than it drifts by
static const float FULL = 0.34f;       // g: 20 degrees is as hard as it runs
static const float STILL_G = 0.02f;    // put down, not held in a hand
static const float STILL_S = 20.0f;    // for this long: that is level from now on
static const float LEARN_G = 0.15f;    // 9 degrees, enough to tell a direction

// Which way the reading moves when the right side goes down. The default is the
// GY-291 on the carrier board, seen from the front (USB at the back): its Y
// arrow points right, and an axis that dips reads negative.
static float gDir[3] = { 0.0f, -1.0f, 0.0f };
static float gLp[3], gRef[3], gAnchor[3];
static float gSeen = 0, gStill = 0, gTilt = 0;
static const float SETTLE_S = 0.8f;    // then the first reference is taken

void flowSetDir(const int8_t d[3]) {
  const float n = sqrtf((float)(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
  if (n < 90.0f || n > 110.0f) return;
  for (int i = 0; i < 3; i++) gDir[i] = d[i] / n;
}
void flowGetDir(int8_t d[3]) {
  for (int i = 0; i < 3; i++) d[i] = (int8_t)lroundf(gDir[i] * 100.0f);
}

bool flowSetLevel() {
  if (gSeen < SETTLE_S) return false;
  for (int i = 0; i < 3; i++) gRef[i] = gLp[i];
  gStill = 0;
  return true;
}

bool flowLearnRight() {
  if (gSeen < SETTLE_S) return false;
  float d[3], n = 0;
  for (int i = 0; i < 3; i++) { d[i] = gLp[i] - gRef[i]; n += d[i] * d[i]; }
  n = sqrtf(n);
  if (n < LEARN_G) return false;
  for (int i = 0; i < 3; i++) gDir[i] = d[i] / n;
  return true;
}

void flowSense(const float* g, float dt) {
  if (!g) { gSeen = 0; gTilt = 0; return; }        // starts afresh when it is back
  // Only gravity tells which way is down. A knock or a jolt adds to it, and
  // then the total is no longer 1 g.
  const float mag = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
  if (fabsf(mag - 1.0f) > 0.3f) return;
  if (gSeen <= 0) for (int i = 0; i < 3; i++) gLp[i] = gAnchor[i] = g[i];
  const float a = dt / (0.15f + dt);
  bool moved = false;
  for (int i = 0; i < 3; i++) {
    gLp[i] += (g[i] - gLp[i]) * a;
    if (fabsf(gLp[i] - gAnchor[i]) > STILL_G) moved = true;
  }
  if (gSeen < SETTLE_S) {
    gSeen += dt;
    for (int i = 0; i < 3; i++) gRef[i] = gAnchor[i] = gLp[i];
    gStill = 0; gTilt = 0;
    return;
  }
  if (moved) {
    for (int i = 0; i < 3; i++) gAnchor[i] = gLp[i];
    gStill = 0;
  } else if ((gStill += dt) >= STILL_S) {
    flowSetLevel();
  }
  float t = 0;
  for (int i = 0; i < 3; i++) t += (gLp[i] - gRef[i]) * gDir[i];
  const float m = clampf((fabsf(t) - DEAD) / (FULL - DEAD), 0.0f, 1.0f);
  gTilt = t < 0 ? -m : m;
}

// --- water ------------------------------------------------------------------
// It has weight: it is slow to start and swings back past the middle once or
// twice when the tank is set level again.
static const float FLOW_MAX = 42.0f;   // px/s; a neon cruises at 14
static const float OMEGA = 2.4f, ZETA = 0.42f;
static float gU = 0, gV = 0, gForce = 0, gForceT = 0;

// It turns back on itself before the glass, so nothing is pinned to a pane.
static const float TURN_X0 = 36.0f, TURN_X1 = 204.0f, TURN_W = 34.0f;

void flowForce(float level, float secs) {
  gForce = clampf(level, -1.0f, 1.0f);
  gForceT = secs;
}

struct Mote { float x, y, k; };
static const int N_MOTE = 22;
static Mote gMote[N_MOTE];
static bool gMotes = false;

void flowStep(float dt) {
  float want = gTilt;
  if (gForceT > 0) { gForceT -= dt; want = gForce; }
  gV += ((want - gU) * OMEGA * OMEGA - 2.0f * ZETA * OMEGA * gV) * dt;
  gU = clampf(gU + gV * dt, -1.4f, 1.4f);
  if (want == 0 && fabsf(gU) < 0.004f && fabsf(gV) < 0.01f) gU = gV = 0;
  if (gU == 0) return;

  if (!gMotes) {
    gMotes = true;
    for (int i = 0; i < N_MOTE; i++)
      gMote[i] = { 14.0f + rnd01() * 212.0f, 26.0f + rnd01() * 170.0f, 0.7f + rnd01() * 0.6f };
  }
  for (int i = 0; i < N_MOTE; i++) {
    Mote& m = gMote[i];
    m.x += gU * FLOW_MAX * 1.5f * m.k * dt;
    if (m.x < 12.0f || m.x > 228.0f) {             // leaves one side, enters the other
      m.x = m.x < 12.0f ? 228.0f : 12.0f;
      m.y = 26.0f + rnd01() * 170.0f;
    }
  }
}

float flowLevel() { return gU; }

float flowAt(float x, float y) {
  if (gU == 0) return 0;
  const float room = gU > 0 ? TURN_X1 - x : x - TURN_X0;
  const float side = clampf(room * (1.0f / TURN_W), 0.0f, 1.0f);
  const float bed = 1.0f - 0.55f * clampf((y - 150.0f) * (1.0f / 60.0f), 0.0f, 1.0f);
  return gU * FLOW_MAX * side * bed;
}

void flowDraw() {
  const float s = fabsf(gU);
  if (s < 0.08f || !gMotes) return;
  const uint16_t c = rgb565(150, 205, 225);
  const int peak = (int)(clampf((s - 0.08f) * 1.6f, 0.0f, 1.0f) * 19.0f + 0.5f);   // of 32
  const int len = 2 + (int)(s * 7.0f);
  for (int i = 0; i < N_MOTE; i++) {
    const Mote& m = gMote[i];
    // it comes up out of the dark at one side and goes back into it at the other
    const float edge = clampf(fminf(m.x - 12.0f, 228.0f - m.x) * (1.0f / 24.0f), 0.0f, 1.0f);
    const int x0 = (int)m.x, y = (int)m.y;
    for (int j = 0; j < len; j++) {                // a streak, fading behind it
      const int a = (int)(peak * edge * (len - j) / len);
      if (a > 0) px_blend(gU > 0 ? x0 - j : x0 + j, y, c, a);
    }
  }
}
