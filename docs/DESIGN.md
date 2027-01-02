# How Strategos works

All of the engine is in `engine/engine.cpp`, in five sections. `engine_uci.cpp`
and `book_probe.cpp` are thin programs around it. Move generation comes from
`chess.hpp`; everything described here is Strategos's own code.

## Evaluation

Since generation 4 the search scores positions with a small neural network, in
`NetworkScorer`:

- **Inputs:** 768 switches, one for each piece type, colour and square.
- **Hidden layer:** 128 sums, worked out twice with the same weights: once as seen by the
  side to move and once by the other side. Each is limited to 0-1 and squared.
- **Output:** one number, scaled to centipawns.
- **Speed:** a move changes only a few inputs, so the sums are updated instead of worked out
  again. Weights are whole numbers, kept in the generated file `engine/network.hpp`.

It learned from the engine's own games; see "Generation 4" below. The evaluation written by
hand, `evaluate`, is described in the rest of this section. It is no longer used in play, but
it produced the games the network learned from, and the trainer compares against it.
It returns centipawns for the side to move.

- **Material:** pawn 100, knight 300, bishop 320, rook 500, queen 900.
- **Square profiles:** instead of a 64-number table per piece, each piece has a
  short profile: a bonus per rank, a bonus per distance from the middle files,
  and a pull towards the centre. The full tables are computed at compile time.
  A profile is 13 numbers, so it can still be read and explained.
- **King safety:** enemy pieces attacking the squares around the king and how many do,
  the pawns sheltering it, enemy pawns advancing on it, and files by it with no pawns.
- **Passed pawns:** by rank, more if the square in front is empty, and by how far each
  king is from that square.
- **Mobility:** by how many squares a piece can go to that are not its own side's or
  guarded by an enemy pawn.
- **Smaller terms:** isolated, doubled and guarded pawns, pawns attacking pieces, the
  bishop pair, rooks on open files, and having the move.
- **Tapering:** every positional term has a middlegame and an endgame value,
  blended by the material left. The king's profile is the clearest case: stay
  castled in the middlegame, walk to the centre in the endgame.

The numbers were not typed in by hand; see "Generation 3" below. The features are
described once, in `describe_pawns_and_king` and `describe_pieces`, and both the engine and
the tuner read them there, so what is tuned is what is played. The first of the two depends
only on pawns and kings, which seldom move, so `ScoreCache` remembers its result, along
with the whole score of recent positions.

Black uses White's tables through a vertical flip, so the two sides cannot
drift apart. A unit test checks this on mirrored positions.

## Search

`Searcher` runs negamax alpha-beta inside iterative deepening.

- **Time limit:** the clock is read every 1,024 positions. When time runs out the
  best move so far is played. The last depth's best move is always searched first,
  so an unfinished depth can only confirm it or find a better one.
  Depth 1 always finishes, so there is always a move.
- **Game clock:** a move's share is 1/40 of the time left, less what the
  connection costs per move (`Move Overhead`). No new depth starts once
  60% of the share is gone, since it would rarely finish, but a depth already under
  way may run to three times the share. No move may use more than half the clock.
- **Quiescence search:** at depth 0 the search keeps playing captures until the
  position is quiet, so a piece is not counted as won when it can be taken
  straight back. The side to move may decline every capture, unless it is in
  check; then all its moves are searched.
  Captures that lose material once every recapture is counted are skipped.
- **Null-window search:** after the first move, the others are only asked whether
  they are better, which is cheaper than an exact score. One that is gets searched again.
- **Aspiration windows:** from depth 5 the search expects a score within 25
  centipawns of the last depth's, and widens the range if it is wrong.
- **Pruning near the horizon:** with six plies or fewer left, a side far enough ahead
  is taken to stay ahead. With four or fewer, quiet moves that come very late or are too
  far behind to catch up are skipped, but never a check, since it might be mate.
- **Null-move pruning:** if a side could pass its turn and still be too well off
  for the opponent to allow the position, the line is cut short. This fails in
  zugzwang, where any move loses but passing would hold, so it is not used in
  check or with fewer than two pieces besides king and pawns.
- **Late move reductions:** good ordering puts the best move early, so later quiet
  moves get a shallower search first, and a full one only if they beat alpha. The reduction
  grows with the depth and the move number, and shrinks for moves with a good history.
- **Improving:** if the side to move stands no better than at its last turn, late moves are
  reduced more and skipped sooner.
- **Singular moves:** if every other move falls well short of the remembered best one, the
  position depends on that move, so it is searched one ply deeper. If others are good enough
  too, the line is cut short.
- **Hash table:** 2^20 slots of 16 bytes, 16 MB in total, fixed. An entry is kept
  only if it is a deeper result for the same position from the current search.
- **Move ordering:** hash move, captures (most valuable victim, then least
  valuable attacker), two killer moves per ply, quiet moves by how often they have
  caused cutoffs, in general and as a reply to the move just played (history), then captures
  that lose material. Moves are picked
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
| Engine at that point against the old engine | 200 | 99.0% | +798 (+679 to +1200) |
| Pawn and file terms together, against none | 200 | 42.2% | −54 (−102 to −8) |
| Passed pawns only (halved values), against none | 300 | 46.0% | −28 (−65 to +9) |
| Isolated pawns only, against none | 300 | 45.7% | −30 (−67 to +6) |
| Open files only, against none | 300 | 45.8% | −29 (−67 to +8) |
| Game clock rule, against an even split cut off mid-depth | 200 | 67.0% | +123 (+81 to +169) |
| Planning for 40 more moves and the network delay, against 30 and no delay | 400 | 54.9% | +34 (+4 to +64) |

### Generation 2: searching deeper

Ten search ideas were written behind switches, then each was switched off and played
against the version with all ten. A minus means the idea was worth having. The null-window
match had 400 games at 20 ms a move on a laptop; the rest had 1,200 at 50 ms on GitHub
Actions (`.github/workflows/selfplay.yml`), where the engine scored 48.3% against itself
(-28 to +5 Elo).

| Switched off | Score | Elo (95% range) | Kept |
|---|---:|---|---|
| History ordering | 25.0% | −191 (−211 to −172) | yes |
| Pruning near the horizon | 26.2% | −180 (−199 to −162) | yes |
| Skipping losing captures | 39.7% | −73 (−90 to −56) | yes |
| Null-window search | 41.8% | −58 (−88 to −28) | yes |
| Aspiration windows | 43.3% | −47 (−64 to −30) | yes |
| Best move of an unfinished depth | 47.7% | −16 (−32 to 0) | yes, after the retest below |
| Hash table in quiescence | 49.5% | −3 (−20 to +13) | no |
| Searching one ply deeper after a check | 51.1% | +8 (−9 to +24) | no |
| Larger late move reductions | 51.1% | +8 (−8 to +24) | no |
| Larger null-move reduction | 53.8% | +26 (+10 to +42) | no |

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| The six kept ideas against all ten | 1,200 | 51.1% | +8 (−9 to +24) |
| Retest: six ideas without the unfinished depth's move, against with it | 2,400 | 47.2% | −20 (−31 to −8) |
| Doing less wasted work (49% more positions a second), against before | 2,400 | 59.3% | +65 (+54 to +77) |
| **Generation 2 against Generation 1** | 1,200 | 86.7% | +326 (+303 to +351) |

Self-play between close relatives exaggerates gains, so this is not +326 on Lichess.
There, against bots rated 2000-2199, generation 1 scored 2/10 and generation 2 scored 7/10.

### Generation 3: understanding positions

About five of generation 1's nine Lichess losses came from an exposed king and two from
passed pawns, so those terms were added, with mobility and pawn structure. Their numbers
come from data:

1. `tune/generate.cpp` played 180,000 fast games of generation 2 against itself on GitHub
   Actions and saved 2.03 million different calm positions with who won.
2. `tune/tune.cpp` moved 408 numbers, the profiles included, to predict those results
   better. The mean squared error on positions held back fell from 0.1307 to 0.1233.
3. `tune/apply.py` put the numbers into the engine.

Each group was then switched off, without tuning the rest again, so these figures probably
flatter the terms a little (1,050 games each):

| Switched off | Score | Elo (95% range) | Kept |
|---|---:|---|---|
| King safety | 38.1% | −84 (−103 to −66) | yes |
| Passed pawns | 39.3% | −75 (−94 to −57) | yes |
| Mobility | 40.0% | −70 (−87 to −53) | yes |
| Pawn structure | 42.3% | −54 (−71 to −37) | yes |
| Bishop pair, rook files, pawn threats | 44.6% | −38 (−55 to −21) | yes |

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| Remembering scores and faster bit counting, against before | 1,200 | 53.9% | +27 (+11 to +43) |
| Tuning again on 2.16 million positions from generation 3's games, against the first tuning | 2,400 | 49.7% | −2 (−14 to +9), not kept |
| **Generation 3 against generation 2** | 2,400 | 88.0% | +345 (+328 to +365) |
| The same with 200 ms a move | 840 | 89.5% | +373 (+342 to +408) |

As before, self-play exaggerates: this is not +345 on Lichess. There, generation 3 scored
8.5/10 against bots rated 2000-2199, after 2/10 and 7/10 for the first two generations.

### Generation 4: a neural network

1. Generation 3 played about 2.3 million fast games against itself on GitHub Actions, and
   36.4 million different positions were kept, each with who won and the search's score.
2. `nnue/train.py` trained five networks for five hours each on GitHub's ordinary
   processors. They differ in size and in how much they learn from who won, as against the
   search's score.
3. Each played 1,050 games against generation 3 at 50 ms a move:

| Hidden sums | Learns from who won | Score | Elo (95% range) |
|---:|---:|---:|---|
| 64 | 30% | 87.6% | +339 (+314 to +367) |
| 128 | 30% | 85.9% | +313 (+289 to +340) |
| 256 | 30% | 87.8% | +342 (+318 to +370) |
| 128 | not at all | 83.2% | +278 (+256 to +303) |
| **128** | **60%** | 86.8% | +327 (+303 to +355) |

Those are too close to choose from, so the best three played each other at 200 ms a move:

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| 128 (60%) against 64 | 1,300 | 54.7% | +32 (+19 to +46) |
| 128 (60%) against 256 | 1,300 | 51.2% | +9 (−5 to +23) |
| 256 against 64 | 1,300 | 53.8% | +27 (+13 to +41) |

The second is a tie within the margin of error. 128 was chosen because it is half the
size and faster. The larger one saw its data only 13 times in the five hours, against 26,
so it may have more to give.

The first collection of positions was wasteful: the engine always answers a position the
same way, and with two random opening moves about half the games started alike. Four random
moves make 98% of the openings different.

On Lichess, generation 4 scored 42/50 (35 wins, 14 draws, 1 loss) against bots rated
2200-2499, a performance of about 2600 (95% range 2530 to 2720) on Lichess's bot scale.

### Generation 4.1: retuning the search for the network

The search still had the settings chosen for generation 2's evaluation. Each idea was added
alone and played 1,500 games at 50 ms a move against generation 4:

| Added | Score | Elo (95% range) | Kept |
|---|---:|---|---|
| Singular move one ply deeper | 58.3% | +58 (+45 to +71) | yes |
| History of replies | 53.6% | +25 (+12 to +38) | yes |
| Improving | 52.7% | +19 (+6 to +32) | yes |
| Reductions that grow with depth and move number | 52.4% | +16 (+3 to +30) | yes |
| One ply deeper after a check | 51.7% | +12 (−1 to +25) | no, see below |
| Deeper null move | 51.1% | +7 (−6 to +20) | no, see below |
| Futility margin 60 instead of 80 | 50.5% | +4 (−9 to +17) | no |
| One ply shallower without a remembered move | 50.1% | +1 (−13 to +14) | no |
| Skipping small captures | 49.2% | −6 (−19 to +8) | no |
| Futility margin 110 | 47.7% | −16 (−29 to −3) | no |
| Skipping losing captures near the horizon | 47.6% | −17 (−30 to −4) | no |

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| The four kept ideas together against generation 4 | 1,800 | 67.3% | +125 (+113 to +138) |
| The same with 200 ms a move | 1,200 | 69.4% | +142 (+128 to +157) |
| Adding one ply deeper after a check, against the four | 2,100 | 47.6% | −17 (−27 to −6) |
| Adding deeper null move, against the four | 2,100 | 51.3% | +9 (−2 to +20) |
| The four without growing reductions, against the four | 1,800 | 45.7% | −30 (−42 to −18) |
| The four without improving, against the four | 1,800 | 45.3% | −33 (−44 to −21) |

The ideas were picked because they scored well, which flatters them, so the finished version
was played again on new openings:

| Match | Games | Score | Elo (95% range) |
|---|---:|---:|---|
| **Generation 4.1 against generation 4** | 2,100 | 64.8% | +106 (+95 to +118) |
| The same with 200 ms a move | 1,200 | 66.6% | +120 (+106 to +134) |
| Generation 4.1 against generation 3, 200 ms a move | 1,000 | 93.8% | +472 (+440 to +510) |

### Evaluation terms that did not help at first

From the first table: passed-pawn, isolated-pawn and open-file terms were written, tested and
removed. Those tests predate quiescence search and used numbers picked by hand. With tuned
numbers the same ideas won in generation 3. Skipping small captures was removed for the same reason: it did not win.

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
- The evaluation is a sum of separate terms, so it cannot see how they combine.
- A search cannot be interrupted: UCI `stop` is ignored until it finishes.
