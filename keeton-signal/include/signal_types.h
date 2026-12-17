/* signal_types.h
 * Shared types for the traffic signal controllers.
 * Nothing in here touches hardware, so the same logic runs on a PC
 * (tests and simulator) and on the MSPM0G3507 LaunchPad.
 */
#ifndef SIGNAL_TYPES_H
#define SIGNAL_TYPES_H

#include <stdbool.h>
#include <stdint.h>

/* Lamp colors use one bit each, so a lamp value can drive three LEDs directly. */
typedef enum {
  LAMP_GREEN  = 1,
  LAMP_YELLOW = 2,
  LAMP_RED    = 4
} lamp_t;

/* Pedestrian head. */
typedef enum {
  PED_OFF  = 0,  /* dark, used for the flashing don't-walk blink */
  PED_DONT = 1,  /* solid or flashing red hand */
  PED_WALK = 2   /* walking person */
} ped_t;

/* Approach A is the main street (Dean Keeton, east-west).
 * Approach B is the cross street (north-south). */
typedef struct {
  bool car_a;  /* car waiting on approach A */
  bool car_b;  /* car waiting on approach B */
  bool ped;    /* walk button pressed */
} sensors_t;

typedef struct {
  lamp_t a;
  lamp_t b;
  ped_t  walk;
} lights_t;

/* All times in milliseconds. */
typedef struct {
  uint32_t min_green;     /* shortest green once a phase starts */
  uint32_t max_extend;    /* longest a green can hold after a conflicting call shows up */
  uint32_t gap;           /* end green early if no car shows up for this long */
  uint32_t ped_extend;    /* tighter cap on the extension while a walker is waiting */
  uint32_t yellow;
  uint32_t all_red;       /* clearance after each yellow and after the walk */
  uint32_t walk;          /* solid walk time */
  uint32_t flash_total;   /* flashing don't-walk time */
  uint32_t flash_period;  /* one on or off step of the flash */
} timing_t;

/* Timings taken from the original Lab 4 build:
 * 2000 ms green, 500 ms yellow, 500 ms all red, 1000 ms walk,
 * and four 1000 ms flash steps. max_extend, gap and ped_extend are new
 * for the adaptive controller. */
#ifndef PED_EXTEND
#define PED_EXTEND 1000
#endif
static const timing_t TIMING_DEFAULT = {
  .min_green    = 2000,
  .max_extend   = 4000,
  .gap          = 1000,
  .ped_extend   = PED_EXTEND,
  .yellow       = 500,
  .all_red      = 500,
  .walk         = 1000,
  .flash_total  = 4000,
  .flash_period = 1000
};

#endif
