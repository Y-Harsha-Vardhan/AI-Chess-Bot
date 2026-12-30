"""
Play a fixed number of rated games with lichess-bot, then stop.

    ~/lichess-bot/venv/bin/python lichess/play.py BOT_USERNAME --games 10

Counts games as they are saved to lichess/games. After the last one, or when
--minutes run out, lichess-bot is asked to stop; it finishes a running game first.
"""

import argparse
import signal
import subprocess
import sys
import time
from pathlib import Path

from results import read_games

HERE = Path(__file__).resolve().parent
LONGEST_GAME = 25 * 60  # seconds, with some room to spare


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("bot")
    parser.add_argument("--games", type=int, default=10)
    parser.add_argument("--minutes", type=float, help="start no new games after this long")
    parser.add_argument("--config", type=Path, default=HERE / "config.yml")
    parser.add_argument("--lichess-bot", type=Path, default=Path.home() / "lichess-bot")
    args = parser.parse_args()

    before = len(read_games(args.bot)[0])
    deadline = time.monotonic() + args.minutes * 60 if args.minutes else float("inf")
    played = 0
    # Its own session, so that Ctrl-C reaches it only through this script.
    bot = subprocess.Popen([sys.executable, "lichess-bot.py", "--config", str(args.config.resolve())],
                           cwd=args.lichess_bot, start_new_session=True)
    try:
        while bot.poll() is None and played < args.games and time.monotonic() < deadline:
            time.sleep(2)
            now = len(read_games(args.bot)[0]) - before
            if now != played:
                played = now
                print(f"### {played} of {args.games} games finished", flush=True)
    except KeyboardInterrupt:
        print("### stopping after the current game", flush=True)

    if bot.poll() is None:
        bot.send_signal(signal.SIGINT)
        try:
            bot.wait(LONGEST_GAME)
        except subprocess.TimeoutExpired:
            bot.terminate()
            bot.wait()
    played = len(read_games(args.bot)[0]) - before
    print(f"### done: {played} of {args.games} games finished", flush=True)
    sys.exit(0 if played else 1)


if __name__ == "__main__":
    main()
