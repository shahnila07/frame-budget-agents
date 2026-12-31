/* agents.h - game AI agents with very different costs per decision. */
#ifndef AGENTS_H
#define AGENTS_H

#include "game.h"

typedef enum {
    AGENT_RANDOM,  /* picks a random safe move */
    AGENT_GREEDY,  /* hand written rule: move toward food, avoid walls */
    AGENT_QLEARN,  /* tabular Q learning, very cheap at run time */
    AGENT_ROLLOUT, /* Monte Carlo rollouts with a fixed count, cost not bounded */
    AGENT_ANYTIME, /* Monte Carlo rollouts that stop when the time budget is used */
    NUM_AGENT_TYPES
} AgentType;

#define Q_STATES 288 /* 8 danger patterns x 9 food directions x 4 headings */

typedef struct {
    AgentType type;
    unsigned rng;
    /* Q learning */
    float q[Q_STATES][NUM_ACTIONS];
    float alpha, gamma, epsilon;
    /* rollout planners */
    int rollouts;      /* per action, for AGENT_ROLLOUT */
    int depth;         /* steps per rollout */
    double budget_ms;  /* for AGENT_ANYTIME */
    long last_rollouts; /* how many rollouts the last decision used */
} Agent;

const char *agent_name(AgentType t);
int agent_parse(const char *name, AgentType *out);
void agent_init(Agent *a, AgentType t, unsigned seed);
int agent_act(Agent *a, const Game *g);

int q_state(const Game *g);
void q_train(Agent *a, int episodes, unsigned seed);

#endif
