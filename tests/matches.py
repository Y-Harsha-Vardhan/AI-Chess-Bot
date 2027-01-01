"""Split the matches in matches.json over many machines and add up the results.

    matches.py plan              print the GitHub Actions job matrix
    matches.py report FOLDER     add up the selfplay.py outputs saved in FOLDER

Used by .github/workflows/selfplay.yml. "new" and "old" are each
"this" for the engine in this commit, "this+NAME=1" for it with a macro defined, a git tag such as gen-1, or a full commit id.
"""

import json
import math
import re
import sys
from pathlib import Path

PLAN = json.loads((Path(__file__).parent / "matches.json").read_text())


def plan():
    jobs = []
    for m, match in enumerate(PLAN["matches"]):
        for part in range(match["machines"]):
            jobs.append({"id": f"{m}-{part}", "new": match["new"], "old": match["old"],
                         "games": match.get("games", PLAN["games_per_machine"]),
                         "movetime": match.get("movetime", PLAN["movetime"]),
                         "seed": PLAN["seed"] + len(jobs)})
    return jobs


def elo(score):
    score = min(max(score, 1e-3), 1 - 1e-3)
    return -400 * math.log10(1 / score - 1)


def report(folder):
    print("| Match | Games | Won | Drawn | Lost | Score | Elo (95% range) |\n|---|---:|---:|---:|---:|---:|---|")
    for m, match in enumerate(PLAN["matches"]):
        total = [0, 0, 0]
        parts = 0
        for part in range(match["machines"]):
            file = Path(folder) / f"{m}-{part}.txt"
            found = file.exists() and re.search(r"wins (\d+)  draws (\d+)  losses (\d+)", file.read_text())
            if found:
                parts += 1
                total = [a + int(b) for a, b in zip(total, found.groups())]
        n = sum(total)
        if not n:
            print(f"| {match['name']} | 0 | | | | | no result |")
            continue
        won, drawn, lost = total
        mean = (won + drawn / 2) / n
        spread = won * (1 - mean) ** 2 + drawn * (0.5 - mean) ** 2 + lost * mean ** 2
        error = 1.96 * math.sqrt(spread) / n
        missing = "" if parts == match["machines"] else f", {match['machines'] - parts} machines missing"
        print(f"| {match['name']} | {n} | {won} | {drawn} | {lost} | {mean:.1%} "
              f"| {elo(mean):+.0f} ({elo(mean - error):+.0f} to {elo(mean + error):+.0f}){missing} |")


if __name__ == "__main__":
    if sys.argv[1] == "plan":
        print(json.dumps(plan()))
    else:
        report(sys.argv[2])
