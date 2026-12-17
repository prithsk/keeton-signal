# Design experiments

Each change was checked against the same simulator runs: 30 seeds of one hour each, with the same arrivals for both controllers. Times are in seconds.

## 1. First adaptive version

Gap-out at 1 s, max extension at 4 s, and a plain round robin of A, B and walk.

| Scenario | Avg car, fixed | Avg car, adaptive | Avg walk, fixed | Avg walk, adaptive |
|---|---|---|---|---|
| Balanced | 3.08 | 2.13 | 1.79 | 2.63 |
| Busy main, quiet side | 13.16 | 1.48 | 1.81 | 2.38 |
| Rush hour | 157.20 | 4.04 | 1.91 | 4.50 |

Cars did much better, but **walkers waited longer than with the fixed cycle**. Longer greens and the strict rotation meant a walker often sat through the cross street's whole green first.

## 2. Tighter cap while a walker waits

I swept `ped_extend` with the plain round robin kept in place.

| ped_extend | Avg walk wait, balanced | Avg walk wait, rush hour |
|---|---|---|
| 4000 ms | 2.63 | 4.50 |
| 1000 ms | 2.43 | 3.26 |
| 0 ms | 2.36 | 3.17 |

This helped, but even at 0 ms walkers still waited longer than with the fixed cycle (1.79 and 1.91). The cap alone was not the main cause.

## 3. Walker goes at the next all-red, cars alternate

When someone is waiting to walk, the next all-red now goes to the walk, though never twice in a row. The two car approaches alternate on their own track so neither starves.

| ped_extend | Avg walk wait, balanced | Avg walk wait, rush hour | Avg car wait, rush hour |
|---|---|---|---|
| 4000 ms | 1.74 | 2.48 | 4.38 |
| **1000 ms** | **1.60** | **1.84** | **4.98** |
| 0 ms | 1.55 | 1.75 | 5.05 |

At 1000 ms, the adaptive controller beats the fixed cycle on both car wait and walker wait in each scenario, so that became the default. Going down to 0 ms gains very little for walkers and costs more car wait.

## Test checks

Every change above passed `make test`. That includes the randomized safety checks and a worst-case wait bound that catches starvation.
