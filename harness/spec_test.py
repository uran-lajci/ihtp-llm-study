#!/usr/bin/env python3
"""Spec: does a specialist do better on its focus instance than its general strength predicts?

Input: the 30 x 30 score table (E4 plus the E3 runs of each specialist on its own instance), one row
per run with the columns solver, instance, seed, feasible, cost; and the best known scores.

For each instance the 30 specialists are ranked by their median cost over the seeds, with an
infeasible run counted as worse than any feasible one. The statistics are the sum of the own
specialists' ranks on their focus instances and the number of own specialists ranked first. The null
distribution shuffles the focus instances among the specialists; each specialist keeps all its
results, so its general strength is kept.

Writes results/summary/spec_test.md (see EXPERIMENTS.md, Spec).

usage: spec_test.py [-s SCORES] [-b BEST_KNOWN] [-o OUTPUT] [-n PERMUTATIONS] [--seed SEED]
"""

import csv
import os
import random
import statistics
from argparse import ArgumentParser
from collections import defaultdict

INFEASIBLE = float('inf')


def main(
    scores_path: str = 'general_reference/scores.csv',
    best_known_path: str = 'baselines/upper_bounds_20261029.csv',
    output_path: str = 'results/summary/spec_test.md',
    permutations: int = 100_000,
    seed: int = 20261107,
) -> None:
    runs: dict[tuple[str, str], list[float]] = defaultdict(list)
    with open(scores_path) as f:
        for row in csv.DictReader(f):
            cost = float(row['cost']) if row['feasible'] == 'True' else INFEASIBLE
            runs[(row['solver'], row['instance'])].append(cost)

    with open(best_known_path) as f:
        best_known = {row['instance']: float(row['cost']) for row in csv.DictReader(f)}

    instances = sorted({instance for _, instance in runs})
    solvers = sorted({solver for solver, _ in runs})
    if solvers != instances:
        raise SystemExit(f'expected one specialist per instance, got solvers {solvers}')

    median = {key: statistics.median(costs) for key, costs in runs.items()}
    rank: dict[tuple[str, str], int] = {}
    for instance in instances:
        for position, solver in enumerate(sorted(solvers, key=lambda s: median[(s, instance)]), start=1):
            rank[(solver, instance)] = position

    own_ranks = [rank[(instance, instance)] for instance in instances]
    observed_sum = sum(own_ranks)
    observed_first = sum(r == 1 for r in own_ranks)

    rng = random.Random(seed)
    null_sums = []
    sums_at_most_observed = 0
    firsts_at_least_observed = 0
    for _ in range(permutations):
        focus = solvers[:]
        rng.shuffle(focus)
        perm_ranks = [rank[(focus[k], instance)] for k, instance in enumerate(instances)]
        null_sums.append(sum(perm_ranks))
        sums_at_most_observed += sum(perm_ranks) <= observed_sum
        firsts_at_least_observed += sum(r == 1 for r in perm_ranks) >= observed_first

    # Own specialist's median gap minus the median gap of the other 29 specialists on the same instance
    def gap(solver: str, instance: str) -> float:
        return (median[(solver, instance)] - best_known[instance]) / best_known[instance] * 100

    advantage = []
    for instance in instances:
        others = [gap(s, instance) for s in solvers if s != instance and median[(s, instance)] < INFEASIBLE]
        if median[(instance, instance)] < INFEASIBLE:
            advantage.append(gap(instance, instance) - statistics.median(others))

    n = len(instances)
    lines = [
        '# Spec: specialisation test',
        '',
        f'Input: `{scores_path}` ({sum(len(c) for c in runs.values())} runs), '
        f'best known scores `{best_known_path}`. {permutations:,} permutations, seed {seed}.',
        '',
        '| Measure | Observed | Under the null | p |',
        '|---|---|---|---|',
        f'| Mean rank of the own specialist on its focus instance (1 = best of {n}) '
        f'| {observed_sum / n:.1f} | {statistics.mean(null_sums) / n:.1f} '
        f'| {max(sums_at_most_observed, 1) / permutations:.5f}{"" if sums_at_most_observed else " (upper bound)"} |',
        f'| Own specialists ranked first | {observed_first} | | {firsts_at_least_observed / permutations:.5f} |',
        '',
        f'Own specialist\'s median gap to the best known score minus that of the other {n - 1} specialists '
        f'on the same instance: median {statistics.median(advantage):+.2f} points, '
        f'mean {statistics.mean(advantage):+.2f}, lower (better) on {sum(a < 0 for a in advantage)} of {len(advantage)}.',
        '',
        'Own specialist\'s rank per instance: ' + ', '.join(f'{i} {r}' for i, r in zip(instances, own_ranks)) + '.',
        '',
    ]
    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    with open(output_path, 'w') as f:
        f.write('\n'.join(lines))
    print('\n'.join(lines))


if __name__ == '__main__':
    parser = ArgumentParser()
    parser.add_argument('-s', '--scores', type=str, default='general_reference/scores.csv')
    parser.add_argument('-b', '--best_known', type=str, default='baselines/upper_bounds_20261029.csv')
    parser.add_argument('-o', '--output', type=str, default='results/summary/spec_test.md')
    parser.add_argument('-n', '--permutations', type=int, default=100_000)
    parser.add_argument('--seed', type=int, default=20261107)

    args = parser.parse_args()
    main(args.scores, args.best_known, args.output, args.permutations, args.seed)
