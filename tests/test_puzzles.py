"""
Strategos puzzle test harness.

Reads puzzles.txt, validates each line against python-chess (only puzzles
whose listed move is in fact a forced mate are kept), then drives
engine/engine_uci over stdin/stdout to test each one.

The engine PASSES a puzzle if its bestmove leads to forced mate in the
same number of moves as the listed solution. That means alternate mating
moves are accepted, but non-mating moves are not.

Outputs puzzle_results.txt with per-puzzle pass/fail and overall accuracy.
"""

import subprocess
import sys
import time
from pathlib import Path

import chess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ENGINE = ROOT / "engine" / "engine_uci"
PUZZLES = HERE / "puzzles.txt"
RESULTS = HERE / "puzzle_results.txt"

MOVETIME_MS = 2500  # per puzzle


def forced_mate_in(board: chess.Board, n: int) -> bool:
    """True if the side to move can force checkmate in <= n full moves."""
    if board.is_checkmate():
        return False  # already mated, no move to play
    if n <= 0:
        return False
    for mv in board.legal_moves:
        board.push(mv)
        if board.is_checkmate():
            board.pop()
            return True
        if opponent_cannot_escape(board, n - 1):
            board.pop()
            return True
        board.pop()
    return False


def opponent_cannot_escape(board: chess.Board, n: int) -> bool:
    """After our move, every legal opponent reply allows us to force mate in n."""
    if board.is_checkmate():
        return True
    if board.is_stalemate() or board.is_insufficient_material():
        return False
    replies = list(board.legal_moves)
    if not replies:
        return False
    for mv in replies:
        board.push(mv)
        ok = forced_mate_in(board, n)
        board.pop()
        if not ok:
            return False
    return True


def move_leads_to_mate_in(board: chess.Board, move: chess.Move, n: int) -> bool:
    """True if `move` is legal and forces mate within n moves."""
    if move not in board.legal_moves:
        return False
    board.push(move)
    if n == 1:
        result = board.is_checkmate()
    else:
        result = opponent_cannot_escape(board, n - 1)
    board.pop()
    return result


def parse_puzzles(path: Path):
    puzzles = []
    skipped = []
    for raw in path.read_text().splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split("|")]
        if len(parts) != 3:
            skipped.append((raw, "bad format"))
            continue
        fen, san, src = parts
        try:
            board = chess.Board(fen)
        except ValueError as e:
            skipped.append((src, f"bad FEN: {e}"))
            continue
        try:
            move = board.parse_san(san)
        except (chess.IllegalMoveError, chess.InvalidMoveError, chess.AmbiguousMoveError, ValueError) as e:
            skipped.append((src, f"bad SAN '{san}': {e}"))
            continue
        # Decide mate-in-N: try 1 then 2
        depth = None
        for n in (1, 2):
            if move_leads_to_mate_in(board, move, n):
                depth = n
                break
        if depth is None:
            skipped.append((src, f"listed move {san} ({move.uci()}) is not mate-in-1 or mate-in-2"))
            continue
        puzzles.append({
            "src": src,
            "fen": fen,
            "san": san,
            "expected_uci": move.uci(),
            "mate_in": depth,
        })
    return puzzles, skipped


def ask_engine(proc, fen: str, movetime_ms: int) -> str:
    proc.stdin.write(f"ucinewgame\nposition fen {fen}\ngo movetime {movetime_ms}\n")
    proc.stdin.flush()
    while True:
        line = proc.stdout.readline()
        if not line:
            raise RuntimeError("engine closed stdout")
        line = line.strip()
        if line.startswith("bestmove"):
            return line.split()[1]


def main():
    if not ENGINE.exists():
        print(f"Engine binary not found at {ENGINE}. Build with:")
        print("  cd engine && g++ -std=c++17 -O2 engine_uci.cpp -o engine_uci")
        sys.exit(1)

    puzzles, skipped = parse_puzzles(PUZZLES)
    print(f"Loaded {len(puzzles)} validated puzzles ({len(skipped)} skipped).")
    for src, reason in skipped:
        print(f"  SKIP {src}: {reason}")

    # The engine must run from engine/ so it can find Titans.bin (it actually
    # doesn't need the book for UCI puzzle mode, but stay in repo root).
    proc = subprocess.Popen(
        [str(ENGINE)],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, text=True, bufsize=1,
        cwd=str(ENGINE.parent),
    )
    # Handshake
    proc.stdin.write("uci\nisready\n")
    proc.stdin.flush()
    while True:
        line = proc.stdout.readline()
        if line.strip() == "readyok":
            break

    results = []
    t0 = time.time()
    for i, p in enumerate(puzzles, 1):
        try:
            engine_uci = ask_engine(proc, p["fen"], MOVETIME_MS)
        except RuntimeError as e:
            engine_uci = f"<error: {e}>"
        board = chess.Board(p["fen"])
        passed = False
        try:
            mv = chess.Move.from_uci(engine_uci)
            passed = move_leads_to_mate_in(board, mv, p["mate_in"])
        except (chess.InvalidMoveError, ValueError):
            pass
        results.append({**p, "engine_uci": engine_uci, "pass": passed})
        status = "PASS" if passed else "FAIL"
        print(f"  [{i:>2}/{len(puzzles)}] {p['src']:<8} M{p['mate_in']}  expected={p['expected_uci']:<6} engine={engine_uci:<6} {status}")

    proc.stdin.write("quit\n")
    proc.stdin.flush()
    proc.wait(timeout=5)

    passes = sum(1 for r in results if r["pass"])
    total = len(results)
    pct = (100.0 * passes / total) if total else 0.0
    elapsed = time.time() - t0

    with open(RESULTS, "w") as f:
        f.write(f"Strategos puzzle test results\n")
        f.write(f"Movetime per puzzle: {MOVETIME_MS} ms\n")
        f.write(f"Validated puzzles: {total}  (skipped at load: {len(skipped)})\n")
        f.write(f"Passes: {passes}\n")
        f.write(f"Accuracy: {pct:.2f}%\n")
        f.write(f"Wall time: {elapsed:.1f} s\n\n")
        for src, reason in skipped:
            f.write(f"SKIP {src}: {reason}\n")
        f.write("\n")
        for r in results:
            f.write(
                f"{'PASS' if r['pass'] else 'FAIL'}  {r['src']:<8} M{r['mate_in']}  "
                f"FEN={r['fen']}  expected={r['expected_uci']}  engine={r['engine_uci']}\n"
            )

    print()
    print(f"Validated puzzles: {total}")
    print(f"Passes: {passes}")
    print(f"Accuracy: {pct:.2f}%")
    print(f"Results written to {RESULTS}")


if __name__ == "__main__":
    main()
