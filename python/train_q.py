#!/usr/bin/env python3
"""Pre-entraine la table Q sur PC et genere software/q_table_init.h
Usage : python train_q.py [nb_episodes]"""
import random, sys, os
from snake_env import *

def best(q):
    b = 0
    for a in (1, 2):
        if q[a] > q[b]:
            b = a
    return b

def train(episodes, alpha=0.1, gamma=0.9, seed=1):
    rng = random.Random(seed)
    env = Snake(rng)
    Q = [[0.0] * N_ACTIONS for _ in range(N_STATES)]
    for ep in range(episodes):
        eps = max(0.01, 1.0 - ep / (0.6 * episodes))
        env.reset()
        while True:
            s = env.state()
            a = rng.randrange(3) if rng.random() < eps else best(Q[s])
            d0 = env.dist()
            res = env.step(a)
            if res < 0:   r = -10
            elif res == 1: r = 10
            else:          r = 1 if env.dist() < d0 else -1
            target = r if res < 0 else r + gamma * max(Q[env.state()])
            Q[s][a] += alpha * (target - Q[s][a])
            if res < 0:
                break
        if (ep + 1) % (episodes // 10) == 0:
            print(f"episode {ep+1}/{episodes}  eps={eps:.2f}")
    return Q

def evaluate(Q, games=300, seed=7):
    env = Snake(random.Random(seed))
    tot, mx = 0, 0
    for _ in range(games):
        env.reset()
        while env.step(best(Q[env.state()])) >= 0:
            pass
        tot += env.score
        mx = max(mx, env.score)
    return tot / games, mx

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 40000
    Q = train(n)
    avg, mx = evaluate(Q)
    print(f"Evaluation greedy : score moyen = {avg:.1f}, max = {mx}")
    out = os.path.join(os.path.dirname(__file__), "..", "software", "q_table_init.h")
    with open(out, "w") as f:
        f.write("/* Genere par train_q.py - valeurs Q en virgule fixe (x16) */\n")
        f.write("static int16_t q_table[512][3] = {\n")
        for row in Q:
            v = [max(-32768, min(32767, int(round(x * Q_SCALE)))) for x in row]
            f.write("  {%d,%d,%d},\n" % tuple(v))
        f.write("};\n")
    print("Ecrit :", os.path.normpath(out))
