#pragma once

// Toolbox used by every stage (mission, obstacles, goal).

// Directions for turnToFace()
const int FACE_UP    = 0;   //  1.57 (toward A)
const int FACE_DOWN  = 1;   // -1.57 (toward B)
const int FACE_LEFT  = 2;   //  3.14 / -3.14
const int FACE_RIGHT = 3;   //  0

void waitForVisible();                  // stop and wait until the marker is seen

void spinClockwise(int speed);          // theta goes DOWN
void spinCounterClockwise(int speed);   // theta goes UP

void turnToFace(int dir);               // rough turn, then small bumps until facing dir
void turnToFaceUp();
void turnToFaceDown();
void turnToFaceLeft();
void turnToFaceRight();

// Get onto the line x = laneX (face left/right, drive, stop) before the long drive.
void lineUpOnX(float laneX);

// Drive forward until y reaches stopY, steering to stay on the line x = laneX.
void driveUpTo(float stopY, float laneX);     // facing up (1.57)
void driveDownTo(float stopY, float laneX);   // facing down (-1.57)

// Drive forward facing right until x reaches stopX, staying on the line y = laneY.
void driveRightTo(float stopX, float laneY, int speed);

// Go straight up/down into the lane y = laneY, then face right.
void moveToLane(float laneY);

// Stop-and-bump forward or backward until y is within Y_TOL of targetY.
// facingUp = facing A (forward = bigger y), otherwise facing B (forward = smaller y).
void fixY(float targetY, bool facingUp, float tol);