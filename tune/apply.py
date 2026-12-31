"""Put the numbers printed by tune/tune.cpp into engine/engine.cpp.

    apply.py weights.txt
"""

import re
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parent.parent / "engine" / "engine.cpp"
PIECES = ["pawn", "knight", "bishop", "rook", "queen", "king"]


def profiles(name, numbers):
    rows = []
    for i, piece in enumerate(PIECES):
        n = numbers[13 * i:13 * i + 13]
        rows.append(f"    {{{{{', '.join(n[:8])}}}, {{{', '.join(n[8:12])}}}, {n[12]}}},  // {piece}")
    return f"constexpr Profile {name}[6] = {{\n" + "\n".join(rows) + "\n};"


def main():
    text = ENGINE.read_text()
    for line in Path(sys.argv[1]).read_text().splitlines():
        name, *numbers = line.split()
        if name in ("MIDDLEGAME", "ENDGAME"):
            text, found = re.subn(rf"constexpr Profile {name}\[6\] = \{{.*?\n\}};", lambda _: profiles(name, numbers), text, flags=re.S)
        else:
            values = ", ".join(numbers)
            text, found = re.subn(rf"(constexpr Score {name}\[\d+\]\s*=) \{{.*?\}};", lambda m: f"{m[1]} {{{values}}};", text, flags=re.S)
        if found != 1:
            sys.exit(f"{name}: found {found} times in {ENGINE}")
    ENGINE.write_text(text)


if __name__ == "__main__":
    main()
