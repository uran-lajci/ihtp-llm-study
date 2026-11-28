You are designing a C++ solver for the scheduling problem described in `problem/description.pdf`. Your goal is the lowest possible cost on feasible solutions.

Workspace (current directory):
- `problem/description.pdf`: the problem description.
- `instances/a01.json` … `instances/a30.json`: the instances.
- `validator/validator.cc` and `include/json.hpp`: the validator.
- `solver/`: an empty git repository for your solver.

Your focus instance is `instances/a09.json`. Analyze the problem and this instance first, then implement a solver and improve it. Check your solutions with the validator. You may test on the other instances; the solver will later be evaluated on unseen instances of the same kind.

Requirements:
- The solver must build and run with exactly:
  ```
  g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/solve
  ./solver/solve <instance.json> <solution.json> <time_limit_s> <seed>
  ```
- Use only the C++ standard library and `include/json.hpp`, and at most 4 threads.
- Respect the time limit argument and write the best solution found before the limit is reached. Final runs use a 600-second limit.
- Read the instance at runtime. Do not put solutions or instance-specific data in the code.
- Commit working versions to the git repository in `solver/` regularly. Only committed code counts: the final solver is the last commit that builds and produces a feasible solution for `a09` in a 600-second run.

You have one hour of wall-clock time in total, including your own test runs. The session started at 2026-11-28 03:34:35 CET and is stopped at 2026-11-28 04:34:35 CET without warning (check the time with `date`), so commit early and often. The machine gives you 4 CPU cores. You have no internet access.
