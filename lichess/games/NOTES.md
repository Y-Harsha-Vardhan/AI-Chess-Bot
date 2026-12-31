These are all the games the account had played by 30 December 2026, in three sets.

1. **Five games against bots rated 1400-1599**, played on a laptop. The plan was 10; the
   set was cut to 5 while the fifth was being played, because the opponents were too weak
   to tell us much.
2. **Ten games against bots rated 1800-1999**, played on a GitHub Actions machine with a
   newer version that spends more of its clock.
3. **Ten games against bots rated 2000-2199**, played on a GitHub Actions machine after
   the clock rule was changed to save more time for long games.

The `speed-*.txt` files have the speed of those two machines.

The one loss in the second set was on time: a 130-move game with no time added per move, which Strategos
rated as slightly in its favour when its clock ran out.
The clock rule was changed afterwards; see `docs/DESIGN.md`. None of the eight losses in
the third set was on time; one of its two wins was, from a losing position. The draw was a repetition on move 12.

"Our rating" is provisional. It starts at 3000 for new bots and had not settled by the end,
so it says little about strength.
