# Servers and how to run the experiment

This file lists the six evaluation servers and gives the commands to run on each, in order. What the experiment is and why it is built this way is in [EXPERIMENTS.md](EXPERIMENTS.md).

## The six servers

| Server | Hardware | CPU | Memory | System | State |
|---|---|---|---|---|---|
| PARTINA | Dell PowerEdge R440 | Intel Xeon Bronze 3106, 8 cores, 1.70 GHz, no hyper-threading | 30 GiB usable, 2 GiB swap | Ubuntu 22.04.2 LTS, kernel 6.8.0-138, g++ 11.4.0 | checked on 11 Nov 2026: up for 40 days, load average 3.2 (1 minute), 3.5 (5 minutes), 2.1 (15 minutes); another account has a desktop session open. A MongoDB service was seen running on 7 Nov 2026 |
| DASTILA | Dell PowerEdge R440 | Intel Xeon Bronze 3106, 8 cores, 1.70 GHz, no hyper-threading | 30 GiB usable, 2 GiB swap | Ubuntu 22.04.5 LTS, kernel 6.8.0-138, g++ 11.4.0 | checked on 11 Nov 2026 at 19:12, 4 minutes after a restart: load average 5.3 (1 minute), 3.8 (5 minutes), 1.7 (15 minutes), no other account logged in |
| DIRISTA | Dell PowerEdge R440 | Intel Xeon Bronze 3106, 8 cores, 1.70 GHz, no hyper-threading | 30 GiB usable, 2 GiB swap | Ubuntu 22.04.5 LTS, kernel 6.8.0-138, g++ 11.4.0 | checked on 11 Nov 2026 at 19:30, 8 minutes after a restart: load average 1.3 (1 minute), 3.0 (5 minutes), 1.7 (15 minutes); another account has had a desktop session open since 19:23 |
| MANDETA | Dell PowerEdge R440 | Intel Xeon Bronze 3106, 8 cores, 1.70 GHz, no hyper-threading | 30 GiB usable, 2 GiB swap | Ubuntu 22.04.5 LTS, kernel 6.8.0-138, g++ 11.4.0 | checked on 11 Nov 2026 at 19:54: up for 40 days, load average 2.6 (1 minute), 2.2 (5 minutes), 1.5 (15 minutes), no other account logged in |
| LYDRA | Dell PowerEdge R440 | Intel Xeon Bronze 3106, 8 cores, 1.70 GHz, no hyper-threading | 30 GiB usable | Ubuntu 22.04.5 LTS, kernel 6.8.0-106, g++ 11.4.0 | checked on 11 Nov 2026 |
| MIRGETA | Dell PowerEdge R440 | Intel Xeon Bronze 3106, 8 cores, 1.70 GHz, no hyper-threading | 30 GiB usable, 2 GiB swap | Ubuntu 22.04.5 LTS, kernel 6.8.0-138, g++ 11.4.0 | checked on 11 Nov 2026 at 19:01, 3 minutes after a restart: load average 2.5 (1 minute), 1.8 (5 minutes), 0.8 (15 minutes), no other account logged in. At 18:39 the same day, before the restart, it ran Ubuntu 22.04.2 with kernel 6.8.0-106, had been up for 4 days, and another account had a desktop session open since 7 Nov 2026 |

All six are the same model, with the same CPU, memory and g++ version. The table was filled in on 11 Nov 2026 from a listing of each server's hardware and system (`lscpu`, `free`, `lsb_release`, `uname`, `g++ --version`, `uptime`, `who`). Step 2 below prints the same facts again. The servers differ in the Ubuntu point release (22.04.2 on PARTINA, 22.04.5 on the other five) and the kernel (6.8.0-106 on LYDRA, 6.8.0-138 on the other five); the plan fixes only the g++ version.

**What the plan assumes about every server**

- 8 physical cores, so two runs side by side: cores 0–3 and cores 4–7.
- The same g++ version on all six. `config/versions.txt` expects 11.4.0 (`EVAL_GXX_VERSION`), the compiler of an updated Ubuntu 22.04. If a server reports another version, stop and report it; the value is then set once for all six.
- No other work on the server while a stage runs. Two runs use all 8 cores. Idle services such as the desktop and MongoDB are fine; a second job is not. Every run records how much CPU time other processes took on its cores, and runs above the limit are redone.

**Which instances each server runs**

| Server | Public | Hidden |
|---|---|---|
| PARTINA | i01 i14 i15 i28 i30 | m03 m08 m15 m18 m24 |
| DASTILA | i02 i13 i16 i19 i22 | m01 m12 m17 m25 m27 |
| DIRISTA | i03 i10 i12 i17 i23 | m04 m11 m16 m19 m30 |
| MANDETA | i04 i08 i11 i21 i24 | m05 m09 m10 m23 m26 |
| LYDRA | i06 i07 i20 i26 i29 | m02 m14 m20 m22 m28 |
| MIRGETA | i05 i09 i18 i25 i27 | m06 m07 m13 m21 m29 |

A server finds its own row through its host name. If a host name differs from the name in the table, put the name in front of every command, for example `IHTP_SERVER=LYDRA harness/run_main.sh status`.

## Short version

On each server, inside a screen session, one line runs the checks and then the selection block. Each command starts only if the one before it ended without a problem:

```
harness/server_setup.sh && harness/run_main.sh speed && harness/run_main.sh smoke && harness/run_main.sh select
```

Before typing it, `uptime` should show a load near 0. If the line stops early, the last lines on the screen say why; send them only then. The steps below explain each command.

## Before you start

- The laptop's commits are pushed, so that every server clones the same commit.
- You have your own account on each server.
- Each stage below is started by you. No command starts the next stage on its own.

## Step 1: clone and open a screen session (each server)

```
git clone git@github.com:uran-lajci/ihtp-llm-study.git
cd ihtp-llm-study
screen -S run_screen
```

If the server has no SSH key for GitHub, clone with the `https://github.com/uran-lajci/ihtp-llm-study.git` address instead. Everything below is typed inside the screen session. Leave it with `Ctrl-A` then `D`; the commands keep running. Come back with `screen -xS run_screen`.

## Step 2: set-up check (each server, 1 minute)

```
harness/server_setup.sh
```

It prints the server's facts (model, CPU, memory, system, kernel, g++) and checks the tools, the sandbox, the memory cap and the slots. It must end with `setup OK on <SERVER>` and show two slots, `0,1,2,3` and `4,5,6,7`.

Things it may ask for:

| Message | What to do |
|---|---|
| `bwrap is missing` or `g++ is missing` | `sudo apt install bubblewrap g++` (needs an administrator) |
| `lingering is off` | `loginctl enable-linger $USER`. If it asks for a password you do not have, an administrator runs `sudo loginctl enable-linger <your user>` once |
| `g++ is X; config expects 11.4.0` | Stop. Send the version of all six servers; nothing is run until they agree |
| `systemd-run --user --scope failed` | Log in with ssh or at the console, not through `su` |

**Why lingering is needed although screen is used.** Screen keeps your terminal alive after you log out. Each solver run is also placed in a systemd unit of your user, which enforces the memory cap and measures the run. Without lingering, Linux stops your user's systemd service when you log out, and every later run fails. Screen and lingering are both needed.

## Step 3: speed check (each server, about 5 minutes)

```
harness/run_main.sh speed
```

It times a fixed amount of work on each slot alone, three times, and then on both slots together, three times. It prints the mean times and writes `results/main/<SERVER>/speed_check.csv`.

The file is collected with the results later; nothing needs to be sent now.

## Step 4: smoke test (each server, about 20 minutes)

```
harness/run_main.sh smoke
```

It builds the 40 solvers and runs each for 10 seconds on two of the server's public instances. It must end with `smoke test OK on <SERVER>` and `solvers built: 40 of 40`. Infeasible results after 10 seconds are not a problem. The output goes to `work/main_smoke/` and is not part of the study.

## Step 5: selection block (each server, about 17 hours)

```
harness/run_main.sh select
```

200 runs: seed 1 of the 40 solvers on the server's five public instances. Detach from screen and let it run.

Check progress at any time, from any terminal on the server:

```
cd ihtp-llm-study && harness/run_main.sh status
```

When it has finished on a server:

```
harness/run_main.sh pack
```

This writes `work/ihtp-main-<SERVER>.tar.gz`. Copy the six files to the laptop, into the study folder, and unpack each one there.

Since 12 November 2026 the results are sent through git instead, which needs no copying. On the server, when no stage is running:

```
git add results/main
git commit -m "<SERVER>: results of the select stage"
git pull --rebase
git push
```

and `git pull` on the laptop. With packed files, unpack each one in the study folder:

```
tar -xzf ihtp-main-LYDRA.tar.gz
```

Then, on the laptop:

```
python3 harness/check_selection.py           # report
python3 harness/check_selection.py --apply   # writes config/solvers_final.csv if all 40 pass
```

- **All 40 pass:** commit and push `config/solvers_final.csv`, then `git pull` on every server.
- **Some fail:** `--apply` replaces each failed solver by the commit before it in `config/solvers.csv`. Commit and push, `git pull` on every server, run `harness/run_main.sh select` there again (only the new solvers run), pack, copy, and check again.

## Step 6: main block (each server, about 13.5 days)

Only after the code check of the 40 final solvers is recorded (EXPERIMENTS.md, "Final solvers") and `git pull` has brought `config/solvers_final.csv` to the server:

```
harness/run_main.sh main
```

3,800 runs: seeds 2–10 on the public instances and seeds 1–10 on the hidden instances. Detach from screen. Use `harness/run_main.sh status` to see the progress, the time left and the number of disturbed runs.

When it has finished, if `status` shows disturbed runs:

```
harness/run_main.sh main --redo-disturbed
```

## Step 7: collect (laptop)

On each server run `harness/run_main.sh pack`, copy the six files to the laptop and unpack them as in step 5. Then:

```
python3 harness/merge_main.py
```

It writes `results/main/scores.csv` with all 24,000 runs and `results/main/check.md` with the checks. It must end with `No problems found`.

## If something goes wrong

| Situation | What to do |
|---|---|
| The server rebooted or the command stopped | Open screen again and run the same command. Finished runs are kept; a run that was cut off is redone |
| `another experiment is already running on this machine` | A stage is still running on this server. Check with `harness/run_main.sh status` |
| Someone else started heavy work on the server | Let the stage finish. The affected runs show up as disturbed and are redone with `--redo-disturbed` |
| A server is lost for good | Tell me which one. Its unfinished instances are moved to another server and run there from the start, so that each instance still comes from one server |
| You need to stop a stage | `Ctrl-C` inside screen. Start the same command again later |

## Rules while the experiment runs

- Do not run `git pull` or change files in the clone while a stage is running. Pull only between stages.
- Do not start two stage commands on one server. The second one refuses to start.
- Use the same number of slots on all six servers. If one server has to go down to one run at a time, all six do: `harness/server_setup.sh --reserve 4` gives one slot on cores 4–7, and the main block then takes about 27 days.
- Do not delete `results/main/<SERVER>/` on a server until `merge_main.py` has passed on the laptop.
