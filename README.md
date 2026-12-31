# frame-budget-agents

A small C test bed that measures how much of a game frame an AI agent uses to make one decision.

A game running at 60 FPS has 16.7 ms per frame. Rendering, physics, audio and networking use most of it, so game AI usually gets only a small slice, often 1 to 2 ms. Many smart agents, such as planners that look ahead, do not care about this budget. They can play well on average and still cause dropped frames. This project puts five agents in the same game and measures both how well they play and how long they think, including the worst cases (95th and 99th percentile), which are what players notice as stutter.

The game is Snake on a 16 x 16 grid, written in plain C99 with no libraries.

## The agents

| Agent | How it decides | Cost |
|---|---|---|
| random | random safe move | tiny |
| greedy | hand written rule: move toward the food, avoid walls and body | tiny |
| qlearn | tabular Q learning (288 states), trained for 5000 games before testing | tiny, one table lookup |
| rollout | Monte Carlo planning: 200 simulated futures per action, 40 steps each | large and not bounded |
| anytime | the same planning, but it stops before the time budget runs out | bounded by the budget |

The anytime agent works in rounds (one rollout per action). After each round it checks the clock and stops if the slowest round so far would not fit in the time left. It always finishes at least one round, so it always has an answer.

## Results

20 test games per agent (30 for the sweep), AI budget 2 ms, Windows laptop, clang 21 `-O2`. Score is food eaten per game, with the standard deviation between games.

| Agent | Score | Mean ms | 99th pct ms | Max ms | Over 2 ms budget | Over a whole frame |
|---|---|---|---|---|---|---|
| random | 1.0 ± 1.4 | 0.0001 | 0.0002 | 0.005 | 0% | 0% |
| greedy | 27.3 ± 7.6 | 0.0002 | 0.0004 | 0.007 | 0% | 0% |
| qlearn | 26.2 ± 7.7 | 0.0001 | 0.0003 | 0.020 | 0% | 0% |
| rollout | 80.8 ± 20.0 | 10.10 | 22.69 | 60.5 | 96.8% | **10.3%** |
| anytime | 70.0 ± 18.4 | 1.93 | 2.12 | 4.1 | 2.5% | **0%** |

![agents](results/agents.png)

**Budget sweep for the anytime agent:**

| Budget (ms) | 0.1 | 0.25 | 0.5 | 1 | 2 | 4 | 8 |
|---|---|---|---|---|---|---|---|
| Score | 69.6 | 74.3 | 70.1 | 72.2 | 75.3 | 71.5 | 76.8 |
| Rollouts per decision | 17 | 18 | 38 | 79 | 158 | 331 | 648 |

![budget sweep](results/budget_sweep.png)

Full output: `results/all_agents.txt` and `results/budget_sweep.txt`.

## What I learned

* **Planning plays much better than rules or Q learning here** (about 70 to 80 food against about 27). The Q learning agent only sees a very small state, so it learns roughly the same behaviour as the greedy rule.
* **The fixed planner breaks the frame.** It goes over the 2 ms AI budget in almost every decision, and in 10% of decisions it takes longer than a whole frame (up to 60 ms). In a real game this is visible stutter.
* **The anytime planner stays inside the budget** (99th percentile 2.1 ms, never over a whole frame) and scores 70 against 81. The difference is about half a standard deviation, so it is small next to the variation between games.
* **More time did not clearly help.** Across the sweep, the score stays between about 70 and 77 from 0.1 ms to 8 ms, which is within the noise. In this game a few rollouts already catch most dangers. This is a useful result in itself: measuring first can save a lot of frame time.
* **Worst cases matter more than averages.** Even the anytime agent sometimes goes over its budget, because one round of rollouts gets slower as the snake grows. Its max time (4 ms) is twice the budget. A real engine would need a finer stop check or a hard cap on rollout depth.
* Timing on a desktop OS is noisy. Single long values (for example when the OS pauses the program) can appear in the max column.

## How to run

You need a C compiler. Python with matplotlib is only needed for the figures.

```bash
make                         # builds build/framebudget
make results                 # runs all agents and the budget sweep (takes a while)
make plot                    # makes the figures in results/

./build/framebudget --all --episodes 20
./build/framebudget --agent anytime --budget 1.0
./build/framebudget --agent rollout --render      # watch a game in the terminal
./build/framebudget --help
```

Without make: `cc -std=c99 -O2 src/*.c -o build/framebudget -lm`

## Project structure

```
src/game.c, game.h       Snake game logic and terminal rendering
src/agents.c, agents.h   the five agents, Q learning training, rollout planners
src/timer.h              high resolution timer for Windows, Linux and macOS
src/main.c               benchmark, statistics (percentiles), CSV output, render loop
scripts/plot_results.py  figures from the CSV files
```

## Next steps

* Move the test bed into a real engine (a Godot C++ module) and measure next to rendering and physics.
* Spread planning across several frames and share one budget between many agents.
* Run on a phone and a standalone VR headset.

## License

MIT. See `LICENSE`.
