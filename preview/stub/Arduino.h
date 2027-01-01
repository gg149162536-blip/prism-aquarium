// Just enough of Arduino-ESP32 to run the tank on a PC.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <algorithm>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define IRAM_ATTR
#define DRAM_ATTR
#define PROGMEM
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#define MALLOC_CAP_DMA 0
#define MALLOC_CAP_SPIRAM 0
extern uint32_t gSimUs;
uint32_t esp_random();
inline uint32_t micros() { return gSimUs; }
inline uint32_t millis() { return gSimUs / 1000; }
inline int64_t esp_timer_get_time() { return gSimUs; }
inline int xPortGetCoreID() { return 0; }
inline void delay(int) {}
inline void* heap_caps_malloc(size_t n, int) { return malloc(n); }
inline void* heap_caps_aligned_alloc(size_t, size_t n, int) { return malloc(n); }
inline void heap_caps_free(void* p) { free(p); }
inline size_t heap_caps_get_free_size(int) { return 1 << 20; }
inline size_t heap_caps_get_largest_free_block(int) { return 1 << 20; }
struct SerialStub {
  template <class... A> void printf(const char* f, A... a) { ::fprintf(stderr, f, a...); }
  void println(const char* s = "") { ::fprintf(stderr, "%s\n", s); }
  void print(const char* s) { ::fprintf(stderr, "%s", s); }
};
static SerialStub Serial;
