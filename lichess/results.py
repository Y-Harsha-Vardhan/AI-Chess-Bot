"""
Summarise the games in lichess/games as lichess/games/README.md.

    python3 lichess/results.py BOT_USERNAME

Ratings and results come from the PGN headers Lichess wrote. Every finished
rated game is counted, wins and losses alike.
"""

import sys
from pathlib import Path

import chess.pgn

GAMES = Path(__file__).resolve().parent / "games"
POINTS = {"1-0": (1.0, 0.0), "0-1": (0.0, 1.0), "1/2-1/2": (0.5, 0.5)}


def read_games(bot):
    """Returns (finished rated games by `bot`, number of other games found)."""
    rows, skipped = [], 0
    for path in GAMES.glob("*.pgn"):
        with open(path, encoding="utf-8") as pgn:
            while (game := chess.pgn.read_game(pgn)) is not None:
                h = game.headers
                sides = [h.get("White", "").lower(), h.get("Black", "").lower()]
                if (bot.lower() not in sides or h.get("Result") not in POINTS
                        or not game.mainline_moves() or "casual" in h.get("Event", "").lower()):
                    skipped += 1
                    continue
                us = sides.index(bot.lower())
                mine, theirs = ("White", "Black") if us == 0 else ("Black", "White")
                rows.append({
                    "when": f"{h.get('UTCDate', h.get('Date', '?'))} {h.get('UTCTime', '')}".strip(),
                    "opponent": h[theirs], "rating": h.get(f"{theirs}Elo", "?"), "own": h.get(f"{mine}Elo", "?"),
                    "colour": mine, "points": POINTS[h["Result"]][us],
                    "ending": h.get("Termination", ""), "clock": h.get("TimeControl", ""), "link": h.get("Site", "")})
    rows.sort(key=lambda r: r["when"])
    return rows, skipped


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    bot = sys.argv[1]
    rows, skipped = read_games(bot)
    if not rows:
        sys.exit(f"no finished rated games by {bot} in {GAMES}")

    points = [r["points"] for r in rows]
    ratings = [int(r["rating"]) for r in rows if r["rating"].isdigit()]
    summary = (f"{len(rows)} rated games: {points.count(1.0)} won, {points.count(0.5)} drawn, "
               f"{points.count(0.0)} lost ({sum(points) / len(rows):.0%})")
    if ratings:
        summary += f". Opponents averaged {sum(ratings) / len(ratings):.0f}."

    # The same score by opponent strength, so easy games cannot hide hard ones.
    bands = {}
    for r in rows:
        if r["rating"].isdigit():
            bands.setdefault(int(r["rating"]) // 200 * 200, []).append(r["points"])
    table = ["| Opponents rated | Games | Won | Drawn | Lost | Score |", "|---|---:|---:|---:|---:|---:|"]
    table += [f"| {low}-{low + 199} | {len(p)} | {p.count(1.0)} | {p.count(0.5)} | {p.count(0.0)} | {sum(p) / len(p):.0%} |"
              for low, p in sorted(bands.items())]

    word = {1.0: "won", 0.5: "drew", 0.0: "lost"}
    notes = GAMES / "NOTES.md"  # anything a reader should know about how the games came about
    lines = ["# Strategos on Lichess", "", summary, "", *table, "", *([notes.read_text(encoding="utf-8").strip(), ""] if notes.exists() else []),
             "| Date (UTC) | Opponent | Their rating | Our rating | Played | Clock | Result | Ending | Game |",
             "|---|---|---:|---:|---|---|---|---|---|"]
    lines += [f"| {r['when']} | {r['opponent']} | {r['rating']} | {r['own']} | {r['colour']} | {r['clock']} "
              f"| {word[r['points']]} | {r['ending']} | [link]({r['link']}) |" for r in rows]
    (GAMES / "README.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(summary + (f" ({skipped} unfinished, casual or unrelated games left out)" if skipped else ""))


if __name__ == "__main__":
    main()
