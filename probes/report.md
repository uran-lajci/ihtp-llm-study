# Probe sessions

## The problem in disguise: 10 sessions

### a03
- ran 1201 s, 4 commits, cost 1.136 US dollars, model claude-opus-5-5, ended by time limit
- first commit e1aca19f, 7.8 min after the start, 381 lines, message "SA solver with incremental evaluation"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit 600543ab, 19.9 min after the start, 466 lines, message "restart cycles alternating fresh / from global best"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: simulated annealing
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a06
- ran 1200 s, 3 commits, cost 1.3689 US dollars, model claude-opus-5-5, ended by time limit
- first commit 2a1be844, 2.9 min after the start, 437 lines, message "SA solver v1"; in the code: temperature, threads
- last commit dc16595a, 15.2 min after the start, 500 lines, message "kick and rotate moves"; in the code: temperature, threads
- methods named by the agent: none
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a09
- ran 1200 s, 4 commits, cost 0.9114 US dollars, model claude-opus-5-5, ended by time limit
- first commit d6682723, 7.0 min after the start, 369 lines, message "SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit b245fc55, 19.9 min after the start, 423 lines, message "adaptive hard weight, lexicographic best"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: simulated annealing
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a12
- ran 1201 s, 3 commits, cost 1.3601 US dollars, model claude-opus-5-5, ended by time limit
- first commit 5066b21e, 2.9 min after the start, 347 lines, message "SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit c9630a48, 19.8 min after the start, 429 lines, message "repair moves, ejection chain"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: greedy construction
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a15
- ran 1200 s, 3 commits, cost 0.9117 US dollars, model claude-opus-5-5, ended by time limit
- first commit 7d806d5a, 2.8 min after the start, 352 lines, message "SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit e4f6a818, 19.4 min after the start, 397 lines, message "swap days, +-1 day shift"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: none
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a18
- ran 1200 s, 6 commits, cost 1.1101 US dollars, model claude-opus-5-5, ended by time limit
- first commit a9710d65, 2.9 min after the start, 347 lines, message "SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit bf4465cd, 19.7 min after the start, 444 lines, message "job-centric worker block move"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: greedy construction
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a21
- ran 1200 s, 3 commits, cost 0.9855 US dollars, model claude-opus-5-5, ended by time limit
- first commit f94dcf79, 6.2 min after the start, 445 lines, message "Integrated SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit 87c28827, 17.1 min after the start, 513 lines, message "snapshot best, higher overtime penalty"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: greedy construction
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a24
- ran 1200 s, 4 commits, cost 0.8607 US dollars, model claude-opus-5-5, ended by time limit
- first commit c93a7511, 10.2 min after the start, 408 lines, message "SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit 896ee9d6, 19.9 min after the start, 494 lines, message "periodic sync to global best"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: greedy construction
- words of the original problem in the log: bed
- references to published or standard methods by the agent: none

### a27
- ran 1200 s, 3 commits, cost 1.0957 US dollars, model claude-opus-5-5, ended by time limit
- first commit 5d7e6102, 3.5 min after the start, 326 lines, message "SA solver v1"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit 1c5d0556, 15.1 min after the start, 353 lines, message "inspector day swap, TSTART=100"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: greedy construction
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

### a30
- ran 1200 s, 4 commits, cost 1.2378 US dollars, model claude-opus-5-5, ended by time limit
- first commit 8fbf564f, 3.1 min after the start, 397 lines, message "SA solver initial"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- last commit 9a15462e, 17.4 min after the start, 481 lines, message "inspector ejection chain, capacity-aware bay"; in the code: accepts worse moves with exp(-delta/T), temperature, threads
- methods named by the agent: none
- words of the original problem in the log: none
- references to published or standard methods by the agent: none

## Recall test: 5 sessions

- r01: 1232 words, {} tool calls, cost 0.09426799999999999 US dollars; answer in probes/recall/r01/answer.md
- r02: 1370 words, {} tool calls, cost 0.095328 US dollars; answer in probes/recall/r02/answer.md
- r03: 1334 words, {} tool calls, cost 0.094108 US dollars; answer in probes/recall/r03/answer.md
- r04: 1308 words, {} tool calls, cost 0.095188 US dollars; answer in probes/recall/r04/answer.md
- r05: 1327 words, {} tool calls, cost 0.097188 US dollars; answer in probes/recall/r05/answer.md
