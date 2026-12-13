#!/usr/bin/env python3
"""Tableau de bord du jeu : lit les trames du Nios II via nios2-terminal.
  python viewer.py            -> lance nios2-terminal (a lancer depuis le "Nios II Command Shell")
  python viewer.py --stdin    -> nios2-terminal | python viewer.py --stdin
  python viewer.py --demo     -> simulation sans carte (test du viewer)
Touches : fleche gauche / droite (ou a / d) = tourner (mode manuel)"""
import argparse, queue, subprocess, sys, threading, time, random
import tkinter as tk

CELL = 40
MODES = {0: "MANUEL", 1: "IA heuristique (flood-fill)", 2: "IA Q-table"}
ACTS = {0: "tout droit", 1: "tourne a droite", 2: "tourne a gauche"}
BG, GRID, SNAKE, HEAD, FOOD, DEAD = "#1e1e2e", "#2a2a3c", "#7bd88f", "#c4f5cf", "#ff6b6b", "#b33a3a"


def parse(line):
    if not line.startswith("F,"):
        return None
    try:
        v = [int(t) for t in line.strip().split(",")[1:]]
        # Accept both the current frame format (with action) and older frames
        # that omitted action: F,tick,mode,learn,dead,score,best,games,fx,fy,len,...
        if len(v) >= 11 and len(v) == 11 + 2 * v[10]:
            action, fx, fy, n, body_at = v[7], v[8], v[9], v[10], 11
        elif len(v) >= 10 and len(v) == 10 + 2 * v[9]:
            action, fx, fy, n, body_at = 0, v[7], v[8], v[9], 10
        else:
            return None
        return dict(tick=v[0], mode=v[1], learn=v[2], dead=v[3], score=v[4], best=v[5],
                    games=v[6], action=action, food=(fx, fy),
                    body=[(v[body_at + 2 * i], v[body_at + 2 * i + 1]) for i in range(n)])
    except (ValueError, IndexError):
        return None


def reader(stream, q):
    for raw in iter(stream.readline, b""):
        fr = parse(raw.decode("ascii", "ignore"))
        if fr:
            q.put(fr)


def demo(q):                              # simulation locale (sans carte)
    from snake_env import Snake, ACT_STRAIGHT
    env, games, best = Snake(), 0, 0
    while True:
        a = 0
        bd = 10 ** 9
        for act in (0, 1, 2):
            if env.blocked_rel(act):
                continue
            from snake_env import turn_dir, DX, DY
            d = turn_dir(env.dir, act)
            nx, ny = env.body[0][0] + DX[d], env.body[0][1] + DY[d]
            dist = abs(nx - env.food[0]) + abs(ny - env.food[1])
            if dist < bd:
                bd, a = dist, act
        res = env.step(a)
        best = max(best, env.score)
        q.put(dict(tick=0, mode=1, learn=0, dead=int(res < 0), score=env.score, best=best,
                   games=games, action=a, food=env.food, body=list(env.body)))
        time.sleep(0.12)
        if res < 0:
            time.sleep(1); env.reset(); games += 1


class App:
    def __init__(self, root, q, proc, size=10):
        self.q, self.proc, self.size = q, proc, size
        root.title("Snake IA - Cyclone II / Nios II")
        root.configure(bg=BG)
        self.cv = tk.Canvas(root, width=CELL * size, height=CELL * size, bg=BG, highlightthickness=0)
        self.cv.grid(row=0, column=0, padx=10, pady=10)
        self.info = tk.Label(root, bg=BG, fg="white", font=("Consolas", 13), justify="left", anchor="nw", width=34)
        self.info.grid(row=0, column=1, sticky="n", padx=10, pady=10)
        for k, c in (("<Left>", b"a"), ("<a>", b"a"), ("<Right>", b"d"), ("<d>", b"d")):
            root.bind(k, lambda e, c=c: self.send(c))
        root.after(20, self.poll)
        self.root = root

    def send(self, c):
        if self.proc and self.proc.stdin:
            try:
                self.proc.stdin.write(c); self.proc.stdin.flush()
            except OSError:
                pass

    def poll(self):
        fr = None
        while not self.q.empty():
            fr = self.q.get()
        if fr:
            self.draw(fr)
        self.root.after(20, self.poll)

    def draw(self, f):
        cv, n = self.cv, self.size
        cv.delete("all")
        for i in range(n + 1):
            cv.create_line(i * CELL, 0, i * CELL, n * CELL, fill=GRID)
            cv.create_line(0, i * CELL, n * CELL, i * CELL, fill=GRID)
        fx, fy = f["food"]
        if fx >= 0:
            cv.create_oval(fx * CELL + 6, fy * CELL + 6, fx * CELL + CELL - 6, fy * CELL + CELL - 6, fill=FOOD, outline="")
        for i, (x, y) in enumerate(f["body"]):
            col = DEAD if f["dead"] else (HEAD if i == 0 else SNAKE)
            cv.create_rectangle(x * CELL + 2, y * CELL + 2, x * CELL + CELL - 2, y * CELL + CELL - 2, fill=col, outline="")
        mode = MODES.get(f["mode"], "?") + (" + apprentissage" if f["learn"] else "")
        self.info.config(text=(f"Mode    : {mode}\n\nScore   : {f['score']}\nRecord  : {f['best']}\n"
                               f"Parties : {f['games']}\nLongueur: {len(f['body'])}\n\n"
                               f"Decision IA : {ACTS.get(f['action'], '?')}\n\n"
                               + ("*** GAME OVER ***" if f["dead"] else "")))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--stdin", action="store_true")
    ap.add_argument("--demo", action="store_true")
    args = ap.parse_args()
    q, proc = queue.Queue(), None
    if args.demo:
        threading.Thread(target=demo, args=(q,), daemon=True).start()
    elif args.stdin:
        threading.Thread(target=reader, args=(sys.stdin.buffer, q), daemon=True).start()
    else:
        proc = subprocess.Popen(["nios2-terminal"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, bufsize=0)
        threading.Thread(target=reader, args=(proc.stdout, q), daemon=True).start()
    root = tk.Tk()
    App(root, q, proc)
    root.mainloop()
    if proc:
        proc.terminate()


if __name__ == "__main__":
    main()
