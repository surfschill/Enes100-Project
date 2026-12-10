#include <Arduino.h>
#include "config.h"       
#include "vision.h"       
#include "navigation.h"   
#include "motors.h"       
#include "mission.h"

const int TOP_UNKNOWN = -1;   // our own "no match" value for topography
static bool atSiteA = true; 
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
  atSiteA = true;
  visionPrint("Going to A");
  lineUpOnX(MISSION_LANE_X);     // get onto the line first
  turnToFaceUp();
  driveUpTo(MISSION_A_STOP_Y, MISSION_LANE_X);
  turnToFaceUp();                // straighten up at the end (small bumps only)
}

// Started at A: go down to B.
void goToMissionB() {
    atSiteA = false;
  visionPrint("Going to B");
  lineUpOnX(MISSION_B_LANE_X);   // get onto the B line first
  turnToFaceDown();
  driveDownTo(MISSION_B_STOP_Y, MISSION_B_LANE_X );
  turnToFaceDown();              // straighten up at the end (small bumps only)
}

// Pick the site on the opposite side from where we start.
void goToMission() {
  waitForVisible();                              // waits for a REAL reading first 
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
// NOTE: with INPUT_PULLUP a PRESSED button reads LOW (0), an unpressed one reads HIGH (1).
static int matchTopography(int b1, int b2, int b3) {
  if (b1 == LOW && b2 == LOW  && b3 == HIGH) return 0;   // A: 0,0,1
  if (b1 == LOW && b2 == HIGH && b3 == LOW)  return 1;   // B: 0,1,0
  if (b1 == LOW && b2 == LOW  && b3 == LOW)  return 2;   // C: 0,0,0
  return TOP_UNKNOWN;
}

// Reads the 3 buttons and returns the topography.
// If the pattern isn't valid yet (a switch not fully pressed), nudge forward a little
// and read again, up to 5 times. Returns -1 only if it never gets a valid pattern.
int detectTopography() {
  for (int attempt = 0; attempt < 5; attempt++) {
    int b1 = digitalRead(BUTTON1);
    int b2 = digitalRead(BUTTON2);
    int b3 = digitalRead(BUTTON3);

    visionPrintValue("Button 1 (pin 2): ", b1);   // 0 = pressed, 1 = not pressed
    visionPrintValue("Button 2 (pin 3): ", b2);
    visionPrintValue("Button 3 (pin 4): ", b3);

    int result = matchTopography(b1, b2, b3);
    if (result != TOP_UNKNOWN) return result;     // valid pattern: done

    // Not a valid pattern yet: push a tiny bit further into the block, then read again
    setMotors(CREEP_SPEED, CREEP_SPEED);
    delay(150);
    stopMotors();
    delay(300);
  }
  return TOP_UNKNOWN;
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

// Returns how many lit candles the flame sensors detect.
int countCandles() {
  int count = 0;
  for (int i = 0; i < NUM_FLAME_PINS; i++) {
    if (isCandleLit(FLAME_PINS[i])) count++;
  }
  return count;
}

static float siteLaneX() { return atSiteA ? MISSION_LANE_X : MISSION_B_LANE_X; }

// Angle to aim at while moving along y: straight up/down, leaned back toward the mission line
// (same idea as driveUpTo). Backing up needs the opposite lean to move the same way.
static float aimToward(bool facingUp, bool forward) {
  float lean = LANE_GAIN * (getX() - siteLaneX());   // + = too far right
  if (lean >  MAX_LEAN) lean =  MAX_LEAN;
  if (lean < -MAX_LEAN) lean = -MAX_LEAN;
  if (!forward) lean = -lean;                         // reversing: steer the other way
  return facingUp ? 1.57 + lean : -1.57 - lean;
}

// ============= DRIVING STRAIGHT TO A Y (for the sweep) =============

// Drive forward or backward until the marker reaches targetY, holding the straight heading
// (same steering as fixY). No precision stop needed here, so no settle-and-check.
static void driveStraightToY(float targetY, bool facingUp, int moveSpeed = SWEEP_SPEED) {
  waitForVisible();
  bool targetAbove = (targetY > getY());
  bool goForward   = facingUp ? targetAbove : !targetAbove;
  int  speed       = goForward ? moveSpeed : -moveSpeed;

  unsigned long start = millis();
  while (millis() - start < 4000) {                    // never more than 4 s
    waitForVisible();
    float y = getY();
    if (targetAbove  && y >= targetY) break;           // reached it
    if (!targetAbove && y <= targetY) break;

    float aim = aimToward(facingUp, goForward);        // straight + lean back toward the line
    int c = (int)((getTheta() - aim) * STEER_GAIN);
    setMotors(speed + c, speed - c);
    delay(20);
  }
  stopMotors();
  delay(200);
}

// ============= SWEEPING OVER THE CANDLES =============

// Drive back and forth over the candles SWEEPS times so the passive suppression
// passes over every flame. After each pass it straightens (small bumps), so the next
// pass and the final creep start pointing straight at the block.
static void sweepOverCandles(bool facingUp) {
  float nearY = facingUp ? SWEEP_NEAR_Y_A : SWEEP_NEAR_Y_B;
  float farY  = facingUp ? SWEEP_FAR_Y_A  : SWEEP_FAR_Y_B;

  visionPrint("Sweeping over the candles");
  driveStraightToY(nearY, facingUp);                   // get to the start of the sweep
  for (int i = 0; i < SWEEPS; i++) {
    driveStraightToY(farY,  facingUp);                 // forward over the candles
    driveStraightToY(nearY, facingUp);                 // and back
    stopMotors();
    delay(SWEEP_PAUSE_MS);                             // stop rocking + let vision catch up
    turnToFace(facingUp ? FACE_UP : FACE_DOWN);        // straighten: undo any twist from the wheels
  }
}

// ============= CREEPING UNTIL THE BUTTONS ARE HIT =============

// Button 1 is pressed for EVERY topography (A, B and C), so "button 1 reads 0" means
// "we're touching the block". Creep forward (holding the heading) until that happens,
// then wait BUTTON_SETTLE_MS so all the switches finish clicking.
// Backups so it can never push forever: a y limit past CONTACT_Y, and CREEP_MAX_MS.
static void creepUntilButtons(bool facingUp) {
  float aim    = facingUp ? 1.57 : -1.57;
  float limitY = facingUp ? CONTACT_Y_A + 0.05 : CONTACT_Y_B - 0.05;

  unsigned long start = millis();
  while (millis() - start < (unsigned long)CREEP_MAX_MS) {
    if (digitalRead(BUTTON1) == LOW) {                 // touching the block
      visionPrint("Button 1 pressed: touching the block");
      break;
    }
    waitForVisible();
    float y = getY();
    if (facingUp  && y >= limitY) break;               // backup: went too far
    if (!facingUp && y <= limitY) break;

  int c = (int)((getTheta() - aimToward(facingUp, true)) * STEER_GAIN);   // straight + toward the line    // hold the heading
    setMotors(CREEP_SPEED + c, CREEP_SPEED - c);
    delay(10);
  }
  stopMotors();
  delay(BUTTON_SETTLE_MS);                             // let all the switches settle
}

// ============= LEAVING THE MISSION SITE =============

// Back straight away from the block to y = LEAVE_Y (fixY backs up and holds the heading),
// then turn to face right (theta 0), ready for the obstacles.
 void leaveMissionSite(bool facingUp) {
  visionPrint("Leaving the mission site");
  float backTo = LANES[MIDDLE_LANE] - SENSOR_Y_OFFSET;
  visionPrintValue("Backing up to y: ", backTo);
  driveStraightToY(backTo, facingUp, LEAVE_SPEED);  // back up until AT or PAST the middle row - overshoot only adds room
  delay(SETTLE_MS);   // facing the block, so this means backing up
  turnToFace(FACE_RIGHT);             // theta 0: pointing at the obstacles
  visionPrintValue("Ready, theta: ", getTheta());
}

// ============= COUNTING CANDLES ROW BY ROW =============

// The middle candle is always lit, so start at ALWAYS_LIT_CANDLES (1).
// For each outside row: move to that row's EXACT y (fixY drives forward or backs up, holding
// the heading), straighten, then count with the two arm sensors (0, 1 or 2).

/*
static int countCandlesRowByRow(bool facingUp) {
  const float* rows = facingUp ? ROW_Y_A : ROW_Y_B;
  int total = ALWAYS_LIT_CANDLES;

  for (int r = 0; r < NUM_ROWS; r++) {
    fixY(rows[r], facingUp);                         // sensors right over this row
    turnToFace(facingUp ? FACE_UP : FACE_DOWN);      // undo any twist left over
    int n = countCandles();                          // left + right sensor: 0, 1 or 2
    total += n;

    visionPrintValue("Row: ", r + 1);
    visionPrintValue("  candles in row: ", n);
  }
  return total;
}
*/
// ============= DO THE MISSION =============

void doMission() {
  waitForVisible();
  bool facingUp = atSiteA;          // facing up = at A, facing down = at B
  
  // 1. Count the candles row by row (only if COUNT_CANDLES is true in config.h)
  int candles = CANDLE_GUESS;                  // -1 = don't report a count
  //if (COUNT_CANDLES) {
  //  candles = countCandlesRowByRow(facingUp);
  //}

  // 2. Sweep back and forth over the candles so the suppression puts every flame out
  sweepOverCandles(facingUp);

  // 3. Creep until button 1 clicks (touching the block), wait 1 s, then read all the buttons
  //    (detectTopography still nudges and retries if the pattern isn't valid yet)
  creepUntilButtons(facingUp);
  int topography = detectTopography();

  visionPrintValue("Candles: ", candles);
  delay(2000);
  visionPrintValue("Topography (0=A, 1=B, 2=C, -1=unknown): ", topography);
  delay(2000);

  // 4. Send the results ONCE
  sendMissionResults(candles, topography);   // lives in vision.cpp

  delay(3000);
  leaveMissionSite(facingUp);
}