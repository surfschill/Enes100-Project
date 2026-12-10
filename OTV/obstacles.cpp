#include <Arduino.h>
#include "config.h"
#include "vision.h"
#include "motors.h"
#include "navigation.h"
#include "ultrasonic.h"
#include "obstacles.h"

// The plan:
//   1. doMission already left us at the LOOK SPOT of the start-side row, facing right.
//   2. Drive to CHECK_1_X and LOOK (3 readings, majority vote). Blocked? Move to another
//      lane's look spot and look again. Clear? Drive through to CHECK_2_X.
//   3. Column 2: same thing, but use what we learned at column 1 (see "THE ROW RULE").
//   4. While driving through: if x stops growing for STUCK_MS, we hit something the sensor
//      missed -> back up, call that lane blocked, try another.
// Vision tells us WHERE we are. The ultrasonic only answers "is this lane blocked?"
//
// THE ROW RULE (Arena Details): every lane has exactly ONE obstacle, in column 1 OR 2.
//   Lane blocked at column 1  ->  that lane is CLEAR at column 2.
//   Lane clear   at column 1  ->  that lane is BLOCKED at column 2.
//
// ONLY THE LEFT SENSOR WORKS: it sits SENSOR_Y_OFFSET above the marker (when facing right).
// So we LOOK from y = lane - SENSOR_Y_OFFSET, which puts the beam on the lane's center.
// When driving through we steer back to the lane's center.

// What we know about column 2 for each lane: -1 = don't know, 0 = clear, 1 = blocked
static int column2[NUM_LANES];

// Where the marker has to be so the LEFT sensor's beam is on the lane's center
static float lookY(int lane) { return LANES[lane] - SENSOR_Y_OFFSET; }

// ============= LOOKING =============
// Stop, let the OSV settle, then read the sensor LOOKS times.
// Blocked only if MORE THAN HALF the readings say blocked (one bad echo can't fool it).
static bool laneIsClear() {
  stopMotors();
  delay(SETTLE_MS);
  visionPrintValue("Looking from y: ", getY());
  
  int saysBlocked = 0;
  for (int i = 0; i < LOOKS; i++) {
    float d = frontDistance();
    visionPrintValue("Front distance: ", d);
    if (d < LOOK_DIST) saysBlocked++;
    delay(100);
  }
  return saysBlocked * 2 <= LOOKS;      // 3 looks: blocked if 2 or 3 say blocked
}

// ============= DRIVING THROUGH (with stuck check) =============
// Drive right to passX, steering toward laneY (the lane's center).
// Returns true if it got there, false if it got STUCK (x stopped growing for STUCK_MS).
static bool driveThrough(float passX, float laneY) {
  turnToFaceRight();
  waitForVisible();
  float bestX = getX();
  unsigned long lastProgress = millis();

  while (true) {
    waitForVisible();
    float x = getX(), y = getY(), t = getTheta();
    if (x >= passX) { stopMotors(); return true; }

    // Still moving? Remember the furthest x and when we got there.
    if (x > bestX + STUCK_MOVE) { bestX = x; lastProgress = millis(); }
    if (millis() - lastProgress > (unsigned long)STUCK_MS) {
      stopMotors();
      visionPrint("Stuck: x stopped growing, something is in this lane");
      return false;
    }

    // Too high (y > laneY): aim a bit down. Too low: aim a bit up. Never more than MAX_LEAN.
    float lean = (y - laneY) * LANE_GAIN;
    if (lean >  MAX_LEAN) lean =  MAX_LEAN;
    if (lean < -MAX_LEAN) lean = -MAX_LEAN;
    float aim = -lean;

    int c = (int)((t - aim) * STEER_GAIN);
    setMotors(DRIVE_SPEED + c, DRIVE_SPEED - c);
    delay(20);
  }
}

// Back straight up (still facing right) until x is STUCK_BACKUP smaller, max 2.5 s.
static void backUpAfterStuck() {
  waitForVisible();
  float startX = getX();
  unsigned long start = millis();
  while (millis() - start < 2500) {
    waitForVisible();
    if (getX() <= startX - STUCK_BACKUP) break;
    int c = (int)((getTheta() - 0) * STEER_GAIN);      // hold theta 0 while reversing
    setMotors(-SLOW_SPEED + c, -SLOW_SPEED - c);
    delay(20);
  }
  stopMotors();
  delay(SETTLE_MS);
}

// ============= CENTERING ON A LANE (for tight gaps) =============
// Put the BODY (marker) exactly on the lane's center before driving through a gap:
// turn up or down, fixY to the exact y (within Y_TOL = 1.5 cm), turn back to face right.
static void centerOnLane(float laneY) {
  waitForVisible();
  float err = laneY - getY();
  if (err > -CENTER_TOL && err < CENTER_TOL) return;     // already centered
  bool goUp = (err > 0);
  turnToFace(goUp ? FACE_UP : FACE_DOWN);
  fixY(laneY, goUp, CENTER_TOL);
  turnToFaceRight();
}

// ============= PICKING THE NEXT LANE =============
// Closest lane we haven't tried yet. If two are equally close (we're in the middle),
// pick the one on the goal side, so we're already closer to the goal lane.
// Returns -1 if every lane has been tried.
static int nextLane(int lane, bool tried[]) {
  int best = -1;
  for (int i = 0; i < NUM_LANES; i++) {
    if (tried[i]) continue;
    if (best == -1) { best = i; continue; }

    int distI    = abs(i - lane);
    int distBest = abs(best - lane);
    if (distI < distBest) best = i;
    if (distI == distBest) {
      // tie: prefer the lane closer to the goal lane
      float iToGoal    = LANES[i] - GOAL_LANE_Y;
      float bestToGoal = LANES[best] - GOAL_LANE_Y;
      if (iToGoal < 0) iToGoal = -iToGoal;
      if (bestToGoal < 0) bestToGoal = -bestToGoal;
      if (iToGoal < bestToGoal) best = i;
    }
  }
  return best;
}

// ============= ONE COLUMN =============
// column = 1 or 2. We're at the check point, facing right, in `lane`.
// Find a clear lane, drive through to passX. Returns the lane we went through.
static int getThroughColumn(int column, int lane, float passX) {
  bool tried[NUM_LANES] = {false, false, false};

  // Column 2: lanes we already KNOW are blocked (from the row rule) count as tried
  if (column == 2) {
    for (int i = 0; i < NUM_LANES; i++) if (column2[i] == 1) tried[i] = true;
  }

  while (true) {
    // This lane is out: pick another one
    if (tried[lane]) {
      int next = nextLane(lane, tried);
      if (next == -1) {
        // Every lane looked blocked (bad readings?). Forget it all and look again.
        visionPrint("Every lane looked blocked, looking again");
        for (int i = 0; i < NUM_LANES; i++) tried[i] = false;
        if (column == 2) for (int i = 0; i < NUM_LANES; i++) column2[i] = -1;
        continue;
      }
      lane = next;
      visionPrintValue("Changing to lane y = ", LANES[lane]);
    }

    bool clear;
    if (column == 2 && column2[lane] == 0) {
      // Known clear from column 1: no need to look, just get in the lane
      visionPrintValue("Known clear (row rule), lane y = ", LANES[lane]);
      clear = true;
    } else {
      moveToLane(lookY(lane));             // look spot: beam on the lane's center
      clear = laneIsClear();
      if (column == 1) column2[lane] = clear ? 1 : 0;    // the row rule
    }

    if (clear) {
      visionPrintValue("Clear, going through lane y = ", LANES[lane]);
      centerOnLane(LANES[lane]);           // body exactly on the row's center before the gap
      if (driveThrough(passX, LANES[lane])) return lane;

      // Got stuck: the sensor missed it. Back up and call this lane blocked.
      backUpAfterStuck();
      if (column == 1) column2[lane] = 0;    // blocked at column 1 -> clear at column 2
    } else {
      visionPrint("Blocked");
    }
    tried[lane] = true;
  }
}

// ============= THE WHOLE OBSTACLE FIELD =============
void navigateObstacles() {
  visionPrint("Obstacles: start");
  for (int i = 0; i < NUM_LANES; i++) column2[i] = -1;

  // doMission backed up to a row's look spot and turned right. Start in the row we're in:
  // the one whose look spot is closest to our y.
  int lane = MIDDLE_LANE;
  visionPrintValue("Starting in lane y = ", LANES[lane]);
  moveToLane(lookY(lane));                       // does nothing if already there
  driveRightTo(CHECK_1_X, lookY(lane), DRIVE_SPEED);

  lane = getThroughColumn(1, lane, CHECK_2_X);        // column 1
  lane = getThroughColumn(2, lane, PAST_COLUMNS_X);   // column 2

  stopMotors();
  visionPrint("Obstacles: done");
}