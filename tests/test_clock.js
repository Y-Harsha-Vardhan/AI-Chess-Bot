// Tests web/clock.js with a fake time source: `node tests/test_clock.js`.

const assert = require("assert");
const ChessClock = require("../web/clock.js");

let time = 1000;
const clock = new ChessClock(60000, () => time);
time += 5000;
assert.strictEqual(clock.remaining("w"), 60000, "nothing runs before the start");

clock.run("w");
time += 3000;
assert.strictEqual(clock.remaining("w"), 57000);
assert.strictEqual(clock.remaining("b"), 60000);
clock.run("b");
time += 10000;
assert.deepStrictEqual([clock.remaining("w"), clock.remaining("b")], [57000, 50000]);
clock.run(null);
time += 99999;
assert.deepStrictEqual([clock.remaining("w"), clock.remaining("b")], [57000, 50000], "stopped");
clock.run("w");
time += 60000;
assert.strictEqual(clock.remaining("w"), 0, "never negative");

// The engine never plans to use more than it has, down to the last moment.
const long = new ChessClock(180000, () => time);
long.run("b");
for (let move = 0; move < 150; move++) {
  const budget = long.budget("b");
  assert(budget >= 20 && budget < long.remaining("b"), `move ${move}`);
  time += budget;
}
assert(long.remaining("b") > 0);

for (const [ms, text] of [[300000, "5:00"], [299001, "5:00"], [299000, "4:59"], [61000, "1:01"], [20000, "0:20"],
  [19950, "0:20.0"], [9400, "0:09.4"], [1, "0:00.1"], [0, "0:00.0"]]) assert.strictEqual(ChessClock.format(ms), text);

const fen = "4k1n1/8/8/8/8/8/4P3/4K3 w - - 0 1";
assert.strictEqual(ChessClock.canMate(fen, "w"), true, "a pawn can promote");
assert.strictEqual(ChessClock.canMate(fen, "b"), false, "a lone knight cannot mate");
assert.strictEqual(ChessClock.canMate("4k3/8/8/8/8/8/8/4K3 w - - 0 1", "w"), false);
assert.strictEqual(ChessClock.canMate("3bkn2/8/8/8/8/8/8/4K3 w - - 0 1", "b"), true);

console.log("all clock tests passed");
