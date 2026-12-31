/* main.c - runs agents in the Snake game and measures how much of the
   frame time each agent uses to make one decision.

   Examples:
     framebudget --agent anytime --budget 2.0
     framebudget --all --csv results/summary.csv
     framebudget --agent qlearn --render
*/
#include "agents.h"
#include "game.h"
#include "timer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAME_MS (1000.0 / 60.0) /* one frame at 60 FPS */

typedef struct {
    AgentType type;
    int episodes;
    int train_episodes;
    double budget_ms;
    int rollouts;
    int depth;
    unsigned seed;
} Config;

typedef struct {
    double mean_ms, p50_ms, p95_ms, p99_ms, max_ms;
    double over_budget_pct; /* decisions that took longer than the AI budget */
    double over_frame_pct;  /* decisions that took longer than a whole frame */
    double mean_score;
    double score_std; /* spread of the score between games */
    double mean_steps;
    double mean_rollouts;
    long decisions;
} Stats;

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double percentile(const double *sorted, long n, double p)
{
    long i = (long)(p * (n - 1) + 0.5);
    return sorted[i < 0 ? 0 : (i >= n ? n - 1 : i)];
}

static void prepare_agent(Agent *a, const Config *c)
{
    agent_init(a, c->type, c->seed * 31u + 5u);
    a->budget_ms = c->budget_ms;
    a->rollouts = c->rollouts;
    a->depth = c->depth;
    if (c->type == AGENT_QLEARN)
        q_train(a, c->train_episodes, c->seed + 1000u);
}

static Stats run(const Config *c)
{
    Agent agent;
    Game g;
    Stats s;
    long cap = 1 << 16, n = 0, total_rollouts = 0, over_b = 0, over_f = 0;
    double *times = malloc(sizeof(double) * cap), sum = 0;
    long score_sum = 0, step_sum = 0;
    double score_sq = 0;
    int ep;

    memset(&s, 0, sizeof(s));
    prepare_agent(&agent, c);

    for (ep = 0; ep < c->episodes; ep++) {
        /* evaluation games use different seeds from training games */
        game_reset(&g, c->seed * 7919u + (unsigned)ep * 104729u + 17u);
        while (g.alive) {
            double t0 = now_ms(), dt;
            int act = agent_act(&agent, &g);
            dt = now_ms() - t0;
            game_step(&g, act);

            if (n == cap) {
                cap *= 2;
                times = realloc(times, sizeof(double) * cap);
            }
            times[n++] = dt;
            sum += dt;
            total_rollouts += agent.last_rollouts;
            if (dt > c->budget_ms)
                over_b++;
            if (dt > FRAME_MS)
                over_f++;
        }
        score_sum += g.score;
        score_sq += (double)g.score * g.score;
        step_sum += g.steps;
    }

    qsort(times, n, sizeof(double), cmp_double);
    s.decisions = n;
    s.mean_ms = sum / n;
    s.p50_ms = percentile(times, n, 0.50);
    s.p95_ms = percentile(times, n, 0.95);
    s.p99_ms = percentile(times, n, 0.99);
    s.max_ms = times[n - 1];
    s.over_budget_pct = 100.0 * over_b / n;
    s.over_frame_pct = 100.0 * over_f / n;
    s.mean_score = (double)score_sum / c->episodes;
    s.score_std = sqrt(fmax(0.0, score_sq / c->episodes - s.mean_score * s.mean_score));
    s.mean_steps = (double)step_sum / c->episodes;
    s.mean_rollouts = (double)total_rollouts / n;
    free(times);
    return s;
}

static void print_header(FILE *f, int csv)
{
    if (csv)
        fprintf(f, "agent,budget_ms,rollouts,mean_score,score_std,mean_steps,mean_ms,p50_ms,p95_ms,p99_ms,max_ms,"
                   "over_budget_pct,over_frame_pct,mean_rollouts_per_decision\n");
    else
        fprintf(f, "%-8s %7s %6s %7s %8s %8s %8s %8s %9s %9s\n", "agent", "score", "+/-", "mean_ms",
                "p95_ms", "p99_ms", "max_ms", "rollouts", ">budget%", ">frame%");
}

static void print_row(FILE *f, int csv, const Config *c, const Stats *s)
{
    if (csv)
        fprintf(f, "%s,%.3f,%d,%.3f,%.3f,%.1f,%.5f,%.5f,%.5f,%.5f,%.5f,%.2f,%.2f,%.1f\n",
                agent_name(c->type), c->budget_ms, c->rollouts, s->mean_score, s->score_std, s->mean_steps,
                s->mean_ms, s->p50_ms, s->p95_ms, s->p99_ms, s->max_ms, s->over_budget_pct,
                s->over_frame_pct, s->mean_rollouts);
    else
        fprintf(f, "%-8s %7.2f %6.2f %7.4f %8.4f %8.4f %8.3f %8.0f %9.2f %9.2f\n", agent_name(c->type),
                s->mean_score, s->score_std, s->mean_ms, s->p95_ms, s->p99_ms, s->max_ms, s->mean_rollouts,
                s->over_budget_pct, s->over_frame_pct);
}

/* Plays one game in the terminal with a fixed time step game loop.
   The agent gets its decision inside the frame, then the loop sleeps
   for whatever time is left of the frame. */
static void render(const Config *c, int fps)
{
    Agent agent;
    Game g;
    double frame = 1000.0 / fps;
    prepare_agent(&agent, c);
    game_reset(&g, c->seed * 7919u + 17u);
    printf("\x1b[2J");
    while (g.alive) {
        double t0 = now_ms(), think;
        int act = agent_act(&agent, &g);
        think = now_ms() - t0;
        game_step(&g, act);
        game_render(&g);
        printf("agent %s  think %.3f ms of %.1f ms frame   \n", agent_name(c->type), think, frame);
        sleep_ms(frame - (now_ms() - t0));
    }
    printf("game over, score %d\n", g.score);
}

static void usage(void)
{
    puts("usage: framebudget [options]\n"
         "  --agent NAME     random | greedy | qlearn | rollout | anytime (default anytime)\n"
         "  --all            run every agent and print a table\n"
         "  --sweep          run the anytime agent with budgets from 0.1 to 8 ms\n"
         "  --episodes N     evaluation games per agent (default 20)\n"
         "  --train N        training games for qlearn (default 5000)\n"
         "  --budget MS      AI time budget per frame in ms (default 2.0)\n"
         "  --rollouts N     rollouts per action for the fixed rollout agent (default 200)\n"
         "  --depth N        steps per rollout (default 40)\n"
         "  --seed N         random seed (default 1)\n"
         "  --csv FILE       also write results as CSV\n"
         "  --render [FPS]   watch one game in the terminal (default 15 FPS)");
}

int main(int argc, char **argv)
{
    Config c = {AGENT_ANYTIME, 20, 5000, 2.0, 200, 40, 1u};
    int all = 0, sweep = 0, fps = 0, i;
    const char *csv_path = NULL;
    FILE *csv = NULL;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (!strcmp(a, "--agent") && v) {
            if (!agent_parse(v, &c.type)) {
                fprintf(stderr, "unknown agent: %s\n", v);
                return 1;
            }
            i++;
        } else if (!strcmp(a, "--all")) all = 1;
        else if (!strcmp(a, "--sweep")) sweep = 1;
        else if (!strcmp(a, "--episodes") && v) { c.episodes = atoi(v); i++; }
        else if (!strcmp(a, "--train") && v) { c.train_episodes = atoi(v); i++; }
        else if (!strcmp(a, "--budget") && v) { c.budget_ms = atof(v); i++; }
        else if (!strcmp(a, "--rollouts") && v) { c.rollouts = atoi(v); i++; }
        else if (!strcmp(a, "--depth") && v) { c.depth = atoi(v); i++; }
        else if (!strcmp(a, "--seed") && v) { c.seed = (unsigned)atoi(v); i++; }
        else if (!strcmp(a, "--csv") && v) { csv_path = v; i++; }
        else if (!strcmp(a, "--render")) {
            fps = 15;
            if (v && v[0] != '-') { fps = atoi(v); i++; }
        } else {
            usage();
            return !strcmp(a, "--help") ? 0 : 1;
        }
    }
    if (c.episodes < 1) c.episodes = 1;

    if (fps > 0) {
        render(&c, fps);
        return 0;
    }

    if (csv_path) {
        csv = fopen(csv_path, "w");
        if (!csv) {
            fprintf(stderr, "cannot open %s\n", csv_path);
            return 1;
        }
        print_header(csv, 1);
    }

    printf("frame at 60 FPS = %.2f ms, AI budget = %.2f ms, %d games per agent\n\n", FRAME_MS,
           c.budget_ms, c.episodes);
    print_header(stdout, 0);

    if (sweep) {
        static const double budgets[] = {0.1, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0};
        size_t k;
        c.type = AGENT_ANYTIME;
        for (k = 0; k < sizeof(budgets) / sizeof(budgets[0]); k++) {
            Stats s;
            c.budget_ms = budgets[k];
            s = run(&c);
            print_row(stdout, 0, &c, &s);
            if (csv) print_row(csv, 1, &c, &s);
        }
    } else {
        int t, first = all ? 0 : (int)c.type, last = all ? NUM_AGENT_TYPES - 1 : (int)c.type;
        for (t = first; t <= last; t++) {
            Stats s;
            c.type = (AgentType)t;
            s = run(&c);
            print_row(stdout, 0, &c, &s);
            if (csv) print_row(csv, 1, &c, &s);
        }
    }

    if (csv) {
        fclose(csv);
        printf("\nwrote %s\n", csv_path);
    }
    return 0;
}
