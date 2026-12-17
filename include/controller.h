/* controller.h
 * Two controllers with the same interface:
 *   adaptive_*  actuated control that reacts to the car sensors
 *   fixed_*     fixed cycle that ignores the car sensors (the baseline)
 *
 * Both are driven by a tick: call *_step every dt_ms with the current
 * sensors and it returns the lights to show. Nothing blocks, so the
 * step can run inside a timer interrupt.
 */
#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "signal_types.h"

typedef enum {
  ST_A_GREEN,
  ST_A_YELLOW,
  ST_A_CLEAR,
  ST_B_GREEN,
  ST_B_YELLOW,
  ST_B_CLEAR,
  ST_WALK,
  ST_FLASH,
  ST_WALK_CLEAR,
  ST_COUNT
} state_t;

typedef enum { SERVE_A = 0, SERVE_B = 1, SERVE_PED = 2 } serve_t;

typedef struct {
  timing_t t;
  state_t  state;
  uint32_t in_state;     /* ms spent in the current state */
  uint32_t since_car;    /* ms since a car was last seen on the green approach */
  uint32_t conflict_for; /* ms a conflicting call has been waiting during this green */
  bool     call_a, call_b, call_ped;  /* latched requests */
  serve_t  last;         /* last thing served */
  serve_t  last_car;     /* last car approach served, so A and B alternate */
} controller_t;

void     adaptive_init(controller_t *c, const timing_t *t);
lights_t adaptive_step(controller_t *c, uint32_t dt_ms, sensors_t s);

void     fixed_init(controller_t *c, const timing_t *t);
lights_t fixed_step(controller_t *c, uint32_t dt_ms, sensors_t s);

/* Lights for a state; shared by both controllers. */
lights_t lights_for(const controller_t *c);
const char *state_name(state_t s);

#endif
