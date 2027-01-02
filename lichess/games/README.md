# Strategos on Lichess

95 rated games: 64 won, 18 drawn, 13 lost (77%). Opponents averaged 2167.

| Opponents rated | Games | Won | Drawn | Lost | Score |
|---|---:|---:|---:|---:|---:|
| 1400-1599 | 5 | 5 | 0 | 0 | 100% |
| 1800-1999 | 10 | 8 | 1 | 1 | 85% |
| 2000-2199 | 30 | 16 | 3 | 11 | 58% |
| 2200-2399 | 37 | 29 | 8 | 0 | 89% |
| 2400-2599 | 13 | 6 | 6 | 1 | 69% |

These are all the games the account had played by 2 January 2027, in six sets. The first
three were played by generation 1 and the others by generations 2, 3 and 4, so the table above
mixes four versions. Against bots rated 2000-2199, ten games each:

| Version | Won | Drawn | Lost | Score |
|---|---:|---:|---:|---:|
| Generation 1 | 2 | 0 | 8 | 20% |
| Generation 2 (`gen-2`) | 6 | 2 | 2 | 70% |
| Generation 3 (`gen-3`) | 8 | 1 | 1 | 85% |

Generation 4 (`gen-4`) played 50 games against stronger bots, rated 2200-2499:

| Opponents rated | Won | Drawn | Lost | Score |
|---|---:|---:|---:|---:|
| 2200-2299 | 22 | 2 | 0 | 96% |
| 2300-2399 | 7 | 6 | 0 | 77% |
| 2400-2499 | 6 | 6 | 1 | 69% |
| **All, averaging 2317** | **35** | **14** | **1** | **84%** |

That is a performance of about 2600 on Lichess's bot scale (95% range 2530 to 2720). Two of
the wins were on time.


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
6. **Fifty games against bots rated 2200-2499**, played by generation 4 on GitHub Actions,
   in five linked jobs of ten.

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
| 2027.01.01 04:44:50 | JongsungKim | 2313 | 2203 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/cm59Z3Z1) |
| 2027.01.01 05:06:05 | RastaHippo | 2306 | 2218 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/CxvwgeHJ) |
| 2027.01.01 05:22:56 | Karpsen | 2203 | 2231 | White | 600+0 | won | Normal | [link](https://lichess.org/game/6PpnSph4) |
| 2027.01.01 05:40:29 | Laoch-VI | 2227 | 2240 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/0HRPRY6c) |
| 2027.01.01 06:00:07 | LingyunChess | 2483 | 2250 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/eNNysPI3) |
| 2027.01.01 06:12:44 | aposeij | 2292 | 2255 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/8hUKpSEu) |
| 2027.01.01 06:35:11 | thunfisch-bot | 2283 | 2266 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/2epDAHwo) |
| 2027.01.01 06:54:01 | octarine-bot | 2411 | 2276 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/lw6DB2VD) |
| 2027.01.01 07:14:57 | darwin-chess-bot | 2214 | 2280 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/eloH7qgo) |
| 2027.01.01 07:37:30 | VnamebotV1 | 2414 | 2287 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/OZkNf07J) |
| 2027.01.01 07:57:08 | TomokoNN | 2263 | 2290 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/S8yxD00v) |
| 2027.01.01 08:09:46 | VidBot | 2300 | 2290 | White | 600+0 | won | Normal | [link](https://lichess.org/game/nZZo3DV7) |
| 2027.01.01 08:25:03 | halcyonbot | 2209 | 2298 | White | 600+0 | won | Normal | [link](https://lichess.org/game/u8OAnuEH) |
| 2027.01.01 08:43:24 | PonderBot | 2288 | 2304 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/he1yXsJD) |
| 2027.01.01 08:49:36 | octarine-bot | 2411 | 2304 | White | 600+0 | won | Normal | [link](https://lichess.org/game/eqqAw1mq) |
| 2027.01.01 09:10:39 | thunfisch-bot | 2277 | 2313 | White | 600+0 | won | Normal | [link](https://lichess.org/game/Ve9GuSLd) |
| 2027.01.01 09:28:39 | VnamebotV1 | 2410 | 2320 | White | 600+0 | won | Time forfeit | [link](https://lichess.org/game/0BKYybIl) |
| 2027.01.01 09:50:35 | aposeij | 2288 | 2329 | White | 600+0 | won | Normal | [link](https://lichess.org/game/ELDMV6I2) |
| 2027.01.01 10:03:41 | ben-bot | 2428 | 2335 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/xQEI6Rn9) |
| 2027.01.01 10:21:07 | Goldfish-Engine | 2204 | 2345 | White | 600+0 | won | Normal | [link](https://lichess.org/game/EW5yiSik) |
| 2027.01.01 10:30:42 | sxphia | 2477 | 2349 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/A3zlGwYI) |
| 2027.01.01 10:44:09 | RavenEngine | 2280 | 2351 | White | 600+0 | won | Normal | [link](https://lichess.org/game/IhkDcWKl) |
| 2027.01.01 11:01:55 | Laoch-VI | 2223 | 2356 | White | 600+0 | won | Normal | [link](https://lichess.org/game/y9jfdCdx) |
| 2027.01.01 11:19:13 | FlippersTheSeal | 2381 | 2360 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/FuKnSuoB) |
| 2027.01.01 11:34:24 | Blobfish-Bot | 2431 | 2360 | Black | 600+0 | won | Time forfeit | [link](https://lichess.org/game/s7grcUZD) |
| 2027.01.01 11:55:13 | PonderBot | 2290 | 2368 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/rLpNj4XO) |
| 2027.01.01 12:01:53 | halcyonbot | 2203 | 2374 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/hcJ8dqfv) |
| 2027.01.01 12:19:11 | halcyonbot | 2204 | 2377 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/NZrM3USj) |
| 2027.01.01 12:32:16 | TomokoNN | 2265 | 2381 | White | 600+0 | won | Normal | [link](https://lichess.org/game/Nl1jIuxH) |
| 2027.01.01 12:50:37 | FlippersTheSeal | 2381 | 2385 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/PZVsQkex) |
| 2027.01.01 13:08:45 | ben-bot | 2421 | 2385 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/szdoFbWA) |
| 2027.01.01 13:30:57 | Laoch-VI | 2230 | 2385 | White | 600+0 | won | Normal | [link](https://lichess.org/game/GUL57Gqo) |
| 2027.01.01 13:54:06 | debzero | 2333 | 2389 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/bptx7p4p) |
| 2027.01.01 14:15:22 | halcyonbot | 2203 | 2388 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/aFoNr7at) |
| 2027.01.01 14:38:17 | mate1-bot | 2357 | 2391 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/BnQkNw4u) |
| 2027.01.01 14:54:46 | Tomasdfgh | 2317 | 2390 | White | 600+0 | won | Normal | [link](https://lichess.org/game/mAUuQOCk) |
| 2027.01.01 15:08:20 | aposeij | 2284 | 2395 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/Gbp3wU9z) |
| 2027.01.01 15:27:44 | aposeij | 2279 | 2399 | White | 600+0 | won | Normal | [link](https://lichess.org/game/Wz3jwzts) |
| 2027.01.01 15:44:13 | sxphia | 2476 | 2402 | Black | 600+0 | lost | Normal | [link](https://lichess.org/game/stqcHj94) |
| 2027.01.01 16:07:42 | likeawizard-bot | 2466 | 2398 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/7Lsayswg) |
| 2027.01.01 16:30:59 | Tomasdfgh | 2317 | 2405 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/4Ou4HxPY) |
| 2027.01.01 16:43:15 | darwin-chess-bot | 2206 | 2410 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/qLD82xxT) |
| 2027.01.01 17:02:25 | Traductus_Chess_Bot | 2315 | 2413 | Black | 600+0 | drew | Normal | [link](https://lichess.org/game/ARJuethQ) |
| 2027.01.01 17:18:26 | Goldfish-Engine | 2214 | 2411 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/XBCTr7mj) |
| 2027.01.01 17:30:35 | GNUPassant | 2337 | 2414 | Black | 600+0 | won | Normal | [link](https://lichess.org/game/cAN8LNu6) |
| 2027.01.01 17:46:57 | bot64jaques | 2384 | 2419 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/a6Ub3GiP) |
| 2027.01.01 18:12:04 | chiral_ebt | 2430 | 2418 | White | 600+0 | won | Normal | [link](https://lichess.org/game/rkjdlR36) |
| 2027.01.01 18:31:42 | JongsungKim | 2304 | 2424 | White | 600+0 | won | Normal | [link](https://lichess.org/game/svz6egBp) |
| 2027.01.01 18:49:56 | Karpsen | 2200 | 2428 | White | 600+0 | won | Normal | [link](https://lichess.org/game/cusVSgL4) |
| 2027.01.01 19:01:58 | Blobfish-Bot | 2428 | 2430 | White | 600+0 | drew | Normal | [link](https://lichess.org/game/Bb5KkrH9) |
