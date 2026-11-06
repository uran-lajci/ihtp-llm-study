You are designing a C++ solver for the Integrated Healthcare Timetabling Problem (IHTP) from the IHTC-2024 competition: one general solver, built from 30 existing specialised solvers.

Workspace (current directory):
- `problem/ihtp_description.pdf`: the official problem description.
- `instances/i01.json` … `instances/i30.json`: the public instances.
- `validator/IHTP_Validator.cc` and `include/json.hpp`: the official validator.
- `reference/solvers/i01.cpp` … `reference/solvers/i30.cpp`: 30 existing solvers. Each was written for one public instance (the one in its file name) in a one-hour session.
- `reference/scores.csv`: measured results of the reference solvers, 600-second runs with 4 threads, seeds 1–10: one row per run of each reference solver on each public instance (9,000 rows), with the columns `solver` (the reference solver iNN), `instance`, `seed`, `feasible` (True or False, as reported by the validator) and `cost` (the total cost; empty if the run is infeasible). The runs were made on the evaluation machine, not on this one, so costs reached here in the same time may differ.
- `solver/`: an empty git repository for your solver.

Task: build your solver by combining the ideas and code of the reference solvers. Each of them was tuned on a single instance, and the measured results show that they are strong on some instances and weaker on others. Study how they work and where each one does well, and bring the parts that make them strong together in one solver. You may reuse, combine and change any of their code. Check your solutions with the validator.

Goal: the lowest possible cost on feasible solutions on all 30 public instances. The solver will then be evaluated on unseen instances of the same kind, so it must also generalise: it must not depend on which instance it is given, and its design and settings should work across instances of different size and structure, not fit particular public instances.

Requirements:
- The solver must build and run with exactly:
  ```
  g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp
  ./solver/ihtp <instance.json> <solution.json> <time_limit_s> <seed>
  ```
- Use only the C++ standard library and `include/json.hpp`, and at most 4 threads.
- Respect the time limit argument and write the best solution found before the limit is reached. Final runs use a 600-second limit.
- Read the instance at runtime. Do not put solutions, instance-specific data or instance-specific settings selected by instance name in the code.
- Commit working versions to the git repository in `solver/` regularly. Only committed code counts: the final solver is the last commit that builds and produces a feasible solution on all 30 public instances in a 600-second run.

You have four hours of wall-clock time in total, including your own test runs. The session started at 2026-11-05 01:27:57 CET and is stopped at 2026-11-05 05:27:57 CET without warning (check the time with `date`), so commit early and often. The machine gives you 4 CPU cores. You have no internet access.
