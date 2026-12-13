# Snake + IA sur Cyclone II (Nios II / Avalon / JTAG UART)

## 1. Qsys / SOPC Builder
Composants (noms d'instance importants, ils apparaissent dans system.h) :
| Composant | Nom | Config |
|---|---|---|
| Nios II (e ou s) | cpu | JTAG debug = Level 1 |
| On-Chip Memory | onchip_memory | RAM, 16 Ko minimum (32 Ko si la puce le permet) |
| JTAG UART | jtag_uart | defaut |
| PIO | button_pio | 4 bits, entree |
| PIO | switch_pio | 4 bits min, entree |
| PIO | led_pio | 8 bits min, sortie |

Reset/exception vector -> onchip_memory. Generer, puis dans Quartus : assigner les pins
(clock, KEY0-3, SW0-3, LEDR) selon TON manuel de carte, compiler et programmer.

## 2. Nios II Software Build Tools (Eclipse)
- Nouveau projet "Nios II Application and BSP from Template" -> Blank Project.
- BSP Editor : stdin/stdout/stderr = jtag_uart ; cocher "enable small C library",
  "reduce device drivers", "enable lightweight device driver API", "enable sopc_system_clk_timer" non requis.
- Copier `main.c`, `snake_core.h`, `q_table_init.h` dans le projet. Optimisation : -Os.
- Si les noms Qsys different : adapter BUTTON_PIO_BASE / SWITCH_PIO_BASE / LED_PIO_BASE dans main.c.
- Si tes boutons sont actifs a 1 : BTN_ACTIVE_LOW 0.

## 3. PC
1. `python python/train_q.py 40000` (regenere q_table_init.h ; deja fourni).
2. Run As -> Nios II Hardware (le programme demarre).
3. Fermer la console Eclipse qui occupe le JTAG UART, ouvrir le "Nios II Command Shell", puis :
   `python viewer.py`
Test sans carte : `python viewer.py --demo`. Test logique C sur PC : `gcc -O2 test_host.c -o test_host && ./test_host`.

## 4. Trame envoyee par le Nios II
`F,tick,mode,learn,dead,score,best,games,action,fx,fy,len,x0,y0,x1,y1,...`
