#pragma once
#include <Arduino.h>

// All the numbers you tune in lab live here. Change a value, re-upload, test.

// ============= VISION SYSTEM =============
const char* const TEAM_NAME = "Jersey Mikes";   
const int MARKER_ID = 61;                       
const int ROOM      = 1201;                     // 1116, 1120, or 1201

// Theta reading when physically facing straight up, minus 1.57 (re-measure in each room)
const float THETA_OFFSET_A = +0.02;
const float THETA_OFFSET_B = -0.06;   // bottom half (B side): -1.67 measured facing down -> -1.67 - (-1.57)

// ============= ARENA (measure in your lab room) =============
const float MISSION_A_STOP_Y = 0.8;   // stop here when driving up to A (arms must not reach the candles)
const float MISSION_B_STOP_Y = 1.15;   // stop here when driving down to B (mirror of A: same distance from the site)
const float MISSION_LANE_X   = 0.25;  // x of the straight line between B and A
const float MISSION_B_LANE_X = 0.35;  // line used when going to B (measured)

// ============= DRIVING AND TURNING =============
// Turning: rough turn first, then small bumps
const int   TURN_SPEED     = 175;   // rough turn (high enough that neither side stalls)
const float TURN_ROUGH_TOL = 0.25;  // rough turn stops this close (rad, ~14 deg) - early, because vision lags
const float TURN_TOL       = 0.025;  // "facing it" = within this (rad, ~2.3 deg)
const int   ADJUST_SPEED   = 190;   // each small bump 
const int   ADJUST_MS      = 60;    // how long each bump lasts
const int   SETTLE_MS      = 500;   // wait after stopping so vision sends a fresh reading
const int   MAX_ADJUSTS    = 12;    // give up bumping after this many

const int DRIVE_SPEED = 150;
const int SLOW_SPEED  = 130;   // last stretch before a stop point, and lining up
const float SLOW_ZONE = 0.20;  // start slowing this far (m) before the stop point

// Lining up on x before the long drive
const float X_TOL        = 0.10;  // already within this of the line: skip lining up (placed in the square = skip)
const float LINEUP_EARLY = 0.05;  // stop this far before the line (it coasts the rest)

// Staying on the line while driving
const float LANE_GAIN  = 3.0;  // lean 0.3 rad back toward the line for every 0.1 m off it
const float MAX_LEAN   = 0.15; // never lean more than ~9 degrees (always less than HEADING_FIX_TOL)
const float STEER_GAIN = 160;  // how hard to steer toward the aim (too high = zig-zag)
const float HEADING_FIX_TOL = 0.20;  // while driving: off by more than this (~11 deg) -> stop and bump back
const int   MAX_FIXES       = 3;     // at most this many stop-and-fix per drive (never gets stuck)

// ============= MOTOR DRIVER PINS =============
const int LEFT_EN   = 9;    // ENB (PWM ~9)
const int LEFT_IN1  = 10;   // IN3
const int LEFT_IN2  = 11;   // IN4
const int RIGHT_EN  = 5;    // ENA (PWM ~5)
const int RIGHT_IN1 = 8;    // IN2 (swapped so the right side goes forward)
const int RIGHT_IN2 = 7;    // IN1

// ============= MISSION SENSORS (match your wiring) =============
const int BUTTON1 = 2;
const int BUTTON2 = 3;
const int BUTTON3 = 4;

const int FLAME_PINS[]    = {A0, A1};          // left arm, right arm
const int NUM_FLAME_PINS  = sizeof(FLAME_PINS) / sizeof(FLAME_PINS[0]);
const int FLAME_THRESHOLD = 780;   // no flame ~960, flame ~616 (measured over the candles)
const int FLAME_SAMPLES   = 10;    // readings averaged per sensor

// Candle counting ON/OFF.
// false = skip the flame counting: just drive into the block (suppression) and read the buttons.
// CANDLE_GUESS = what to report for the candle count when not counting (-1 = report nothing).
const bool COUNT_CANDLES = false;
const int  CANDLE_GUESS  = -1;

// Counting the candles: stop with the arm SENSORS right over each outside row, count, move on.
// The MIDDLE candle is always lit, so the count starts at 1.
// ROW_Y = marker y when the sensors are right over that row. MEASURE with PositionReader:
// place the OSV by hand with the sensors over the front row, read y; same for the back row.
const int   ALWAYS_LIT_CANDLES = 1;            // the middle candle
const int   NUM_ROWS           = 2;            // front row and back row (left + right candle each)
const float ROW_Y_A[]          = {1.13, 1.26}; // at A (facing up):   front row, back row (measured)
const float ROW_Y_B[]          = {0.87, 0.74}; // at B (facing down): mirror of A - MEASURE to confirm

// Exact-y stops (fixY): drive slowly toward the row, stop a bit early, check, repeat if needed
const float X_LINEUP_TOL  = 0.03;   // lining up on x under the mission site
const float LEAVE_TOL     = 0.05;   // backing up after the mission (testing looser)
const float LANE_MOVE_TOL = 0.10;   // moving to a row to LOOK (testing looser)
const float CENTER_TOL    = 0.05;   // centering before a gap - keep tight-ish
const float ROW_Y_TOL     = 0.02;   // candle rows (unused right now)  
const float Y_EARLY       = 0.03;   // stop this far before the row (it coasts the rest)
const int   Y_MOVE_SPEED  = 120;    // slow, steady speed (high enough that BOTH sides move)
const int   MAX_Y_ADJUSTS = 6;      // tries before giving up (usually 1-2 are enough)

const int LEAVE_SPEED = 90;

// Creeping up to the block after counting (measure CONTACT_Y by placing the OSV by hand
// with the arms fully against the topography block and reading y on the vision page)
const float CONTACT_Y_A  = 1.23;   // marker y when touching the block at A (driving up, measured)
const float CONTACT_Y_B  = 0.80;   // marker y when touching the block at B (mirror of A - MEASURE to confirm)
const int   CREEP_SPEED  = 160;    // slow, but must still move the OSV
const int   BUTTON_SETTLE_MS = 3000;  // after button 1 clicks: wait this long before reading all buttons

// Sweeping back and forth over the candles so the (passive) suppression reaches every flame.
// The OSV drives between NEAR and FAR (marker y) SWEEPS times, holding its heading.
// FAR must stay short of the block (smaller than CONTACT_Y at A, bigger than CONTACT_Y at B).
const int   SWEEPS          = 4;      // how many times back and forth
const int   SWEEP_SPEED     = 130;    // steady speed (high enough that both sides move)
const float SWEEP_NEAR_Y_A  = 1.0;   // at A: start of the sweep
const float SWEEP_FAR_Y_A   = 1.18;   // at A: far end of the sweep (arm length further)
const float SWEEP_NEAR_Y_B  = 0.90;   // at B: mirror of A - MEASURE to confirm
const float SWEEP_FAR_Y_B   = 0.85;   // at B: mirror of A - MEASURE to confirm
const long  CREEP_MAX_MS = 6000;   // give up creeping after this long (safety; longer creep now)
const int   SWEEP_PAUSE_MS   = 1500;  // pause at the near spot after each back pass, before straightening

// ============= ULTRASONIC SENSORS (front of the arms - match your wiring) =============
const int LEFT_TRIG  = 12;
const int LEFT_ECHO  = 13;
const int RIGHT_TRIG = A4;
const int RIGHT_ECHO = A5;
const bool USE_RIGHT_ULTRASONIC = false;   // right sensor burned: ignore it until replaced

// ============= OBSTACLE FIELD (from Arena Details) =============
// Rows: every row has exactly ONE obstacle somewhere (column 1 or column 2).
const float LANES[]   = {0.50, 1.07, 1.67};   // bottom, middle, top
const int   NUM_LANES = 3;
const int   MIDDLE_LANE = 1;               // index into LANES

const float COLUMN_1_X = 1.5;   // centers of the two obstacle columns
const float COLUMN_2_X = 2.3;

// Where the MARKER stops to look at each column (measure: OTV must be able to spin here
// without the arms or the back hitting anything).
const float CHECK_1_X      = 0.58;   // look at column 1 from here
const float CHECK_2_X      = 1.48;   // past column 1, look at column 2 from here
const float PAST_COLUMNS_X = 2.70;   // fully past column 2

const float LOOK_DIST   = 0.30;  // sensor reads closer than this = lane blocked
                                 // (sees the column in front, but not the one after it)
const float LANE_Y_TOL  = 0.12;  // within this of a lane's y = already in that lane

// Only the LEFT ultrasonic works. Facing right, it sits this far ABOVE the marker (measure it:
// sideways distance from the marker's center to the left sensor). We look from
// y = lane - SENSOR_Y_OFFSET so its beam goes right down the lane's center.
// (After the mission the OSV also backs up to the middle lane's look spot: 1.0 - this.)
const float SENSOR_Y_OFFSET = 0.00;
const int   LOOKS        = 3;     // readings per look; blocked only if most of them say so
const int   STUCK_MS     = 5600;  // driving through: x hasn't grown for this long = stuck
const float STUCK_MOVE   = 0.02;  // x has to grow by at least this to count as moving
const float STUCK_BACKUP = 0.25;  // when stuck: back up this far before changing lanes

// ============= GOAL =============
const float GOAL_LANE_Y = 0.51;   // 0.5 = bottom half (LOG),  1.5 = top half (LIMBO)
const float GOAL_X      = 3.70;  // drive until the marker passes this x
const int   GOAL_SPEED  = 255;   // full power to climb the log