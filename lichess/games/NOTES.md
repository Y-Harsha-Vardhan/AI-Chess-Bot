These are all the games the account had played by 1 January 2027, in five sets. The first
three were played by generation 1 and the others by generations 2 and 3, so the table above
mixes three versions. Against bots rated 2000-2199, ten games each:

| Version | Won | Drawn | Lost | Score |
|---|---:|---:|---:|---:|
| Generation 1 | 2 | 0 | 8 | 20% |
| Generation 2 (`gen-2`) | 6 | 2 | 2 | 70% |
| Generation 3 (`gen-3`) | 8 | 1 | 1 | 85% |


1. **Five games against bots rated 1400-1599**, played on a laptop. The plan was 10; the
   set was cut to 5 while the fifth was being played, because the opponents were too weak
   to tell us much.
2. **Ten games against bots rated 1800-1999**, played on a GitHub Actions machine with a
   newer version that spends more of its clock.
3. **Ten games against bots rated 2000-2199**, played on a GitHub Actions machine after
   the clock rule was changed to save more time for long games.
4. **Ten games against bots rated 2000-2199**, played by generation 2 on a GitHub Actions
   machine. An eleventh was cancelled because the opponent never moved.
5. **Ten games against bots rated 2000-2199**, played by generation 3 on a GitHub Actions
   machine.

The `speed-*.txt` files have the speed of the GitHub machines.

The one loss in the second set was on time: a 130-move game with no time added per move, which Strategos
rated as slightly in its favour when its clock ran out.
The clock rule was changed afterwards; see `docs/DESIGN.md`. None of the eight losses in
the third set was on time; one of its two wins was, from a losing position. The draw was a repetition on move 12.

"Our rating" is provisional. It starts at 3000 for new bots and had not settled by the end,
so it says little about strength.
