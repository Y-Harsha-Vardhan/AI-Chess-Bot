// Plays on the built page in headless Chrome with real mouse, touch and key
// events: `make test-page`. Set SHOTS=<folder> to keep screenshots.

const assert = require("assert");
const fs = require("fs");
const http = require("http");
const os = require("os");
const path = require("path");
const { spawn } = require("child_process");

const DIST = path.join(__dirname, "../web/dist");
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm",
  ".webmanifest": "application/manifest+json", ".png": "image/png" };
const sleep = (ms) => new Promise((done) => setTimeout(done, ms));

let offline = false;
const server = http.createServer((request, response) => {
  if (offline) return request.socket.destroy();
  const file = path.join(DIST, path.basename(request.url) || "index.html");
  if (!fs.existsSync(file)) return response.writeHead(404).end();
  response.writeHead(200, { "Content-Type": TYPES[path.extname(file)] ?? "application/octet-stream" });
  fs.createReadStream(file).pipe(response);
});

async function openChrome(profile) {
  const chrome = spawn(process.env.CHROME ?? "google-chrome", ["--headless=new", "--remote-debugging-port=0",
    `--user-data-dir=${profile}`, "--no-first-run", "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
  const port = await new Promise((done, fail) => {
    chrome.stderr.on("data", (text) => { const m = String(text).match(/127\.0\.0\.1:(\d+)/); if (m) done(m[1]); });
    chrome.on("exit", () => fail(new Error("Chrome did not start")));
  });
  return { chrome, port };
}

async function openPage(port, url, { width, height, mobile }) {
  const target = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: "PUT" })).json();
  const socket = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise((done) => { socket.onopen = done; });
  const waiting = new Map(), errors = [];
  let id = 0;
  socket.onmessage = ({ data }) => {
    const message = JSON.parse(data);
    if (message.id) { waiting.get(message.id)(message); waiting.delete(message.id); }
    if (message.method === "Runtime.exceptionThrown") errors.push(message.params.exceptionDetails.exception?.description);
    if (message.method === "Runtime.consoleAPICalled" && ["error", "warning"].includes(message.params.type))
      errors.push(message.params.args.map((a) => a.value).join(" "));
  };
  const send = (method, params = {}) => new Promise((done, fail) => {
    waiting.set(++id, (m) => (m.error ? fail(new Error(m.error.message)) : done(m.result)));
    socket.send(JSON.stringify({ id, method, params }));
  });
  await send("Runtime.enable");
  await send("Page.enable");
  await send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: mobile ? 2 : 1, mobile });
  if (mobile) await send("Emulation.setTouchEmulationEnabled", { enabled: true });
  await send("Storage.clearDataForOrigin", { origin: new URL(url).origin, storageTypes: "all" });  // a first visit
  await send("Page.navigate", { url });

  const run = async (expression) => {
    const r = await send("Runtime.evaluate", { expression, returnByValue: true, awaitPromise: true });
    if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description);
    return r.result.value;
  };
  const until = async (expression, ms = 15000) => {
    for (const end = Date.now() + ms; Date.now() < end; await sleep(15))
      if (await run(expression).catch(() => false)) return;
    throw new Error(`timed out: ${expression}\nstate: ${await run("JSON.stringify([game, document.getElementById('status').textContent])")}`);
  };
  const centre = (selector) => run(`(() => { const e = document.querySelector(${JSON.stringify(selector)});
    e.scrollIntoView({ block: "nearest" }); const r = e.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()`);
  const mouse = (type, [x, y]) => send("Input.dispatchMouseEvent", { type, x, y, button: "left", buttons: type === "mouseReleased" ? 0 : 1, clickCount: 1 });
  const square = (name) => `[data-square="${name}"]`;
  const click = async (selector) => {
    const at = await centre(selector);
    if (mobile) {
      await send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [{ x: at[0], y: at[1] }] });
      await send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
    } else { await mouse("mousePressed", at); await mouse("mouseReleased", at); }
  };
  return {
    run, until, click, errors, send,
    clickMove: async (move) => { await click(square(move.slice(0, 2))); await click(square(move.slice(2, 4))); },
    drag: async (from, to) => {
      const a = await centre(square(from)), b = await centre(square(to));
      await mouse("mousePressed", a);
      await mouse("mouseMoved", [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]);
      await mouse("mouseMoved", b);
      await mouse("mouseReleased", b);
    },
    key: async (key) => { for (const type of ["keyDown", "keyUp"]) await send("Input.dispatchKeyEvent", { type, key }); },
    yourMove: () => until("canMove()"),
    // Start a game from the new game screen, opening it if needed.
    newGame: async (button, minutes) => {
      await until("game.status || game.thinking");
      if (!await run("$('setup').open")) await click("#setup-open");
      if (minutes !== undefined) await click(`input[name=clock][value="${minutes}"]`);
      await click(button);
      await until("!$('setup').open");
    },
    // Load a position reached by legal moves, with the player to move.
    setUp: async (moves, human) => {
      await run(`interrupt(); game.human = "${human}"; game.flipped = ${human === "b"}; game.moves = ${JSON.stringify(moves.split(" "))}; requestStatus()`);
      await until("game.status");
    },
    shot: async (name) => {
      if (!process.env.SHOTS) return;
      await sleep(500);
      const { data } = await send("Page.captureScreenshot", { format: "png", captureBeyondViewport: mobile });
      fs.writeFileSync(path.join(process.env.SHOTS, `${name}.png`), Buffer.from(data, "base64"));
    },
  };
}

const moves = (page) => page.run("game.moves.join(' ')");
const statusText = (page) => page.run("document.getElementById('status').textContent");

async function testControls(page) {
  // The first screen is the settings; nothing else on the page offers them.
  await page.yourMove();
  assert.strictEqual(await page.run("$('setup').open"), true);
  assert.strictEqual(await page.run("$('setup-cancel').hidden"), true);
  assert.strictEqual(await page.run("document.querySelectorAll('aside input').length"), 0);
  await page.shot("setup");
  await page.click('input[name=clock][value="10"]');
  await page.click('#new-default');
  assert.strictEqual(await page.run("[game.minutes, game.ms, game.human, game.clock].join()"), "0,1500,w,");
  await page.yourMove();
  await page.until("book");
  assert.strictEqual(await statusText(page), "Your move.");
  await page.clickMove("e2e4");
  await page.until("game.moves.length === 2");
  await page.yourMove();
  assert.match(await page.run("document.getElementById('note').textContent"), /opening book/);

  // Out of book, the panel fills in and the time limit holds.
  await page.setUp("a2a3 h7h5 h2h4 a7a6 b2b3 h8h6", "w");
  const start = Date.now();
  await page.drag("a1", "a2");
  await page.until("game.thinking");
  await page.until("game.moves.length === 8");
  assert(Date.now() - start < 2200, `reply took ${Date.now() - start} ms at a 1500 ms setting`);
  assert(await page.run("document.querySelectorAll('#depths li').length") >= 5);
  await page.shot("desktop");

  // Illegal targets are refused, and tapping a piece twice lets go of it.
  await page.yourMove();
  const before = await moves(page);
  await page.drag("b1", "b5");
  await page.clickMove("c1c1");
  assert.strictEqual(await moves(page), before);
  assert.strictEqual(await page.run("selected"), null);

  // Undo while the engine is thinking, then play on.
  await page.clickMove("e2e4");
  await page.until("game.thinking");
  await page.click("#undo");
  await page.yourMove();
  assert.strictEqual(await moves(page), before);
  await page.click("#undo");
  await page.yourMove();
  assert.strictEqual((await moves(page)).split(" ").length, 6);

  // Keyboard only: focus e2, pick it up, go up two, drop it.
  await page.newGame("#new-white");
  await page.yourMove();
  await page.run("squares.e2.focus()");
  for (const key of ["Enter", "ArrowUp", "ArrowUp", "Enter"]) await page.key(key);
  await page.until("game.moves[0] === 'e2e4'");

  // New game as Black while it is thinking: the engine opens, the board turns.
  await page.newGame("#new-black");
  await page.until("game.moves.length === 1");
  await page.yourMove();
  assert.strictEqual(await page.run("$('board').firstChild.dataset.square"), "h1");
  assert.strictEqual(await page.run("$('undo').disabled"), true);
  await page.click("#flip");
  assert.strictEqual(await page.run("$('board').firstChild.dataset.square"), "a8");
}

async function testSpecialMoves(page) {
  await page.newGame("#new-default");
  await page.yourMove();
  await page.setUp("e2e4 e7e5 g1f3 b8c6 f1c4 g8f6", "w");
  await page.clickMove("e1g1");
  await page.until("piecesFromFen(game.status.fen).f1 === 'R'");
  await page.setUp("e2e4 a7a6 e4e5 d7d5", "w");
  await page.clickMove("e5d6");
  await page.until("game.moves.length >= 5 && !piecesFromFen(game.status.fen).d5");

  await page.setUp("h2h4 g7g5 h4g5 h7h6 g5h6 a7a6 h6h7 a6a5", "w");
  await page.clickMove("h7g8");
  await page.until("!$('promotion').hidden");
  await page.click('[data-square="a1"]');  // changed their mind
  assert.strictEqual(await page.run("$('promotion').hidden"), true);
  assert.strictEqual(await page.run("game.moves.length"), 8);
  await page.run("selected = null; draw()");
  await page.clickMove("h7g8");
  await page.until("!$('promotion').hidden");
  await page.shot("promotion");
  await page.click('#promotion [aria-label="knight"]');
  await page.until("game.moves[8] === 'h7g8n'");

  await page.setUp("e2e4 e7e5 d1h5 b8c6 f1c4 g8f6", "w");
  await page.clickMove("h5f7");
  await page.until("game.status?.result");
  assert.strictEqual(await statusText(page), "Checkmate. You win!");
  await page.shot("checkmate");
  await page.setUp("f2f3 e7e5 g2g4 d8h4", "w");
  assert.strictEqual(await statusText(page), "Checkmate. Strategos wins.");
  await page.setUp("g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1 f6g8", "w");
  assert.strictEqual(await statusText(page), "Draw by threefold repetition.");
  await page.click("#undo");
  await page.yourMove();
}

async function testClock(page) {
  await page.newGame("#new-default");
  await page.yourMove();
  assert.strictEqual(await page.run("$('clock-top').hidden"), true);
  await page.newGame("#new-white", 3);
  await page.yourMove();
  const times = () => page.run("[game.clock.remaining('w'), game.clock.remaining('b')]");
  assert.strictEqual(await page.run("$('clock-bottom').innerText.replace(/\\s+/g, ' ')"), "You 3:00");
  assert.strictEqual(await page.run("$('think-choice').hidden"), true);
  await sleep(300);
  assert.deepStrictEqual(await times(), [180000, 180000], "nothing runs before the first move");

  await page.clickMove("a2a3");
  await page.until("game.moves.length === 2");
  await page.yourMove();
  await sleep(300);
  const [white] = await times();
  assert(white < 179900 && white > 175000, `player's clock: ${white}`);
  assert.strictEqual(await page.run("$('undo').disabled"), true);

  // Out of book the engine pays for its own thinking: at most a tenth of 90 seconds.
  await page.setUp("a2a3 h7h5 h2h4 a7a6 b2b3 h8h6", "w");
  await page.run("game.clock.left.b = 90000");
  await page.clickMove("e2e4");
  await page.until("game.moves.length === 8");
  const spent = 90000 - (await times())[1];
  assert(spent > 500 && spent < 9300, `engine used ${spent} ms`);
  await page.shot("clock");

  // Looking at the settings and going back changes nothing.
  await page.click("#setup-open");
  await page.click('input[name=clock][value="10"]');
  await page.click("#setup-cancel button");
  assert.strictEqual(await page.run("[game.moves.length, game.minutes].join()"), "8,3");
  await page.click("#setup-open");
  assert.strictEqual(await page.run("chosen('clock')"), 3);
  await page.click("#setup-cancel button");

  // The player's flag falls.
  await page.yourMove();
  await page.run("game.clock.left.w = 0; game.clock.since = performance.now()");
  await page.until("game.ended");
  assert.strictEqual(await statusText(page), "You ran out of time. Strategos wins.");
  await page.clickMove("d2d4");
  assert.strictEqual(await page.run("game.moves.length"), 8, "no moves after the flag");

  // The engine's flag falls while it is thinking.
  await page.newGame("#new-white", 10);
  await page.yourMove();
  assert.deepStrictEqual(await times(), [600000, 600000]);
  await page.setUp("a2a3 h7h5 h2h4 a7a6 b2b3 h8h6", "w");
  await page.clickMove("e2e4");
  await page.until("game.thinking && game.clock.side === 'b'");
  await page.run("game.clock.left.b = 0");
  await page.until("game.ended");
  assert.strictEqual(await statusText(page), "Strategos ran out of time. You win!");
  await sleep(500);
  assert.strictEqual(await page.run("game.moves.length"), 7);

  // Back to no clock.
  await page.newGame("#new-black", 0);
  await page.until("game.moves.length === 1");
  await page.yourMove();
  assert.strictEqual(await page.run("game.clock"), null);
  assert.strictEqual(await page.run("$('clock-top').hidden"), true);
}

// Leaving, coming back, resigning, and playing with no connection.
async function testComingBack(page) {
  await page.yourMove();
  assert.strictEqual(await page.run("$('help').open"), false, "no welcome on a computer");
  assert.strictEqual(await page.run("$('clock-bottom').offsetHeight"), 0);
  await page.newGame("#new-black", 5);
  await page.until("game.moves.length === 1");
  await page.yourMove();
  await page.run("game.clock.left.w = 20000");  // or it may think for half a minute
  await page.clickMove("a7a6");
  await page.until("game.moves.length === 3");
  await page.yourMove();
  const played = await moves(page);

  // Hidden: the engine and the clocks stop, then carry on.
  const hide = (hidden) => page.run(`Object.defineProperty(document, "hidden", { value: ${hidden}, configurable: true });
    document.dispatchEvent(new Event("visibilitychange"))`);
  await hide(true);
  const left = await page.run("game.clock.remaining('b')");
  await sleep(300);
  assert.strictEqual(await page.run("game.clock.remaining('b')"), left);
  await hide(false);
  await sleep(100);
  assert(await page.run("game.clock.remaining('b')") < left);
  await page.setUp("a2a3 h7h5 h2h4 a7a6 b2b3", "b");
  await page.clickMove("h8h6");
  await page.until("game.thinking");
  await hide(true);
  await sleep(200);
  assert.strictEqual(await page.run("game.thinking"), false);
  await hide(false);
  await page.until("game.moves.length === 7");
  await page.setUp(played, "b");
  await page.yourMove();

  // Reloading with the server gone brings back the same game from the saved copy.
  await page.until("navigator.serviceWorker.ready.then((r) => !!r.active)");
  offline = true;
  await page.send("Page.reload");
  await sleep(300);
  await page.yourMove();
  await page.until("book");
  offline = false;
  assert.strictEqual(await moves(page), played);
  assert.strictEqual(await page.run("game.human + game.minutes + game.clock.side"), "b5b");

  // Resigning takes two presses, and the result survives a reload.
  await page.click("#resign");
  assert.strictEqual(await page.run("game.ended"), "");
  await page.click("#resign");
  assert.strictEqual(await statusText(page), "You resigned. Strategos wins.");
  await page.send("Page.reload");
  await sleep(300);
  await page.until("game.status");
  assert.strictEqual(await statusText(page), "You resigned. Strategos wins.");
  assert.strictEqual(await page.run("game.clock.side"), null);
}

// The native engine plays the visitor's side, move by move on the real board.
function nativePlayer() {
  const engine = spawn(path.join(__dirname, "../engine/engine_uci"));
  let heard = "", answer;
  engine.stdout.on("data", (text) => {
    heard += text;
    const best = heard.match(/bestmove (\S+)/);
    if (best) { heard = ""; answer(best[1]); }
  });
  return {
    pick: (moves) => new Promise((done) => {
      answer = done;
      engine.stdin.write(`position startpos moves ${moves}\ngo movetime 30\n`);
    }),
    quit: () => engine.kill(),
  };
}

async function testFullGame(page, human) {
  await page.yourMove();
  await page.run("document.querySelector('input[name=ms]:checked').value = 40");
  await page.newGame(human === "w" ? "#new-white" : "#new-black");
  const memory = () => page.run("performance.memory.usedJSHeapSize");
  const start = await memory();
  const player = nativePlayer();
  for (let turn = 0; turn < 200; turn++) {
    await page.until("game.status && !game.thinking && (game.status.result || game.status.turn === game.human)");
    if (await page.run("game.status.result")) break;
    const move = await player.pick(await moves(page));
    const count = await page.run("game.moves.length");
    await page.clickMove(move);
    if (move.length === 5) await page.click("#promotion button");
    await page.until(`game.moves.length > ${count}`);
  }
  player.quit();
  const result = await page.run("game.status.result"), length = await page.run("game.moves.length");
  assert(result, `game as ${human} did not finish in ${length} plies`);
  assert(await memory() - start < 30e6, "memory grew");
  return `${human}: ${result} after ${length} plies`;
}

async function testPhone(page) {
  const fits = async () => assert(await page.run(`[...document.querySelectorAll(".controls button, #board, .clock")]
    .every((e) => { const r = e.getBoundingClientRect(); return !r.height || (r.top >= 0 && r.bottom <= innerHeight); })
    && document.documentElement.scrollHeight <= innerHeight`), "the game does not fit the screen");
  await page.yourMove();
  assert.strictEqual(await page.run("$('help').open"), true, "welcome on the first visit");
  await page.shot("phone-welcome");
  await page.click("#help button");
  await page.until("$('setup').open");  // then the settings
  await page.click("#new-default");
  assert.strictEqual(await page.run("$('help').open"), false);
  await fits();
  await page.clickMove("d2d4");
  await page.until("game.moves.length === 2");
  await page.yourMove();
  await page.setUp("a2a3 h7h5 h2h4 a7a6 b2b3 h8h6", "w");
  await page.clickMove("e2e4");
  await page.until("game.moves.length === 8");
  assert(await page.run("document.documentElement.scrollWidth <= innerWidth"), "page scrolls sideways");
  assert(await page.run("[...document.querySelectorAll('.controls button')].every((b) => b.offsetHeight >= 40)"));
  await page.shot("phone");
  await page.click("#panel-open");
  assert(await page.run("$('depths').offsetHeight > 0"));
  await page.shot("phone-engine");
  await page.click("#panel-close");
  assert(await page.run("$('depths').offsetHeight === 0"));
  await page.click("#setup-open");
  await page.click('input[name=clock][value="5"]');
  await page.shot("phone-setup");
  await page.click("#new-white");
  assert.strictEqual(await page.run("$('setup').open"), false);
  await page.yourMove();
  assert(await page.run("document.documentElement.scrollWidth <= innerWidth"), "timed page scrolls sideways");
  await page.shot("phone-clock");
  for (const [width, height] of [[375, 740], [320, 560], [430, 930]]) {
    await page.send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 2, mobile: true });
    await sleep(100);
    await fits();
  }
}

(async () => {
  await new Promise((done) => server.listen(0, "127.0.0.1", done));
  const profile = fs.mkdtempSync(path.join(os.tmpdir(), "strategos-chrome-"));
  const { chrome, port } = await openChrome(profile);
  const url = `http://127.0.0.1:${server.address().port}/`;
  const desktop = { width: 1280, height: 860, mobile: false }, phone = { width: 375, height: 740, mobile: true };
  let failed = false;
  // One page at a time: a background tab is throttled and drops input.
  for (const [name, size, test] of [
    ["controls", desktop, testControls], ["special moves", desktop, testSpecialMoves], ["game clock", desktop, testClock], ["phone", phone, testPhone], ["coming back", desktop, testComingBack],
    ["full game as White", desktop, (p) => testFullGame(p, "w")], ["full game as Black", desktop, (p) => testFullGame(p, "b")]]) {
    const page = await openPage(port, url, size);
    try {
      const detail = await test(page);
      assert.deepStrictEqual(page.errors, []);
      console.log(`ok    ${name}${detail ? ` (${detail})` : ""}`);
    } catch (error) {
      failed = true;
      console.log(`FAIL  ${name}: ${error.message}\n${error.stack.split("\n").filter((l) => l.includes("test_page")).slice(0, 3).join("\n")}\n${page.errors.join("\n")}`);
    }
    await page.send("Page.close").catch(() => {});
  }
  chrome.removeAllListeners("exit");
  chrome.on("exit", async () => {
    await sleep(500);  // Chrome's helpers may still be writing to the profile
    try { fs.rmSync(profile, { recursive: true, force: true }); } catch { console.log(`left behind: ${profile}`); }
    process.exit(failed ? 1 : 0);
  });
  chrome.kill();
  server.close();
})();
