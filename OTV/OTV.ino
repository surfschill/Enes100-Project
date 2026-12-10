#include <Arduino.h>
#include "vision.h"
#include "motors.h"
#include "navigation.h"
#include "mission.h"
#include "obstacles.h"
#include "goal.h"
#include "ultrasonic.h"

// ===== WHAT TO RUN =====
// 0 = full run          (start square -> mission -> obstacles -> goal)
// 1 = leave + obstacles (place it by hand against the block, facing it, like the mission just finished)
// 2 = obstacles only    (place it by hand at a row's look spot, facing right)
// 3 = obstacles + goal  (same placement as 2)
const int TEST_MODE = 0;

void setup() {
  setupMotors();
  stopMotors();
  setupMissionSensors();   // button pins
  setupUltrasonics();      // TRIG pins as outputs
  visionBegin();
  visionPrintValue("Setup done, TEST_MODE = ", TEST_MODE);
  delay(2000);             // time to step back

  if (TEST_MODE == 0) {
    goToMission();
    stopMotors();
    doMission();           // ends with backing up + turning right
    navigateObstacles();
    goToGoal();
  }
  else if (TEST_MODE == 1) {
    waitForVisible();
    leaveMissionSite(getTheta() > 0);   // facing up = at A, facing down = at B
    navigateObstacles();
  }
  else if (TEST_MODE == 2) {
    navigateObstacles();
  }
  else if (TEST_MODE == 3) {
    navigateObstacles();
    goToGoal();
  }

  stopMotors();
  visionPrint("Finished");
}

void loop() {}