#include <Arduino.h>
#include "config.h"
#include "ultrasonic.h"

// ============= SETUP =============
void setupUltrasonics() {
  pinMode(LEFT_TRIG, OUTPUT);  pinMode(LEFT_ECHO, INPUT);
  pinMode(RIGHT_TRIG, OUTPUT); pinMode(RIGHT_ECHO, INPUT);
  digitalWrite(LEFT_TRIG, LOW);
  digitalWrite(RIGHT_TRIG, LOW);
}

// ============= ONE READING =============
static float pingOnce(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long us = pulseIn(echoPin, HIGH, 25000);   // give up after 25 ms (~4 m)
  if (us == 0) return 4.0;                            // no echo = nothing in front
  return us * 0.000343 / 2.0;                         // speed of sound 343 m/s
}

// ============= STEADY READING =============

float readDistance(int trigPin, int echoPin) {
  float a = pingOnce(trigPin, echoPin); delay(30);
  float b = pingOnce(trigPin, echoPin); delay(30);
  float c = pingOnce(trigPin, echoPin); delay(30);

  if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
  if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
  return c;
}

// ============= BOTH SENSORS(left one works only currently) =============

float frontDistance() {
  float left = readDistance(LEFT_TRIG, LEFT_ECHO);
  if (!USE_RIGHT_ULTRASONIC) return left;          // right sensor dead: left only

  float right = readDistance(RIGHT_TRIG, RIGHT_ECHO);
  return (left < right) ? left : right;
}