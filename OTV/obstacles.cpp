#include <Arduino.h>
#include "config.h"
#include "vision.h"
#include "motors.h"
#include "navigation.h"
#include "ultrasonic.h"
#include "obstacles.h"

// Hardware interface functions
float upperDistance();
float lowerDistance();
void setDrivePWM(int left, int right);

// ========== OBSTACLE TYPES ==========

enum ObstacleType {
  CLEAR,
  SOLID,
  LOW_OBSTACLE,
  UNKNOWN
};


// ============= SCANNING SURROUNDINGS =============
static bool laneIsClear() {
  stopMotors();
  delay(SETTLE_MS);

    const int SAMPLES = 5;
    float readings[SAMPLES];

    for (int i = 0; i < SAMPLES; i++) {
        readings[i] = frontDistance();

        // Reject invalid readings
        if (!isfinite(readings[i]) || readings[i] <= 0) {
            visionPrint("Invalid ultrasonic reading");
            return false;
        }

        delay(60);
    }

    // Sort readings from smallest to largest
    for (int i = 0; i < SAMPLES - 1; i++) {
        for (int j = i + 1; j < SAMPLES; j++) {
            if (readings[j] < readings[i]) {
                float temp = readings[i];
                readings[i] = readings[j];
                readings[j] = temp;
            }
        }
    }

    // Middle reading
    float d = readings[SAMPLES / 2];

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
      // tie: preference for the lane closer to the goal lane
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

// Erica's Navigation:

// This code establishes the arena outer border boundaries
  static bool insideArena(float x, float y) {

  return (
    x >= BORDER_MARGIN &&
    x <= ARENA_X - BORDER_MARGIN &&
    y >= BORDER_MARGIN &&
    y <= ARENA_Y - BORDER_MARGIN
  );
}
static bool safePosition() {

  if (!isVisible()) {
    stopMotors();
    return false;
  }

  float x = getX();
  float y = getY();

  if (!insideArena(x, y)) {
    stopMotors();
    return false;
  }

  return true;
}

// Initiate Navigation
bool navigateObstacles() {

  stopMotors();

  if (!safePosition()) {
    return false;
  }

  // Verify starting position
  if (abs(getX() - START_X) > 0.05 ||
      abs(getY() - START_Y) > 0.05) {
    return false;
  }

  // STEP 1: Face EAST (theta = 0)
  turnToAngle(EAST);

  // STEP 2: Drive to (1.0, 1.0)
  if (!driveSegment(1.0, 1.0,
                    NORMAL_SPEED, false)) {
    return false;
  }

  // STEP 3: Move SOUTH to bottom lane
  // changeLane() handles the theta angles
  if (!changeLane(GOAL_LANE)) {
    return false;
  }

  // STEP 4: Face EAST and pass first column
  turnToAngle(EAST);

  if (!passColumn(FIRST_COLUMN_X,
                  BETWEEN_COLUMNS_X)) {
    return false;
  }

  // STEP 5: Face EAST and pass second column
  turnToAngle(EAST);

  if (!passColumn(SECOND_COLUMN_X,
                  OPEN_ZONE_X)) {
    return false;
  }

  // STEP 6: Align with and traverse log
  if (!crossLog()) {
    return false;
  }

  // STEP 7: Stop in goal zone
  stopMotors();

  visionPrint("Goal reached!");

  return true;
}
// Obstacle Avoidance
static bool changeLane(int targetLane) {

  if (targetLane < 0 || targetLane >= NUM_LANES) {
    return false;
  }

  float currentX = getX();
  float currentY = getY();
  float targetY = LANES[targetLane];

  if (!insideArena(currentX, targetY)) {
    return false;
  }

  // Move NORTH
  if (targetY > currentY + POSITION_TOL) {

    turnToAngle(NORTH);

  }

  // Move SOUTH
  else if (targetY < currentY - POSITION_TOL) {

    turnToAngle(SOUTH);

  }

  // Already in correct lane
  else {

    turnToAngle(EAST);
    return safePosition();

  }

  if (!safePosition()) {
    return false;
  }

  // Drive to the new lane
  if (!driveSegment(
        currentX,
        targetY,
        NORMAL_SPEED,
        false
      )) {
    return false;
  }

  stopMotors();

  // Always face the obstacle column again
  turnToAngle(EAST);

  return safePosition();
}

// Obstacle Type

enum ObstacleType {
  CLEAR,
  LEFT_BLOCKED,
  RIGHT_BLOCKED,
  BOTH_BLOCKED,
  UNKNOWN
};

static ObstacleType detectObstacle(float limit) {

  stopMotors();
  delay(150);

  float left = leftDistance();

  delay(SENSOR_DELAY);

  float right = rightDistance();

  // Check for invalid measurements
  if (!isfinite(left) || !isfinite(right) ||
      left <= 0 || right <= 0) {

    return UNKNOWN;
  }

  bool leftBlocked = left < limit;
  bool rightBlocked = right < limit;

  if (leftBlocked && rightBlocked) {
    return BOTH_BLOCKED;
  }

  if (leftBlocked) {
    return LEFT_BLOCKED;
  }

  if (rightBlocked) {
    return RIGHT_BLOCKED;
  }

  return CLEAR;
}

//Preferred Lane
static int preferredLane(
  int lane,
  ObstacleType obstacle
) {

  // Obstacle on left: consider moving south
  if (obstacle == LEFT_BLOCKED) {

    if (lane > 0) {
      return lane - 1;
    }
  }

  // Obstacle on right: consider moving north
  if (obstacle == RIGHT_BLOCKED) {

    if (lane < NUM_LANES - 1) {
      return lane + 1;
    }
  }

  // Prefer the lane closest to the log
  if (lane > GOAL_LANE) {
    return lane - 1;
  }

  if (lane < NUM_LANES - 1) {
    return lane + 1;
  }

  return -1;
}

