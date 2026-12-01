#pragma once

// Everything that talks to the vision system goes through here.

void  visionBegin();                     

bool  isVisible();                       // can the camera see our marker?
float getX();
float getY();
float getTheta();                        

void  visionPrint(const char* msg);
void  visionPrintValue(const char* label, float value);

void  sendMissionResults(int candles, int topography);   // topography: 0=A, 1=B, 2=C, -1=unknown