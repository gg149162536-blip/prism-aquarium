#ifndef PIXAQ_FOOD_H
#define PIXAQ_FOOD_H
// Fish food: pellets that fall from the surface, get chased and get eaten.
#include <Arduino.h>

void foodDrop(int n);                 // scatter n pellets at the surface
void foodStep(float dt);
void foodDraw();                      // call while FB is ours, after the fish
int  foodCount();
int  foodEaten();                     // total since boot
// Nearest pellet lying in the rows [yLo,yHi]; false if there is none.
bool foodNearest(float x, float y, float yLo, float yHi, float* fx, float* fy);
// Eat one pellet within r of (x,y); true if there was one.
bool foodBite(float x, float y, float r);

#endif
