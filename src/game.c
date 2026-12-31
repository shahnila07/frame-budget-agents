#include "game.h"

#include <stdio.h>

unsigned rng_next(unsigned *s)
{
    /* xorshift32: fast and good enough for games and rollouts */
    unsigned x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

float rng_float(unsigned *s)
{
    return (rng_next(s) >> 8) * (1.0f / 16777216.0f);
}

int dir_after(int dir, int action)
{
    if (action == ACT_LEFT)
        return (dir + 3) % 4;
    if (action == ACT_RIGHT)
        return (dir + 1) % 4;
    return dir;
}

Vec2 next_pos(Vec2 p, int dir)
{
    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {-1, 0, 1, 0};
    Vec2 n = {p.x + dx[dir], p.y + dy[dir]};
    return n;
}

/* A cell is blocked if it is outside the grid or on the body.
   The last tail segment is ignored because it moves away this step. */
int game_blocked(const Game *g, Vec2 p)
{
    int i;
    if (p.x < 0 || p.y < 0 || p.x >= GRID_W || p.y >= GRID_H)
        return 1;
    for (i = 0; i < g->len - 1; i++)
        if (g->body[i].x == p.x && g->body[i].y == p.y)
            return 1;
    return 0;
}

static int on_body(const Game *g, Vec2 p)
{
    int i;
    for (i = 0; i < g->len; i++)
        if (g->body[i].x == p.x && g->body[i].y == p.y)
            return 1;
    return 0;
}

static void place_food(Game *g)
{
    int tries;
    if (g->len >= MAX_LEN) { /* the board is full: the snake has won */
        g->alive = 0;
        return;
    }
    for (tries = 0; tries < 10000; tries++) {
        Vec2 p = {(int)(rng_next(&g->rng) % GRID_W), (int)(rng_next(&g->rng) % GRID_H)};
        if (!on_body(g, p)) {
            g->food = p;
            return;
        }
    }
    g->alive = 0;
}

void game_reset(Game *g, unsigned seed)
{
    g->rng = seed ? seed : 1u;
    g->len = 3;
    g->dir = DIR_RIGHT;
    g->body[0].x = GRID_W / 2;     g->body[0].y = GRID_H / 2;
    g->body[1].x = GRID_W / 2 - 1; g->body[1].y = GRID_H / 2;
    g->body[2].x = GRID_W / 2 - 2; g->body[2].y = GRID_H / 2;
    g->alive = 1;
    g->score = 0;
    g->steps = 0;
    g->steps_since_food = 0;
    place_food(g);
}

float game_step(Game *g, int action)
{
    Vec2 head;
    int ate, i;

    if (!g->alive)
        return 0.0f;

    g->dir = dir_after(g->dir, action);
    head = next_pos(g->body[0], g->dir);
    g->steps++;
    g->steps_since_food++;

    if (game_blocked(g, head)) {
        g->alive = 0;
        return REWARD_DEATH;
    }

    ate = (head.x == g->food.x && head.y == g->food.y);
    if (ate && g->len < MAX_LEN)
        g->len++;
    for (i = g->len - 1; i > 0; i--)
        g->body[i] = g->body[i - 1];
    g->body[0] = head;

    if (ate) {
        g->score++;
        g->steps_since_food = 0;
        place_food(g);
        return REWARD_FOOD;
    }
    if (g->steps_since_food > STARVE_LIMIT) {
        g->alive = 0;
        return REWARD_DEATH;
    }
    return REWARD_STEP;
}

void game_render(const Game *g)
{
    char grid[GRID_H][GRID_W + 1];
    int x, y, i;
    for (y = 0; y < GRID_H; y++) {
        for (x = 0; x < GRID_W; x++)
            grid[y][x] = '.';
        grid[y][GRID_W] = '\0';
    }
    grid[g->food.y][g->food.x] = '*';
    for (i = g->len - 1; i >= 0; i--) {
        Vec2 p = g->body[i];
        if (p.x >= 0 && p.y >= 0 && p.x < GRID_W && p.y < GRID_H)
            grid[p.y][p.x] = (i == 0) ? '@' : 'o';
    }
    printf("\x1b[H"); /* move cursor to top left */
    for (y = 0; y < GRID_H; y++)
        printf("%s\n", grid[y]);
    printf("score %d  steps %d   \n", g->score, g->steps);
    fflush(stdout);
}
