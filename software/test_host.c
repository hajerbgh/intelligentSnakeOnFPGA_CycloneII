/* Test sur PC : gcc -O2 test_host.c -o test_host && ./test_host */
#include <stdio.h>
#include "snake_core.h"
int main(void) {
    for (int mode = 0; mode < 2; mode++) {
        long tot = 0; int mx = 0, n = 300;
        for (int i = 0; i < n; i++) {
            Game g; game_reset(&g);
            for (;;) {
                int a = mode ? q_best(get_state(&g)) : ai_heuristic(&g);
                if (game_step(&g, a) < 0) break;
            }
            tot += g.score; if (g.score > mx) mx = g.score;
        }
        printf("%-12s score moyen = %.1f  max = %d\n", mode ? "Q-table" : "Heuristique", (double)tot / n, mx);
    }
    return 0;
}
