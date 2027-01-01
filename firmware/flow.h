#ifndef PIXAQ_FLOW_H
#define PIXAQ_FLOW_H
// Tilt the tank and the water runs to the low side, carrying what is in it.
#include <Arduino.h>

// --- what the tilt sensor feels ---------------------------------------------
// One accelerometer reading in g, or nullptr when there is none this frame.
void  flowSense(const float* g, float dt);
bool  flowSetLevel();              // the way it stands now is level
bool  flowLearnRight();            // it is being held right side down now
void  flowSetDir(const int8_t d[3]);   // unit vector x100; ignored if not one
void  flowGetDir(int8_t d[3]);

// --- the water ----------------------------------------------------------------
void  flowForce(float level, float secs);  // -1..1 without a sensor, for a while
void  flowStep(float dt);
float flowLevel();                 // -1 (hard left) .. 1 (hard right), overshoots
float flowAt(float x, float y);    // px/s along x at a point
void  flowDraw();                  // the specks it carries; behind the fish

#endif
