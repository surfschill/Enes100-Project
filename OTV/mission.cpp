#include <Arduino.h>
#include "config.h"       // stop y values, button pins, flame sensor settings
#include "vision.h"       // getX(), getY(), visionPrint(), visionPrintValue(), sendMissionResults()
#include "navigation.h"   // waitForVisible(), lineUpOnX(), turnToFaceUp/Down(), driveUpTo/DownTo()
#include "motors.h"       // setMotors(), stopMotors()
#include "mission.h"

const int TOP_UNKNOWN = -1;   // our own "no match" value for topography

// ============= SETUP =============

// Call once from setup() in OTV.ino.
void setupMissionSensors() {
  pinMode(BUTTON1, INPUT_PULLUP);
  pinMode(BUTTON2, INPUT_PULLUP);
  pinMode(BUTTON3, INPUT_PULLUP);
}

// ============= GETTING TO THE MISSION SITE =============

// Started at B: go up to A.
void goToMissionA() {
  visionPrint("Going to A");
  lineUpOnX(MISSION_LANE_X);     // get onto the line first
  turnToFaceUp();
  driveUpTo(MISSION_A_STOP_Y, MISSION_LANE_X);
  turnToFaceUp();                // straighten up at the end (small bumps only)
}

// Started at A: go down to B.
void goToMissionB() {
  visionPrint("Going to B");
  lineUpOnX(MISSION_LANE_X);     // get onto the line first
  turnToFaceDown();
  driveDownTo(MISSION_B_STOP_Y, MISSION_LANE_X);
  turnToFaceDown();              // straighten up at the end (small bumps only)
}

// Pick the site on the opposite side from where we start.
void goToMission() {
  waitForVisible();                              
  visionPrintValue("Start x: ", getX());
  visionPrintValue("Start y: ", getY());

  if (getY() > 1.0) {
    goToMissionB();     // started at A
  } else {
    goToMissionA();     // started at B
  }

  delay(500);                                  // let it finish sliding
  visionPrint("At mission site");
  visionPrintValue("Stopped at x: ", getX());   // should be close to MISSION_LANE_X
  visionPrintValue("Stopped at y: ", getY());
}

// ============= TOPOGRAPHY =============

// Matches the 3 button readings to a topography: 0 = A, 1 = B, 2 = C.
// NOTE: with INPUT_PULLUP a PRESSED button reads LOW, an unpressed one reads HIGH.
static int matchTopography(int b1, int b2, int b3) {
  if (b1 == HIGH && b2 == HIGH && b3 == LOW)  return 0;   // A: 1,1,0
  if (b1 == HIGH && b2 == LOW  && b3 == HIGH)  return 1;   // B: 1,0,0
  if (b1 == HIGH && b2 == HIGH && b3 == HIGH) return 2;   // C: 1,1,1
  return TOP_UNKNOWN;
}

// Reads the 3 buttons and returns the topography.
int detectTopography() {
  int b1 = digitalRead(BUTTON1);
  int b2 = digitalRead(BUTTON2);
  int b3 = digitalRead(BUTTON3);
  return matchTopography(b1, b2, b3);
}

// ============= CANDLES =============

// True if the flame sensor on `pin` sees a lit candle.
// Averages several readings so one flicker doesn't change the count.
static bool isCandleLit(int pin) {
  long total = 0;
  for (int i = 0; i < FLAME_SAMPLES; i++) {
    total += analogRead(pin);
    delay(5);
  }
  int average = total / FLAME_SAMPLES;
  return average < FLAME_THRESHOLD;   // lower reading = flame detected
}

// Returns how many lit candles the flame sensors detect right now.
int countCandles() {
  int count = 0;
  for (int i = 0; i < NUM_FLAME_PINS; i++) {
    if (isCandleLit(FLAME_PINS[i])) count++;
  }
  return count;
}

// ============= CREEPING FORWARD =============

// Creep slowly forward until the marker reaches targetY, then stop and settle.

static void creepToY(float targetY, bool facingUp) {
  unsigned long start = millis();
  while (millis() - start < (unsigned long)CREEP_MAX_MS) {
    waitForVisible();
    float y = getY();
    if (facingUp  && y >= targetY) break;
    if (!facingUp && y <= targetY) break;
    setMotors(CREEP_SPEED, CREEP_SPEED);
    delay(20);
  }
  stopMotors();
  delay(SETTLE_MS);                 // let it stop moving before reading sensors
}

// ============= COUNTING CANDLES ROW BY ROW =============


static int countCandlesRowByRow(bool facingUp) {
  const float* rows = facingUp ? ROW_Y_A : ROW_Y_B;
  int total = ALWAYS_LIT_CANDLES;

  for (int r = 0; r < NUM_ROWS; r++) {
    creepToY(rows[r], facingUp);
    int n = countCandles();          // left + right sensor: 0, 1 or 2
    total += n;

    visionPrintValue("Row: ", r + 1);
    visionPrintValue("  candles in row: ", n);
  }
  return total;
}

// ============= DO THE MISSION =============

void doMission() {
  waitForVisible();
  bool facingUp = (getTheta() > 0);          // facing up = at A, facing down = at B

  // 1. Count the candles row by row (before the suppression reaches them)
  int candles = countCandlesRowByRow(facingUp);

  // 2. Creep up against the block so the buttons get pressed
  creepToY(facingUp ? CONTACT_Y_A : CONTACT_Y_B, facingUp);

  // 3. Let it settle against the block, then read the buttons
  delay(500);
  int topography = detectTopography();

  visionPrintValue("Candles: ", candles);
  visionPrintValue("Topography (0=A, 1=B, 2=C, -1=unknown): ", topography);

  // 4. Send the results ONCE
  sendMissionResults(candles, topography);   
}