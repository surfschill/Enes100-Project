#include <Arduino.h>
#include "config.h"
#include "vision.h"
#include "motors.h"
#include "navigation.h"
#include "goal.h"


void goToGoal() {
  visionPrint("Goal: start");
  moveToLane(GOAL_LANE_Y);
  driveRightTo(GOAL_X, GOAL_LANE_Y, GOAL_SPEED);
  stopMotors();
  visionPrint("Goal: reached");
}