#include "agents.h"
#include "timer.h"

#include <string.h>

static const char *NAMES[NUM_AGENT_TYPES] = {"random", "greedy", "qlearn", "rollout", "anytime"};

const char *agent_name(AgentType t) { return NAMES[t]; }

int agent_parse(const char *name, AgentType *out)
{
    int i;
    for (i = 0; i < NUM_AGENT_TYPES; i++)
        if (strcmp(name, NAMES[i]) == 0) {
            *out = (AgentType)i;
            return 1;
        }
    return 0;
}

void agent_init(Agent *a, AgentType t, unsigned seed)
{
    memset(a, 0, sizeof(*a));
    a->type = t;
    a->rng = seed ? seed : 7u;
    a->alpha = 0.1f;
    a->gamma = 0.9f;
    a->epsilon = 0.0f;
    a->rollouts = 200;
    a->depth = 40;
    a->budget_ms = 2.0;
}

static int safe(const Game *g, int action)
{
    return !game_blocked(g, next_pos(g->body[0], dir_after(g->dir, action)));
}

static int random_safe(const Game *g, unsigned *rng)
{
    int options[NUM_ACTIONS], n = 0, a;
    for (a = 0; a < NUM_ACTIONS; a++)
        if (safe(g, a))
            options[n++] = a;
    if (n == 0)
        return ACT_STRAIGHT;
    return options[rng_next(rng) % n];
}

static int manhattan(Vec2 a, Vec2 b)
{
    int dx = a.x - b.x, dy = a.y - b.y;
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
}

static int greedy(const Game *g, unsigned *rng)
{
    int best = -1, best_d = 1 << 30, a;
    for (a = 0; a < NUM_ACTIONS; a++) {
        Vec2 p = next_pos(g->body[0], dir_after(g->dir, a));
        int d;
        if (game_blocked(g, p))
            continue;
        d = manhattan(p, g->food) * 4 + (int)(rng_next(rng) % 3); /* small noise breaks ties */
        if (d < best_d) {
            best_d = d;
            best = a;
        }
    }
    return best < 0 ? ACT_STRAIGHT : best;
}

/* ---- Q learning ---- */

static int sign3(int v) { return v < 0 ? 0 : (v == 0 ? 1 : 2); }

int q_state(const Game *g)
{
    int danger = 0, a;
    Vec2 h = g->body[0];
    for (a = 0; a < NUM_ACTIONS; a++)
        if (!safe(g, a))
            danger |= 1 << a;
    return danger + 8 * (sign3(g->food.x - h.x) + 3 * sign3(g->food.y - h.y)) + 72 * g->dir;
}

static int argmax3(const float *v)
{
    int best = 0, i;
    for (i = 1; i < NUM_ACTIONS; i++)
        if (v[i] > v[best])
            best = i;
    return best;
}

static int q_act(Agent *a, const Game *g)
{
    if (a->epsilon > 0 && rng_float(&a->rng) < a->epsilon)
        return (int)(rng_next(&a->rng) % NUM_ACTIONS);
    return argmax3(a->q[q_state(g)]);
}

void q_train(Agent *a, int episodes, unsigned seed)
{
    Game g;
    int ep;
    for (ep = 0; ep < episodes; ep++) {
        /* epsilon decays from 1.0 to 0.01 over the first 80% of training */
        float frac = (float)ep / (0.8f * episodes);
        a->epsilon = frac >= 1.0f ? 0.01f : 1.0f - 0.99f * frac;
        game_reset(&g, seed + (unsigned)ep * 2654435761u);
        while (g.alive) {
            int s = q_state(&g);
            int act = q_act(a, &g);
            float r = game_step(&g, act);
            float target = r;
            if (g.alive) {
                const float *next = a->q[q_state(&g)];
                target += a->gamma * next[argmax3(next)];
            }
            a->q[s][act] += a->alpha * (target - a->q[s][act]);
        }
    }
    a->epsilon = 0.0f;
}

/* ---- Monte Carlo rollouts ---- */

/* Take the first action, then follow a noisy greedy policy for `depth` steps.
   Returns the discounted sum of rewards. */
static float rollout(const Game *start, int first_action, int depth, unsigned *rng)
{
    Game g = *start;
    float total = game_step(&g, first_action), discount = 1.0f;
    int i;
    for (i = 0; i < depth && g.alive; i++) {
        int act = rng_float(rng) < 0.25f ? random_safe(&g, rng) : greedy(&g, rng);
        discount *= 0.95f;
        total += discount * game_step(&g, act);
    }
    return total;
}

static int pick_best(const double *sum, const long *count)
{
    int best = 0, a;
    double best_v = -1e30;
    for (a = 0; a < NUM_ACTIONS; a++) {
        double v = count[a] ? sum[a] / count[a] : -1e30;
        if (v > best_v) {
            best_v = v;
            best = a;
        }
    }
    return best;
}

static int rollout_fixed(Agent *a, const Game *g)
{
    double sum[NUM_ACTIONS] = {0};
    long count[NUM_ACTIONS] = {0};
    int act, i;
    for (act = 0; act < NUM_ACTIONS; act++)
        for (i = 0; i < a->rollouts; i++) {
            sum[act] += rollout(g, act, a->depth, &a->rng);
            count[act]++;
        }
    a->last_rollouts = (long)a->rollouts * NUM_ACTIONS;
    return pick_best(sum, count);
}

/* Anytime planner: does rounds of rollouts (one per action) and stops
   when the next round would probably go past the time budget.
   Always does at least one round, so it always has an answer. */
static int rollout_anytime(Agent *a, const Game *g)
{
    double sum[NUM_ACTIONS] = {0};
    long count[NUM_ACTIONS] = {0};
    double start = now_ms(), deadline = start + a->budget_ms, t = start, slowest = 0;
    long rounds = 0;
    int act;
    do {
        double round_start = t;
        for (act = 0; act < NUM_ACTIONS; act++) {
            sum[act] += rollout(g, act, a->depth, &a->rng);
            count[act]++;
        }
        rounds++;
        t = now_ms();
        /* plan for the slowest round seen so far, not the average */
        if (t - round_start > slowest)
            slowest = t - round_start;
    } while (t + slowest < deadline);
    a->last_rollouts = rounds * NUM_ACTIONS;
    return pick_best(sum, count);
}

int agent_act(Agent *a, const Game *g)
{
    a->last_rollouts = 0;
    switch (a->type) {
    case AGENT_RANDOM:  return random_safe(g, &a->rng);
    case AGENT_GREEDY:  return greedy(g, &a->rng);
    case AGENT_QLEARN:  return q_act(a, g);
    case AGENT_ROLLOUT: return rollout_fixed(a, g);
    case AGENT_ANYTIME: return rollout_anytime(a, g);
    default:            return ACT_STRAIGHT;
    }
}
