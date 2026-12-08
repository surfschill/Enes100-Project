#pragma once
#include <Arduino.h>


// ============= VISION SYSTEM =============
const char* const TEAM_NAME = "Jersey Mikes";   // our Team name 
const int MARKER_ID = 61;                       // number on the aruco marker
const int ROOM      = 1201;                     // 1116, 1120, or 1201 depending on the room we are testing in


const float THETA_OFFSET = 0.0;  //this is just the theta offset

// ============= ARENA=============
const float MISSION_A_STOP_Y = 1.0;   // stop here when driving up to A (arms can be aligned with the fire)
const float MISSION_B_STOP_Y = 1.0;   // stop here when driving down to B (mirror of A: same distance from the site)
const float MISSION_LANE_X   = 0.25;  // x of the straight line between B and A (measured with PathLogger)

// ============= DRIVING AND TURNING =============
// Turning: rough turn first, then small bumps
const int   TURN_SPEED     = 170;   // rough turn 
const float TURN_ROUGH_TOL = 0.25;  // rough turn stops this close (rad, ~14 deg) - early, because vision lags
const float TURN_TOL       = 0.04;  // "facing it" = within this (rad, ~2.3 deg)
const int   ADJUST_SPEED   = 190;   // each small bump (must still actually turn the OSV)
const int   ADJUST_MS      = 90;    // how long each bump lasts
const int   SETTLE_MS      = 500;   // how long otv waits after stopping so vision sends a fresh reading
const int   MAX_ADJUSTS    = 10;    // gives up bumping after this many

const int DRIVE_SPEED = 170;   // speed when not adjusting(small bumps) and not creeping (slow)
const int SLOW_SPEED  = 150;   // last stretch before a stop point, and lining up
const float SLOW_ZONE = 0.20;  // start slowing this far (m) before the stop point

// Lining up on x before the long drive
const float X_TOL        = 0.06;  // already within this of the line: skip lining up 
const float LINEUP_EARLY = 0.05;  // stop this far before the line 

// Staying on the line while driving
const float LANE_GAIN  = 3.0;  // lean 0.3 rad back toward the line for every 0.1 m off it
const float MAX_LEAN   = 0.15; // never lean more than ~9 degrees (always less than HEADING_FIX_TOL)
const float STEER_GAIN = 160;  // how hard to steer toward the aim (too high might cause zig zagging)
const float HEADING_FIX_TOL = 0.20;  // while driving: off by more than this (~11 deg) -> stop and bump back
const int   MAX_FIXES       = 3;     // at most this many stop-and-fix per drive (never gets stuck)

// ============= MOTOR DRIVER PINS =============
const int LEFT_EN   = 9;    // ENB (PWM ~9)
const int LEFT_IN1  = 10;   // IN3
const int LEFT_IN2  = 11;   // IN4
const int RIGHT_EN  = 6;    // ENA (PWM ~6)
const int RIGHT_IN1 = 8;    // IN2 (swapped so the right side goes forward)
const int RIGHT_IN2 = 7;    // IN1

// ============= MISSION SENSORS (BUTTONS) =============
const int BUTTON1 = 2;
const int BUTTON2 = 3;
const int BUTTON3 = 4;

const int FLAME_PINS[]    = {A0, A1};          // left arm, right arm
const int NUM_FLAME_PINS  = sizeof(FLAME_PINS) / sizeof(FLAME_PINS[0]);
const int FLAME_THRESHOLD = 780;   // no flame ~960, flame ~616 (measured over the candles)
const int FLAME_SAMPLES   = 10;    // readings averaged per sensor

// Counting the candles: the MIDDLE candle is always lit, so we only check the two outside rows.
// ROW_Y = marker y where the arm SENSORS are right over that row.
// Measure: place the OSV by hand with the sensors over the front row, read y; same for the back row.
const int   ALWAYS_LIT_CANDLES = 1;            // the middle candle
const int   NUM_ROWS           = 2;            // front row and back row (left + right candle each)
const float ROW_Y_A[]          = {1.00, 1.15}; // driving UP to A   (y gets bigger)
const float ROW_Y_B[]          = {0.95, 0.81}; // driving DOWN to B (y gets smaller)

// Creeping up to the block after counting ( we need to measure CONTACT_Y by placing the OSV by hand
// with the arms fully against the topography block and reading y on the vision page)
const float CONTACT_Y_A  = 1.25;   // marker y when touching the block at A (driving up)
const float CONTACT_Y_B  = 0.75;   // marker y when touching the block at B (driving down)
const int   CREEP_SPEED  = 160;    // slow, but must still move the OSV
const long  CREEP_MAX_MS = 4000;   // give up creeping after this long (safety)

// ============= ULTRASONIC SENSORS =============
const int LEFT_TRIG  = 12;
const int LEFT_ECHO  = 13;
const int RIGHT_TRIG = 5;
const int RIGHT_ECHO = A5;

// ============= OBSTACLE FIELD =============
// Rows: every row has exactly ONE obstacle somewhere (column 1 or column 2).
const float LANES[]   = {0.5, 1.0, 1.5};   // bottom, middle, top
const int   NUM_LANES = 3;
const int   MIDDLE_LANE = 1;               // index into LANES

const float COLUMN_1_X = 1.5;   // centers of the two obstacle columns
const float COLUMN_2_X = 2.3;

// Where the MARKER stops to look at each column (measure: OTV must be able to spin here
// without the arms or the back hitting anything).
const float CHECK_1_X      = 0.90;   // look at column 1 from here
const float CHECK_2_X      = 1.75;   // past column 1, look at column 2 from here
const float PAST_COLUMNS_X = 2.70;   // fully past column 2

const float LOOK_DIST   = 0.60;  // sensor reads closer than this = lane blocked
                                 // (sees the column in front, but not the one after it)
const float LANE_Y_TOL  = 0.05;  // within this of a lane's y = already in that lane
const int   BACKUP_MS   = 700;   // back away from the mission site before turning

// ============= GOAL =============
const float GOAL_LANE_Y = 0.5;   // 0.5 = bottom half (LOG),  1.5 = top half (LIMBO)
const float GOAL_X      = 3.70;  // drive until the marker passes this x
const int   GOAL_SPEED  = 255;   // full power to clim

// FOR NAVIGATION

// ========== ARENA DIMENSIONS ==========

const float ARENA_X = 4.0;
const float ARENA_Y = 2.0;

// Minimum center-to-border distance
const float BORDER_MARGIN = 0.25;

// ========== OBSTACLE LANES ==========

const int NUM_LANES = 3;

const float LANES[NUM_LANES] = {
  0.5, 1.0, 1.5
};

const int GOAL_LANE = 0;

// ========== NAVIGATION COORDINATES ==========

// Starting position
const float START_X = 0.50;
const float START_Y = 1.00;
const float START_THETA = 0.0;

// First navigation checkpoint
const float CHECKPOINT_X = 1.00;
const float CHECKPOINT_Y = 1.00;

// Obstacle columns
const float FIRST_COLUMN_X = 1.40;
const float SECOND_COLUMN_X = 2.20;
const float BETWEEN_COLUMNS_X = 1.80;

// Open zone
const float OPEN_ZONE_X = 2.80;

// Final log
const float LOG_ALIGN_X = 3.10;
const float LOG_X = 3.40;

// Goal position
const float GOAL_X = 3.70;
const float GOAL_Y = 0.50;

// ========== SENSOR SETTINGS ==========

// Distances in centimeters
const float LOOK_DIST = 55.0;
const float STOP_DIST = 20.0;

const int SETTLE_MS = 200;

// ========== MOTOR SETTINGS ==========

const int NORMAL_SPEED = 180;
const int RUMBLE_SPEED = 210;
const int LOG_SPEED = 230;

const float POSITION_TOL = 0.03;
const float HEADING_TOL = 0.08;

const unsigned long MOVE_TIMEOUT = 12000;


