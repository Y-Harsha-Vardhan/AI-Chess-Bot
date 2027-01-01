# Strategos on Lichess

45 rated games: 29 won, 4 drawn, 12 lost (69%). Opponents averaged 1999.

| Opponents rated | Games | Won | Drawn | Lost | Score |
|---|---:|---:|---:|---:|---:|
| 1400-1599 | 5 | 5 | 0 | 0 | 100% |
| 1800-1999 | 10 | 8 | 1 | 1 | 85% |
| 2000-2199 | 30 | 16 | 3 | 11 | 58% |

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

| Date (UTC) | Opponent | Their rating | Our rating | Played | Clock | Result | Ending | Game |
|---|---|---:|---:|---|---|---|---|---|
| 2026.12.30 07:54:21 | BertBot | 1464 | 3000 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/pgf9XDaA) |
| 2026.12.30 08:01:08 | RDTChessBot | 1596 | 3000 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/AXQFpoMe) |
| 2026.12.30 08:12:00 | zanak-bot | 1495 | 3000 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/H48CRyVm) |
| 2026.12.30 08:26:59 | xen-0 | 1474 | 3001 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/Wp2Pvi5R) |
| 2026.12.30 08:41:07 | kilochess16 | 1404 | 3001 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/T4XtVOhm) |
| 2026.12.30 09:19:21 | cannotcheckmateme | 1823 | 3001 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/9FkKC7Er) |
| 2026.12.30 09:29:45 | alex9347_engine | 1847 | 3003 | White | 600+0 | won | Normal | [link](https://lichess.org/game/F0cyIHCY) |
| 2026.12.30 09:39:29 | kilochess256 | 1804 | 3005 | Black | 600+0 | lost | Time forfeit | [link](https://lichess.org/game/4PpqO2iQ) |
| 2026.12.30 09:53:03 | JASS_B628 | 1944 | 2305 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/0KVB9YJQ) |
| 2026.12.30 09:56:53 | Klak_Engine | 1985 | 2020 | White | 600+0 | won | Normal | [link](https://lichess.org/game/07do6a7p) |
| 2026.12.30 10:09:46 | Walleye_Bot | 1998 | 2182 | White | 600+0 | won | Normal | [link](https://lichess.org/game/0CTV4i6z) |
| 2026.12.30 10:30:34 | kilochess256 | 1811 | 2249 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/Jkab4l9G) |
| 2026.12.30 10:37:20 | PulsePatzer | 1886 | 2269 | White | 600+0 | won | Normal | [link](https://lichess.org/game/UqOrgel8) |
| 2026.12.30 10:51:37 | JASS_B628 | 1945 | 2290 | White | 600+0 | won | Normal | [link](https://lichess.org/game/DfGhi9NY) |
| 2026.12.30 11:15:06 | NICE_BOT | 1885 | 2312 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/RZ0bApYd) |
| 2026.12.30 12:06:56 | maello_bot | 2084 | 2327 | White | 600+0 | lost | Normal | [link](https://lichess.org/game/jl0p5iFo) |
| 2026.12.30 12:23:03 | maello_bot | 2095 | 2205 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/VjmOvJFx) |
| 2026.12.30 12:42:41 | Goldfish-Engine | 2199 | 2125 | White | 600+0 | lost | Normal | [link](https://lichess.org/game/W9Mv5hKi) |
| 2026.12.30 12:55:20 | TomokoNN | 2187 | 2081 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/SzE6gZI0) |
| 2026.12.30 13:16:56 | ratsu-bot | 2184 | 2145 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/k45yTHXA) |
| 2026.12.30 13:37:52 | ratsu-bot | 2189 | 2109 | Black | 600+0 | won | Time forfeit | [link](https://lichess.org/game/cg34shnm) |
| 2026.12.30 14:01:43 | Ptit-biscuit | 2194 | 2157 | White | 600+0 | lost | Normal | [link](https://lichess.org/game/HUhwuRgB) |
| 2026.12.30 14:15:38 | AetherBot | 2128 | 2126 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/RN5MrP6x) |
| 2026.12.30 14:35:51 | darwin-chess-bot | 2198 | 2096 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/S67cmJMU) |
| 2026.12.30 14:54:54 | myChessJava | 2121 | 2076 | White | 600+0 | lost | Normal | [link](https://lichess.org/game/DoBpviir) |
| 2026.12.31 16:01:36 | kern-0 | 2055 | 2052 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/LYsLLWfB) |
| 2026.12.31 16:21:34 | AetherBot | 2123 | 2053 | White | 600+0 | lost | Normal | [link](https://lichess.org/game/8mU6BcQL) |
| 2026.12.31 16:40:38 | Moteur441 | 2020 | 2034 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/LaGVgrNx) |
| 2026.12.31 17:00:08 | kopyto_dev | 2098 | 2056 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/PsJPRyZI) |
| 2026.12.31 17:19:33 | kern-0 | 2060 | 2039 | White | 600+0 | won | Normal | [link](https://lichess.org/game/GOLnBEZ8) |
| 2026.12.31 17:36:09 | Tente-V2 | 2067 | 2059 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/szPg5ipS) |
| 2026.12.31 17:53:33 | devchessplayer-bot | 2087 | 2060 | White | 600+0 | won | Normal | [link](https://lichess.org/game/gY3n7srJ) |
| 2026.12.31 18:16:27 | kopyto_dev | 2101 | 2079 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/ecjOcevW) |
| 2026.12.31 18:34:34 | willi-bot | 2052 | 2098 | White | 600+0 | won | Normal | [link](https://lichess.org/game/e1WmdhM9) |
| 2026.12.31 18:45:55 | Athena-ChessBot | 2129 | 2111 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/8gwrJ61Z) |
| 2026.12.31 19:10:15 | Laoch-VI | 2198 | 2128 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/IiySUnE3) |
| 2026.12.31 19:28:22 | philidor-142M | 2162 | 2132 | White | 600+0 | won | Normal | [link](https://lichess.org/game/WxH2n5I4) |
| 2026.12.31 19:39:07 | maello_bot | 2091 | 2147 | White | 600+0 | won | Normal | [link](https://lichess.org/game/1b9m6M8G) |
| 2026.12.31 19:54:19 | Athena-ChessBot | 2123 | 2158 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/mxk3QF0Q) |
| 2026.12.31 20:13:17 | Athena-ChessBot | 2117 | 2170 | White | 600+0 | won | Normal | [link](https://lichess.org/game/B9hCdySi) |
| 2026.12.31 20:33:49 | kopyto_dev | 2081 | 2181 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/dqPwsTh8) |
| 2026.12.31 20:51:21 | ArsBot | 2183 | 2190 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/gvowejxY) |
| 2026.12.31 21:28:26 | stickshark99 | 2135 | 2179 | White | 600+0 | won | Normal | [link](https://lichess.org/game/187nIoCM) |
| 2026.12.31 21:43:50 | maello_bot | 2084 | 2188 | White | 600+0 | won | Normal | [link](https://lichess.org/game/ZllGfmPf) |
| 2026.12.31 21:52:43 | kern-0 | 2054 | 2196 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/yS73c5Jn) |
