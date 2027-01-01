#pragma GCC optimize("O3")
#include "flow.h"
#include "bubbles.h"
#include "plants.h"
#include "gfx.h"
#include "fastmath.h"
#include "scenery.h"
#include <string.h>

// ---------------------------------------------------------------------------
// A blade is a column of rows. Nothing here is sampled from a bitmap: the
// shape is a taper, the motion is a sine per row (integers: there are some five
// hundred rows a frame and no FPU), and the colour is two greens - a dim body and a slightly brighter tip.
//
// The palette sits well below the fish - the fish are the light source in the
// prism, the bed only gives the eye a floor - but it has to be bright enough to
// actually be seen. Body green runs 70..96 of 255, tips 110..135: still a
// couple of stops under a lit fish, roughly 3.5x the first pass, which read as
// black on a real panel.
// ---------------------------------------------------------------------------
namespace {

const int P_TOP = 166;              // first row of the bed
const int P_BOT = FB_H - 10;        // last row, inside the prism mask
const int P_X0  = 10;               // left edge inside the mask
const int P_X1  = FB_W - 10;

const int N_BLADE = 11;

struct Blade {
  int32_t  bx;      // base centre column, 1/4096 px like all the lengths here
  int      by;      // base row
  int      h;       // height in rows
  int32_t  w;       // half-width at the base
  int32_t  amp;     // sway amplitude at the tip
  uint32_t k;       // wave number along the height, in turns / 2^32 per row
  uint32_t ph;      // phase, so the blades do not move in lockstep
  int32_t  invH;    // 65536 / h
  uint16_t c;       // body colour
  uint16_t cTip;    // tip colour
};

Blade  gB[N_BLADE];
uint32_t gPh = 0;    // the sway's clock, in turns / 2^32
bool   gInited = false;

}  // namespace

int plantsTop() { return P_TOP; }

void plantsInit() {
  if (gInited) return;
  gInited = true;

  const float span = (float)(P_X1 - P_X0 - 16);
  for (int i = 0; i < N_BLADE; i++) {
    Blade& b = gB[i];
    // even spacing plus a jitter, so the bed reads as grown rather than planted
    const float bx = (float)P_X0 + 8.0f + span * (float)i / (float)(N_BLADE - 1)
         + (float)(int)(esp_random() % 11) - 5.0f;
    b.by  = P_BOT - 1 - (int)(esp_random() % 4);
    b.h   = 34 + (int)(esp_random() % 30);
    b.bx   = (int32_t)(bx * 4096.0f);
    b.invH = 65536 / b.h;
    b.w   = (int32_t)((1.6f + (float)(esp_random() % 100) / 100.0f * 1.5f) * 4096.0f);   // 1.6..3.1
    b.amp = (int32_t)((1.8f + (float)(esp_random() % 100) / 100.0f * 1.8f) * 4096.0f);   // 1.8..3.6
    b.k   = phaseQ(0.14f + (float)(esp_random() % 100) / 450.0f);
    b.ph  = phaseQ((float)(int)(esp_random() % 1024));
    int g = 70 + (int)(esp_random() % 26);
    b.c    = rgb565(8, g, 28);
    b.cTip = rgb565(20, g + 40, 45);
  }
}

// A burst of bubbles sets them tossing: wider, quicker, and all leaning about
// together as the water turns over.
uint32_t gToss = 0;
void plantsStep(float dt) {
  const float r = bubbleRush();
  gPh += phaseQ(dt * (1.5f + 3.5f * r));
  gToss += phaseQ(dt * 4.2f);
}

void plantsDraw(int y0, int y1) {
  int top = y0 > P_TOP ? y0 : P_TOP;
  int bot = y1 < P_BOT ? y1 : P_BOT;
  if (top >= bot) return;

  // The sway moved since the last frame, so every row of the band is stale
  // even if nothing drew over it: clear the band first, then paint it again.
  for (int y = top; y < bot; y++) {
    memset(FB + (size_t)y * FB_W + P_X0, 0, (size_t)(P_X1 - P_X0) * sizeof(uint16_t));
    gDirtyLo[y] = FB_W;              // backdrop, not content
    gDirtyHi[y] = 0;
  }

  // What stands on the bed goes down before the blades do, so the bed grows up
  // in front of it. It has to be here rather than in renderBack: the clear
  // above would take it straight back off.
  { PROF(0); sceneryDraw(top, bot); }
  PROF(1);

  const float rush = bubbleRush();
  const int32_t bend = (int32_t)((flowLevel() * 15.0f                // a current lays them over
                                + rush * 5.0f * (isinQ(gToss) * (1.0f / 32768.0f))) * 4096.0f);
  const int32_t more = (int32_t)((1.0f + 0.9f * rush) * 256.0f);
  for (int i = 0; i < N_BLADE; i++) {
    const Blade& b = gB[i];
    const uint16_t body = sw16(b.c), tip = sw16(b.cTip);
    int y = b.by - b.h, y1b = b.by;
    if (y < top) y = top;
    if (y1b >= bot) y1b = bot - 1;
    for (; y <= y1b; y++) {
      const int d = b.by - y;
      const int32_t t = d * b.invH;                        // 0 base, 65536 tip
      // the base is pinned and the tip swings the most - that is what makes it
      // read as a plant rather than a translating rectangle
      const int32_t wave = ((b.amp * more >> 8) * isinQ((uint32_t)y * b.k + gPh + b.ph)) >> 15;
      int32_t sway = (int32_t)(((int64_t)wave * t) >> 16);
      if (bend) sway += (int32_t)(((int64_t)bend * (((int64_t)t * t) >> 16)) >> 16);
      const int32_t half = b.w - (int32_t)(((int64_t)b.w * t) >> 16) * 3 / 5;
      const int cx = (b.bx + sway + 2048) >> 12, n = (half + 2048) >> 12;
      int x0 = cx - n, x1 = cx + n;
      if (x0 < P_X0) x0 = P_X0;
      if (x1 >= P_X1) x1 = P_X1 - 1;
      const uint16_t col = (d * 5 > b.h * 4) ? tip : body;
      uint16_t* const row = FB + y * FB_W;
      for (int x = x0; x <= x1; x++) row[x] = col;
    }
  }
}
