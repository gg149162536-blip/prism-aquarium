#pragma GCC optimize("O3")
#include "scenery.h"
#include "gfx.h"
#include "flow.h"
#include "fastmath.h"

// ---------------------------------------------------------------------------
// Three objects on the bed. Everything is drawn at real size and clipped both
// by the prism mask and by the band the caller is refreshing, so a partial
// refresh (the pusher takes the panel a band at a time) costs a partial draw.
//
// Shapes are the cheap kind: a rock is stacked half-ellipses, a coral is a
// spine with four branches, an anemone is a tapered column with nine tentacles
// stepped in small segments. No sprite, no allocation, nothing to keep in RAM.
// ---------------------------------------------------------------------------

namespace {

const int MASK = 10;                    // prism rim: nothing is lit outside it
const int BED = FB_H - 11;              // where the rock sits

// The bed's own greens are 70..96 with tips at 110..135. These are a stop or
// two under that: they have to be found by the eye, not to compete with it.
const uint16_t C_ROCK_D  = rgb565( 20,  28,  40);
const uint16_t C_ROCK_M  = rgb565( 34,  48,  66);
const uint16_t C_ROCK_L  = rgb565( 48,  66,  88);
const uint16_t C_CORAL   = rgb565(146,  62,  94);
const uint16_t C_CORAL_L = rgb565(190,  94, 128);
const uint16_t C_AN_COL  = rgb565(140,  74, 104);
const uint16_t C_AN_RIM  = rgb565(182, 112, 152);
const uint16_t C_AN_TEN  = rgb565(214, 140, 190);
const uint16_t C_AN_TIP  = rgb565(250, 214, 240);

// The two anemones sit either side of the middle, the rock and its coral to
// the left. Even thirds, so nothing crowds the glass.
const int AN_X[2] = { 122, 208 };
const int AN_W    = 24;                 // foot width
const int RC_X    = 54;                 // rock centre
const int RC_RX   = 20, RC_RY = 14;
const int CO_H    = 30;                 // coral height above the rock

// What a clownfish in the crown looks like from here: where it is, and how
// much of the fan should care. Set once a frame by sceneryLure(), read by
// every anemone drawn in that frame. Single core, so a plain global is enough.
float sLureX = 0.0f, sLureY = 0.0f, sLureS = 0.0f;

// Direct store, no dirty mark: this is backdrop, and the caller has already
// marked every row of the band as stale.
inline void put(int x, int y, uint16_t c, int y0, int y1) {
  if ((unsigned)x >= (unsigned)(FB_W - MASK) || x < MASK) return;
  if (y < y0 || y >= y1) return;
  FB[y * FB_W + x] = sw16(c);
}

// 2 px thick: a 1 px line on 240 with a prism behind it disappears into the
// black at the first reflection.
void seg(int x0, int y0, int x1, int y1, uint16_t c, int b0, int b1) {
  if ((y0 < b0 && y1 < b0) || (y0 >= b1 && y1 >= b1)) return;    // another band's
  int dx = x1 - x0, dy = y1 - y0;
  int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  int n = ax > ay ? ax : ay;
  if (n == 0) { put(x0, y0, c, b0, b1); return; }
  for (int i = 0; i <= n; i++) {
    const int x = x0 + dx * i / n, y = y0 + dy * i / n;
    put(x, y, c, b0, b1);
    put(x + 1, y, c, b0, b1);
  }
}

// One row, x0..x1 inclusive.
void span(int x0, int x1, int y, uint16_t c, int y0, int y1) {
  if (y < y0 || y >= y1) return;
  if (x0 < MASK) x0 = MASK;
  if (x1 >= FB_W - MASK) x1 = FB_W - MASK - 1;
  uint16_t* const row = FB + y * FB_W;
  const uint16_t cs = sw16(c);
  for (int x = x0; x <= x1; x++) row[x] = cs;
}

// The rock never moves, so its rows are worked out once and only laid down
// again each frame.
struct Run { uint8_t x0, x1, y; uint16_t c; };
Run sRock[40];
int sRocks = 0;

// Half an ellipse, flat side down: the only shape a rock needs.
void blob(int cx, int cy, int rx, int ry, uint16_t c) {
  for (int y = cy - ry; y <= cy; y++) {
    const float t = (float)(y - cy) / (float)ry;
    const float k = 1.0f - t * t;
    if (k <= 0.0f || sRocks >= 40) continue;
    const int n = (int)((float)rx * sqrtf(k) + 0.5f);
    sRock[sRocks++] = { (uint8_t)(cx - n), (uint8_t)(cx + n), (uint8_t)y, c };
  }
}

// A rock, three lumps: a big one, a shoulder to its left, a chip on top. The
// left one is drawn last so its lit face overlaps the big one.
void rock(int b0, int b1) {
  if (!sRocks) {
    blob(RC_X, BED, RC_RX, RC_RY, C_ROCK_M);
    blob(RC_X - RC_RX + 5, BED, 9, 8, C_ROCK_L);
    blob(RC_X + 4, BED - RC_RY + 1, 7, 5, C_ROCK_L);
    blob(RC_X + RC_RX - 4, BED, 7, 6, C_ROCK_D);
  }
  for (int i = 0; i < sRocks; i++) span(sRock[i].x0, sRock[i].x1, sRock[i].y, sRock[i].c, b0, b1);
  // the shadow line where the body meets the sand
  span(RC_X - RC_RX + 3, RC_X + RC_RX - 4, BED, C_ROCK_D, b0, b1);
}

// A branching coral standing on the rock. Four branches off a slightly curved
// spine, each ending in one short fork - that is enough to read as coral at
// this size, and the alternative (a fan, a brain) turns into a smudge.
void coral(float t, int b0, int b1) {
  const int bx = RC_X - 2, by = BED - RC_RY + 3;
  const float sway = 0.7f * fsin(t * 0.7f);
  seg(bx, by, bx + 2 + (int)sway, by - CO_H, C_CORAL, b0, b1);

  // (height fraction, direction, length)
  static const int8_t BR[4][3] = {
    { 30, -1, 12 }, { 48,  1, 13 }, { 66, -1, 10 }, { 82,  1,  9 },
  };
  for (int i = 0; i < 4; i++) {
    const int fy = CO_H * BR[i][0] / 100;
    const int sx = bx + (2 * BR[i][0]) / 100, sy = by - fy;
    const int len = BR[i][2], dir = BR[i][1];
    const int ex = sx + dir * len, ey = sy - len * 4 / 5;
    seg(sx, sy, ex, ey, C_CORAL, b0, b1);
    // a brighter tip fork, the one thing that catches a reflection and reads
    // as a growing edge
    seg(ex, ey, ex + dir * 3, ey - 4, C_CORAL_L, b0, b1);
    seg(ex, ey, ex - dir * 1, ey - 5, C_CORAL_L, b0, b1);
  }
}

// An anemone: a column that widens to the foot, a lit rim, nine tentacles. The
// tentacles are stepped in ten short segments rather than the three long ones
// the 320-wide original uses, because a 5 px jump on a 240 panel shows as a
// kink and seven kinked lines read as a garden fork.
//
// Where the tentacles go is worked out once a frame (fanStep) and drawn by
// whichever bands they cross. Positions are 16.16, angles turns / 2^32.
const int AN_N = 9, AN_STEPS = 10;
const int AN_COLH = AN_W * 38 / 100;    // 9 px
const int AN_TOPW = AN_W * 92 / 100;    // the column narrows as it rises
const float RAD = 683565275.58f;        // a radian, in those units

struct Fan { int32_t x[AN_N][AN_STEPS + 1], y[AN_N][AN_STEPS + 1]; };
Fan sFan[2];

void fanStep(Fan& F, int cx, uint32_t t) {
  const int ry = BED - AN_COLH;
  // A clownfish sitting in the crown is the one thing these tentacles react to:
  // `pull` leans the fan towards it sideways, `excite` straightens and livens
  // it - the fan closing round the fish is the whole read, and it costs one
  // distance per anemone per frame.
  float pull = 0.0f, excite = 0.0f;
  if (sLureS > 0.0f) {
    const float lx = sLureX - (float)cx;
    const float ly = sLureY - (float)ry;          // negative: the fish is above
    const float d2 = lx * lx + ly * ly;
    const float reach = 34.0f;
    if (d2 < reach * reach) {
      excite = sLureS * (1.0f - fastSqrt(d2) * (1.0f / reach));
      pull = (lx / 12.0f < -1.0f) ? -1.0f : (lx / 12.0f > 1.0f ? 1.0f : lx / 12.0f);
      pull *= excite;
    }
  }
  // near vertical at the root, opening out with height, plus a wave that grows
  // towards the tip so the whole fan breathes - and, when a fish is in it, the
  // wave runs harder and the tips lean its way
  const int32_t lean = (int32_t)((1.0f - 0.45f * excite) * 0.85f / AN_N * RAD);
  const int32_t wave = (int32_t)(0.34f * (1.0f + 0.9f * excite) * RAD);
  const int32_t over = (int32_t)((pull * 0.55f + flowLevel() * 0.6f) * RAD);
  const int32_t L = (int32_t)((float)AN_W * 0.88f / AN_STEPS * 65536.0f);
  const uint32_t dI = phaseQ(0.9f), dJ = phaseQ(0.26f);
  for (int i = 0; i < AN_N; i++) {
    int32_t x = (cx << 16) + (int32_t)((((float)i + 0.5f) / AN_N * 0.92f - 0.46f) * AN_TOPW * 65536.0f);
    int32_t y = (ry - 1) << 16;
    // the outermost lean at the root, taken in as the fan closes round a fish
    const int32_t a0 = lean * (2 * i + 1 - AN_N) / 2;
    F.x[i][0] = x; F.y[i][0] = y;
    for (int j = 1; j <= AN_STEPS; j++) {                 // f = j / 10 of the way up
      const int32_t w = (int32_t)(((int64_t)wave * isinQ(t + i * dI + j * dJ)) >> 15);
      const uint32_t ang = (uint32_t)(a0 / 200 * (70 + 21 * j) + (w / 10 + over / 10) * j);
      x += (L * (isinQ(ang) >> 2)) >> 13;
      y -= (L * (isinQ(ang + 0x40000000u) >> 2)) >> 13;
      F.x[i][j] = x; F.y[i][j] = y;
    }
  }
}

void anemone(const Fan& F, int cx, int b0, int b1) {
  for (int y = BED; y >= BED - AN_COLH; y--) {
    const int f = BED - y;                       // 0 at the foot
    const int n = AN_W / 2 - (AN_W - AN_TOPW) * f / (2 * AN_COLH);
    // the foot is in shadow, the last row of the column is nearly black
    span(cx - n, cx + n, y, y == BED ? C_ROCK_D : C_AN_COL, b0, b1);
  }
  // the oral disc: the rim the tentacles come out of, a touch brighter
  const int ry = BED - AN_COLH;
  span(cx - AN_TOPW / 2 + 1, cx + AN_TOPW / 2 - 1, ry, C_AN_RIM, b0, b1);
  span(cx - AN_TOPW / 2 + 3, cx + AN_TOPW / 2 - 3, ry - 1, C_AN_RIM, b0, b1);

  // Nine tentacles, stepped in ten short segments. Six long ones read as a
  // comb and thirteen short ones fuse into one pink lump: nine is the number
  // where the gaps survive at this size.
  for (int i = 0; i < AN_N; i++) {
    for (int j = 0; j < AN_STEPS; j++)
      seg(F.x[i][j] >> 16, F.y[i][j] >> 16,
          (F.x[i][j + 1] + 32768) >> 16, (F.y[i][j + 1] + 32768) >> 16, C_AN_TEN, b0, b1);
    const int x = (F.x[i][AN_STEPS] + 32768) >> 16, y = (F.y[i][AN_STEPS] + 32768) >> 16;
    put(x, y, C_AN_TIP, b0, b1);
    put(x + 1, y, C_AN_TIP, b0, b1);
  }
}

}  // namespace

void sceneryDraw(int y0, int y1) {
  // one clock for the tentacles and the coral; nothing here needs to know how
  // long the last frame was. The bed comes in bands, top one first: the frame's
  // shapes are settled then.
  static float t = 0.0f;
  static int last = FB_H;
  if (y0 <= last) {
    const uint64_t ms = millis();
    t = (float)ms * 0.0018f;
    fanStep(sFan[0], AN_X[0], (uint32_t)(ms * 1230417));           // 0.0018 rad/ms
    fanStep(sFan[1], AN_X[1], (uint32_t)(ms * 1439588));           // and 1.17 times that
  }
  last = y0;

  rock(y0, y1);
  coral(t, y0, y1);
  for (int i = 0; i < 2; i++) anemone(sFan[i], AN_X[i], y0, y1);
}

void sceneryLure(float x, float y, float s) {
  sLureX = x; sLureY = y; sLureS = s;
}

int sceneryAnemoneCount() { return 2; }

float sceneryAnemoneX(int i) { return (float)AN_X[i & 1]; }

// Where a clownfish settles: the rows its tentacles reach, less a little, so
// the fish sits in the crown with the tips over its belly rather than on top of
// the fan. Derived from the same numbers the drawing uses, so moving the
// anemone moves the fish with it.
float sceneryAnemoneY(int i) {
  (void)i;
  const int colH = AN_W * 38 / 100;
  const float L = (float)AN_W * 0.88f;
  return (float)(BED - colH - (int)(L * 0.95f));
}
