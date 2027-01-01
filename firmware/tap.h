#ifndef PIXAQ_TAP_H
#define PIXAQ_TAP_H
// Knock input: an optional ADXL345 or ADXL346 on I2C, plus the board's BOOT button.
#include <Arduino.h>

#ifndef PIN_I2C_SDA
#define PIN_I2C_SDA 0
#endif
#ifndef PIN_I2C_SCL
#define PIN_I2C_SCL 1
#endif
#ifndef PIN_BTN
#define PIN_BTN 9           // BOOT: only a strapping pin during reset
#endif

enum TapEvent : uint8_t { TAP_NONE = 0, TAP_FEED, TAP_SCARE,    // one knock, two
                          TAP_BURST, TAP_VISITOR };             // button: a press, a hold

bool     tapInit(uint8_t threshold);   // true if the sensor answered
void     tapSetThreshold(uint8_t t);   // 62.5 mg per step
const char* tapName();                 // which sensor, or "none"
TapEvent tapPoll();                    // once a frame
bool     tapAccel(float g[3]);         // what it feels now, in g; false if it is not there

#endif
