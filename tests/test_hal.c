/* test_hal.c
 * Runs the real board code (hal/mspm0/main.c) against fake registers
 * to check pin setup, the light-to-pin mapping and the switch debounce.
 */
#include <stdio.h>
#define main fw_main
#include "../hal/mspm0/main.c"
#undef main

gpio_t mock_gpiob; iomux_t mock_iomux; systick_t mock_systick;
void mock_apply(void) {
  mock_gpiob.DOE  |= mock_gpiob.DOESET31_0;
  mock_gpiob.DOUT &= ~mock_gpiob.DOUTCLR31_0;
  mock_gpiob.DOUT |= mock_gpiob.DOUTSET31_0;
  mock_gpiob.DOESET31_0 = mock_gpiob.DOUTCLR31_0 = mock_gpiob.DOUTSET31_0 = 0;
}

/* Expected pins written out by number, so a wrong macro in main.c shows up. */
#define PB(n) (1u << (n))
#define EXP_LIGHTS (PB(0)|PB(1)|PB(2)|PB(6)|PB(7)|PB(8)|PB(22)|PB(26)|PB(27))

static int fails = 0, checks = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { fails++; printf("FAIL %s\n", m); } } while (0)

static void tick(uint32_t din, int n) {
  for (int i = 0; i < n; i++) { mock_gpiob.DIN31_0 = din; SysTick_Handler(); mock_apply(); }
}

int main(void) {
  gpio_init(); mock_apply();
  adaptive_init(&ctl, &TIMING_DEFAULT);
  write_lights(lights_for(&ctl)); mock_apply();

  CHECK(mock_gpiob.DOE == EXP_LIGHTS, "exactly the 9 light pins are outputs");
  CHECK(mock_iomux.SECCFG.PINCM[IOMUX_PINCM32] & IOMUX_PINCM_INENA_ENABLE, "PB15 is an input");
  CHECK(mock_iomux.SECCFG.PINCM[IOMUX_PINCM43] & IOMUX_PINCM_INENA_ENABLE, "PB17 is an input");
  CHECK((mock_gpiob.DOUT & EXP_LIGHTS) == (PB(6) | PB(2) | PB(26)),
        "start: A green, B red, don't walk");

  /* a 10 ms glitch on the walk button must be ignored */
  tick(PB(17), 1); tick(0, 300);
  CHECK(ctl.state == ST_A_GREEN && !ctl.call_ped, "one-tick bounce is ignored");

  /* a real 50 ms press gets a walk */
  tick(PB(17), 5); tick(0, 102);
  CHECK(ctl.state == ST_WALK, "held press leads to walk");
  CHECK((mock_gpiob.DOUT & EXP_LIGHTS) == (PB(8) | PB(2) | PB(26) | PB(27) | PB(22)),
        "walk shows white and both reds");

  /* other port B pins are never touched */
  mock_gpiob.DOUT |= (1u << 3) | (1u << 30);
  tick(PB(16), 500);
  CHECK((mock_gpiob.DOUT & ((1u << 3) | (1u << 30))) == ((1u << 3) | (1u << 30)),
        "pins outside the light mask keep their value");

  printf("%d/%d HAL checks passed\n", checks - fails, checks);
  return fails ? 1 : 0;
}
