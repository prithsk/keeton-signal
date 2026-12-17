/* main.c
 * MSPM0G3507 LaunchPad driver for the adaptive traffic controller.
 *
 * Everything runs from one 10 ms SysTick interrupt:
 *   1) read and debounce the three switches
 *   2) step the controller (no blocking waits anywhere)
 *   3) write the lights
 * The main loop just sleeps between ticks.
 *
 * Wiring, same as the original breadboard:
 *   PB15 west car switch    (approach A)   inputs need 10k pulldowns
 *   PB16 south car switch   (approach B)
 *   PB17 walk button
 *   PB6/PB7/PB8  A green / yellow / red    LEDs through 470 ohm
 *   PB0/PB1/PB2  B green / yellow / red
 *   PB22/PB26/PB27 on-board RGB LED is the walk head:
 *       red = don't walk, white = walk, dark = flash off step
 *
 * Runs at the reset clock (32 MHz SYSOSC), so no clock setup is needed.
 */
#include <ti/devices/msp/msp.h>
#include "controller.h"

#define CPU_HZ      32000000u
#define TICK_MS     10u
#define DEBOUNCE    2u      /* a switch must read the same for 2 ticks (20 ms) */

/* port B bits */
#define B_GREEN   (1u << 0)
#define B_YELLOW  (1u << 1)
#define B_RED     (1u << 2)
#define A_GREEN   (1u << 6)
#define A_YELLOW  (1u << 7)
#define A_RED     (1u << 8)
#define SW_A      (1u << 15)
#define SW_B      (1u << 16)
#define SW_WALK   (1u << 17)
#define RGB_BLUE  (1u << 22)
#define RGB_RED   (1u << 26)
#define RGB_GREEN (1u << 27)

#define LIGHT_MASK (B_GREEN | B_YELLOW | B_RED | A_GREEN | A_YELLOW | A_RED | \
                    RGB_BLUE | RGB_RED | RGB_GREEN)

#define PIN_OUT (IOMUX_PINCM_PC_CONNECTED | 0x1u)                  /* GPIO, output */
#define PIN_IN  (IOMUX_PINCM_PC_CONNECTED | IOMUX_PINCM_INENA_ENABLE | 0x1u)

static controller_t ctl;

static void gpio_init(void) {
  GPIOB->GPRCM.RSTCTL = GPIO_RSTCTL_KEY_UNLOCK_W | GPIO_RSTCTL_RESETSTKYCLR_CLR |
                        GPIO_RSTCTL_RESETASSERT_ASSERT;
  GPIOB->GPRCM.PWREN  = GPIO_PWREN_KEY_UNLOCK_W | GPIO_PWREN_ENABLE_ENABLE;
  for (volatile int i = 0; i < 32; i++) {}  /* let the port power up */

  static const uint8_t outs[] = {
    IOMUX_PINCM12, IOMUX_PINCM13, IOMUX_PINCM15,   /* PB0 PB1 PB2 */
    IOMUX_PINCM23, IOMUX_PINCM24, IOMUX_PINCM25,   /* PB6 PB7 PB8 */
    IOMUX_PINCM50, IOMUX_PINCM57, IOMUX_PINCM58    /* PB22 PB26 PB27 */
  };
  static const uint8_t ins[] = {
    IOMUX_PINCM32, IOMUX_PINCM33, IOMUX_PINCM43    /* PB15 PB16 PB17 */
  };
  for (unsigned i = 0; i < sizeof outs; i++) IOMUX->SECCFG.PINCM[outs[i]] = PIN_OUT;
  for (unsigned i = 0; i < sizeof ins; i++)  IOMUX->SECCFG.PINCM[ins[i]]  = PIN_IN;

  GPIOB->DOUTCLR31_0 = LIGHT_MASK;
  GPIOB->DOESET31_0  = LIGHT_MASK;
}

static uint32_t lamp_bits(lamp_t l, uint32_t g, uint32_t y, uint32_t r) {
  return (l == LAMP_GREEN) ? g : (l == LAMP_YELLOW) ? y : r;
}

/* Set and clear registers change only our pins, so other code
 * sharing port B is never disturbed. */
static void write_lights(lights_t L) {
  uint32_t on = lamp_bits(L.a, A_GREEN, A_YELLOW, A_RED) |
                lamp_bits(L.b, B_GREEN, B_YELLOW, B_RED);
  if (L.walk == PED_WALK)      on |= RGB_RED | RGB_GREEN | RGB_BLUE;  /* white */
  else if (L.walk == PED_DONT) on |= RGB_RED;
  GPIOB->DOUTCLR31_0 = LIGHT_MASK & ~on;
  GPIOB->DOUTSET31_0 = on;
}

/* A switch only changes after it reads the same value DEBOUNCE ticks in a row. */
static sensors_t read_sensors(void) {
  static uint32_t stable, last, count;
  uint32_t now = GPIOB->DIN31_0 & (SW_A | SW_B | SW_WALK);
  if (now == last) { if (count < DEBOUNCE) count++; }
  else { count = 0; last = now; }
  if (count >= DEBOUNCE) stable = now;
  sensors_t s = { (stable & SW_A) != 0, (stable & SW_B) != 0, (stable & SW_WALK) != 0 };
  return s;
}

void SysTick_Handler(void) {
  write_lights(adaptive_step(&ctl, TICK_MS, read_sensors()));
}

int main(void) {
  gpio_init();
  adaptive_init(&ctl, &TIMING_DEFAULT);
  write_lights(lights_for(&ctl));

  SysTick->LOAD = CPU_HZ / 1000u * TICK_MS - 1u;
  SysTick->VAL  = 0;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk |
                  SysTick_CTRL_ENABLE_Msk;
  __enable_irq();

  while (1) {
    __WFI();  /* sleep until the next tick */
  }
}
