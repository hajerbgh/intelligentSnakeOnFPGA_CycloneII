/* Snake + IA sur Cyclone II / Nios II - affichage sur PC via JTAG UART
 *
 * Switches : SW0 = 0 manuel | 1 IA
 *            SW1 = 0 IA heuristique | 1 IA Q-table
 *            SW2 = apprentissage Q en ligne (si SW0=1 et SW1=1)
 *            SW3 = jeu rapide
 * Boutons  : BTN_RIGHT = tourner a droite, BTN_LEFT = tourner a gauche (mode manuel)
 * PC       : touches 'd' / 'a' envoyees par le viewer = idem boutons
 * LEDs     : score en binaire
 *
 * Les noms BUTTON_PIO_BASE, SWITCH_PIO_BASE, LED_PIO_BASE doivent correspondre
 * aux noms de tes instances dans Qsys (voir system.h).
 */
#include <unistd.h>
#include <fcntl.h>
#include "io.h"
#include "system.h"
#include "snake_core.h"

/* Addresses from the projet_codesign Qsys design; system.h takes precedence. */
#ifndef BUTTON_PIO_BASE
#define BUTTON_PIO_BASE 0x3000
#endif
#ifndef SWITCH_PIO_BASE
#define SWITCH_PIO_BASE 0x3010
#endif
#ifndef LED_PIO_BASE
#define LED_PIO_BASE 0x3020
#endif

#define BTN_ACTIVE_LOW 1          /* boutons KEY des cartes DE1/DE2 : actifs a 0 */
#define BTN_RIGHT 0x01            /* KEY0 */
#define BTN_LEFT  0x02            /* KEY1 */
#define POLL_MS   10
#define EPS_PCT   5               /* exploration (%) pendant l'apprentissage */

enum { MODE_MANUAL = 0, MODE_HEUR = 1, MODE_Q = 2 };

static unsigned read_buttons(void) {
    unsigned v = IORD(BUTTON_PIO_BASE, 0) & 0xF;
    return BTN_ACTIVE_LOW ? (~v & 0xF) : v;
}
static unsigned read_switches(void) { return IORD(SWITCH_PIO_BASE, 0); }

/* ---------- envoi d'une trame texte vers le PC ---------- */
static char buf[1024];
static char *put_int(char *p, int v) {
    char t[12]; int n = 0;
    if (v < 0) { *p++ = '-'; v = -v; }
    do { t[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}
/* F,tick,mode,learn,dead,score,best,games,action,fx,fy,len,x0,y0,x1,y1,... */
static void send_frame(const Game *g, int mode, int learn, int dead,
                       int best, int games, int action, unsigned tick) {
    char *p = buf;
    int i;
    int f[11] = {(int)tick, mode, learn, dead, g->score, best, games, action, g->fx, g->fy, g->len};
    *p++ = 'F';
    for (i = 0; i < 11; i++) { *p++ = ','; p = put_int(p, f[i]); }
    for (i = 0; i < g->len; i++) {
        *p++ = ','; p = put_int(p, g->x[i]);
        *p++ = ','; p = put_int(p, g->y[i]);
    }
    *p++ = '\n';
    write(STDOUT_FILENO, buf, p - buf);
}

int main(void) {
    Game g;
    int best = 0, games = 0;
    int t;
    unsigned tick = 0, polls = 0, prev_btn = 0;

    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);   /* lecture non bloquante des touches PC */
    game_reset(&g);
    send_frame(&g, MODE_MANUAL, 0, 0, best, games, 0, tick);

    for (;;) {
        unsigned sw = read_switches();
        int mode = !(sw & 1) ? MODE_MANUAL : ((sw & 2) ? MODE_Q : MODE_HEUR);
        int learn = (mode == MODE_Q) && (sw & 4);
        int tick_ms = (sw & 8) ? 60 : 200;
        int pending = ACT_STRAIGHT;
        int s, a, d0, res;

        /* attente d'un pas de jeu, en scrutant boutons et clavier PC */
        for (t = 0; t < tick_ms; t += POLL_MS) {
            unsigned b, edge;
            char c;
            polls++;
            b = read_buttons(); edge = b & ~prev_btn;
            prev_btn = b;
            if (edge & BTN_RIGHT) pending = ACT_RIGHT;
            if (edge & BTN_LEFT)  pending = ACT_LEFT;
            if (edge) { rng_state ^= polls * 2654435761u; if (!rng_state) rng_state = 1; }
            while (read(STDIN_FILENO, &c, 1) > 0) {
                if (c == 'd') pending = ACT_RIGHT;
                else if (c == 'a') pending = ACT_LEFT;
            }
            usleep(POLL_MS * 1000);
        }

        /* decision */
        s = get_state(&g);
        if (mode == MODE_MANUAL)    a = pending;
        else if (mode == MODE_HEUR) a = ai_heuristic(&g);
        else a = (learn && (int)(rnd() % 100) < EPS_PCT) ? (int)(rnd() % 3) : q_best(s);

        d0 = dist_food(&g);
        res = game_step(&g, a);
        if (learn) q_update(s, a, reward(res, d0, dist_food(&g)), get_state(&g), res < 0);

        tick++;
        IOWR(LED_PIO_BASE, 0, g.score);

        if (res < 0) {                                   /* partie terminee */
            if (g.score > best) best = g.score;
            games++;
            send_frame(&g, mode, learn, 1, best, games, a, tick);
            usleep(1000000);
            game_reset(&g);
        } else {
            send_frame(&g, mode, learn, 0, best, games, a, tick);
        }
    }
    return 0;
}
