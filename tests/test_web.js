// Tests the WebAssembly build from Node: `web/build.sh && node tests/test_web.js`.
// Needs engine/engine_uci (`make`) to compare against.

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");

const root = path.join(__dirname, "..");
const createStrategos = require(path.join(root, "web/dist", process.argv[2] || "strategos.js"));

function nativeSearch(fen, depth) {
  const out = execFileSync(path.join(root, "engine/engine_uci"), {
    input: `position fen ${fen}\ngo depth ${depth}\nquit\n`, encoding: "utf8" });
  return { best: out.match(/bestmove (\S+)/)[1], nodes: Number(out.trim().split("\n").at(-2).match(/nodes (\d+)/)[1]) };
}

createStrategos().then((engine) => {
  const call = (name, result, args = []) => engine.cwrap(name, result, args);
  const setPosition = call("set_position", "number", ["string", "string"]);
  const status = () => JSON.parse(call("status", "string")());
  const go = (ms, depth) => JSON.parse(call("go", "string", ["number", "number"])(ms, depth));
  const bookMove = call("book_move", "string");
  const newGame = call("new_game", null);
  const play = (fen, moves = "") => { assert.strictEqual(setPosition(fen, moves), 1); return status(); };

  // Same moves and node counts as the native build.
  for (const line of fs.readFileSync(path.join(root, "tests/puzzles.txt"), "utf8").split("\n")) {
    const fen = line.split("|")[0].trim();
    if (!line.includes("| SC.")) continue;
    newGame();
    play(fen);
    const web = go(0, 6), native = nativeSearch(fen, 6);
    assert.deepStrictEqual({ best: web.best, nodes: web.nodes }, native, fen);
  }

  // Rules.
  assert.strictEqual(play("").legal.length, 20);
  assert(play("", "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6").legal.includes("e1g1"), "castling offered");
  assert(play("", "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 e1g1").fen.startsWith("r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQ1RK1"));
  assert(play("", "e2e4 a7a6 e4e5 d7d5 e5d6").fen.startsWith("rnbqkbnr/1pp1pppp/p2P4/8/"), "en passant");
  const promotions = play("7k/P7/8/8/8/8/8/K7 w - - 0 1").legal.filter((m) => m.startsWith("a7a8"));
  assert.deepStrictEqual(promotions.sort(), ["a7a8b", "a7a8n", "a7a8q", "a7a8r"]);
  assert.strictEqual(play("", "f2f3 e7e5 g2g4 d8h4").result, "checkmate");
  assert.deepStrictEqual(status().history, ["f3", "e5", "g4", "Qh4#"]);
  assert.strictEqual(play("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1").result, "stalemate");
  assert.strictEqual(play("", "g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1 f6g8").result, "threefold repetition");
  const before = play("", "e2e4").fen;
  assert.strictEqual(setPosition("", "e2e5"), 0, "illegal move refused");
  assert.strictEqual(status().fen, before, "board unchanged after a refused move");

  // Scores are from White's side whoever is to move, and depths are reported.
  play("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
  assert.strictEqual(go(0, 4).mate, 1);
  play("r5k1/8/8/8/8/8/5PPP/6K1 b - - 0 1");
  assert.strictEqual(go(0, 4).mate, -1);
  const depths = [];
  engine.onDepth = (r) => depths.push(r.depth);
  play("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
  const start = Date.now(), timed = go(500, 32), spent = Date.now() - start;
  assert.deepStrictEqual(depths, depths.map((_, i) => i + 1));
  assert.strictEqual(depths.at(-1), timed.depth);
  assert(spent < 600, `asked for 500 ms, took ${spent}`);

  // On a game clock it stays inside its time, even with almost none left.
  for (const left of [1, 300, 6000]) {
    const from = Date.now();
    assert(JSON.parse(call("go_on_clock", "string", ["number"])(left)).best);
    assert(Date.now() - from < Math.max(100, left / 2), `${left} ms left`);
  }

  // Opening book.
  play("");
  assert.strictEqual(bookMove(), "", "no book loaded yet");
  const bytes = fs.readFileSync(path.join(root, "engine/Titans.bin"));
  const at = engine._malloc(bytes.length);
  engine.HEAPU8.set(bytes, at);
  assert.strictEqual(call("load_book", "number", ["number", "number"])(at, bytes.length), 1);
  engine._free(at);
  assert(status().legal.includes(bookMove()));

  console.log(`all web tests passed (500 ms search: depth ${timed.depth}, ${Math.round(timed.nodes / timed.ms)}k positions/s)`);
});
