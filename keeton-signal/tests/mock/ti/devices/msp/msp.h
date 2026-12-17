/* Fake MSPM0 registers so hal/mspm0/main.c can be tested on a PC. */
#ifndef MOCK_MSP_H
#define MOCK_MSP_H
#include <stdint.h>
typedef struct { uint32_t RSTCTL, PWREN; } gprcm_t;
typedef struct { gprcm_t GPRCM; uint32_t DOUT, DOE, DIN31_0;
                 uint32_t DOUTSET31_0, DOUTCLR31_0, DOESET31_0; } gpio_t;
typedef struct { struct { uint32_t PINCM[64]; } SECCFG; } iomux_t;
typedef struct { uint32_t CTRL, LOAD, VAL; } systick_t;
extern gpio_t mock_gpiob; extern iomux_t mock_iomux; extern systick_t mock_systick;
#define GPIOB (&mock_gpiob)
#define IOMUX (&mock_iomux)
#define SysTick (&mock_systick)
#define GPIO_RSTCTL_KEY_UNLOCK_W 0xB1000000u
#define GPIO_RSTCTL_RESETSTKYCLR_CLR 2u
#define GPIO_RSTCTL_RESETASSERT_ASSERT 1u
#define GPIO_PWREN_KEY_UNLOCK_W 0x26000000u
#define GPIO_PWREN_ENABLE_ENABLE 1u
#define IOMUX_PINCM_PC_CONNECTED 0x80u
#define IOMUX_PINCM_INENA_ENABLE 0x40000u
enum { IOMUX_PINCM12=11, IOMUX_PINCM13=12, IOMUX_PINCM15=14, IOMUX_PINCM23=22,
       IOMUX_PINCM24=23, IOMUX_PINCM25=24, IOMUX_PINCM32=31, IOMUX_PINCM33=32,
       IOMUX_PINCM43=42, IOMUX_PINCM50=49, IOMUX_PINCM57=56, IOMUX_PINCM58=57 };
#define SysTick_CTRL_CLKSOURCE_Msk 4u
#define SysTick_CTRL_TICKINT_Msk 2u
#define SysTick_CTRL_ENABLE_Msk 1u
/* The set/clear registers are write-only on the chip; the mock applies them. */
void mock_apply(void);
static inline void __enable_irq(void) {}
static inline void __WFI(void) { mock_apply(); }
#endif
