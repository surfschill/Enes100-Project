#pragma once

// The two ultrasonic sensors on the front of the arms.

void  setupUltrasonics();      // call once in setup()
float readDistance(int trigPin, int echoPin);   // meters (4.0 = nothing seen)
float frontDistance();         // the CLOSER of the two sensors, in meters