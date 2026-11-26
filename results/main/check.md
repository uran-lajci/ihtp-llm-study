# Main experiment: merge check

- Runs: 24000 of 24000 (40 solvers x 60 instances x 10 seeds).
- g++: 11.4.0; binaries identical on all servers: yes.
- Slots: 0,1,2,3; 4,5,6,7.
- Feasible: 23918; infeasible: 82.
- Over the time limit: 0; killed at the hard limit: 0.
- Solver tasks (the main thread plus its worker threads; 5 = main thread and 4 workers): highest 6, runs above 5: 9 (counted from: pids.peak).
- Disturbed (other processes used more than 48 s of CPU on the run's cores): 0.

| Server | Runs | Infeasible | Disturbed | Foreign CPU s, median | Foreign CPU s, max | Speed alone (s) | Speed together (s) |
|---|---|---|---|---|---|---|---|
| DASTILA | 4000 | 10 | 0 | 4.63 | 34.12 | 29.42 | 29.59 |
| DIRISTA | 4000 | 3 | 0 | 6.125 | 40.8 | 29.57 | 30.01 |
| LYDRA | 4000 | 26 | 0 | 3.31 | 43.9 | 29.46 | 30.02 |
| MANDETA | 4000 | 0 | 0 | 3.29 | 34.07 | 29.42 | 29.75 |
| MIRGETA | 4000 | 0 | 0 | 3.26 | 47.81 | 29.47 | 29.68 |
| PARTINA | 4000 | 43 | 0 | 5.09 | 40.13 | 29.83 | 30.96 |

## No problems found
