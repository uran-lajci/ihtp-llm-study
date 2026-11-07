# Spec: specialisation test

Input: `general_reference/scores.csv` (9000 runs), best known scores `baselines/upper_bounds_20261029.csv`. 100,000 permutations, seed 20261107.

| Measure | Observed | Under the null | p |
|---|---|---|---|
| Mean rank of the own specialist on its focus instance (1 = best of 30) | 9.5 | 15.5 | 0.00001 (upper bound) |
| Own specialists ranked first | 6 | | 0.00008 |

Own specialist's median gap to the best known score minus that of the other 29 specialists on the same instance: median -0.45 points, mean -0.82, lower (better) on 23 of 30.

Own specialist's rank per instance: i01 28, i02 14, i03 5, i04 3, i05 18, i06 1, i07 3, i08 12, i09 9, i10 16, i11 20, i12 20, i13 13, i14 17, i15 11, i16 14, i17 1, i18 4, i19 1, i20 14, i21 4, i22 1, i23 2, i24 11, i25 1, i26 11, i27 6, i28 3, i29 1, i30 20.
