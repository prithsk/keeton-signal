/* test_controller.c
 * Unit tests for specific transitions plus randomized safety checks.
 * Build and run on a PC: make test
 */
#include <stdio.h>
#include <stdlib.h>
#include "controller.h"

static int fails = 0, checks = 0;
#define CHECK(cond, msg) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); } } while (0)

static const sensors_t NONE = {false, false, false};
static const uint32_t DT = 10;

/* Run the adaptive controller for ms with fixed sensors. */
static lights_t run(controller_t *c, uint32_t ms, sensors_t s) {
  lights_t L = lights_for(c);
  for (uint32_t t = 0; t < ms; t += DT) L = adaptive_step(c, DT, s);
  return L;
}

static void test_rests_in_green_with_no_demand(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  run(&c, 60000, NONE);
  CHECK(c.state == ST_A_GREEN, "should rest in A green with nobody waiting");
}

static void test_side_street_car_gets_served(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  run(&c, 5000, NONE);
  sensors_t b = {false, true, false};
  run(&c, 10, b);  /* one tick of a car on B */
  /* A has no cars, so A should gap out right away, then yellow, then clear */
  run(&c, 500 + 500 + 20, NONE);
  CHECK(c.state == ST_B_GREEN, "car on B should get a green within yellow + all red");
}

static void test_min_green_holds(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  sensors_t b = {false, true, false};
  run(&c, 1500, b);
  CHECK(c.state == ST_A_GREEN, "A green must last at least min_green");
}

static void test_gap_extends_green(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  sensors_t both = {true, true, false};
  run(&c, 3000, both);
  CHECK(c.state == ST_A_GREEN, "steady cars on A should extend the green past min");
}

static void test_max_extend_caps_green(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  sensors_t both = {true, true, false};
  run(&c, TIMING_DEFAULT.max_extend + 20, both);
  CHECK(c.state == ST_A_YELLOW, "green must end at max_extend even with steady cars");
}

static void test_short_button_press_is_latched(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  run(&c, 3000, NONE);
  sensors_t p = {false, false, true};
  run(&c, 10, p);
  run(&c, 500 + 500 + 20, NONE);
  CHECK(c.state == ST_WALK, "a 10 ms press should still get a walk");
}

static void test_walk_sequence(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  run(&c, 3000, NONE);
  sensors_t p = {false, false, true};
  run(&c, 10, p);
  run(&c, 1020, NONE);
  CHECK(c.state == ST_WALK, "walk starts");
  lights_t L = run(&c, 1000, NONE);
  CHECK(c.state == ST_FLASH && L.walk == PED_DONT, "flash starts on the red hand");
  L = run(&c, 1000, NONE);
  CHECK(L.walk == PED_OFF, "flash goes dark on the second step");
  run(&c, 3000, NONE);
  CHECK(c.state == ST_WALK_CLEAR, "all red after the flash");
}

static void test_round_robin(void) {
  controller_t c; adaptive_init(&c, &TIMING_DEFAULT);
  sensors_t all = {true, true, true};
  state_t order[8]; int n = 0;
  state_t prev = c.state;
  for (int t = 0; t < 120000 && n < 8; t += DT) {
    adaptive_step(&c, DT, all);
    if (c.state != prev && (c.state == ST_A_GREEN || c.state == ST_B_GREEN || c.state == ST_WALK))
      order[n++] = c.state;
    prev = c.state;
  }
  CHECK(n == 8, "should serve 8 phases under full demand");
  CHECK(order[0] == ST_WALK && order[1] == ST_B_GREEN && order[2] == ST_WALK &&
        order[3] == ST_A_GREEN, "full demand should go walk, B, walk, A");
}

/* Randomized safety: thousands of random sensor sequences, check
 * invariants on every tick for both controllers. */
static void test_random_safety(int adaptive) {
  srand(adaptive ? 1234 : 4321);
  int conflict = 0, walk_unsafe = 0, yellow_skip = 0, short_green = 0;
  uint32_t worst_wait_a = 0, worst_wait_b = 0, worst_wait_p = 0;
  for (int run_i = 0; run_i < 200; run_i++) {
    controller_t c;
    if (adaptive) adaptive_init(&c, &TIMING_DEFAULT); else fixed_init(&c, &TIMING_DEFAULT);
    sensors_t s = NONE;
    state_t prev = c.state;
    uint32_t green_len = 0, wait_a = 0, wait_b = 0, wait_p = 0;
    for (uint32_t t = 0; t < 600000; t += DT) {
      if (rand() % 50 == 0) s.car_a = rand() % 2;
      if (rand() % 50 == 0) s.car_b = rand() % 2;
      s.ped = (rand() % 400 == 0);
      lights_t L = adaptive ? adaptive_step(&c, DT, s) : fixed_step(&c, DT, s);

      if (L.a != LAMP_RED && L.b != LAMP_RED) conflict++;
      if (L.walk == PED_WALK && (L.a != LAMP_RED || L.b != LAMP_RED)) walk_unsafe++;
      if ((prev == ST_A_GREEN && c.state != ST_A_GREEN && c.state != ST_A_YELLOW) ||
          (prev == ST_B_GREEN && c.state != ST_B_GREEN && c.state != ST_B_YELLOW)) yellow_skip++;
      if (prev == ST_A_GREEN || prev == ST_B_GREEN) {
        green_len = (c.state == prev) ? green_len + DT : green_len;
        if (c.state != prev && green_len + DT < TIMING_DEFAULT.min_green) short_green++;
      }
      if (c.state != prev) green_len = 0;

      /* how long a latched request waits before it is served */
      wait_a = (c.call_a) ? wait_a + DT : 0;
      wait_b = (c.call_b) ? wait_b + DT : 0;
      wait_p = (c.call_ped) ? wait_p + DT : 0;
      if (wait_a > worst_wait_a) worst_wait_a = wait_a;
      if (wait_b > worst_wait_b) worst_wait_b = wait_b;
      if (wait_p > worst_wait_p) worst_wait_p = wait_p;
      prev = c.state;
    }
  }
  const char *who = adaptive ? "adaptive" : "fixed";
  char m[128];
  snprintf(m, sizeof m, "%s: conflicting greens", who);  CHECK(conflict == 0, m);
  snprintf(m, sizeof m, "%s: walk during non-red", who); CHECK(walk_unsafe == 0, m);
  snprintf(m, sizeof m, "%s: green ended without yellow", who); CHECK(yellow_skip == 0, m);
  snprintf(m, sizeof m, "%s: green shorter than min", who); CHECK(short_green == 0, m);

  /* Worst case for any request: one max green + yellow + clear for each
   * other phase plus a full walk. Anything above that means starvation. */
  const timing_t *T = &TIMING_DEFAULT;
  uint32_t walk_block = T->walk + T->flash_total + T->all_red;
  uint32_t green_block = T->min_green + T->max_extend + T->yellow + T->all_red;
  uint32_t bound = 2 * green_block + walk_block + 1000;
  snprintf(m, sizeof m, "%s: request starved (worst %u/%u/%u ms, bound %u)",
           who, worst_wait_a, worst_wait_b, worst_wait_p, bound);
  CHECK(worst_wait_a <= bound && worst_wait_b <= bound && worst_wait_p <= bound, m);
  printf("  %s worst request wait: A %u ms, B %u ms, walk %u ms (bound %u)\n",
         who, worst_wait_a, worst_wait_b, worst_wait_p, bound);
}

int main(void) {
  test_rests_in_green_with_no_demand();
  test_side_street_car_gets_served();
  test_min_green_holds();
  test_gap_extends_green();
  test_max_extend_caps_green();
  test_short_button_press_is_latched();
  test_walk_sequence();
  test_round_robin();
  test_random_safety(1);
  test_random_safety(0);
  printf("%d/%d checks passed\n", checks - fails, checks);
  return fails ? 1 : 0;
}
