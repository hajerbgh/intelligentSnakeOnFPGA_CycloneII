# 🐍 Snake intelligent sur FPGA Cyclone II

**Nios II + bus Avalon + composant VHDL personnalisé + Machine Learning embarqué**

Mini-projet de codesign matériel/logiciel : un jeu de Snake (grille 10×10) tourne sur un processeur **Nios II** (soft-core dans un FPGA **Cyclone II EP2C20F484C7**, carte DE1). Il est piloté soit par le joueur, soit par une IA (heuristique ou Q-learning). Le PC sert uniquement d'écran, via le câble USB-Blaster (JTAG UART).

> Contrainte de départ : une seule carte, sans capteur, sans VGA, sans UART. Seul le câble USB-Blaster est disponible. L'environnement est donc simulé dans le Nios II et le PC affiche le résultat.

---

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Architecture](#architecture)
- [Structure du dépôt](#structure-du-dépôt)
- [Matériel requis et logiciels](#matériel-requis-et-logiciels)
- [Mise en place (une seule fois)](#mise-en-place-une-seule-fois)
- [Lancer une démonstration](#lancer-une-démonstration)
- [Commandes du jeu](#commandes-du-jeu)
- [Les deux IA](#les-deux-ia)
- [Le composant VHDL `snake_state_unit`](#le-composant-vhdl-snake_state_unit)
- [Résultats](#résultats)
- [Tests et validation](#tests-et-validation)
- [Problèmes connus et dépannage](#problèmes-connus-et-dépannage)
- [Limites et améliorations](#limites-et-améliorations)

---

## Fonctionnalités

- Snake jouable avec les boutons de la carte (mode manuel)
- **IA A** : heuristique avec flood-fill (évite les culs-de-sac)
- **IA B** : Q-learning tabulaire en virgule fixe (table de 512 × 3 valeurs)
- Apprentissage en ligne sur la carte (switch SW2)
- Composant Avalon-MM esclave en VHDL qui calcule la perception de l'agent
- Mécanisme de vérification matériel/logiciel (`HW_CHECK`)
- Tableau de bord PC en Python/Tkinter (grille, score, record, mode, décision de l'IA)
- Entraînement de la table Q sur PC, miroir exact du jeu C

## Architecture

```
                     FPGA Cyclone II EP2C20
 ┌───────────────────────────────────────────────────────────┐
 │  Nios II (CPU) : jeu + IA en C                            │
 │     │  bus Avalon-MM                                      │
 │     ├── On-chip memory   programme, données, table Q      │
 │     ├── PIO switches     choix du mode                    │
 │     ├── PIO boutons      virages (mode manuel)            │
 │     ├── PIO LEDs         score en binaire                 │
 │     ├── JTAG UART  ──────────────► USB-Blaster ──► PC     │
 │     └── snake_state_unit (VHDL)                           │
 └───────────────────────────────────────────────────────────┘
                                                PC : nios2-terminal ──► viewer.py
```

Boucle de jeu, à chaque pas (200 ms, ou 60 ms en mode rapide) :

1. Le Nios II lit les switches et les boutons.
2. Il calcule l'état du jeu (en C, ou via `snake_state_unit`).
3. L'IA choisit une action : tout droit, droite ou gauche.
4. Le jeu avance (collision, nourriture, score) et, si l'apprentissage est actif, la table Q est mise à jour.
5. Le score s'affiche sur les LEDs et une trame texte part vers le PC par le JTAG UART.
6. `viewer.py` redessine la grille.

Où se passe quoi :

| Élément | Où | Fichier |
|---|---|---|
| Règles du jeu, collisions | Nios II (C) | `snake_core.h` |
| IA heuristique + flood-fill | Nios II (C) | `snake_core.h` |
| Q-learning (décision et mise à jour) | Nios II (C) | `snake_core.h` |
| Entraînement initial de la table Q | PC (Python) | `train_q.py` |
| Calcul de l'état (9 bits) | C par défaut, VHDL si `USE_HW_STATE` | `get_state()` / `snake_state_unit.vhd` |
| Affichage | PC | `viewer.py` |

## Structure du dépôt

```
snake_ai/
├── README.md
├── hw/
│   └── snake_state_unit.vhd     composant Avalon personnalisé (VHDL)
├── software/                    à copier dans le projet Nios II
│   ├── main.c                   boucle principale, E/S, protocole série
│   ├── snake_core.h             jeu + IA heuristique + Q-learning
│   ├── q_table_init.h           table Q pré-entraînée (générée)
│   ├── hw_state.h               pilote du composant matériel
│   └── test_host.c              test de la logique C sur PC
└── python/
    ├── snake_env.py             copie Python exacte du jeu
    ├── train_q.py               entraînement de la table Q
    └── viewer.py                affichage sur PC
```

## Matériel requis et logiciels

- Carte **DE1** (Cyclone II EP2C20F484C7), alimentation secteur branchée
- Câble USB-Blaster
- Quartus II 13.0sp1 (Qsys, Programmer) et Nios II EDS (Eclipse, Nios II Command Shell)
- Python 3 avec Tkinter (aucune dépendance externe)
- `gcc` pour le test sur PC (optionnel)

## Mise en place (une seule fois)

### 1. Système Qsys

Composants à instancier :

| Composant | Instance | Rôle |
|---|---|---|
| Nios II (e ou s) | `nios2_qsys_0` | CPU, debug JTAG activé |
| On-Chip Memory | `onchip_memory2_0` | RAM (16 Ko) |
| JTAG UART | `jtag_uart_0` | liaison avec le PC |
| PIO entrée 4 bits | `button_pio` | KEY0 à KEY3 |
| PIO entrée 4 bits | `switch_pio` | SW0 à SW3 |
| PIO sortie 8 bits | `led_pio` | LEDR0 à LEDR7 |
| `snake_state_unit` | `snake_state_unit_0` | composant personnalisé |

Pour `snake_state_unit` (Component Editor) : ajouter `hw/snake_state_unit.vhd`, associer `clk` à l'horloge, `reset_n` au reset, `avs_*` à l'interface Avalon slave (`address`, `write`, `writedata`, `readdata`). Dans l'onglet Interfaces : *Associated Clock* et *Associated Reset* renseignés, *Address units* = WORDS, *Read wait* = 0, *Write wait* = 0, *Read latency* = 0. Relier ensuite le composant à l'horloge, au reset et au **data master** du Nios II, puis *Assign Base Addresses* et *Generate*.

### 2. Quartus

Vérifier le Pin Planner (carte DE1), puis *Processing → Start Compilation* :

| Signal | Pin |
|---|---|
| `clk_clk` | PIN_L1 (50 MHz) |
| `reset_reset_n` | PIN_L2 (SW9, **doit rester en haut**) |
| `button_pio_export[3:0]` | T21, T22, R21, R22 (KEY3 à KEY0) |
| `switch_pio_export[3:0]` | V12, M22, L21, L22 (SW3 à SW0) |
| `led_pio_export[7:0]` | U18, Y18, V19, T18, Y19, U19, R19, R20 (LEDR7 à LEDR0) |

> Si `reset_reset_n` n'est pas affecté explicitement, Quartus choisit une pin au hasard et le CPU peut rester en reset (`Pausing target processor: not responding`).

### 3. Projet Nios II (Eclipse)

1. Créer un *Blank Project* et son BSP avec `stdin`, `stdout` et `stderr` sur `jtag_uart_0`, *small C library* et *reduce device drivers* cochés.
2. Copier `main.c`, `snake_core.h`, `q_table_init.h` (et `hw_state.h` si le composant est utilisé).
3. Un seul `main` dans le projet : supprimer `hello_world_small.c`.
4. Après toute modification de Qsys : clic droit sur `_bsp` → *Nios II → Generate BSP*, puis Clean et Build.

## Lancer une démonstration

Carte alimentée, câble USB-Blaster branché, **SW9 en haut**. Dans le *Nios II Command Shell* (toujours des `/` dans les chemins, jamais de `\`) :

```bash
# 1. Programmer le FPGA
cd /cygdrive/c/altera/13.0sp1/projet_codesign
nios2-configure-sof output_files/projet_codesign.sof

# 2. Charger et lancer le programme
cd software/projet_codesign
nios2-download -g projet_codesign.elf

# 3. Dans un NOUVEAU Nios II Command Shell : affichage
cd /cygdrive/c/altera/13.0sp1/projet_codesign/snake_ai/python
python viewer.py
```

Variantes :

```bash
python viewer.py --demo        # simulation sans carte (test de l'affichage)
nios2-terminal                 # trames brutes (Ctrl+C pour quitter)
nios2-terminal | python viewer.py --stdin
```

> Un seul programme à la fois peut utiliser le JTAG UART : fermer la console Eclipse et tout `nios2-terminal` avant de lancer `viewer.py`.
> Le FPGA perd sa configuration à chaque coupure d'alimentation : refaire l'étape 1 avant l'étape 2.

## Commandes du jeu

| Commande | Effet |
|---|---|
| SW0 = 0 | mode manuel |
| SW0 = 1, SW1 = 0 | IA heuristique (flood-fill) |
| SW0 = 1, SW1 = 1 | IA Q-table |
| SW2 = 1 (avec SW0 = SW1 = 1) | apprentissage en ligne |
| SW3 = 1 | jeu rapide (60 ms par pas au lieu de 200 ms) |
| SW9 | reset du processeur : le laisser en haut |
| KEY0 / KEY1 | tourner à droite / à gauche (mode manuel) |
| LEDR7..0 | score en binaire (0xFF si `HW_CHECK` détecte un écart) |

On peut changer de mode en cours de partie pour comparer les deux IA en direct.

## Les deux IA

### IA A : heuristique + flood-fill

Pour chacune des 3 actions, un score est calculé :

| Situation | Effet |
|---|---|
| Case visée = mur ou corps | −10000 (interdit) |
| Distance de Manhattan `d` à la pomme | −10 × d |
| La case visée est la pomme | +50 |
| Espace accessible (flood-fill) < longueur du serpent | −(300 + (len − area) × 10) |

Le flood-fill est itératif (pile, sans récursivité), adapté à un petit processeur.

### IA B : Q-learning tabulaire

- **État** : 9 bits = 3 dangers (devant, droite, gauche) + 2 bits de direction + 4 bits « où est la pomme » → 512 états
- **Actions** : tout droit, tourner à droite, tourner à gauche
- **Récompenses** : pomme +10, mort −10, rapprochement +1, éloignement −1 (×16 en virgule fixe)
- **Table Q** : 512 × 3 entiers 16 bits (≈ 3 Ko), valeurs ×16
- **Mise à jour** : `Q(s,a) ← Q(s,a) + α·(r + γ·max Q(s') − Q(s,a))`, avec α = 1/8 et γ = 29/32, uniquement avec des décalages de bits (le Nios II n'a pas d'unité flottante)

### Apprentissage en deux temps

1. **Sur PC** : `python train_q.py 40000` joue 40 000 parties avec exploration ε-greedy (100 % aléatoire au début, 1 % à 60 % de l'entraînement) et génère `q_table_init.h`.
2. **Sur la carte** : la table est chargée déjà entraînée et reste figée tant que SW2 = 0. Avec SW2 = 1, le Nios II continue d'apprendre en jouant (5 % de coups aléatoires). La table est en RAM : les modifications sont **perdues au reset**.

Les lignes `{0,0,0}` de la table correspondent à des états impossibles (par exemple la pomme sur la tête du serpent).

## Le composant VHDL `snake_state_unit`

Périphérique Avalon-MM esclave qui calcule en matériel la « perception » de l'agent (équivalent de `get_state()`), ainsi que les distances de Manhattan vers la pomme pour les 3 actions. Les trois tests de danger sont trois copies de logique évaluées en parallèle.

| Adresse (mots) | Accès | Contenu |
|---|---|---|
| 0 | W/R | `hx[3:0]`, `hy[7:4]`, `fx[11:8]`, `fy[15:12]`, `dir[17:16]` |
| 1 | W/R | `occ[31:0]` |
| 2 | W/R | `occ[63:32]` |
| 3 | W/R | `occ[95:64]` |
| 4 | W/R | `occ[99:96]` |
| 5 | R | `state[8:0]` |
| 6 | R | `dist0[7:0]`, `dist1[15:8]`, `dist2[23:16]` |

`occ` est la grille d'occupation (bit `y*10 + x` à 1 si le serpent occupe la case). Mot `state` : bits 0 à 2 = dangers (devant, droite, gauche), bits 4:3 = direction, bits 5 à 8 = pomme à gauche, à droite, en haut, en bas.

### Activer le composant

Dans `main.c` :

```c
#define USE_HW_STATE   /* l'état de la Q-table vient du FPGA */
#define HW_CHECK       /* compare matériel et logiciel à chaque pas */
```

Sans ces lignes, le jeu utilise `get_state()` en C et le composant n'est pas appelé. Avec `HW_CHECK`, au moindre écart entre matériel et logiciel, toutes les LEDs s'allument (`0xFF`).

> **Note honnête sur les performances.** Pour cette fonction très légère, le gain de vitesse est faible, voire nul : le chemin matériel exige 5 écritures et 1 lecture Avalon, plus la construction de la grille de bits. L'intérêt du composant est de démontrer toute la chaîne de codesign (partition, interface mappée en mémoire, pilote, validation par comparaison avec un modèle de référence). Un flood-fill matériel serait le candidat à un vrai gain.

## Résultats

Mesures sur PC (300 parties, `test_host.c`) :

| IA | Score moyen |
|---|---|
| Heuristique + flood-fill | ≈ 31 |
| Q-table (greedy) | ≈ 16 |

La Q-table fait moins bien car son état ne contient pas la forme du corps : elle voit un danger immédiat mais pas qu'elle s'enferme. C'est une limite du modèle d'état choisi, pas un bug.

## Tests et validation

| Test | Commande | Ce qu'il prouve |
|---|---|---|
| Logique C sur PC | `gcc -O2 test_host.c -o test_host && ./test_host` | Le jeu et les IA fonctionnent |
| Équivalence C / Python | comparer les scores de `train_q.py` et `test_host` | Les deux jeux sont identiques |
| Affichage sans carte | `python viewer.py --demo` | Le viewer fonctionne |
| Trames brutes | `nios2-terminal` | Le Nios II émet des lignes `F,...` |
| Composant VHDL | `USE_HW_STATE` + `HW_CHECK` | Le matériel donne le même état que le logiciel |

Protocole série (une ligne ASCII par pas) :

```
F,tick,mode,learn,dead,score,best,games,action,fx,fy,len,x0,y0,x1,y1,...
```

## Problèmes connus et dépannage

| Symptôme | Cause et remède |
|---|---|
| Le serpent se fige après la première trame | `read(STDIN_FILENO)` avec `O_NONBLOCK` peut bloquer le CPU avec le HAL du Nios II. Commenter le `fcntl(...)` et la boucle `read(...)` dans `main.c` : les boutons KEY0/KEY1 suffisent. Les touches `a`/`d` du viewer sont alors inactives. |
| `Pausing target processor: not responding` | Design non chargé ou CPU en reset : reprogrammer le `.sof`, vérifier SW9 en haut et l'affectation de `reset_reset_n` (PIN_L2). |
| `Verify failed between address ...` | Téléchargement corrompu : relancer, brancher l'USB-Blaster directement au PC, vérifier l'alimentation de la carte. |
| `sopcinfo has been modified since the BSP was generated` | Clic droit sur `_bsp` → *Generate BSP*, puis Clean + Build. |
| `multiple definition of main` | Supprimer `hello_world_small.c` du projet. |
| `viewer.py` n'affiche rien | Programme non lancé, ou un autre outil (console Eclipse, `nios2-terminal` oublié) occupe le JTAG UART. |
| `unable to open SOF file` | Dans le shell Cygwin, utiliser des `/` et non des `\`. |
| Toutes les LEDs allumées (`HW_CHECK`) | Écart VHDL/C : vérifier l'ordre des bits, `SSU_BASE` et les paramètres Avalon (latence 0). |
| Après modification de Qsys | Generate Qsys → compilation Quartus complète → reprogrammer le `.sof` → Generate BSP → Clean + Build. |

## Limites et améliorations

- Le composant VHDL n'accélère pas `get_state()` ; un flood-fill matériel avec compteur de cycles permettrait de mesurer un vrai facteur d'accélération.
- Enrichir l'état de la Q-table avec un bit « espace accessible suffisant » (flood-fill) pour se rapprocher de l'heuristique.
- Petit réseau de neurones quantifié 8 bits avec accélérateur MAC Avalon.
- Sauvegarder la table Q apprise en ligne (la renvoyer au PC par le JTAG UART).
- Afficher score et record sur les afficheurs 7 segments.
- Rétablir la lecture non bloquante des touches PC (`a` / `d`).

## Auteur

*Ton nom — module de codesign matériel/logiciel — année universitaire.*

## Licence

*À compléter (par exemple MIT).*
