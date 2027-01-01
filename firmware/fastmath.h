#ifndef PIXAQ_FASTMATH_H
#define PIXAQ_FASTMATH_H
// ---------------------------------------------------------------------------
// fastmath.h — 1024-entry sine table with linear interpolation.
//
// newlib's sinf spends most of its time on argument reduction, and it gets
// slower the larger the argument is. The wave phases here run into the
// hundreds of radians, and the tail undulation alone evaluates a sine per
// sprite row per segment per fish - profiling showed that costing more than
// the pixel loop it feeds, and drifting worse as the phases grew.
//
// These waves are decorative, so a table is both accurate enough (~1e-5) and
// roughly an order of magnitude faster, with a cost that does not depend on
// how far the phase has run.
// ---------------------------------------------------------------------------
#include <Arduino.h>
#include <math.h>
#include <string.h>

extern float SIN_LUT[1025];
extern int16_t ISIN_LUT[1025];     // the same wave, Q15
void fastMathInit();

// Phase as a full-turn fraction in 32 bits (2^32 = 2pi), so stepping it is an
// integer add that wraps by itself. C3 build: the drawing setup steps waves
// along a sprite's rows and columns this way instead of a float sine each.
static inline uint32_t phaseQ(float rad) {
  return (uint32_t)(int64_t)(rad * 683565275.5764f);       // 2^32 / 2pi
}
static inline int32_t isinQ(uint32_t ph) {                 // Q15
  const uint32_t i = ph >> 22, fr = (ph >> 6) & 0xFFFF;
  const int32_t a = ISIN_LUT[i], b = ISIN_LUT[i + 1];
  return a + (((b - a) * (int32_t)fr) >> 16);
}

static inline float fsin(float x) {
  float t = x * (float)(1024.0 / (2 * M_PI));
  int i = (int)t;
  if (t < 0) i--;
  float fr = t - (float)i;
  i &= 1023;
  return SIN_LUT[i] + (SIN_LUT[i + 1] - SIN_LUT[i]) * fr;
}

static inline float fcos(float x) { return fsin(x + (float)M_PI_2); }

// Square root from a table over the mantissa: about 2e-6 of the value off, and
// integer but for the bit copies. newlib's does it a bit at a time.
extern uint32_t SQRT_LUT[257];     // sqrt over [1, 4), 2.30; 128 steps an octave
static inline float fastSqrt(float x) {
  uint32_t u;
  memcpy(&u, &x, 4);
  if ((int32_t)u < 0x00800000) return 0.0f;                 // 0, tiny or negative
  const uint32_t e = (u >> 23) + 127, odd = e & 1, m = u & 0x7FFFFF;   // e is biased twice over
  const uint32_t i = (odd << 7) + (m >> 16), fr = m & 0xFFFF;
  const uint32_t a = SQRT_LUT[i], b = SQRT_LUT[i + 1];
  const uint32_t r = a + (uint32_t)(((uint64_t)(b - a) * fr) >> 16);         // 1.0 .. 2.0, 2.30
  uint32_t o = ((e - odd) >> 1) << 23;
  o += (r - 0x40000000u + 64) >> 7;
  float y;
  memcpy(&y, &o, 4);
  return y;
}

// cheap angle wrap; the inputs here are always within a turn or two of range
static inline float fwrap(float a) {
  while (a > (float)M_PI)  a -= (float)(2 * M_PI);
  while (a < -(float)M_PI) a += (float)(2 * M_PI);
  return a;
}

// atan2 to ~1e-5 rad without libm: the C3 has no FPU and newlib's atan2f is
// several thousand cycles of soft-float.
static inline float fatan2(float y, float x) {
  const float ax = fabsf(x), ay = fabsf(y);
  if (ax == 0.0f && ay == 0.0f) return 0.0f;
  const bool swap = ay > ax;
  const float q = swap ? ax / ay : ay / ax;
  const float a = q * q;
  float r = ((-0.0464964749f * a + 0.15931422f) * a - 0.327622764f) * a * q + q;
  if (swap) r = (float)M_PI_2 - r;
  if (x < 0) r = (float)M_PI - r;
  return y < 0 ? -r : r;
}

// Where the frame goes, for the timing build (-DPERF_LOG=1): PROF(i) adds the
// time from here to the end of the scope to slot i. Nothing otherwise.
#if defined(PERF_LOG) && PERF_LOG
extern uint32_t gProf[16];
struct ProfScope {
  int i; uint32_t t;
  explicit ProfScope(int n) : i(n), t(micros()) {}
  ~ProfScope() { gProf[i] += micros() - t; }
};
#define PROF(i) ProfScope prof_##i(i)
#else
#define PROF(i) do {} while (0)
#endif

#endif // PIXAQ_FASTMATH_H
