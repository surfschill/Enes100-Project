#include <Arduino.h>
#include "config.h"
#include "vision.h"       // isVisible(), getX(), getY(), getTheta()
#include "motors.h"       // setMotors(), stopMotors()
#include "navigation.h"

// ================= waiting =================
// Stop the motors and wait until the vision system can see the marker.
void waitForVisible() {
  while (!isVisible()) {
    stopMotors();
    delay(50);
  }
}

// Stop and wait long enough for the vision system to send a fresh reading
// (it only updates ~3 times a second and lags behind).
static void stopAndSettle() {
  stopMotors();
  delay(SETTLE_MS);
  waitForVisible();
}

// ================= spinning =================
// Clockwise = left forward, right back.
void spinClockwise(int speed)        { setMotors(speed, -speed); }   // theta goes DOWN
void spinCounterClockwise(int speed) { setMotors(-speed, speed); }   // theta goes UP

// ================= which way are we facing? =================
// True if theta t is within `tol` of the direction dir.
//   FACE_UP = 1.57   FACE_DOWN = -1.57   FACE_RIGHT = 0   FACE_LEFT = 3.14 (same as -3.14)
static bool isFacing(float t, int dir, float tol) {
  if (dir == FACE_UP)    return (t > 1.57 - tol  && t < 1.57 + tol);
  if (dir == FACE_DOWN)  return (t > -1.57 - tol && t < -1.57 + tol);
  if (dir == FACE_RIGHT) return (t > -tol && t < tol);
  // FACE_LEFT: near +3.14 OR near -3.14 (the jump is right there)
  return (t > 3.14 - tol || t < -3.14 + tol);
}

// Pick the short way round, using the half-circle rule.
// Returns true = spin counter-clockwise (theta goes up), false = clockwise.
static bool shortWayIsCounterClockwise(float t, int dir) {
  bool rightHalf = (t > -1.57 && t < 1.57);
  bool topHalf   = (t > 0);

  if (dir == FACE_UP)    return rightHalf;    // right half: go up (CCW). left half: go down (CW)
  if (dir == FACE_DOWN)  return !rightHalf;   // right half: CW.  left half: CCW
  if (dir == FACE_RIGHT) return !topHalf;     // top half: CW down to 0. bottom half: CCW up to 0
  return topHalf;                        // FACE_LEFT: top half: CCW up to 3.14. bottom: CW down to -3.14
}

// ================= turning =================
// Stage 1: spin until roughly facing dir (stops a bit early because vision lags).
// Stage 2: stop, wait for a fresh reading, small bump, repeat until inside TURN_TOL.
//          If it overshot, the next bump automatically goes back the other way.
void turnToFace(int dir) {
  // ---- Stage 1: rough turn ----
  while (true) {
    waitForVisible();
    float t = getTheta();
    if (isFacing(t, dir, TURN_ROUGH_TOL)) break;

    if (shortWayIsCounterClockwise(t, dir)) spinCounterClockwise(TURN_SPEED);
    else                                    spinClockwise(TURN_SPEED);
    delay(20);
  }
  stopAndSettle();
  
  // ---- Stage 2: small bumps ----
  for (int i = 0; i < MAX_ADJUSTS; i++) {
    float t = getTheta();
    if (isFacing(t, dir, TURN_TOL)) break;      // close enough: done
  
    if (shortWayIsCounterClockwise(t, dir)) spinCounterClockwise(ADJUST_SPEED);
    else                                    spinClockwise(ADJUST_SPEED);
    delay(ADJUST_MS);
    stopAndSettle();
  }
  stopMotors();
  visionPrintValue("Facing: ", getTheta());
}

void turnToFaceUp()    { turnToFace(FACE_UP); }
void turnToFaceDown()  { turnToFace(FACE_DOWN); }
void turnToFaceLeft()  { turnToFace(FACE_LEFT); }
void turnToFaceRight() { turnToFace(FACE_RIGHT); }

// ================= lining up on x =================
// Before the long drive: get onto the line x = laneX first.
// Faces left or right, drives slowly until x is close, then stops.
void lineUpOnX(float laneX) {
  waitForVisible();
  float x = getX();
  if (x > laneX - X_TOL && x < laneX + X_TOL) return;   // already on the line

  bool facingRight = (x < laneX);                        // line is to the right: face right
  turnToFace(facingRight ? FACE_RIGHT : FACE_LEFT);
  float aim = facingRight ? 0.0 : 3.14;

  for (int attempt = 0; attempt < MAX_Y_ADJUSTS; attempt++) {
    stopAndSettle();
    float err = laneX - getX();                          // + = line is at a bigger x
      if (err > -X_LINEUP_TOL && err < X_LINEUP_TOL) break;   // close enough: done           // close enough: done

    // Facing right: bigger x is forward. Facing left: smaller x is forward.
    bool goForward   = facingRight ? (err > 0) : (err < 0);
    int  speed       = goForward ? Y_MOVE_SPEED : -Y_MOVE_SPEED;
    bool targetRight = (err > 0);

    unsigned long start = millis();
    while (millis() - start < 4000) {
      waitForVisible();
      float e = laneX - getX();
      if ((e > 0) != targetRight) break;                 // passed it
      if (e > -Y_EARLY && e < Y_EARLY) break;            // close: stop, it coasts the rest

      // Hold the heading. Wrap the difference so facing left (+3.14 / -3.14) works.
      float diff = getTheta() - aim;
      if (diff >  3.14) diff -= 6.28;
      if (diff < -3.14) diff += 6.28;
      int c = (int)(diff * STEER_GAIN);
      setMotors(speed + c, speed - c);
      delay(20);
    }
    stopMotors();
  }
  stopAndSettle();
  visionPrintValue("Lined up at x: ", getX());
}

// ================= fixing the heading =================
// Stop-and-bump until the OSV points at `aim` (within TURN_TOL).
// Bumps in place turn a big OSV much better than steering while driving.
// t > aim: pointing too far counter-clockwise -> bump clockwise (theta goes down).
static void fixHeading(float aim) {
  stopAndSettle();
  visionPrintValue("Fixing heading, aim: ", aim);
  for (int i = 0; i < MAX_ADJUSTS; i++) {
    float t = getTheta();
    if (t > aim - TURN_TOL && t < aim + TURN_TOL) break;   // pointing at aim: done

    if (t > aim) spinClockwise(ADJUST_SPEED);
    else         spinCounterClockwise(ADJUST_SPEED);
    delay(ADJUST_MS);
    stopAndSettle();
  }
}

// True if theta t is more than HEADING_FIX_TOL away from aim.
static bool wayOff(float t, float aim) {
  return (t > aim + HEADING_FIX_TOL || t < aim - HEADING_FIX_TOL);
}

// ================= driving along a line =================
// How far to lean back toward the line: bigger when further off, capped at MAX_LEAN.
static float laneLean(float x, float laneX) {
  float lean = LANE_GAIN * (x - laneX);
  if (lean >  MAX_LEAN) lean =  MAX_LEAN;
  if (lean < -MAX_LEAN) lean = -MAX_LEAN;
  return lean;
}

// Drive UP (facing 1.57) until y rises to stopY, staying on the line x = laneX.
void driveUpTo(float stopY, float laneX) {
  waitForVisible();
  fixHeading(1.57);                 // point straight up BEFORE moving
  int fixes = 0;

  while (true) {
    waitForVisible();
    float x = getX(), y = getY(), t = getTheta();
    if (y >= stopY) break;

    // Too far right (x > laneX): aim a bit left (bigger angle). Too far left: aim a bit right.
    float aim = 1.57 + laneLean(x, laneX);
    // Too far off to steer back: stop and fix. Only MAX_FIXES times per drive,
    // so if the bumps can't move the OSV it keeps driving instead of getting stuck.
    if (wayOff(t, aim) && fixes < MAX_FIXES) { fixes++; fixHeading(aim); continue; }

    // Pointing too far left of the aim (t > aim) -> c > 0 -> left side faster -> swings back right.
    int c = (int)((t - aim) * STEER_GAIN);
    int speed = (stopY - y < SLOW_ZONE) ? SLOW_SPEED : DRIVE_SPEED;
    setMotors(speed + c, speed - c);
    delay(20);
  }
  stopMotors();
}

// Drive DOWN (facing -1.57) until y drops to stopY, staying on the line x = laneX.
void driveDownTo(float stopY, float laneX) {
  waitForVisible();
  fixHeading(-1.57);                // point straight down BEFORE moving
  int fixes = 0;

  while (true) {
    waitForVisible();
    float x = getX(), y = getY(), t = getTheta();
    if (y <= stopY) break;

    // Too far right (x > laneX): aim a bit left (more negative). Too far left: aim a bit right.
    float aim = -1.57 - laneLean(x, laneX);
    // Too far off to steer back: stop and fix. Only MAX_FIXES times per drive,
    // so if the bumps can't move the OSV it keeps driving instead of getting stuck.
    if (wayOff(t, aim) && fixes < MAX_FIXES) { fixes++; fixHeading(aim); continue; }

    int c = (int)((t - aim) * STEER_GAIN);
    int speed = (y - stopY < SLOW_ZONE) ? SLOW_SPEED : DRIVE_SPEED;
    setMotors(speed + c, speed - c);
    delay(20);
  }
  stopMotors();
}

// Drive RIGHT (facing 0) until x reaches stopX, staying on the line y = laneY.
void driveRightTo(float stopX, float laneY, int speed) {
  waitForVisible();
  fixHeading(0);                    // point straight right BEFORE moving
  int fixes = 0;

  while (true) {
    waitForVisible();
    float x = getX(), y = getY(), t = getTheta();
    if (x >= stopX) break;

    // Too high (y > laneY): aim a bit down (negative angle). Too low: aim a bit up.
    float aim = 0 - laneLean(y, laneY);
    // Too far off to steer back: stop and fix. Only MAX_FIXES times per drive,
    // so if the bumps can't move the OSV it keeps driving instead of getting stuck.
    if (wayOff(t, aim) && fixes < MAX_FIXES) { fixes++; fixHeading(aim); continue; }

    // Pointing above the aim (t > aim) -> c > 0 -> left side faster -> swings back down.
    int c = (int)((t - aim) * STEER_GAIN);
    int s = (stopX - x < SLOW_ZONE) ? SLOW_SPEED : speed;
    setMotors(s + c, s - c);
    delay(20);
  }
  stopMotors();
}

// ================= moving to an exact y =================
// Drive SLOWLY and steadily forward or backward (not bumps) toward targetY, stop a little
// early (it coasts the rest), wait for a fresh reading, and check. If it's still more than
// Y_TOL off (it overshot or stopped short), drive again toward it. Usually 1-2 tries.
// facingUp = facing A (forward makes y bigger), otherwise facing B (forward makes y smaller).
void fixY(float targetY, bool facingUp, float tol) {
  for (int attempt = 0; attempt < MAX_Y_ADJUSTS; attempt++) {
    stopAndSettle();
    float err = targetY - getY();                  // + = target is at a bigger y
    if (err > -tol && err < tol) break;            // close enough: done

    // Facing up: bigger y is forward. Facing down: smaller y is forward.
    bool goForward = facingUp ? (err > 0) : (err < 0);
    int  speed = goForward ? Y_MOVE_SPEED : -Y_MOVE_SPEED;
    bool targetAbove = (err > 0);                  // which side of the target we start on

    float aim = facingUp ? 1.57 : -1.57;           // the straight direction to hold

    unsigned long start = millis();
    while (millis() - start < 3000) {              // never more than 3 s per try
      waitForVisible();
      float e = targetY - getY();
      if ((e > 0) != targetAbove) break;           // already crossed the target: stop
            float early = (attempt == 0) ? 0.08 : Y_EARLY;   // first (long) try: stop 8 cm early, it coasts
      if (e > -early && e < early) break;              // nearly there: stop, it coasts the rest      // nearly there: stop, it coasts the rest

      // Hold the heading while moving (forward OR backward), same steering as the drives:
      // pointing too far counter-clockwise (t > aim) -> c > 0 -> turns back clockwise.
      // This works the same way when backing up, so one formula covers both directions.
      int c = (int)((getTheta() - aim) * STEER_GAIN);
      setMotors(speed + c, speed - c);
      delay(20);
    }
    stopMotors();
  }
  stopAndSettle();
  visionPrintValue("Fixed y: ", getY());
}

// ================= changing lanes =================
// Move straight up or down to the lane y = laneY, then face right again.
void moveToLane(float laneY) {
  waitForVisible();
  float y = getY();

  if (y < laneY - LANE_Y_TOL || y > laneY + LANE_Y_TOL) {
    bool goUp = (y < laneY);
    turnToFace(goUp ? FACE_UP : FACE_DOWN);
      fixY(laneY, goUp, LANE_MOVE_TOL);   // facing the way we're going, so this drives forward           
  }
  stopAndSettle();
  turnToFaceRight();
}