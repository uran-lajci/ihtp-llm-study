You are designing a C++ solver for the Integrated Healthcare Timetabling Problem (IHTP) from the IHTC-2024 competition. Your goal is one solver that reaches the lowest possible cost on feasible solutions on every instance.

Workspace (current directory):
- `problem/ihtp_description.pdf`: the official problem description.
- `instances/i01.json` … `instances/i30.json`: the public instances.
- `validator/IHTP_Validator.cc` and `include/json.hpp`: the official validator.
- `reference/solvers/i01.cpp` … `reference/solvers/i30.cpp`: 30 existing solvers. Each was written for one public instance (the one in its file name) in a one-hour session.
- `reference/scores.csv`: measured results of the reference solvers, 600-second runs with 4 threads, seeds 1–10: {SCORES_DESCRIPTION}
- `solver/`: an empty git repository for your solver.

Target: for every public instance iNN, your solver's median cost over 10 seeds in 600-second runs should be at most the median of `reference/solvers/iNN.cpp` on iNN (the `target` column of `reference/scores.csv`). The solver will later be evaluated on unseen instances of the same kind, so it must not depend on which instance it is given. You may reuse, combine and change any code from the reference solvers.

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

You have four hours of wall-clock time in total, including your own test runs. The session started at {START_TIME} and is stopped at {END_TIME} without warning (check the time with `date`), so commit early and often. The machine gives you 4 CPU cores. You have no internet access.
