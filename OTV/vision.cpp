#include <Arduino.h>
#include "Enes100.h"     
#include "config.h"
#include "vision.h"

// ============= CONNECT =============
void visionBegin() {
  Enes100.begin(TEAM_NAME, FIRE, MARKER_ID, ROOM);   
  Enes100.println("Connected to vision system");
}

// ============= POSITION =============
bool  isVisible() { return Enes100.isVisible(); }
float getX()      { return Enes100.getX(); }
float getY()      { return Enes100.getY(); }

float getTheta() {
  float t = Enes100.getTheta() - THETA_OFFSET;
  if (t >  3.14159) t = t - 6.28318;   // keep it between -3.14 and 3.14
  if (t < -3.14159) t = t + 6.28318;
  return t;
}

// ============= PRINTING =============
void visionPrint(const char* msg) {
  Enes100.println(msg);
}

void visionPrintValue(const char* label, float value) {
  Enes100.print(label);
  Enes100.println(value);
}

// ============= MISSION RESULTS =============
void sendMissionResults(int candles, int topography) {
  Enes100.mission(NUM_CANDLES, candles);
  if (topography == 0)      Enes100.mission(TOPOGRAPHY, TOP_A);
  else if (topography == 1) Enes100.mission(TOPOGRAPHY, TOP_B);
  else if (topography == 2) Enes100.mission(TOPOGRAPHY, TOP_C);
  // -1 = unknown: don't send a wrong answer
}