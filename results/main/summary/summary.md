# Main experiment: results

Input: `scores.csv`, 24000 runs: 40 solvers (30 specialists, 10 generalists) x 60 instances x 10 seeds. Feasible runs: 23918. Best known scores: snapshot of 29 October 2026. Definitions and tests are in the header of `harness/analyze_main.py`.

## All solvers

| Solver | Mean rank public | Mean rank hidden | Mean gap public (%) | Mean gap hidden (%) | Feasible public | Feasible hidden | Competition rank | Place of 6 |
|---|---|---|---|---|---|---|---|---|
| i01-v08 | 22.95 | 23.13 | 1.60 | 1.63 | 100.0% | 100.0% | 22.82 | 1 |
| i02-v07 | 36.13 | 37.30 | 4.75 | 5.01 | 99.7% | 100.0% | 38.77 | 6 |
| i03-v08 | 19.78 | 19.18 | 1.46 | 1.12 | 100.0% | 100.0% | 20.95 | 1 |
| i04-v06 | 25.75 | 24.27 | 2.17 | 1.89 | 100.0% | 100.0% | 24.48 | 2 |
| i05-v05 | 34.70 | 35.07 | 3.07 (3 left out) | 3.71 | 91.0% | 100.0% | 32.98 | 4 |
| i06-v08 | 31.78 | 33.58 | 3.34 | 3.46 | 100.0% | 100.0% | 31.69 | 3 |
| i07-v06 | 30.47 | 33.87 | 4.87 | 4.92 | 100.0% | 100.0% | 36.17 | 5 |
| i08-v06 | 26.53 | 27.03 | 2.13 | 2.09 | 99.0% | 100.0% | 25.92 | 3 |
| i09-v07 | 21.35 | 19.07 | 1.41 | 1.43 | 100.0% | 100.0% | 18.56 | 1 |
| i10-v05 | 28.92 | 31.25 | 2.29 | 2.69 | 100.0% | 100.0% | 29.72 | 3 |
| i11-v09 | 31.55 | 33.18 | 3.11 | 3.30 | 100.0% | 100.0% | 31.64 | 3 |
| i12-v07 | 27.97 | 27.80 | 2.52 | 2.27 | 99.0% | 100.0% | 26.74 | 3 |
| i13-v06 | 26.08 | 25.93 | 2.26 | 2.11 | 100.0% | 100.0% | 24.70 | 2 |
| i14-v07 | 30.22 | 28.58 | 2.65 | 2.28 | 98.3% | 100.0% | 26.30 | 3 |
| i15-v05 | 33.07 | 36.30 | 4.08 (1 left out) | 22.55 | 97.3% | 100.0% | 42.08 | 6 |
| i16-v08 | 28.97 | 29.47 | 2.56 | 2.58 | 100.0% | 100.0% | 28.07 | 3 |
| i17-v08 | 21.03 | 21.42 | 1.47 | 1.44 | 99.3% | 100.0% | 22.45 | 1 |
| i18-v09 | 17.33 | 16.28 | 1.05 | 0.92 | 100.0% | 100.0% | 17.27 | 1 |
| i19-v10 | 22.35 | 21.80 | 1.55 | 1.57 | 100.0% | 100.0% | 24.32 | 2 |
| i20-v05 | 24.25 | 24.98 | 1.85 | 2.14 | 100.0% | 100.0% | 24.29 | 2 |
| i21-v06 | 25.12 | 26.05 | 1.87 (2 left out) | 1.99 | 94.7% | 99.0% | 26.38 | 3 |
| i22-v05 | 11.28 | 10.13 | 0.19 | -0.12 | 100.0% | 100.0% | 11.85 | 1 |
| i23-v05 | 16.05 | 16.98 | 0.90 | 0.94 | 100.0% | 100.0% | 18.50 | 1 |
| i24-v09 | 12.85 | 14.23 | 0.75 | 0.73 | 98.7% | 100.0% | 17.61 | 1 |
| i25-v07 | 23.40 | 24.50 | 2.37 (1 left out) | 1.92 | 97.7% | 100.0% | 27.32 | 3 |
| i26-v05 | 26.03 | 29.28 | 2.20 | 2.76 | 100.0% | 100.0% | 28.37 | 3 |
| i27-v07 | 23.82 | 21.68 | 1.49 | 1.41 | 100.0% | 100.0% | 20.86 | 1 |
| i28-v10 | 20.20 | 20.80 | 1.25 | 1.40 | 100.0% | 100.0% | 21.49 | 1 |
| i29-v10 | 20.12 | 18.72 | 1.21 | 1.14 | 99.0% | 100.0% | 18.92 | 1 |
| i30-v08 | 27.58 | 26.00 | 2.03 | 1.95 | 100.0% | 100.0% | 24.86 | 2 |
| g01-v16 | 4.73 | 4.50 | -0.37 | -0.69 | 100.0% | 100.0% | 9.16 | 1 |
| g02-v07 | 9.93 | 7.62 | 0.05 | -0.30 | 100.0% | 100.0% | 10.38 | 1 |
| g03-v07 | 7.35 | 6.08 | -0.15 | -0.50 | 100.0% | 100.0% | 10.47 | 1 |
| g04-v08 | 12.67 | 10.92 | 0.29 | -0.00 | 100.0% | 100.0% | 12.40 | 1 |
| g05-v11 | 4.30 | 3.50 | -0.44 | -0.73 | 100.0% | 100.0% | 8.90 | 1 |
| g06-v06 | 8.70 | 8.43 | 0.07 | -0.18 | 100.0% | 100.0% | 10.88 | 1 |
| g07-v05 | 10.15 | 8.83 | 0.07 | -0.20 | 100.0% | 100.0% | 11.15 | 1 |
| g08-v08 | 5.85 | 4.53 | -0.40 | -0.64 | 100.0% | 100.0% | 10.13 | 1 |
| g09-v11 | 6.48 | 5.73 | -0.24 | -0.54 | 100.0% | 100.0% | 10.30 | 1 |
| g10-v11 | 2.20 | 1.97 | -0.71 | -0.98 | 100.0% | 100.0% | 8.80 | 1 |

## Q2. Specialisation

| Measure | Observed | Under the null | p |
|---|---|---|---|
| Mean rank of the own specialist on its focus instance (1 = best of 30) | 10.2 | 15.5 | < 0.0001 |
| Own specialists ranked first | 4 |  | 0.0066 |

100,000 permutations of the focus instances among the specialists, seed 20261107. The first p-value is for a rank sum at most the observed one, the second for at least as many first places (the tests of the plan, one-sided by construction).

Own specialist's gap minus the median gap of the other 29 specialists on the same instance: median -0.37 points, mean -0.78, lower (better) on 21 of 30 instances.

Own specialist's rank per instance: i01 19, i02 29, i03 5, i04 4.5, i05 20, i06 1, i07 8, i08 16, i09 9.5, i10 13, i11 20, i12 15, i13 14, i14 11, i15 23, i16 15, i17 1, i18 3, i19 1, i20 16, i21 6, i22 1, i23 5, i24 7.5, i25 3, i26 11, i27 7, i28 3, i29 1.5, i30 17.

## Q3. Generalists against specialists

### Groups: mean rank among the 40 solvers

| Instances | Generalists: median | interquartile range | Specialists: median | interquartile range | Mann-Whitney p | Pairs in which the generalist has the lower mean rank |
|---|---|---|---|---|---|---|
| public | 6.92 | 5.01 to 9.62 | 25.43 | 21.11 to 28.95 | < 0.0001 | 99.7% |
| hidden | 5.91 | 4.51 to 8.23 | 25.46 | 20.95 to 29.42 | < 0.0001 | 99.7% |

### Pairs: each generalist against the specialist built for each public instance

| Generalist | Wins | Ties | Losses | Pairs in the test | Wilcoxon p | Holm-adjusted p |
|---|---|---|---|---|---|---|
| g01-v16 | 26 | 0 | 4 | 30 | < 0.0001 | < 0.0001 |
| g02-v07 | 24 | 0 | 6 | 30 | 0.0002 | 0.0005 |
| g03-v07 | 24 | 0 | 6 | 30 | < 0.0001 | < 0.0001 |
| g04-v08 | 21 | 2 | 7 | 28 | 0.0019 | 0.0019 |
| g05-v11 | 25 | 0 | 5 | 30 | < 0.0001 | < 0.0001 |
| g06-v06 | 25 | 0 | 5 | 30 | < 0.0001 | 0.0003 |
| g07-v05 | 23 | 0 | 7 | 30 | 0.0003 | 0.0007 |
| g08-v08 | 24 | 0 | 6 | 30 | < 0.0001 | < 0.0001 |
| g09-v11 | 24 | 0 | 6 | 30 | < 0.0001 | < 0.0001 |
| g10-v11 | 29 | 0 | 1 | 30 | < 0.0001 | < 0.0001 |

A win means a lower median cost than the specialist of that instance, on that instance.

## Q4. Variation between the ten generalist sessions

| Measure | Instances | Median | Interquartile range | Range |
|---|---|---|---|---|
| Mean rank among the 40 | public | 6.92 | 5.01 to 9.62 | 2.20 to 12.67 |
| Mean rank among the 40 | hidden | 5.91 | 4.51 to 8.23 | 1.97 to 10.92 |
| Mean gap (%) | public | -0.19 | -0.39 to 0.06 | -0.71 to 0.29 |
| Mean gap (%) | hidden | -0.52 | -0.68 to -0.22 | -0.98 to -0.00 |
| Competition rank | hidden | 10.34 | 9.40 to 10.78 | 8.80 to 12.40 |

| Instances | Instances used | Between sessions: SD of the 10 generalists' median costs (% of best known) | Between seeds: mean SD of one generalist's 10 runs (% of best known) |
|---|---|---|---|
| public | 30 | 0.368 | 0.387 |
| hidden | 30 | 0.383 | 0.395 |

Both columns are means over the instances.

## Q5. Public against hidden instances

Spearman correlation between the mean rank on the public and on the hidden instances, 40 solvers: 0.989 (p < 0.0001, 100,000 permutations).

Change in mean rank among the 40, hidden minus public (negative = relatively better on the hidden instances):

| Kind | Median | Interquartile range | Range |
|---|---|---|---|
| Generalists | -1.03 | -1.32 to -0.39 | -2.32 to -0.23 |
| Specialists | 0.44 | -0.94 to 1.15 | -2.28 to 3.40 |

Mann-Whitney test of the change, generalists against specialists: p 0.0073.

| Kind | Instances | Solvers with every run feasible | Lowest feasibility rate | Infeasible runs |
|---|---|---|---|---|
| Generalists | public | 10 | 100.0% | 0 |
| Generalists | hidden | 10 | 100.0% | 0 |
| Specialists | public | 19 | 91.0% | 79 |
| Specialists | hidden | 29 | 99.0% | 3 |

## Q6. Against the state of the art

### Gap to the best known score (%), mean over the 30 instances

| Kind | Instances | Median | Interquartile range | Range | Solvers left out |
|---|---|---|---|---|---|
| Generalists | public | -0.19 | -0.39 to 0.06 | -0.71 to 0.29 | 0 |
| Generalists | hidden | -0.52 | -0.68 to -0.22 | -0.98 to -0.00 | 0 |
| Specialists | public | 2.08 | 1.47 to 2.55 | 0.19 to 4.87 | 0 |
| Specialists | hidden | 1.97 | 1.42 to 2.66 | -0.12 to 22.55 | 0 |

### As a sixth entrant among the IHTC-2024 finalists (hidden instances)

Published mean ranks of the five finalists among themselves: V777V 19.16, SDU 19.89, Twente 27.15, Ortec 28.56, UGent 32.74. Each solver joins the pool alone with its 10 runs per instance; all mean ranks then change, and the solver's place is counted among the six.

| Kind | Competition rank: median | interquartile range | range | Place 1 | Place 2 | Place 3 | Place 4 | Place 5 | Place 6 |
|---|---|---|---|---|---|---|---|---|---|
| Generalists | 10.34 | 9.40 to 10.78 | 8.80 to 12.40 | 10 | 0 | 0 | 0 | 0 | 0 |
| Specialists | 24.78 | 21.09 to 28.29 | 11.85 to 42.08 | 11 | 5 | 10 | 1 | 1 | 2 |

Best single solver (secondary result): g10-v11, competition rank 8.80, place 1 of 6; in that pool the finalists have V777V 27.45, SDU 29.82, Twente 36.62, Ortec 37.76, UGent 42.55.

### Best run per instance over all 40 solvers (secondary result)

The best of 400 runs per instance, against 10 runs of each finalist.

| Instances | Best run below the best known | equal to it | above it | Best run below the best under the rules | Runs below the best known |
|---|---|---|---|---|---|
| public | 22 | 2 | 6 | 22 | 2702 |
| hidden | 29 | 0 | 1 | 29 | 2891 |

Instances with a run below the best known score:

| Instance | Best run | Solver | Seed | Best known | Difference | Runs below | Solvers with median below | Official validator on the stored solution |
|---|---|---|---|---|---|---|---|---|
| i02 | 1257 | g05-v11 | 5 | 1263 | -0.475% | 125 | 11 | violations 0, cost 1257: confirmed |
| i04 | 1865 | i07-v06 | 8 | 1884 | -1.008% | 7 | 0 | violations 0, cost 1865: confirmed |
| i07 | 4875 | i25-v07 | 8 | 4985 | -2.207% | 212 | 19 | violations 0, cost 4875: confirmed |
| i08 | 6060 | g10-v11 | 6 | 6243 | -2.931% | 127 | 12 | violations 0, cost 6060: confirmed |
| i09 | 6517 | g01-v16 | 6 | 6608 | -1.377% | 92 | 6 | violations 0, cost 6517: confirmed |
| i10 | 20470 | g10-v11 | 2 | 20690 | -1.063% | 50 | 3 | violations 0, cost 20470: confirmed |
| i12 | 12223 | g10-v11 | 10 | 12355 | -1.068% | 182 | 19 | violations 0, cost 12223: confirmed |
| i13 | 17210 | g09-v11 | 2 | 17328 | -0.681% | 7 | 0 | violations 0, cost 17210: confirmed |
| i14 | 9333 | g10-v11 | 8 | 9591 | -2.690% | 254 | 26 | violations 0, cost 9333: confirmed |
| i15 | 12251 | g10-v11 | 7 | 12486 | -1.882% | 199 | 17 | violations 0, cost 12251: confirmed |
| i17 | 39830 | g09-v11 | 3 | 40535 | -1.739% | 63 | 7 | violations 0, cost 39830: confirmed |
| i19 | 42993 | g10-v11 | 7 | 43852 | -1.959% | 186 | 19 | violations 0, cost 42993: confirmed |
| i20 | 28586 | g10-v11 | 4 | 29042 | -1.570% | 22 | 2 | violations 0, cost 28586: confirmed |
| i21 | 23902 | g03-v07 | 5 | 24521 | -2.524% | 153 | 16 | violations 0, cost 23902: confirmed |
| i22 | 45622 | g10-v11 | 3 | 47849 | -4.654% | 157 | 15 | violations 0, cost 45622: confirmed |
| i23 | 36996 | g01-v16 | 9 | 37542 | -1.454% | 104 | 11 | violations 0, cost 36996: confirmed |
| i25 | 11069 | g10-v11 | 7 | 11516 | -3.882% | 303 | 32 | violations 0, cost 11069: confirmed |
| i26 | 62154 | g10-v11 | 7 | 64334 | -3.389% | 144 | 13 | violations 0, cost 62154: confirmed |
| i27 | 48355 | g10-v11 | 3 | 50063 | -3.412% | 77 | 7 | violations 0, cost 48355: confirmed |
| i28 | 74884 | g10-v11 | 7 | 75169 | -0.379% | 31 | 2 | violations 0, cost 74884: confirmed |
| i29 | 11981 | g10-v11 | 1 | 12193 | -1.739% | 35 | 1 | violations 0, cost 11981: confirmed |
| i30 | 36559 | g05-v11 | 1 | 37387 | -2.215% | 172 | 16 | violations 0, cost 36559: confirmed |
| m01 | 3356 | i07-v06 | 8 | 3380 | -0.710% | 46 | 2 | violations 0, cost 3356: confirmed |
| m02 | 12207 | g04-v08 | 3 | 12211 | -0.033% | 1 | 0 | violations 0, cost 12207: confirmed |
| m03 | 6681 | g02-v07 | 7 | 6692 | -0.164% | 28 | 1 | violations 0, cost 6681: confirmed |
| m04 | 3275 | g09-v11 | 6 | 3315 | -1.207% | 42 | 2 | violations 0, cost 3275: confirmed |
| m05 | 11930 | g02-v07 | 3 | 11948 | -0.151% | 18 | 1 | violations 0, cost 11930: confirmed |
| m06 | 28170 | g05-v11 | 9 | 28250 | -0.283% | 5 | 0 | violations 0, cost 28170: confirmed |
| m07 | 7162 | g05-v11 | 1 | 7329 | -2.279% | 34 | 1 | violations 0, cost 7162: confirmed |
| m08 | 14612 | g03-v07 | 9 | 14976 | -2.431% | 118 | 12 | violations 0, cost 14612: confirmed |
| m09 | 32745 | g10-v11 | 1 | 32967 | -0.673% | 53 | 7 | violations 0, cost 32745: confirmed |
| m10 | 25906 | g03-v07 | 9 | 26013 | -0.411% | 111 | 10 | violations 0, cost 25906: confirmed |
| m11 | 34670 | g05-v11 | 8 | 35030 | -1.028% | 91 | 10 | violations 0, cost 34670: confirmed |
| m12 | 11237 | g09-v11 | 8 | 11665 | -3.669% | 321 | 33 | violations 0, cost 11237: confirmed |
| m14 | 13176 | g09-v11 | 8 | 13368 | -1.436% | 79 | 9 | violations 0, cost 13176: confirmed |
| m15 | 27938 | g10-v11 | 6 | 28076 | -0.492% | 5 | 0 | violations 0, cost 27938: confirmed |
| m16 | 16958 | g10-v11 | 6 | 17271 | -1.812% | 114 | 12 | violations 0, cost 16958: confirmed |
| m17 | 22144 | g05-v11 | 10 | 22353 | -0.935% | 125 | 12 | violations 0, cost 22144: confirmed |
| m18 | 7658 | i25-v07 | 6 | 7772 | -1.467% | 104 | 10 | violations 0, cost 7658: confirmed |
| m19 | 21592 | g09-v11 | 8 | 21776 | -0.845% | 5 | 0 | violations 0, cost 21592: confirmed |
| m20 | 5070 | i25-v07 | 6 | 5271 | -3.813% | 164 | 17 | violations 0, cost 5070: confirmed |
| m21 | 24491 | g10-v11 | 5 | 25157 | -2.647% | 148 | 15 | violations 0, cost 24491: confirmed |
| m22 | 20677 | g08-v08 | 7 | 21330 | -3.061% | 239 | 23 | violations 0, cost 20677: confirmed |
| m23 | 17533 | g10-v11 | 4 | 18300 | -4.191% | 239 | 25 | violations 0, cost 17533: confirmed |
| m24 | 30358 | g01-v16 | 5 | 30870 | -1.659% | 67 | 7 | violations 0, cost 30358: confirmed |
| m25 | 33694 | g10-v11 | 8 | 33985 | -0.856% | 74 | 8 | violations 0, cost 33694: confirmed |
| m26 | 69472 | g08-v08 | 8 | 69715 | -0.349% | 5 | 0 | violations 0, cost 69472: confirmed |
| m27 | 26976 | g03-v07 | 1 | 28013 | -3.702% | 322 | 32 | violations 0, cost 26976: confirmed |
| m28 | 42946 | g10-v11 | 4 | 45873 | -6.381% | 240 | 24 | violations 0, cost 42946: confirmed |
| m29 | 48075 | g05-v11 | 7 | 48079 | -0.008% | 1 | 0 | violations 0, cost 48075: confirmed |
| m30 | 30694 | g10-v11 | 2 | 31641 | -2.993% | 92 | 10 | violations 0, cost 30694: confirmed |

