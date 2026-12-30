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
- **Game clock:** a move's share is 1/40 of the time left, less what the
  connection costs per move (`Move Overhead`). No new depth starts once
  60% of the share is gone, since it would rarely finish, but a depth already under
  way may run to three times the share. No move may use more than half the clock.
- **Quiescence search:** at depth 0 the search keeps playing captures until the
  position is quiet, so a piece is not counted as won when it can be taken
  straight back. The side to move may decline every capture, unless it is in
  check; then all its moves are searched.
- **Null-move pruning:** if a side could pass its turn and still be too well off
  for the opponent to allow the position, the line is cut short. This fails in
  zugzwang, where any move loses but passing would hold, so it is not used in
  check or with fewer than two pieces besides king and pawns.
- **Late move reductions:** good ordering puts the best move early, so later quiet
  moves get a shallower search first, and a full one only if they beat alpha.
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

## In the browser

`web/strategos_web.cpp` includes the same `engine.cpp`, so there is one engine, not
two. It runs in a Web Worker because a search blocks its thread; that also means a
search can only be stopped by ending the worker, which is what Undo and New game
do. The page holds no chess rules: it keeps the list of moves and asks the engine
which moves are legal. Tests check that the WebAssembly build picks the same moves
and counts the same nodes as the native one.

## What self-play decided

A change to the engine's strength stays only if it wins games. `tests/selfplay.py`
plays each opening twice with colours swapped. As a control, the engine scored
50.4% against an identical copy over 400 games.

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| Redesign against the old engine | 200 | 91.8% | +418 (+355 to +511) |
| Quiescence search, against the redesign without it | 200 | 92.2% | +430 (+361 to +537) |
| Skipping captures too small to matter, against searching them all | 200 | 46.0% | −28 (−71 to +15) |
| Null-move pruning, against the engine without it | 300 | 58.2% | +57 (+21 to +95) |
| Late move reductions, against the engine without them | 300 | 58.8% | +62 (+27 to +98) |
| Current engine against the old engine | 200 | 99.0% | +798 (+679 to +1200) |
| Pawn and file terms together, against none | 200 | 42.2% | −54 (−102 to −8) |
| Passed pawns only (halved values), against none | 300 | 46.0% | −28 (−65 to +9) |
| Isolated pawns only, against none | 300 | 45.7% | −30 (−67 to +6) |
| Open files only, against none | 300 | 45.8% | −29 (−67 to +8) |
| Game clock rule, against an even split cut off mid-depth | 200 | 67.0% | +123 (+81 to +169) |
| Planning for 40 more moves and the network delay, against 30 and no delay | 400 | 54.9% | +34 (+4 to +64) |

So passed-pawn, isolated-pawn and open-file terms were written, tested and
removed. Those tests predate quiescence search, so the terms may be worth
retrying. Skipping small captures was removed for the same reason: it did not win.

Near 100% the Elo figure is very uncertain; read it as "far stronger".

The three single-term tests ran at 30 ms per move, the other matches at 50 ms,
except the two game clock matches, which gave each side 10 seconds for the whole game.
Limits of four and five times the share did no better than three (47.1% and 49.0%
over 240 games each).

The last row followed a Lichess game lost on time after 130 moves. Both sides had 10
seconds and lost 4 ms a move, the same proportion as 0.24 s in a 10-minute game
(`--clock 10 --lag 4 --old-overhead 0`). The old rule lost 16 of the 400 games on time,
the new one none. In a first round of 200 games each, planning for 30, 40 and 50 moves
scored 50.5%, 53.8% and 46.2%; 40 was then replayed on the new openings shown here.

Against Stockfish 17.1 held to a set strength (`UCI_Elo`), 60 games each at 30
seconds per side on a laptop:

| Stockfish set to | Won | Drawn | Lost | Score |
|---|---:|---:|---:|---:|
| 2000 | 54 | 4 | 2 | 93.3% |
| 2300 | 44 | 6 | 10 | 78.3% |
| 2600 | 31 | 19 | 10 | 67.5% |

Three of the wins at 2000 and three at 2600 were on time. This is not a rating:
Stockfish sets that scale at a slower time control, and it is not the Lichess scale.

## Known limits

- Quiescence search looks only at captures, so quiet threats just past the search
  depth are still missed.
- Late move reductions can delay finding a quiet winning move by a ply or two.
- No aspiration windows or principal variation search.
- The profile numbers were chosen by hand, not tuned on data.
- A search cannot be interrupted: UCI `stop` is ignored until it finishes.
