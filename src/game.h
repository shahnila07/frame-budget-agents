/* game.h - a small Snake game used as a test world for game AI agents. */
#ifndef GAME_H
#define GAME_H

#define GRID_W 16
#define GRID_H 16
#define MAX_LEN (GRID_W * GRID_H)
#define STARVE_LIMIT 200 /* episode ends if no food is eaten for this many steps */

#define REWARD_FOOD 10.0f
#define REWARD_DEATH -10.0f
#define REWARD_STEP -0.01f

typedef struct {
    int x, y;
} Vec2;

/* Directions in clockwise order, so turning is +1 or -1 (mod 4). */
enum { DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_LEFT };

/* Actions are relative to the current heading. */
enum { ACT_STRAIGHT, ACT_LEFT, ACT_RIGHT, NUM_ACTIONS };

typedef struct {
    Vec2 body[MAX_LEN]; /* body[0] is the head */
    int len;
    int dir;
    Vec2 food;
    int alive;
    int score;
    int steps;
    int steps_since_food;
    unsigned rng;
} Game;

unsigned rng_next(unsigned *state);
float rng_float(unsigned *state); /* uniform in [0, 1) */

void game_reset(Game *g, unsigned seed);
float game_step(Game *g, int action); /* returns the reward for this step */
int game_blocked(const Game *g, Vec2 p);
int dir_after(int dir, int action);
Vec2 next_pos(Vec2 p, int dir);
void game_render(const Game *g);

#endif
