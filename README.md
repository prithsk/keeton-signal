# keeton-signal

An adaptive traffic light controller in C for the TI MSPM0G3507 LaunchPad, modeled on the Dean Keeton crossing at UT Austin. It reads car sensors and a walk button, and it changes the light timing based on who is actually waiting.

I built this to improve on a fixed-cycle traffic light. A simulator feeds both controllers the same random cars and walkers and measures how long everyone waits.

## Results

30 runs of one hour each per scenario, with the same arrivals for both controllers. Times are in seconds.

| Scenario | Avg car wait, fixed | Avg car wait, adaptive | Avg walk wait, fixed | Avg walk wait, adaptive | Worst car wait, fixed | Worst car wait, adaptive |
|---|---|---|---|---|---|---|
| Quiet night | 1.87 | **0.98** | 1.57 | **1.10** | 11.5 | **9.9** |
| Balanced | 3.08 | **2.26** | 1.79 | **1.60** | 27.6 | **24.1** |
| Busy main, quiet side | 13.16 | **1.63** | 1.81 | **1.64** | 120.7 | **27.3** |
| Main street only | 2.84 | **0.04** | 0.00 | 0.00 | 17.7 | **2.0** |
| Class change walkers | 5.89 | **4.46** | 2.57 | **2.43** | 57.9 | **37.7** |
| Rush hour | 157.20 | **4.98** | 1.91 | **1.84** | 746.4 | **57.2** |

The adaptive controller cuts average car wait in each scenario and by about 30x in rush hour, and it lowers walker wait too. The biggest wins come when one street is busy and the other is quiet, because the fixed cycle keeps giving green time to an empty street. Full numbers are in [`docs/results.csv`](docs/results.csv), and [`docs/experiments.md`](docs/experiments.md) covers the design changes that got here.

## How it works

The controller is a state machine that runs on a 10 ms tick. It has no blocking delays, so the whole thing runs inside one timer interrupt.

```mermaid
stateDiagram-v2
    A_GREEN --> A_YELLOW: gap-out or max extension
    A_YELLOW --> A_CLEAR
    A_CLEAR --> WALK: walker waiting
    A_CLEAR --> B_GREEN: car waiting on B
    B_GREEN --> B_YELLOW
    B_YELLOW --> B_CLEAR
    B_CLEAR --> WALK
    B_CLEAR --> A_GREEN
    WALK --> FLASH
    FLASH --> WALK_CLEAR
    WALK_CLEAR --> A_GREEN
    WALK_CLEAR --> B_GREEN
```

- **Rest in green.** With nobody waiting on the other street, the light stays green and doesn't cycle for no one.
- **Gap-out.** Once someone else is waiting, the green holds only while cars keep arriving. If no car shows up for 1 s, the green ends early.
- **Max extension.** A steady line of cars can hold the green for 4 s at most after a conflicting request, and for 1 s at most when a walker is waiting.
- **Latched requests.** A 10 ms button tap or a car that rolls up during yellow still gets served.
- **Fair ordering.** A waiting walker goes at the next all-red, and the two car approaches take turns, so neither one starves.

The base timings come from my original build: 2 s minimum green, 0.5 s yellow, 0.5 s all-red, 1 s walk and a 4 s flashing don't-walk.

## Tests

```
make test
```

There are two suites, and both run on a PC with no board needed.

- **`tests/test_controller.c`** checks specific transitions, then runs 200 random ten-minute sensor sequences through both controllers. On every 10 ms tick it checks for conflicting greens, a walk signal while any car has a non-red light, a green ending without a yellow, a green shorter than the minimum, and any request waiting longer than a fixed worst-case bound.
- **`tests/test_hal.c`** runs the actual board code against fake MSPM0 registers. It checks the pin setup, the light-to-pin mapping and the switch debounce, and it confirms that pins outside the traffic light are left alone.

To make sure the tests catch problems, I broke the code on purpose: I removed the minimum green, skipped the yellow, turned on both greens, dropped the button latch, removed the debounce and swapped a pin. The tests failed on each one.

## Simulator

```
make sim
```

Cars arrive at random on both approaches and queue up. A car sensor reads true while its queue has a car in it, and one car leaves every 0.5 s of green. Walkers press the button when they arrive, and they all cross when WALK starts. Each scenario runs 30 seeds of one simulated hour.

## Hardware

Board: MSPM0G3507 LaunchPad (LP-MSPM0G3507). It uses the same wiring as my original breadboard.

| Pin | Use |
|---|---|
| PB15 | West car switch (approach A), 10k pulldown |
| PB16 | South car switch (approach B), 10k pulldown |
| PB17 | Walk button, 10k pulldown |
| PB6, PB7, PB8 | Approach A green, yellow, red LEDs through 470 Ω |
| PB0, PB1, PB2 | Approach B green, yellow, red LEDs through 470 Ω |
| PB22, PB26, PB27 | On-board RGB LED as the walk signal: red for don't walk, white for walk |

Remove jumpers J16, J17 and J18 so the light sensor stays off PA22, PA26 and PA27.

### Build the firmware

You need `arm-none-eabi-gcc` and TI's [MSPM0 SDK](https://github.com/TexasInstruments/mspm0-sdk).

```
make firmware MSPM0_SDK=/path/to/mspm0-sdk
```

That builds `build/keeton-signal.elf`, which comes to about 2.2 KB of flash. Flash it with UniFlash or Code Composer Studio. It runs at the reset clock of 32 MHz, so no clock setup is needed.

## Layout

```
include/            shared types and timings
src/controller.c    adaptive and fixed-cycle controllers, no hardware code
hal/mspm0/main.c    MSPM0G3507 driver: GPIO, debounce, SysTick tick
tests/              controller and board tests, with mock registers
sim/simulate.c      traffic simulator
docs/               results and design notes
```

## Limits

- The timings are scaled down from a real intersection, so the waits are in "lab seconds."
- The traffic model is simple. It uses random arrivals and a fixed departure rate, with no turning lanes or platoons.
- The firmware compiles and passes the mock-register tests, but it hasn't been flashed and checked on the board yet.

## License

MIT
