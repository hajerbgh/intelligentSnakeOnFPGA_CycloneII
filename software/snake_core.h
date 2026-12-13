/* snake_core.h : logique du jeu + IA, sans aucune dependance materielle.
 * Miroir exact de python/snake_env.py */
#ifndef SNAKE_CORE_H
#define SNAKE_CORE_H
#include <stdint.h>
#include <string.h>

#define GW 10
#define GH 10
#define MAX_LEN (GW * GH)
#define N_STATES 512
#define N_ACTIONS 3
#define Q_SCALE 16
#define STARVE_LIMIT 200

enum { ACT_STRAIGHT = 0, ACT_RIGHT = 1, ACT_LEFT = 2 };

typedef struct {
    uint8_t x[MAX_LEN], y[MAX_LEN];      /* x[0],y[0] = tete */
    int len, dir, fx, fy, score, since;
    uint8_t occ[GH][GW];
} Game;

static const int8_t DX[4] = {0, 1, 0, -1};   /* 0=HAUT 1=DROITE 2=BAS 3=GAUCHE */
static const int8_t DY[4] = {-1, 0, 1, 0};

/* generateur pseudo-aleatoire xorshift32 */
static uint32_t rng_state = 2463534242u;
static uint32_t rnd(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

/* table Q pre-entrainee (en RAM : elle peut etre affinee en ligne) */
#include "q_table_init.h"

/* ---------------- jeu ---------------- */
static int turn_dir(int d, int a) { return a == ACT_STRAIGHT ? d : (a == ACT_RIGHT ? (d + 1) & 3 : (d + 3) & 3); }

static int is_blocked(const Game *g, int x, int y) {
    return x < 0 || x >= GW || y < 0 || y >= GH || g->occ[y][x];
}

static void place_food(Game *g) {
    int free_cells = GW * GH - g->len;
    int k, y, x;
    if (free_cells <= 0) { g->fx = g->fy = -1; return; }
    k = rnd() % free_cells;
    for (y = 0; y < GH; y++)
        for (x = 0; x < GW; x++)
            if (!g->occ[y][x]) {
                if (k-- == 0) { g->fx = x; g->fy = y; return; }
            }
}

static void game_reset(Game *g) {
    int i;
    memset(g, 0, sizeof(*g));
    g->len = 3; g->dir = 1;
    for (i = 0; i < 3; i++) {
        g->x[i] = GW / 2 - i; g->y[i] = GH / 2;
        g->occ[g->y[i]][g->x[i]] = 1;
    }
    place_food(g);
}

/* retourne 1 = nourriture mangee, 0 = normal, -1 = mort */
static int game_step(Game *g, int action) {
    int i, nd, nx, ny, ate;
    nd = turn_dir(g->dir, action);
    nx = g->x[0] + DX[nd]; ny = g->y[0] + DY[nd];
    if (is_blocked(g, nx, ny)) return -1;
    g->dir = nd;
    ate = (nx == g->fx && ny == g->fy);
    if (ate) g->len++;
    else g->occ[g->y[g->len - 1]][g->x[g->len - 1]] = 0;
    for (i = g->len - 1; i > 0; i--) { g->x[i] = g->x[i - 1]; g->y[i] = g->y[i - 1]; }
    g->x[0] = nx; g->y[0] = ny; g->occ[ny][nx] = 1;
    if (ate) {
        g->score++; g->since = 0;
        if (g->len >= MAX_LEN) return -1;
        place_food(g);
        return 1;
    }
    return (++g->since > STARVE_LIMIT) ? -1 : 0;
}

static int dist_food(const Game *g) {
    int dx = g->x[0] - g->fx, dy = g->y[0] - g->fy;
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
}

/* ---------------- IA A : heuristique + flood-fill ---------------- */
static int flood(const Game *g, int sx, int sy) {
    uint8_t vis[GH][GW];
    int16_t st[MAX_LEN];
    int sp = 0, count = 0, d;
    memset(vis, 0, sizeof(vis));
    vis[sy][sx] = 1; st[sp++] = sy * GW + sx;
    while (sp) {
        int c = st[--sp], cx = c % GW, cy = c / GW;
        for (d = 0; d < 4; d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (nx < 0 || nx >= GW || ny < 0 || ny >= GH) continue;
            if (g->occ[ny][nx] || vis[ny][nx]) continue;
            vis[ny][nx] = 1; count++; st[sp++] = ny * GW + nx;
        }
    }
    return count;
}

static int ai_heuristic(const Game *g) {
    int best_a = 0, best_s = -1000000, a;
    for (a = 0; a < 3; a++) {
        int nd = turn_dir(g->dir, a);
        int nx = g->x[0] + DX[nd], ny = g->y[0] + DY[nd];
        int score;
        if (is_blocked(g, nx, ny)) score = -10000;
        else {
            int dx = nx - g->fx, dy = ny - g->fy;
            int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            score = -10 * d;
            if (d == 0) score += 50;
            int area = flood(g, nx, ny);                 /* evite les culs-de-sac */
            if (area < g->len) score -= 300 + (g->len - area) * 10;
        }
        if (score > best_s) { best_s = score; best_a = a; }
    }
    return best_a;
}

/* ---------------- IA B : Q-learning tabulaire ---------------- */
static int get_state(const Game *g) {
    int hx = g->x[0], hy = g->y[0], s = 0, a;
    for (a = 0; a < 3; a++) {
        int nd = turn_dir(g->dir, a);
        s |= is_blocked(g, hx + DX[nd], hy + DY[nd]) << a;
    }
    s |= g->dir << 3;
    s |= (g->fx < hx) << 5; s |= (g->fx > hx) << 6;
    s |= (g->fy < hy) << 7; s |= (g->fy > hy) << 8;
    return s;
}

static int q_best(int s) {
    int b = 0, a;
    for (a = 1; a < 3; a++) if (q_table[s][a] > q_table[s][b]) b = a;
    return b;
}

static int reward(int res, int d_before, int d_after) {
    if (res < 0)  return -10 * Q_SCALE;
    if (res == 1) return  10 * Q_SCALE;
    return d_after < d_before ? Q_SCALE : -Q_SCALE;
}

/* Q(s,a) += alpha*(r + gamma*max Q(s') - Q(s,a)), alpha=1/8, gamma=29/32 */
static void q_update(int s, int a, int r, int s2, int done) {
    int32_t target = r;
    if (!done) {
        int32_t m = q_table[s2][q_best(s2)];
        target += (29 * m) >> 5;
    }
    int32_t q = q_table[s][a];
    q += (target - q) >> 3;
    if (q > 32767) q = 32767;
    if (q < -32768) q = -32768;
    q_table[s][a] = (int16_t)q;
}

#endif
