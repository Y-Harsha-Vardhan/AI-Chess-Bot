# Testing Strategos on Lichess

Results so far are in [`games/README.md`](games/README.md). This is how they were
played, and how to play more.

**The test:** 10 rated 10-minute games against bots rated 1800-1999 at the time.
The first set, already played, was against bots rated 1400-1599.
The number is fixed in advance and every finished game counts, so one lucky win
cannot pass for a result.

## Set up once

1. Build the engine: `make`.
2. Install lichess-bot:

   ```bash
   git clone https://github.com/lichess-bot-devs/lichess-bot.git ~/lichess-bot
   cd ~/lichess-bot
   python3 -m venv venv && ./venv/bin/pip install -r requirements.txt
   ```

3. Sign up at https://lichess.org/signup with a **new** username that has never
   played a game. Becoming a bot account is permanent.
4. While signed in to that account, create a token at
   https://lichess.org/account/oauth/token with only the `bot:play` permission.
5. Copy `lichess/config.example.yml` to `lichess/config.yml`, replace
   `/path/to/AI-Chess-Bot`, and paste the token. Git ignores this file. Anyone who
   has the token can play as the account, so never share or commit it.

## Play

From `~/lichess-bot`:

```bash
# First run only: -u turns the account into a bot account, permanently.
./venv/bin/python lichess-bot.py -u --config "/path/to/AI-Chess-Bot/lichess/config.yml"

# After that:
./venv/bin/python lichess-bot.py --config "/path/to/AI-Chess-Bot/lichess/config.yml"
```

That plays until stopped. To play a fixed number of games and then stop:

```bash
~/lichess-bot/venv/bin/python lichess/play.py BOT_USERNAME --games 10
```

It finds and challenges opponents by itself, one game at a time. Many bots decline,
so the first game can take a few minutes to start. Ctrl-C lets a running game finish
first. Keep the computer awake.

### From GitHub instead

`.github/workflows/lichess-match.yml` runs the same test on GitHub's machines:

1. Repository **Settings > Secrets and variables > Actions**: add a secret named
   `LICHESS_TOKEN` with the bot's token.
2. **Actions > Lichess match > Run workflow.**

The results table appears on the run's page, with the games as a download. GitHub's
machines differ in speed, so each run records its own in `speed.txt`. Choose the
opponents' ratings when starting the run. Do not run it while the same account is
playing from your computer.

## Record

Every game is saved to `lichess/games/`. Then:

```bash
python3 lichess/results.py BOT_USERNAME
```

This writes `lichess/games/README.md` with each opponent's rating, the result and a
link to the game. Commit it together with the PGN files.

## Honesty rules

- Keep every finished rated game, losses included.
- Quote ratings from the PGN headers, not from memory.
- State the score over all games ("7 of 10 against 1800-1999 bots"), not only the
  best win. If the result is worse than the claim, change the claim.

## Known limits

- Strategos does not think on the opponent's time, so `ponder` is off.
- lichess-bot plays the book moves from `Titans.bin`; the UCI engine itself does not
  use the book.
