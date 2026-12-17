/* simulate.c
 * Feeds the same random car and walker arrivals into the fixed-cycle
 * baseline and the adaptive controller, then compares wait times.
 *
 * Model, on purpose kept simple:
 *  - cars arrive at random on approach A and B and wait in a queue
 *  - a car sensor reads true while that queue has a car in it
 *  - on green, one car leaves every HEADWAY_MS
 *  - walkers press the button when they arrive and all cross at the
 *    start of WALK; a walker who shows up during WALK crosses right away
 *  - times use the Lab 4 timings directly, so a "second" here is a lab second
 *
 * Build and run: make sim
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "controller.h"

#define DT_MS       10
#define HEADWAY_MS  500       /* one car leaves per half second of green */
#define DURATION_MS 3600000   /* one hour per run */
#define SEEDS       30
#define MAXQ        20000

typedef struct {
  const char *name;
  double a_per_s, b_per_s, ped_per_s;
} scenario_t;

static const scenario_t SCENARIOS[] = {
  {"quiet night",          0.03, 0.03, 0.005},
  {"balanced",             0.20, 0.20, 0.02 },
  {"busy main, quiet side",0.40, 0.05, 0.02 },
  {"main only",            0.30, 0.00, 0.00 },
  {"class change walkers", 0.15, 0.10, 0.10 },
  {"rush hour",            0.50, 0.30, 0.03 },
};
#define NSCEN (int)(sizeof SCENARIOS / sizeof SCENARIOS[0])

/* xorshift so both controllers see the exact same arrivals */
static uint64_t rng;
static double urand(void) {
  rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
  return (rng >> 11) * (1.0 / 9007199254740992.0);
}

typedef struct { uint32_t t[MAXQ]; int head, tail; } queue_t;
static void q_push(queue_t *q, uint32_t t) { q->t[q->tail++ % MAXQ] = t; }
static int  q_len(const queue_t *q) { return q->tail - q->head; }
static uint32_t q_pop(queue_t *q) { return q->t[q->head++ % MAXQ]; }

typedef struct {
  double car_sum, ped_sum;
  long   cars, peds;
  uint32_t car_max, ped_max;
  long   left_in_queue;
} stats_t;

static void run_one(int adaptive, const scenario_t *sc, uint64_t seed, stats_t *st) {
  static queue_t qa, qb, qp;
  memset(&qa, 0, sizeof qa); memset(&qb, 0, sizeof qb); memset(&qp, 0, sizeof qp);
  controller_t c;
  if (adaptive) adaptive_init(&c, &TIMING_DEFAULT); else fixed_init(&c, &TIMING_DEFAULT);
  rng = seed;
  uint32_t since_a = 0, since_b = 0;
  lights_t L = lights_for(&c);

  for (uint32_t t = 0; t < DURATION_MS; t += DT_MS) {
    /* arrivals, drawn in the same order every run */
    bool ped_press = false;
    if (urand() < sc->a_per_s * DT_MS / 1000.0) q_push(&qa, t);
    if (urand() < sc->b_per_s * DT_MS / 1000.0) q_push(&qb, t);
    if (urand() < sc->ped_per_s * DT_MS / 1000.0) {
      if (L.walk == PED_WALK) { st->peds++; }  /* crosses now, zero wait */
      else { q_push(&qp, t); ped_press = true; }
    }

    sensors_t s = { q_len(&qa) > 0, q_len(&qb) > 0, ped_press };
    lights_t prev = L;
    L = adaptive ? adaptive_step(&c, DT_MS, s) : fixed_step(&c, DT_MS, s);

    /* departures */
    since_a = (L.a == LAMP_GREEN && prev.a == LAMP_GREEN) ? since_a + DT_MS : 0;
    since_b = (L.b == LAMP_GREEN && prev.b == LAMP_GREEN) ? since_b + DT_MS : 0;
    if (L.a == LAMP_GREEN && since_a >= HEADWAY_MS && q_len(&qa)) {
      uint32_t w = t - q_pop(&qa); st->car_sum += w; st->cars++;
      if (w > st->car_max) st->car_max = w;
      since_a = 0;
    }
    if (L.b == LAMP_GREEN && since_b >= HEADWAY_MS && q_len(&qb)) {
      uint32_t w = t - q_pop(&qb); st->car_sum += w; st->cars++;
      if (w > st->car_max) st->car_max = w;
      since_b = 0;
    }
    if (L.walk == PED_WALK && prev.walk != PED_WALK) {
      while (q_len(&qp)) {
        uint32_t w = t - q_pop(&qp); st->ped_sum += w; st->peds++;
        if (w > st->ped_max) st->ped_max = w;
      }
    }
  }
  st->left_in_queue += q_len(&qa) + q_len(&qb) + q_len(&qp);
}

int main(void) {
  FILE *csv = fopen("docs/results.csv", "w");
  if (csv) fprintf(csv, "scenario,controller,avg_car_wait_s,max_car_wait_s,avg_walk_wait_s,max_walk_wait_s,cars_served,left_in_queue\n");

  printf("%d seeds x 1 hour each, same arrivals for both controllers\n\n", SEEDS);
  printf("%-22s | %-18s | %-18s | %s\n", "scenario", "avg car wait (s)", "avg walk wait (s)", "worst car wait (s)");
  printf("%-22s | %-8s %-9s | %-8s %-9s | %-8s %s\n", "", "fixed", "adaptive", "fixed", "adaptive", "fixed", "adaptive");
  printf("-----------------------+--------------------+--------------------+-------------------\n");

  for (int i = 0; i < NSCEN; i++) {
    stats_t S[2];
    memset(S, 0, sizeof S);
    for (int k = 0; k < 2; k++)
      for (int seed = 1; seed <= SEEDS; seed++)
        run_one(k, &SCENARIOS[i], 0x9E3779B97F4A7C15ULL * (uint64_t)seed + (uint64_t)i, &S[k]);

    double car[2], ped[2];
    for (int k = 0; k < 2; k++) {
      car[k] = S[k].cars ? S[k].car_sum / S[k].cars / 1000.0 : 0;
      ped[k] = S[k].peds ? S[k].ped_sum / S[k].peds / 1000.0 : 0;
      if (csv) fprintf(csv, "%s,%s,%.3f,%.3f,%.3f,%.3f,%ld,%ld\n", SCENARIOS[i].name,
                       k ? "adaptive" : "fixed", car[k], S[k].car_max / 1000.0,
                       ped[k], S[k].ped_max / 1000.0, S[k].cars, S[k].left_in_queue);
    }
    printf("%-22s | %-8.2f %-9.2f | %-8.2f %-9.2f | %-8.1f %.1f\n", SCENARIOS[i].name,
           car[0], car[1], ped[0], ped[1], S[0].car_max / 1000.0, S[1].car_max / 1000.0);
  }
  if (csv) { fclose(csv); printf("\nwrote docs/results.csv\n"); }
  return 0;
}
