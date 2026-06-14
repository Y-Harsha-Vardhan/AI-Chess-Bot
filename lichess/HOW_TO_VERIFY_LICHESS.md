# Running Strategos on Lichess

The "successfully defeating a 1500-rated Lichess bot" resume claim is **not
yet supported** by any artifact in this repository. This document is the
exact procedure to make it supportable.

## Prerequisites

- `engine/engine_uci` is built (`make` from the repo root).
- A Lichess **BOT account** — regular accounts cannot connect via bot API.
  Sign up at https://lichess.org/signup with a **fresh** username that
  has never played a game, then upgrade with:

  ```bash
  curl -d '' https://lichess.org/api/bot/account/upgrade \
       -H "Authorization: Bearer YOUR_TOKEN"
  ```

  The token must have the `bot:play` scope; create it at
  https://lichess.org/account/oauth/token.

- `lichess-bot` cloned somewhere on disk:

  ```bash
  git clone https://github.com/lichess-bot-devs/lichess-bot.git
  cd lichess-bot
  python3 -m venv venv && source venv/bin/activate
  pip install -r requirements.txt
  ```

## Configure lichess-bot for Strategos

From the repo root:

```bash
cp lichess/config.example.yml lichess/config.yml
```

Edit `lichess/config.yml`:

- Paste your token into `token:` — never commit this file
  (it is git-ignored).
- Set `engine.dir` and `engine.working_dir` to the absolute path of this
  repo's `engine/` directory.

Run lichess-bot from inside its checkout, pointing at this config:

```bash
cd path/to/lichess-bot
python3 lichess-bot.py --config /abs/path/to/this/repo/lichess/config.yml
```

`engine_uci` will be spawned with the Lichess clock fed through standard
UCI `go wtime/btime/winc/binc` commands. The wrapper converts those into
an internal per-move budget; you do not need to set `movetime` manually.

## Challenge a rated 1500 bot

While lichess-bot is running:

1. Browse https://lichess.org/player/bots.
2. Find a bot whose **current rating is in the 1400–1599 band**. Ratings
   drift, so confirm the number at challenge time, not from memory.
3. Click the bot's profile → Challenge → select rated, pick a time control
   (10+0 is safe; bullet may starve the engine's search), send.

The Strategos bot account will auto-accept (per `accept_bot: true` in
`config.yml`) and the game starts.

## Record the result

After the game finishes, on the Lichess game page:

1. Click the share menu → Download PGN.
2. Save to `lichess/games/<opponent>_<YYYY-MM-DD>.pgn` in this repo.
3. Append a block to `lichess/games/README.md` (create if absent):

   ```
   ### vs <opponent_username>
   - Opponent rating at game time: <number from Lichess profile>
   - Time control: <e.g. 10+0 rated>
   - Date: <YYYY-MM-DD>
   - Result for Strategos: <1-0 / 0-1 / 1/2-1/2>
   - Lichess URL: https://lichess.org/<game_id>
   - PGN: lichess/games/<opponent>_<YYYY-MM-DD>.pgn
   ```

4. Commit the PGN and the metadata. The PGN's `[WhiteElo]`/`[BlackElo]`
   tags and `[Site]` URL are the authoritative evidence — an interviewer
   can open the URL and replay the game move by move.

## Honesty rules

- Do not fabricate a PGN or paste a self-play game.
- Do not cite a casual (unrated) game as a rating-anchored win.
- Do not paraphrase the opponent's rating — quote the exact value from
  the PGN tags.
- If you only beat a sub-1500 bot, rewrite the resume claim to match the
  rating in the PGN.

## What is intentionally NOT implemented

- **Pondering.** `engine_uci` does not search during the opponent's
  thinking time. `config.example.yml` sets `ponder: false` accordingly.
- **Quiescence search.** The engine evaluates statically at the leaf, so
  it can blunder in sharp tactics where a stand-pat eval is misleading.
  This is the most likely failure mode against a stronger opponent.
- **Polyglot book inside UCI mode.** The book reader in `engine.cpp` only
  fires from the interactive CLI loop. On Lichess, `config.example.yml`
  asks lichess-bot to supply book moves from `Titans.bin` directly; the
  engine receives the first out-of-book position via `position fen ...`
  and takes over from there.
