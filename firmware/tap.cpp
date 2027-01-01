#include "tap.h"
#include <Wire.h>

static uint8_t  gAddr = 0;             // 0: no sensor fitted
static uint8_t  gThr = 0;
static bool     gUp = false;           // fitted and answering
static uint32_t gUpT = 0, gDownT = 0;
static const uint32_t RETRY_MIN = 10000, RETRY_MAX = 300000;
static uint32_t gRetry = RETRY_MIN;

static bool wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(gAddr);
  Wire.write(reg); Wire.write(v);
  return Wire.endTransmission() == 0;
}

static int rd(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

// GY-291 boards are sold with either part. The ADXL346 (0xE6) has the same
// knock and data registers, at the same scales, as the ADXL345 (0xE5).
static uint8_t gId = 0;
static bool known(int id) { return id == 0xE5 || id == 0xE6; }

const char* tapName() { return !gAddr ? "none" : gId == 0xE6 ? "ADXL346" : "ADXL345"; }

void tapSetThreshold(uint8_t t) { gThr = t; if (gUp) wr(0x1D, t); }

// Also run when a sensor comes back: it may have lost power and its settings.
// Stops at the first failure, since each one can cost a full second.
static bool configure() {
  static const uint8_t SET[][2] = {
    {0x2D, 0x00},                      // standby while it is set up
    {0x31, 0x0B},                      // full resolution, +-16 g
    {0x2C, 0x0C},                      // 400 Hz
    {0x21, 0x20},                      // DUR     20 ms
    {0x22, 0x50},                      // LATENT 100 ms
    {0x23, 0xC8},                      // WINDOW 250 ms
    {0x2A, 0x07},                      // tap on X, Y and Z
    {0x2E, 0x60},                      // latch single and double tap
  };
  if (rd(gAddr, 0x00) != gId) return false;
  for (const auto& r : SET) if (!wr(r[0], r[1])) return false;
  if (!wr(0x1D, gThr)) return false;   // THRESH_TAP
  if (!wr(0x2D, 0x08)) return false;   // measure
  return rd(gAddr, 0x30) >= 0;         // drop anything already latched
}

static void sensorDown() { gUp = false; gDownT = millis(); }

bool tapInit(uint8_t threshold) {
  gAddr = 0; gUp = false; gThr = threshold; gRetry = RETRY_MIN;
  pinMode(PIN_BTN, INPUT_PULLUP);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  Wire.setTimeOut(5);
  int id = rd(0x53, 0x00);
  if (known(id)) gAddr = 0x53;                     // SDO low
  else if (known(id = rd(0x1D, 0x00))) gAddr = 0x1D;   // SDO high
  if (!gAddr) { Wire.end(); return false; }
  gId = (uint8_t)id;
  if (configure()) { gUp = true; gUpT = millis(); }
  else sensorDown();                   // it is there; tapPoll() tries again
  return true;
}

static const uint32_t HOLD_MS = 800;       // held this long it is a hold, and acts at once
static const uint32_t CLICK_QUIET = 600;   // after the button, ms the sensor is not believed

TapEvent tapPoll() {
  static bool btnWas = false, held = false, clicked = false, pending = false;
  static uint32_t btnT = 0, tapT = 0, twoT = 0, scareT = 0;
  static uint8_t fails = 0;
  const uint32_t now = millis();

  // A press counts when it is let go, a hold as soon as it is long enough.
  const bool btn = digitalRead(PIN_BTN) == LOW;
  if (btn != btnWas && now - btnT > 40) {
    btnT = now; btnWas = btn;
    clicked = true;
    pending = false;                   // that was the finger landing on the button
    if (btn) held = false;
    else if (!held) return TAP_BURST;
  }
  if (btnWas && btn && !held && now - btnT >= HOLD_MS) { held = true; return TAP_VISITOR; }
  if (!gAddr) return TAP_NONE;

  // Whatever setTimeOut() says, the I2C driver waits a whole second when the
  // bus goes dead (a loose or shorted wire). Asked every frame that would
  // freeze the tank, so a sensor that stops answering is left alone and tried
  // again after 10 s, then 20 s, 40 s ... up to 5 min.
  if (!gUp) {
    if (now - gDownT < gRetry) return TAP_NONE;
    if (configure()) { gUp = true; gUpT = millis(); fails = 0; }
    else {
      sensorDown();
      gRetry = gRetry * 2 > RETRY_MAX ? RETRY_MAX : gRetry * 2;
    }
    return TAP_NONE;
  }

  const int src = rd(gAddr, 0x30);     // reading clears the latch
  if (src < 0) {
    if (++fails >= 3 || millis() - now > 100) {
      sensorDown();
      fails = 0; pending = false;
      return TAP_NONE;
    }
  } else {
    fails = 0;
    if (now - gUpT > 60000) gRetry = RETRY_MIN;    // steady again
  }
  // A double comes with both bits set. The sensor then reports the last knock
  // of the run once more, about 370 ms later, as a single one; taken for a new
  // knock, that straggler fed the fish that had just been scared.
  // The button's own click shakes the sensor as a knock does, so neither counts
  // while it is down and for a moment after.
  if (clicked && !btnWas && now - btnT > CLICK_QUIET) clicked = false;
  if (src > 0 && (src & 0x60) && !clicked) {
    const bool two = src & 0x20, straggler = !two && twoT && now - twoT < 500;
    if (two) twoT = now;
    if ((two || pending) && !straggler) {
      pending = false;
      if (!scareT || now - scareT >= 600) { scareT = now; return TAP_SCARE; }
    } else if (!straggler) { pending = true; tapT = now; }
  }
  // one knock only counts once it is clear no second one is coming
  if (pending && now - tapT > 420) { pending = false; return TAP_FEED; }
  return TAP_NONE;
}

bool tapAccel(float g[3]) {
  if (!gUp) return false;
  const uint32_t t0 = millis();
  uint8_t b[6];
  Wire.beginTransmission(gAddr);
  Wire.write((uint8_t)0x32);
  const bool ok = Wire.endTransmission(false) == 0 && Wire.requestFrom(gAddr, (uint8_t)6) == 6;
  if (!ok) {
    if (millis() - t0 > 100) sensorDown();   // the bus is dead, see tapPoll()
    return false;
  }
  for (int i = 0; i < 6; i++) b[i] = (uint8_t)Wire.read();
  for (int i = 0; i < 3; i++) g[i] = (int16_t)(b[2 * i] | (b[2 * i + 1] << 8)) * 0.0039f;
  return true;
}
