# Strategos — Resume Evidence

This document is the audit trail behind every resume claim made about the
Strategos C++ chess engine. Each claim is mapped to specific code, files,
and reproducible test results.

## Repository contents (engine-side)

| File | Purpose | Lines |
|---|---|---|
| `engine/engine.cpp` | Search, evaluation, opening-book wiring, interactive play | 994 |
| `engine/chess.hpp` | Disservin chess-library v0.6.51 — magic-bitboard movegen, FEN, Zobrist, UCI helpers | 4,426 |
| `engine/engine_uci.cpp` | Minimal UCI wrapper for puzzle testing and Lichess bridging | ~80 |
| `engine/book_probe.cpp` | Standalone Polyglot book sanity check | ~55 |
| `engine/Titans.bin` | Polyglot opening book (121,160 entries) | 1.8 MB binary |
| `tests/puzzles.txt` | 63 verified mate-in-1/-2 puzzles | — |
| `tests/test_puzzles.py` | Driver: validates puzzles, runs engine, scores | — |
| `tests/puzzle_results.txt` | Latest test output | — |
| `lichess/config.example.yml` | lichess-bot template for Strategos | — |
| `lichess/HOW_TO_VERIFY_LICHESS.md` | Procedure to record a real Lichess result | — |

Build:
```bash
make            # builds engine, engine_uci, book_probe
make test       # runs the puzzle suite
make book       # prints the opening-book probe output
```

---

## Evaluation function — every term

From `engine/engine.cpp::basic_evaluation` (lines 432–587):

1. **Insufficient-material short-circuit** (line 434): `board.isInsufficientMaterial() → 0`.
2. **Material balance** (line 493) using `piece_value`:
   - Pawn = 100, Knight = 300, Bishop = 320, Rook = 500, Queen = 900.
3. **Piece-square tables** (line 493, `mp[piece][row][col]`) — separate
   mirrored white/black tables for pawn, knight, bishop, rook, queen.
4. **Phase-dependent king safety** (lines 465–489):
   - Four king PSQTs: `white_king_mid_game_table`, `white_king_end_game_table`,
     `black_king_mid_game_table`, `black_king_end_game_table`.
   - Phase chosen by `endgame()` (lines 305–322), a material-based heuristic:
     side considered in endgame when enemy queen is gone, or queen + at most
     one minor piece, or no queen + at most three minors.
5. **Side-to-move sign flip** (`evaluate`, lines 589–593): returns
   `+basic_evaluation` for White to move, `−basic_evaluation` for Black.

**Defined but not active** (commented out in the source): isolated-pawn
penalty, white/black passed-pawn bonus arrays, rook open/semi-open file
bonus, queen open/semi-open file bonus, and a more nuanced `dead_draw`
detector. The masks needed (`file_mask`, `white_passers`, `black_passers`,
`isolated_pawns`) **are** initialized in `init_eval_masks()` — the feature
is wired in everywhere except the evaluation call. The honest resume
description does not mention these terms.

---

## Search

`alpha_beta` (engine.cpp:596) — negamax with α-β cutoffs. Active features:

- **Iterative deepening** (`search_position`, lines 714–737): depth 1 →
  `MAX_DEPTH=32`, breaks when wall-clock exceeds 15 s on the first
  out-of-book move and 8 s thereafter.
- **Transposition table** keyed by `board.zobrist()` (lines 620–644, 698–711);
  entries store best move, score, depth, and Exact/Lower/Upper bound flag.
- **Move ordering** (lines 650–676):
  - TT move first (+10000)
  - Captures sorted by MVV − LVA using `piece_value_index[]`
  - Killer slot 0 (−2000), killer slot 1 (−3000)
  - Quiet non-killers (−10000)
- **Killer-move table** `Move killers[2][MAX_DEPTH]` updated on β-cutoffs
  for non-capture moves (lines 695–697).
- **Mate-distance scoring**: `-INFINITE + MAX_DEPTH - depth` so shorter
  mates are preferred.
- **Draw detection inside search**: 50-move (`isHalfMoveDraw`) and
  three-fold equivalent (`isRepetition(2)`) collapse to 0 (line 603).

Not implemented: quiescence search, null-move pruning, late-move reductions,
aspiration windows, futility pruning. The engine evaluates statically at
depth 0, which makes it vulnerable to horizon-effect blunders in tactical
play with hanging pieces — this is the honest weakness.

Performance measured on the hardcoded test FEN:
`r1b1kb1r/ppp1pppp/2n5/q2P4/4pB2/2P1Q3/P3PPPP/R3KBNR b KQkq - 0 11`
with `g++ -O2`:
- 2,098,154 nodes searched in ~8 s ⇒ ~262 KN/s
- Iterative depth 8 reached within the time budget
- Best move stable across depths 1–8: `a5d5`

---

## Opening book

Polyglot reader implemented end-to-end:
- Loader (`init_book`, lines 741–767) reads `Titans.bin` (1.8 MB,
  **121,160 entries** confirmed at runtime).
- Lookup (`get_move_from_book`, lines 813–855) binary-searches the file by
  Zobrist key.
- Endianness handled by `decode_key` and `bigEndianToLittleEndian16`
  (lines 769–784).
- Move encoding/decoding including queen/rook/bishop/knight promotion
  codes (`get_polyglot_move_from_uci`, `get_uci_from_polyglot_move`,
  lines 270–291 and 786–811).
- Wired into game loop in `play()` at lines 910–925; falls back to
  alpha-beta when the position leaves the book.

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

### Honest reading of the 100% number

- The **26 SparkChess mate-in-2 puzzles** are the only non-trivial tactical
  evidence — middlegame positions with real defensive resources for the
  loser. The engine solves all of them at 2.5 s/move. This is the data
  point worth quoting on a resume.
- The **30 GEN positions** are easy K+Q-vs-K and K+R+R-vs-K endgames; any
  alpha-beta engine searching past depth 2 will solve them. They make
  the suite hit the "≥50 puzzles" target the resume claim implies, but
  they are not by themselves strong evidence of evaluation quality.
- 100% on this suite **does not generalize to arbitrary tactics**: the
  engine has no quiescence search, so puzzles requiring a deeper capture
  sequence to find the right move would not be reliably solved. The suite
  was deliberately bounded at mate-in-2.

---

## Resume-Ready Claims (verified by code and test output)

The following wordings are directly supported by what is in this repo
right now:

1. **"Built a C++ chess engine on top of a magic-bitboard move generator
   (Disservin chess-library v0.6.51), with a hand-tuned evaluation
   combining material values, piece-square tables, and phase-dependent
   king-safety tables for midgame and endgame."**
   Supported by `engine/engine.cpp` lines 23–66 (king tables), 115–239
   (PSQT + piece values), 305–322 (endgame phase trigger), 432–587
   (evaluation), plus `engine/chess.hpp` lines 636–780 (magic bitboards).

2. **"Designed an alpha-beta negamax search with iterative deepening,
   Zobrist-keyed transposition table, MVV-LVA capture ordering, and
   killer-move heuristic; solves 26 published mate-in-2 puzzles at 100 %
   accuracy with 2.5 s per move."**
   Supported by `engine/engine.cpp:596–737`, `tests/puzzles.txt`
   (SC.01–26), `tests/test_puzzles.py`, `tests/puzzle_results.txt`.

3. **"Integrated a Polyglot opening book (121,160 entries) with binary-
   search lookup and big-endian Zobrist decoding, falling back to search
   when the book is exhausted."**
   Supported by `engine.cpp:71–76, 270–291, 741–855, 910–925` and the
   `book_probe.cpp` output above.

---

## Still Requires Manual Verification

The Lichess result is **not** evidenced by anything in this repository.
Use `lichess/HOW_TO_VERIFY_LICHESS.md` to:

1. Build `engine/engine_uci` (`make`).
2. Install lichess-bot and configure with `lichess/config.example.yml`.
3. Challenge a bot whose current rating is in the 1400–1599 band.
4. Save the PGN to `lichess/games/` and record `[WhiteElo]`/`[BlackElo]`
   plus the game URL.
5. Commit the PGN.

Until that PGN is committed, **do not** keep the "defeated a 1500-rated
Lichess bot" wording on the resume. After it is committed, the supporting
artifact is the PGN file and the Lichess URL inside it — those are what
to point an interviewer at.
