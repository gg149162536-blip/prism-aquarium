#include "fastmath.h"

float SIN_LUT[1025];
int16_t ISIN_LUT[1025];
uint32_t SQRT_LUT[257];

#if defined(PERF_LOG) && PERF_LOG
uint32_t gProf[16];
#endif

void fastMathInit() {
  for (int i = 0; i <= 256; i++)               // the last step of each octave ends on the next
    SQRT_LUT[i] = (uint32_t)llround(sqrt(i < 128 ? 1.0 + i / 128.0 : 2.0 + (i - 128) / 64.0) * 1073741824.0);
  for (int i = 0; i <= 1024; i++) {
    SIN_LUT[i] = sinf(i * (float)(2 * M_PI / 1024));
    ISIN_LUT[i] = (int16_t)lroundf(SIN_LUT[i] * 32767.0f);
  }
}
