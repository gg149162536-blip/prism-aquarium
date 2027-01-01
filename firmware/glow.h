#ifndef PIXAQ_GLOW_H
#define PIXAQ_GLOW_H
// Points of light drifting in the water, each coming up out of the dark,
// hanging there a few seconds and going out again; and the glints the golden
// guest leaves behind it (sim.cpp).
#include <Arduino.h>

void glowInit();
void glowStep(float dt);
void glowDraw();                  // behind the fish
void glowSpark(float x, float y); // one gold glint, fading where it is left

#endif
