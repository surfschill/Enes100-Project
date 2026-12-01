#include "vision.h"
#include "motors.h"
#include "navigation.h"
#include "mission.h"
#include "obstacles.h"
#include "goal.h"


void setup() {
  setupMotors();
  stopMotors();
  setupMissionSensors();   // button pins
  visionBegin();
  visionPrint("Setup done");
  delay(2000);

  goToMission();
  stopMotors();
  doMission();             // count candles, creep up, read topography, send results
  //navigateObstacles();
  //goToGoal();
  stopMotors();
  visionPrint("Finished");
}



void loop() {

    
}

