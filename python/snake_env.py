"""Miroir Python EXACT du jeu en C (software/snake_core.h).
Sert a l'entrainement du Q-learning et au mode --demo du viewer."""
import random

GW = GH = 10
DX = (0, 1, 0, -1)          # 0=HAUT 1=DROITE 2=BAS 3=GAUCHE
DY = (-1, 0, 1, 0)
STARVE_LIMIT = 200
ACT_STRAIGHT, ACT_RIGHT, ACT_LEFT = 0, 1, 2
N_STATES, N_ACTIONS, Q_SCALE = 512, 3, 16


def turn_dir(d, a):
    return (d, (d + 1) & 3, (d + 3) & 3)[a]


class Snake:
    def __init__(self, rng=random):
        self.rng = rng
        self.reset()

    def reset(self):
        self.body = [(GW // 2 - i, GH // 2) for i in range(3)]   # body[0] = tete
        self.occ = set(self.body)
        self.dir, self.score, self.since = 1, 0, 0
        self.place_food()

    def place_food(self):
        free = [(x, y) for y in range(GH) for x in range(GW) if (x, y) not in self.occ]
        self.food = self.rng.choice(free) if free else (-1, -1)

    def blocked(self, x, y):
        return x < 0 or x >= GW or y < 0 or y >= GH or (x, y) in self.occ

    def blocked_rel(self, a):
        d = turn_dir(self.dir, a)
        return self.blocked(self.body[0][0] + DX[d], self.body[0][1] + DY[d])

    def step(self, a):
        """retourne 1 = mange, 0 = normal, -1 = mort"""
        nd = turn_dir(self.dir, a)
        nx, ny = self.body[0][0] + DX[nd], self.body[0][1] + DY[nd]
        if self.blocked(nx, ny):
            return -1
        self.dir = nd
        ate = (nx, ny) == self.food
        if not ate:
            self.occ.discard(self.body.pop())
        self.body.insert(0, (nx, ny))
        self.occ.add((nx, ny))
        if ate:
            self.score += 1
            self.since = 0
            if len(self.body) >= GW * GH:
                return -1
            self.place_food()
            return 1
        self.since += 1
        return -1 if self.since > STARVE_LIMIT else 0

    def state(self):
        hx, hy = self.body[0]
        fx, fy = self.food
        s = int(self.blocked_rel(0)) | int(self.blocked_rel(1)) << 1 | int(self.blocked_rel(2)) << 2
        s |= self.dir << 3
        s |= (fx < hx) << 5 | (fx > hx) << 6 | (fy < hy) << 7 | (fy > hy) << 8
        return s

    def dist(self):
        return abs(self.body[0][0] - self.food[0]) + abs(self.body[0][1] - self.food[1])
