"""
Play two UCI engines against each other and report the score.

Every opening is a random walk through Titans.bin and is played twice with
colours swapped, so neither side profits from a lucky opening. The opening is
fixed by --seed, which makes a match easy to repeat.

    python3 tests/selfplay.py NEW OLD --games 200 --movetime 50
    python3 tests/selfplay.py NEW OLD --games 200 --clock 10
    python3 tests/selfplay.py NEW OLD --games 200 --clock 10 --lag 4 --old-overhead 0

--lag takes extra time off the clock on every move, as a network does. Lichess costs
about 200 ms a move in a 10-minute game, which is 4 ms in a 10-second one.
"""

import argparse
import math
import random
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import chess
import chess.engine
import chess.polyglot

BOOK = Path(__file__).resolve().parent.parent / "engine" / "Titans.bin"
OPENING_PLIES = 8
MAX_PLIES = 500  # adjudicated as a draw


def random_opening(rng):
    board = chess.Board()
    with chess.polyglot.open_reader(BOOK) as book:
        for _ in range(OPENING_PLIES):
            entries = list(book.find_all(board))
            if not entries:
                break
            board.push(rng.choice(entries).move)
    return board


def play_game(new_path, old_path, opening, new_is_white, movetime, seconds, lag=0, overheads=None):
    """Returns (points for NEW, {name: (total seconds, slowest move, moves)})."""
    board = opening.copy()
    engines = {"new": chess.engine.SimpleEngine.popen_uci(new_path, timeout=30),
               "old": chess.engine.SimpleEngine.popen_uci(old_path, timeout=30)}
    for name, ms in (overheads or {}).items():
        engines[name].configure({"Move Overhead": ms})
    left = {"new": seconds, "old": seconds}
    clock = {"new": [0.0, 0.0, 0], "old": [0.0, 0.0, 0]}
    try:
        while not board.is_game_over(claim_draw=True) and board.ply() < MAX_PLIES:
            name = "new" if (board.turn == chess.WHITE) == new_is_white else "old"
            start = time.perf_counter()
            if seconds:
                sides = ("new", "old") if new_is_white else ("old", "new")
                limit = chess.engine.Limit(white_clock=left[sides[0]], black_clock=left[sides[1]])
            else:
                limit = chess.engine.Limit(time=movetime / 1000)
            move = engines[name].play(board, limit).move
            spent = time.perf_counter() - start
            left[name] -= spent + lag / 1000
            if seconds and left[name] < 0:
                clock[name].append("flag")
                return (0.0 if name == "new" else 1.0), clock
            clock[name][0] += spent
            clock[name][1] = max(clock[name][1], spent)
            clock[name][2] += 1
            board.push(move)
    finally:
        for engine in engines.values():
            engine.close()
    winner = board.outcome(claim_draw=True).winner if board.is_game_over(claim_draw=True) else None
    if winner is None:
        return 0.5, clock
    return (1.0 if winner == new_is_white else 0.0), clock


def elo(score):
    score = min(max(score, 1e-3), 1 - 1e-3)
    return -400 * math.log10(1 / score - 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("new")
    parser.add_argument("old")
    parser.add_argument("--games", type=int, default=200)
    parser.add_argument("--movetime", type=int, default=50, help="milliseconds per move")
    parser.add_argument("--clock", type=float, default=0, help="seconds per side for the whole game, instead of --movetime")
    parser.add_argument("--lag", type=int, default=0, help="milliseconds lost to the network on every move, with --clock")
    parser.add_argument("--old-overhead", type=int, help="Move Overhead given to OLD; NEW is always told the lag")
    parser.add_argument("--workers", type=int, default=8, help="games at once; keep below the core count")
    parser.add_argument("--seed", type=int, default=1)
    args = parser.parse_args()

    overheads = None
    if args.lag:
        overheads = {"new": args.lag, "old": args.lag if args.old_overhead is None else args.old_overhead}

    rng = random.Random(args.seed)
    jobs = []
    for _ in range(max(1, args.games // 2)):
        opening = random_opening(rng)
        jobs += [(opening, True), (opening, False)]

    with ThreadPoolExecutor(args.workers) as pool:
        results = list(pool.map(
            lambda job: play_game(args.new, args.old, job[0], job[1], args.movetime, args.clock, args.lag, overheads), jobs))

    points = [r[0] for r in results]
    n = len(points)
    mean = sum(points) / n
    error = 1.96 * math.sqrt(sum((p - mean) ** 2 for p in points) / n / n)
    print(f"games {n}  wins {points.count(1.0)}  draws {points.count(0.5)}  losses {points.count(0.0)}")
    print(f"score {mean:.1%}  elo {elo(mean):+.0f}  (95%: {elo(mean - error):+.0f} to {elo(mean + error):+.0f})")
    for name in ("new", "old"):
        total = sum(r[1][name][0] for r in results)
        moves = sum(r[1][name][2] for r in results)
        slowest = max(r[1][name][1] for r in results)
        flags = sum("flag" in r[1][name] for r in results)
        print(f"{name}: average {1000 * total / moves:.0f} ms per move, slowest {1000 * slowest:.0f} ms"
              + (f", lost on time {flags}" if args.clock else ""))


if __name__ == "__main__":
    main()
