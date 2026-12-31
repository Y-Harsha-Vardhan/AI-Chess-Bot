"""Turn a network saved by train.py into engine/network.hpp, so it is built into the engine.

    to_header.py strategos.nnue
"""

import array
import sys
from pathlib import Path

HEADER = Path(__file__).resolve().parent.parent / "engine" / "network.hpp"


def main():
    raw = Path(sys.argv[1]).read_bytes()
    numbers = array.array("h", raw[:-4])
    offset = int.from_bytes(raw[-4:], "little", signed=True)
    hidden, rest = divmod(len(numbers), 768 + 1 + 2)
    if rest or sys.byteorder != "little":
        sys.exit("not a network from train.py, or not a little-endian computer")
    rows = [",".join(map(str, numbers[i:i + 32])) for i in range(0, len(numbers), 32)]
    HEADER.write_text(f"""// Made by nnue/to_header.py from a network trained with nnue/train.py. Do not edit.
#pragma once
#include <cstdint>

namespace strategos {{

constexpr int NETWORK_HIDDEN = {hidden};
constexpr std::int32_t NETWORK_OFFSET = {offset};
// 768 x {hidden} input weights, {hidden} offsets, 2 x {hidden} output weights.
alignas(64) constexpr std::int16_t NETWORK_WEIGHTS[] = {{
{",\n".join(rows)}}};

}}  // namespace strategos
""")


if __name__ == "__main__":
    main()
