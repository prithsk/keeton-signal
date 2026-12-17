/* controller.c
 * Adaptive (actuated) and fixed-cycle traffic signal controllers.
 */
#include "controller.h"

static const char *NAMES[ST_COUNT] = {
  "A_GREEN", "A_YELLOW", "A_CLEAR",
  "B_GREEN", "B_YELLOW", "B_CLEAR",
  "WALK", "FLASH", "WALK_CLEAR"
};

const char *state_name(state_t s) {
  return (s < ST_COUNT) ? NAMES[s] : "?";
}

static void enter(controller_t *c, state_t s) {
  c->state = s;
  c->in_state = 0;
  c->since_car = 0;
  c->conflict_for = 0;
}

lights_t lights_for(const controller_t *c) {
  lights_t L = { LAMP_RED, LAMP_RED, PED_DONT };
  switch (c->state) {
    case ST_A_GREEN:  L.a = LAMP_GREEN;  break;
    case ST_A_YELLOW: L.a = LAMP_YELLOW; break;
    case ST_B_GREEN:  L.b = LAMP_GREEN;  break;
    case ST_B_YELLOW: L.b = LAMP_YELLOW; break;
    case ST_WALK:     L.walk = PED_WALK; break;
    case ST_FLASH: {
      /* even steps show the red hand, odd steps go dark */
      uint32_t step = c->in_state / c->t.flash_period;
      L.walk = (step % 2 == 0) ? PED_DONT : PED_OFF;
      break;
    }
    default: break;  /* clear states keep everything red */
  }
  return L;
}

/* Latch every request so a short press or a car that rolls up
 * during yellow is never lost. A green approach does not latch
 * its own call because it is being served right now. */
static void latch(controller_t *c, sensors_t s) {
  if (s.car_a && c->state != ST_A_GREEN) c->call_a = true;
  if (s.car_b && c->state != ST_B_GREEN) c->call_b = true;
  if (s.ped && c->state != ST_WALK) c->call_ped = true;
}

/* Pick what to serve after a clearance. A waiting walker goes next
 * (but never twice in a row), and the two car approaches alternate so
 * neither one starves. Falls back to the main street. */
static state_t next_after_clear(controller_t *c) {
  if (c->call_ped && c->last != SERVE_PED) return ST_WALK;
  bool b_first = (c->last_car == SERVE_A);
  if (b_first && c->call_b)  return ST_B_GREEN;
  if (c->call_a)             return ST_A_GREEN;
  if (c->call_b)             return ST_B_GREEN;
  if (c->call_ped)           return ST_WALK;
  return ST_A_GREEN;
}

static void start(controller_t *c, state_t s) {
  if (s == ST_A_GREEN) { c->call_a = false;   c->last = c->last_car = SERVE_A; }
  if (s == ST_B_GREEN) { c->call_b = false;   c->last = c->last_car = SERVE_B; }
  if (s == ST_WALK)    { c->call_ped = false; c->last = SERVE_PED; }
  enter(c, s);
}

/* ---------------- adaptive controller ---------------- */

void adaptive_init(controller_t *c, const timing_t *t) {
  c->t = *t;
  c->call_a = c->call_b = c->call_ped = false;
  c->last = c->last_car = SERVE_A;
  enter(c, ST_A_GREEN);
}

/* One green phase. Holds at least min_green. Rests in green while
 * nobody else is waiting. Once someone else calls, it keeps the green
 * only while cars keep coming (gap) and never past max_extend. */
static bool green_done(controller_t *c, uint32_t dt, bool own_car, bool conflict) {
  c->since_car = own_car ? 0 : c->since_car + dt;
  if (conflict) c->conflict_for += dt;
  if (c->in_state < c->t.min_green) return false;
  if (!conflict) return false;
  if (c->since_car >= c->t.gap) return true;
  /* a waiting walker gets a tighter cap than a waiting car */
  uint32_t cap = c->call_ped ? c->t.ped_extend : c->t.max_extend;
  return c->conflict_for >= cap;
}

lights_t adaptive_step(controller_t *c, uint32_t dt, sensors_t s) {
  latch(c, s);
  c->in_state += dt;

  switch (c->state) {
    case ST_A_GREEN:
      if (green_done(c, dt, s.car_a, c->call_b || c->call_ped)) enter(c, ST_A_YELLOW);
      break;
    case ST_B_GREEN:
      if (green_done(c, dt, s.car_b, c->call_a || c->call_ped)) enter(c, ST_B_YELLOW);
      break;
    case ST_A_YELLOW:
      if (c->in_state >= c->t.yellow) enter(c, ST_A_CLEAR);
      break;
    case ST_B_YELLOW:
      if (c->in_state >= c->t.yellow) enter(c, ST_B_CLEAR);
      break;
    case ST_A_CLEAR:
    case ST_B_CLEAR:
    case ST_WALK_CLEAR:
      if (c->in_state >= c->t.all_red) start(c, next_after_clear(c));
      break;
    case ST_WALK:
      if (c->in_state >= c->t.walk) enter(c, ST_FLASH);
      break;
    case ST_FLASH:
      if (c->in_state >= c->t.flash_total) enter(c, ST_WALK_CLEAR);
      break;
    default:
      enter(c, ST_A_CLEAR);  /* unknown state: fail safe to all red */
      break;
  }
  return lights_for(c);
}

/* ---------------- fixed-cycle baseline ----------------
 * A green, A yellow, clear, B green, B yellow, clear, repeat.
 * Ignores the car sensors. Serves the walk after a clearance when
 * the button was pressed, like a pushbutton on a pre-timed signal. */

void fixed_init(controller_t *c, const timing_t *t) {
  adaptive_init(c, t);
}

lights_t fixed_step(controller_t *c, uint32_t dt, sensors_t s) {
  latch(c, s);
  c->in_state += dt;

  switch (c->state) {
    case ST_A_GREEN:
      if (c->in_state >= c->t.min_green) enter(c, ST_A_YELLOW);
      break;
    case ST_B_GREEN:
      if (c->in_state >= c->t.min_green) enter(c, ST_B_YELLOW);
      break;
    case ST_A_YELLOW:
      if (c->in_state >= c->t.yellow) enter(c, ST_A_CLEAR);
      break;
    case ST_B_YELLOW:
      if (c->in_state >= c->t.yellow) enter(c, ST_B_CLEAR);
      break;
    case ST_A_CLEAR:
      if (c->in_state >= c->t.all_red) {
        c->last = SERVE_A;
        start(c, c->call_ped ? ST_WALK : ST_B_GREEN);
        if (c->state == ST_WALK) c->last = SERVE_A;  /* resume with B after walk */
      }
      break;
    case ST_B_CLEAR:
      if (c->in_state >= c->t.all_red) {
        start(c, c->call_ped ? ST_WALK : ST_A_GREEN);
        if (c->state == ST_WALK) c->last = SERVE_B;  /* resume with A after walk */
      }
      break;
    case ST_WALK:
      if (c->in_state >= c->t.walk) enter(c, ST_FLASH);
      break;
    case ST_FLASH:
      if (c->in_state >= c->t.flash_total) enter(c, ST_WALK_CLEAR);
      break;
    case ST_WALK_CLEAR:
      if (c->in_state >= c->t.all_red)
        start(c, c->last == SERVE_A ? ST_B_GREEN : ST_A_GREEN);
      break;
    default:
      enter(c, ST_A_CLEAR);
      break;
  }
  return lights_for(c);
}
