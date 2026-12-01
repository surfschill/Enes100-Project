#include <Arduino.h>
#include "config.h"
#include "vision.h"
#include "motors.h"
#include "navigation.h"
#include "ultrasonic.h"
#include "obstacles.h"



// ============= LOOKING =============
static bool laneIsClear() {
  stopMotors();
  delay(SETTLE_MS);
  float d = frontDistance();
  visionPrintValue("Front distance: ", d);
  return d > LOOK_DIST;
}

// ============= PICKING THE NEXT LANE =============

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

static int getThroughColumn(int lane, float passX) {
  bool tried[NUM_LANES] = {false, false, false};

  while (true) {
    if (laneIsClear()) {
      visionPrintValue("Clear, going through lane y = ", LANES[lane]);
      driveRightTo(passX, LANES[lane], DRIVE_SPEED);
      return lane;
    }

    visionPrint("Blocked, changing lanes");
    tried[lane] = true;
    int next = nextLane(lane, tried);
    if (next == -1) {
      // Every lane looked blocked (bad reading?). Start over and look again.
      for (int i = 0; i < NUM_LANES; i++) tried[i] = false;
      tried[lane] = true;
      next = nextLane(lane, tried);
    }
    lane = next;
    moveToLane(LANES[lane]);     // turn up/down, drive to the lane, face right again
  }
}

// ============= THE WHOLE OBSTACLE FIELD =============
void navigateObstacles() {
  visionPrint("Obstacles: start");

  // Back away from the mission site so the arms don't hit it when we turn
  setMotors(-SLOW_SPEED, -SLOW_SPEED);
  delay(BACKUP_MS);
  stopMotors();
  delay(SETTLE_MS);

  // Middle lane first: from there every other lane is only one move away
  int lane = MIDDLE_LANE;
  moveToLane(LANES[lane]);
  driveRightTo(CHECK_1_X, LANES[lane], DRIVE_SPEED);

  lane = getThroughColumn(lane, CHECK_2_X);        // column 1
  lane = getThroughColumn(lane, PAST_COLUMNS_X);   // column 2

  stopMotors();
  visionPrint("Obstacles: done");
}