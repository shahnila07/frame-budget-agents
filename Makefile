CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -D_POSIX_C_SOURCE=199309L

SRC = src/main.c src/game.c src/agents.c
HDR = src/game.h src/agents.h src/timer.h

build/framebudget: $(SRC) $(HDR)
	mkdir -p build
	$(CC) $(CFLAGS) $(SRC) -o $@ -lm

results: build/framebudget
	mkdir -p results
	./build/framebudget --all --episodes 20 --csv results/all_agents.csv
	./build/framebudget --sweep --episodes 30 --csv results/budget_sweep.csv

plot:
	python scripts/plot_results.py

clean:
	rm -rf build

.PHONY: results plot clean
