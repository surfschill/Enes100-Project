#pragma once

// ----- setup -----
void setupMissionSensors();   

// ----- getting to the mission site -----
void goToMission();           // picks A or B based on where we start
void goToMissionA();
void goToMissionB();

// ----- the mission itself -----
int  countCandles();          // number of lit candles (0-5)
int  detectTopography();      // 0 = A, 1 = B, 2 = C, -1 = unknown
void doMission();             // measure both and send the results once

 void leaveMissionSite(bool facingUp);   // back up to the row's look spot, turn right