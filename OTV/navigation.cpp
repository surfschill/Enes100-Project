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
static void stopAndSettle() {
  stopMotors();
  delay(SETTLE_MS);
  waitForVisible();
}

// ================= spinning =================
void spinClockwise(int speed)        { setMotors(speed, -speed); }   // theta goes DOWN
void spinCounterClockwise(int speed) { setMotors(-speed, speed); }   // theta goes UP

// ================= which way are we facing? =================

static bool isFacing(float t, int dir, float tol) {
  if (dir == FACE_UP)    return (t > 1.57 - tol  && t < 1.57 + tol);
  if (dir == FACE_DOWN)  return (t > -1.57 - tol && t < -1.57 + tol);
  if (dir == FACE_RIGHT) return (t > -tol && t < tol);
  // FACE_LEFT: near +3.14 OR near -3.14 (the jump is right there)
  return (t > 3.14 - tol || t < -3.14 + tol);
}

// Pick the short way round, using the half-circle rule.
static bool shortWayIsCounterClockwise(float t, int dir) {
  bool rightHalf = (t > -1.57 && t < 1.57);
  bool topHalf   = (t > 0);

  if (dir == FACE_UP)    return rightHalf;    // right half: go up (CCW). left half: go down (CW)
  if (dir == FACE_DOWN)  return !rightHalf;   // right half: CW.  left half: CCW
  if (dir == FACE_RIGHT) return !topHalf;     // top half: CW down to 0. bottom half: CCW up to 0
  return topHalf;                        // FACE_LEFT: top half: CCW up to 3.14. bottom: CW down to -3.14
}

// ================= turning =================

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
void lineUpOnX(float laneX) {
  waitForVisible();
  float x = getX();
  if (x > laneX - X_TOL && x < laneX + X_TOL) return;   // already on the line

  if (x > laneX) {
    // Too far right: face left and drive until x drops to the line
    turnToFaceLeft();
    while (true) {
      waitForVisible();
      if (getX() <= laneX + LINEUP_EARLY) break;        // stop a bit early (it coasts)
      setMotors(SLOW_SPEED, SLOW_SPEED);
      delay(20);
    }
  } else {
    // Too far left: face right and drive until x rises to the line
    turnToFaceRight();
    while (true) {
      waitForVisible();
      if (getX() >= laneX - LINEUP_EARLY) break;
      setMotors(SLOW_SPEED, SLOW_SPEED);
      delay(20);
    }
  }
  stopAndSettle();

  // If it Coasted past the line until close enough.
  
  bool facingLeft = (x > laneX);
  for (int i = 0; i < 3; i++) {
    float now = getX();
    bool overshot = facingLeft ? (now < laneX - X_TOL) : (now > laneX + X_TOL);
    if (!overshot) break;
    visionPrintValue("Overshot, backing up from x: ", now);
    while (true) {
      waitForVisible();
      float xb = getX();
      if (facingLeft ? (xb >= laneX - LINEUP_EARLY) : (xb <= laneX + LINEUP_EARLY)) break;
      setMotors(-SLOW_SPEED, -SLOW_SPEED);
      delay(20);
    }
    stopAndSettle();
  }
  visionPrintValue("Lined up at x: ", getX());
}

// ================= fixing the heading =================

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

// ================= changing lanes =================
// Move straight up or down to the lane y = laneY, then face right again.
void moveToLane(float laneY) {
  waitForVisible();
  float x = getX(), y = getY();

  if (y < laneY - LANE_Y_TOL) {
    turnToFaceUp();
    driveUpTo(laneY - LINEUP_EARLY, x);       // stop a bit early (it coasts)
  } else if (y > laneY + LANE_Y_TOL) {
    turnToFaceDown();
    driveDownTo(laneY + LINEUP_EARLY, x);
  }
  stopAndSettle();
  turnToFaceRight();
}