# How Strategos works

All of the engine is in `engine/engine.cpp`, in five sections. `engine_uci.cpp`
and `book_probe.cpp` are thin programs around it. Move generation comes from
`chess.hpp`; everything described here is Strategos's own code.

## Evaluation

`evaluate` returns centipawns for the side to move.

- **Material:** pawn 100, knight 300, bishop 320, rook 500, queen 900.
- **Square profiles:** instead of a 64-number table per piece, each piece has a
  short profile: a bonus per rank, a bonus per distance from the middle files,
  and a pull towards the centre. The full tables are computed at compile time.
  A profile is 13 numbers, so it can be read, explained and tuned by hand.
- **Tapering:** every positional term has a middlegame and an endgame value,
  blended by the material left. The king's profile is the clearest case: stay
  castled in the middlegame, walk to the centre in the endgame.

Black uses White's tables through a vertical flip, so the two sides cannot
drift apart. A unit test checks this on mirrored positions.

## Search

`Searcher` runs negamax alpha-beta inside iterative deepening.

- **Time limit:** the clock is read every 1,024 positions. When time runs out the
  unfinished depth is thrown away and the last finished depth's move is played.
  Depth 1 always finishes, so there is always a move.
- **Hash table:** 2^20 slots of 16 bytes, 16 MB in total, fixed. An entry is kept
  only if it is a deeper result for the same position from the current search.
- **Move ordering:** hash move, captures (most valuable victim, then least
  valuable attacker), two killer moves per ply, then the rest. Moves are picked
  one at a time because a cutoff usually comes early.
- **Mate scores** count plies from the root, so faster mates score higher. They
  are converted when stored in the hash table, where the same position can be
  reached at different plies.
- **Draws:** a repeated position, the 50-move rule and insufficient material score
  0. Checkmate is tested before the 50-move rule, as the rules require.
- **Best line:** collected during the search. A hash table hit can cut it short.

## Opening book

`OpeningBook` decodes the Polyglot file once at load time, then finds a position
by binary search. Book moves are matched against the legal moves, which handles
castling (stored as king takes rook) and means an illegal move can never be
played. The command-line game picks randomly in proportion to each move's
weight, so games vary.

## What self-play decided

A change to the engine's strength stays only if it wins games. `tests/selfplay.py`
plays each opening twice with colours swapped. As a control, the engine scored
50.4% against an identical copy over 400 games.

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| Redesign against the old engine | 200 | 91.8% | +418 (+355 to +511) |
| Pawn and file terms together, against none | 200 | 42.2% | −54 (−102 to −8) |
| Passed pawns only (halved values), against none | 300 | 46.0% | −28 (−65 to +9) |
| Isolated pawns only, against none | 300 | 45.7% | −30 (−67 to +6) |
| Open files only, against none | 300 | 45.8% | −29 (−67 to +8) |

So passed-pawn, isolated-pawn and open-file terms were written, tested and
removed. They may be worth retrying with quiescence search and tuned values.

The first match and the combined test ran at 50 ms per move, the rest at 30 ms.

## Known limits

- **No quiescence search.** The search stops at depth 0 even in the middle of an
  exchange, so it can misjudge captures. This is the next improvement.
- No null-move pruning, late-move reductions or aspiration windows.
- The profile numbers were chosen by hand, not tuned on data.
- A search cannot be interrupted: UCI `stop` is ignored until it finishes.
