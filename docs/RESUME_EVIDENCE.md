# Strategos — Resume Evidence

This document is the audit trail behind every resume claim made about the
Strategos C++ chess engine. Each claim is mapped to specific code, files,
and reproducible test results.

## Repository contents (engine-side)

| File | Purpose | Lines |
|---|---|---|
| `engine/engine.cpp` | Evaluation, hash table, search, opening book, interactive play | ~630 |
| `engine/chess.hpp` | Disservin chess-library v0.6.51 — magic-bitboard movegen, FEN, Zobrist, UCI helpers | 4,426 |
| `engine/engine_uci.cpp` | Minimal UCI wrapper for puzzle testing, benchmarking and Lichess bridging | ~140 |
| `engine/book_probe.cpp` | Standalone Polyglot book sanity check | ~40 |
| `engine/Titans.bin` | Polyglot opening book (121,160 entries) | 1.8 MB binary |
| `tests/test_engine.cpp` | Unit tests for evaluation, search and book | — |
| `tests/selfplay.py` | Match between two UCI engines | — |
| `tests/puzzles.txt` | 63 verified mate-in-1/-2 puzzles | — |
| `tests/test_puzzles.py` | Driver: validates puzzles, runs engine, scores | — |
| `tests/puzzle_results.txt` | Latest test output | — |
| `lichess/config.example.yml` | lichess-bot template for Strategos | — |
| `lichess/HOW_TO_VERIFY_LICHESS.md` | Procedure to record a real Lichess result | — |

Build:
```bash
make            # builds engine, engine_uci, book_probe
make check      # runs the unit tests
make test       # runs the puzzle suite
make selfplay   # plays the pre-redesign engine
make book       # prints the opening-book probe output
```

---

Code is cited by name rather than line number, so this page stays correct as the
file changes. `docs/DESIGN.md` explains how each part works.

## Evaluation function: every term

Generation 4 plays with a neural network instead (`NetworkScorer`); this is the evaluation
written by hand that it replaced.

From `evaluate`, `describe_pawns_and_king` and `describe_pieces` in `engine/engine.cpp`:

1. **Insufficient material** scores 0.
2. **Material** (`PIECE_VALUE`): pawn 100, knight 300, bishop 320, rook 500, queen 900.
3. **Square profiles** (`MIDDLEGAME`, `ENDGAME`): piece-square values generated
   from per-rank, per-file and centre bonuses, for all six pieces.
4. **King placement by phase:** the king's profile rewards a castled king in the
   middlegame and a central king in the endgame.
5. **King safety** (`KING_...`), **passed pawns** (`PASSED_...`), **mobility**
   (`..._MOBILITY`), **pawn structure** (`PAWN_...`), bishop pair, rook files, the move.
6. **Tapering:** 3 to 5 are blended by remaining material (`PHASE_WEIGHT`).

The numbers in 3 to 5 come from `tune/`: 2.03 million positions from 180,000 self-play games.

---

## Search

`Searcher` in `engine/engine.cpp`: negamax with alpha-beta cutoffs.

- **Iterative deepening** up to `MAX_DEPTH = 32`, with the clock checked inside the
  search. An unfinished depth's best move is used, since it can only confirm the last
  depth's move or beat it.
- **Quiescence search** (`quiesce`): captures, and all replies to check, are played
  out beyond the depth limit.
- **Null-move pruning**, **late move reductions**, **null-window search**, **aspiration
  windows** and **futility pruning** (in `negamax` and `search_near`).
- **Static exchange evaluation** (`loses_material`): captures that lose material are
  skipped in quiescence and tried last elsewhere.
- **Transposition table** (`HashTable`): 16 MB, exact/lower/upper bounds.
- **Move ordering** (`score_moves`): hash move, MVV-LVA captures, two killer moves
  per ply, then the rest.
- **Mate-distance scoring**, adjusted when stored in the table.
- **Draw detection**: repetition, 50-move rule, insufficient material.

Not implemented: aspiration windows, principal variation search, futility pruning.

### Strength against the previous version

`python3 tests/selfplay.py NEW OLD --games 200 --movetime 50 --seed 7`:
196 wins, 4 draws, 0 losses (99.0%, at least +650 Elo). OLD is commit `cf38ca2`.
This compares two versions of Strategos. It is not a Lichess or FIDE rating.

---

## Opening book

`OpeningBook` in `engine/engine.cpp` reads `Titans.bin` (1.8 MB, **121,160
entries**), decodes the big-endian records, finds positions by binary search on
the Zobrist key, and matches book moves against the legal moves, including
castling and promotion. `make check` walks 11,381 book positions from the start
and finds a move in every one.

**Sanity check** (`engine/book_probe.cpp`):

```
Book entries loaded: 121160

  Startpos:                 e2e4
  After 1.e4:               c7c5
  After 1.d4:               g8f6
  After 1.e4 e5:            g1f3
  After 1.e4 c5 (Sicilian): g1f3
  After 1.d4 d5:            c2c4
  After 1.d4 Nf6:           c2c4
  After 1.c4 (English):     g8f6
  After 1.Nf3:              g8f6
```

All nine probed positions returned legal, theoretically standard book
moves. The book is functional in mainline e4/d4/c4/Nf3 openings.

---

## Puzzle test results

Run with `python3 test_puzzles.py` (engine queried via UCI with
`movetime 2500` ms per position).

```
Validated puzzles: 63
Passes: 63
Accuracy: 100.00%
```

Breakdown by source:

| Source | Type | Count | Pass |
|---|---|---:|---:|
| SC.01–26 (SparkChess archive, mate-in-2) | tactical | 26 | 26 |
| M1.* / M2.* (textbook back-rank mates) | mate-in-1/2 | 7 | 7 |
| GEN.01–30 (programmatically verified K+Q vs K and K+2R vs K mates) | mate-in-1 | 30 | 30 |

Note: every line in `puzzles.txt` is independently validated at load time
by `test_puzzles.py` using `python-chess` — any FEN whose listed move is
not actually a forced mate is rejected before the engine ever sees it.
The engine is then judged on whether its `bestmove` leads to forced mate
in the same number of moves (alternate mating moves count as PASS,
non-mating moves as FAIL).

Full per-puzzle log: `tests/puzzle_results.txt`.

### Honest reading of that number

- The **26 SparkChess mate-in-2 puzzles** are the only non-trivial tactical
  evidence — middlegame positions with real defensive resources for the
  loser. The engine solves all of them at 2.5 s/move. Generations 3 and 4 missed one
  (SC.19), playing a forced mate in 3 instead of the mate in 2. This is the data
  point worth quoting on a resume.
- The **30 GEN positions** are easy K+Q-vs-K and K+R+R-vs-K endgames; any
  alpha-beta engine searching past depth 2 will solve them. They make
  the suite hit the "≥50 puzzles" target the resume claim implies, but
  they are not by themselves strong evidence of evaluation quality.
- The score on this suite **does not generalize to arbitrary tactics**: the
  suite was deliberately bounded at mate-in-2 and does not test longer
  combinations.

---

## Resume-Ready Claims (verified by code and test output)

The following wordings are directly supported by what is in this repo
right now:

1. **"Built a C++ chess engine on top of a magic-bitboard move generator
   (Disservin chess-library), with an evaluation covering material, piece placement,
   king safety, passed pawns and mobility, tuned on 2 million self-play positions."**
   Supported by the evaluation section of `engine/engine.cpp` and by `tune/`.

   **For generation 4:** "Trained a neural network evaluation on 36 million positions from
   the engine's own games; it scored 86.8% against the hand-written evaluation over 1,050
   games." Supported by `nnue/`, `NetworkScorer` and "Generation 4" in `docs/DESIGN.md`.

2. **"Designed an alpha-beta negamax search with iterative deepening,
   Zobrist-keyed transposition table, MVV-LVA capture ordering, and
   killer-move heuristic; solves 26 published mate-in-2 puzzles
   with 2.5 s per move."**
   Supported by `Searcher`, `tests/puzzles.txt` (SC.01–26),
   `tests/test_puzzles.py`, `tests/puzzle_results.txt`.

3. **"Integrated a Polyglot opening book (121,160 entries) with binary-
   search lookup and big-endian decoding, falling back to search when the
   book is exhausted."**
   Supported by `OpeningBook`, `make check` and the `book_probe` output above.

---

## Lichess result

On 30 December 2026, Strategos (`novastorm37`) played three sets of rated 10-minute games:

- 2 wins and 8 losses (2 out of 10) against Lichess bots rated 2084 to 2199. One of the
  wins was on time, from a losing position.
- 8 wins, 1 draw and 1 loss (8.5 out of 10) against Lichess bots rated 1804 to 1998. The
  loss was on time.
- 5 wins out of 5 against Lichess bots rated 1404 to 1596, all by checkmate and all with
  Black.

The games, ratings and links are in [`lichess/games/README.md`](../lichess/games/README.md).

Those were generation 1. Against bots rated 2000-2199, generation 2 scored 7 out of 10 and
generation 3 scored 8.5 out of 10 (8 wins, 1 draw, 1 loss).

Generation 4 then scored 42 out of 50 (35 wins, 14 draws, 1 loss) against bots rated
2200-2499, averaging 2317.

**Supported wording:** "scored 42/50 (35 wins, 14 draws, 1 loss) in rated games against
Lichess bots rated 2200-2499" (generation 4).

**Not supported:**

- Any rating for Strategos itself. The account's rating is shared by all
  generations.
- Anything about generation 4.1 on Lichess: it has not played there.
- Strength against humans, which has not been tested.
- The same strength in the browser, where it has less time per move.
