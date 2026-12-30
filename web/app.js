// The board and thinking panel. The rules live in the engine: this file only
// knows the list of moves played and the status the worker sends back for it.

const $ = (id) => document.getElementById(id);
const FILES = "abcdefgh";
const NAMES = { p: "pawn", n: "knight", b: "bishop", r: "rook", q: "queen", k: "king" };

// Original piece set, drawn on a 100 x 100 grid.
const BASE = '<rect x="25" y="80" width="50" height="10" rx="4"/>';
const SHAPES = {
  p: '<path d="M43 50H57L65 78H35Z"/><rect x="36" y="46" width="28" height="7" rx="3.5"/><circle cx="50" cy="33" r="13"/>',
  r: '<path d="M28 20H39V29H45V20H55V29H61V20H72V41L63 48L66 78H34L37 48L28 41Z"/><path class="mark" d="M38 48H62"/>',
  n: '<path d="M33 78C33 62 47 57 48 47C42 49 37 56 30 54C23 52 23 45 27 41L41 26V12L52 22C69 27 73 48 68 78Z"/><circle class="dot" cx="45" cy="33" r="3"/><path class="mark" d="M58 32C63 41 64 52 62 66"/>',
  b: '<path d="M42 60H58L65 78H35Z"/><path d="M50 19C67 32 69 48 58 58H42C31 48 33 32 50 19Z"/><circle cx="50" cy="14" r="5"/><path class="mark" d="M50 32V46M43 39H57"/>',
  q: '<path d="M21 31L36 50L36 24L50 46L64 24L64 50L79 31L69 78H31Z"/><circle cx="20" cy="27" r="5"/><circle cx="36" cy="19" r="5"/><circle cx="64" cy="19" r="5"/><circle cx="80" cy="27" r="5"/><path class="mark" d="M35 67H65"/>',
  k: '<path d="M46 8H54V15H61V23H54V34H46V23H39V15H46Z"/><path d="M50 42C44 30 22 32 24 49C25 60 33 66 34 78H66C67 66 75 60 76 49C78 32 56 30 50 42Z"/><path class="mark" d="M50 44V66M36 68H64"/>',
};
const pieceSvg = (piece) => {
  const kind = piece.toLowerCase();
  return `<svg class="piece ${piece === kind ? "b" : "w"}" viewBox="0 0 100 100" aria-hidden="true">${SHAPES[kind]}${BASE}</svg>`;
};

// ---------------------------------------------------------------- State

const game = {
  moves: [],      // every move so far, in UCI notation
  human: "w",
  flipped: false,
  status: null,   // last answer from the worker; null while waiting for one
  thinking: false,
  minutes: 0,     // on each side's clock; 0 for no clock
  ms: 1500,       // thinking time per move without a clock
  clock: null,    // a ChessClock in timed games
  ended: "",     // how the game ended, if not on the board: time or resignation
};
let selected = null;
let animate = null;  // the move to slide on the next draw

// ---------------------------------------------------------------- Engine

let worker, book = null;

function startWorker() {
  if (worker) worker.terminate();
  worker = new Worker("worker.js");
  worker.onmessage = ({ data }) => handlers[data.type]?.(data);
  worker.onerror = () => { $("status").textContent = "The engine could not load. Try reloading the page."; };
  if (book) worker.postMessage({ type: "book", bytes: book });
}

const handlers = {
  status(status) {
    game.status = status;
    if (status.result) game.clock?.run(null);
    draw();
    save();
    if (!status.result && !game.ended && status.turn !== game.human) think();
  },
  depth: showDepth,
  move(result) {
    game.thinking = false;
    if (result.book) $("note").textContent = "That move came from its opening book, so there was nothing to work out.";
    play(result.best);
  },
};

const chosen = (name) => Number(document.querySelector(`input[name=${name}]:checked`).value);

function think() {
  game.thinking = true;
  $("depths").replaceChildren();
  $("note").textContent = LEGEND;
  // With a clock the engine shares out its own time; otherwise it gets a fixed time per move.
  const limit = game.clock ? { left: game.clock.remaining(game.status.turn) } : { ms: game.ms };
  worker.postMessage({ type: "think", moves: game.moves, ...limit });
  drawStatus();
}

function play(move) {
  checkTime();
  if (game.ended) return;
  game.moves.push(move);
  // Nobody's time runs until the visitor has made a first move.
  if (humanMovesPlayed()) game.clock?.run(sideToMove());
  animate = move;
  if (navigator.userActivation?.hasBeenActive) navigator.vibrate?.(12);
  requestStatus();
}

function requestStatus() {
  selected = null;
  game.status = null;
  worker.postMessage({ type: "position", moves: game.moves });
}

// Drop whatever the engine is doing. A running search only stops with its worker.
function interrupt() {
  if (game.thinking || !game.status) startWorker();
  game.thinking = false;
  closePromotion();
}

function newGame(human) {
  interrupt();
  game.moves = [];
  game.human = human;
  game.flipped = human === "b";
  game.minutes = chosen("clock");
  game.ms = chosen("ms");
  game.clock = game.minutes ? new ChessClock(game.minutes * 60000) : null;
  game.ended = "";
  showGame();
}

function showGame() {
  document.body.classList.toggle("timed", !!game.clock);
  drawClocks();
  clearThinking();
  requestStatus();
}

function resign() {
  if (!game.status || $("resign").disabled) return;
  // The first press only asks, so a stray tap cannot end the game.
  const label = $("resign").lastChild;
  if (label.textContent === "Resign") {
    label.textContent = "Sure?";
    setTimeout(() => { label.textContent = "Resign"; }, 3000);
    return;
  }
  label.textContent = "Resign";
  endGame("You resigned. Strategos wins.");
}

function endGame(how) {
  game.clock?.run(null);
  interrupt();
  selected = null;
  game.ended = how;
  draw();
  save();
}

const sideToMove = () => (game.moves.length % 2 === 0 ? "w" : "b");
const humanMovesPlayed = () => game.moves.some((_, i) => (i % 2 === 0) === (game.human === "w"));

function undo() {
  if (game.clock || game.ended || !humanMovesPlayed()) return;
  interrupt();
  // Back to the position before the player's latest move.
  do game.moves.pop(); while (sideToMove() !== game.human);
  clearThinking();
  requestStatus();
}

// ---------------------------------------------------------------- Clock

// End the game if the running clock has reached zero.
function checkTime() {
  const { clock, status } = game;
  if (!clock?.side || !status || clock.remaining(clock.side) > 0) return;
  const loser = clock.side, winner = loser === "w" ? "b" : "w";
  if (!ChessClock.canMate(status.fen, winner)) endGame("Out of time, but the other side can't checkmate: a draw.");
  else endGame(loser === game.human ? "You ran out of time. Strategos wins." : "Strategos ran out of time. You win!");
}

function drawClocks() {
  const { clock, human, flipped } = game;
  const bottom = flipped ? "b" : "w";
  for (const [id, side] of [["clock-bottom", bottom], ["clock-top", bottom === "w" ? "b" : "w"]]) {
    const box = $(id);
    box.hidden = !clock && !phone.matches;  // phones always show who sits where
    box.lastChild.hidden = !clock;
    box.firstChild.textContent = side === human ? "You" : "Strategos";
    if (!clock) { box.classList.remove("running", "low"); continue; }
    const left = clock.remaining(side);
    box.lastChild.textContent = ChessClock.format(left);
    box.classList.toggle("running", clock.side === side);
    box.classList.toggle("low", left < 20000);
  }
}

// ---------------------------------------------------------------- New game screen

const DEFAULTS = { minutes: 0, ms: 1500 };

function choose({ minutes, ms }) {
  for (const [name, value] of [["clock", minutes], ["ms", ms]]) {
    const input = document.querySelector(`input[name=${name}][value="${value}"]`);
    if (input) input.checked = true;
  }
  drawChoices();
}

// With a game clock the engine shares out its own time.
function drawChoices() { $("think-choice").hidden = chosen("clock") > 0; }

// Settings are fixed once a game starts; this screen only affects the next one.
function openSetup() {
  choose(game);
  $("setup-cancel").hidden = !game.moves.length;
  $("setup").showModal();
}

function start(human) {
  $("setup").close();
  newGame(human);
}

// ---------------------------------------------------------------- Leaving and coming back

// The game is kept in this browser only. Storage can be blocked; then nothing is kept.
const store = {
  get(key) { try { return JSON.parse(localStorage.getItem(`strategos-${key}`)); } catch { return null; } },
  set(key, value) { try { localStorage.setItem(`strategos-${key}`, JSON.stringify(value)); } catch { /* not kept */ } },
};

function save() {
  const { moves, human, flipped, ended, minutes, ms, clock } = game;
  const left = clock && { w: clock.remaining("w"), b: clock.remaining("b") };
  store.set("game", { moves, human, flipped, ended, left, minutes, ms });
}

function restore() {
  const saved = store.get("game");
  if (!saved?.moves?.length) return false;
  const { moves, human, flipped, ended, minutes, ms } = saved;
  Object.assign(game, { moves, human, flipped, ended, minutes, ms, clock: null });
  if (saved.left) {
    game.clock = new ChessClock(0);
    game.clock.left = saved.left;
    if (!ended && humanMovesPlayed()) game.clock.run(sideToMove());
  }
  startWorker();
  showGame();
  return true;
}

// Out of sight, the engine stops and so do the clocks.
let paused = null;

function pause() {
  save();
  paused = { side: game.clock?.side, busy: game.thinking || !game.status };
  game.clock?.run(null);
  if (paused.busy) interrupt();
}

function resume() {
  if (!paused) return;
  if (paused.side) game.clock.run(paused.side);
  if (paused.busy) requestStatus();
  paused = null;
}

// ---------------------------------------------------------------- Phone layout

const phone = matchMedia("(max-width: 700px)");

function showPanel(open) {
  document.body.classList.toggle("panel-shown", open);
  $("panel-open").setAttribute("aria-expanded", open);
}

// ---------------------------------------------------------------- Board

const squares = {};

function buildBoard() {
  for (let i = 0; i < 64; i++) {
    const button = document.createElement("button");
    button.type = "button";
    $("board").append(button);
  }
}

function piecesFromFen(fen) {
  const pieces = {};
  fen.split(" ")[0].split("/").forEach((row, r) => {
    let file = 0;
    for (const c of row) {
      if (c >= "1" && c <= "8") file += Number(c);
      else pieces[FILES[file++] + (8 - r)] = c;
    }
  });
  return pieces;
}

const canMove = () => game.status && !game.status.result && !game.ended && !game.thinking && game.status.turn === game.human;
const targetsFrom = (from) => canMove() ? game.status.legal.filter((m) => m.startsWith(from)).map((m) => m.slice(2, 4)) : [];

function draw() {
  const { status, flipped } = game;
  if (!status) return;
  const pieces = piecesFromFen(status.fen);
  const last = game.moves.at(-1) ?? "";
  const targets = selected ? targetsFrom(selected) : [];
  const focus = document.activeElement?.dataset?.square;
  const tabStop = focus ?? selected ?? (flipped ? "e7" : "e2");

  [...$("board").children].forEach((button, i) => {
    const file = flipped ? 7 - (i % 8) : i % 8;
    const rank = flipped ? 1 + (i >> 3) : 8 - (i >> 3);
    const name = FILES[file] + rank;
    const piece = pieces[name];
    squares[name] = button;
    button.dataset.square = name;
    button.tabIndex = name === tabStop ? 0 : -1;
    const own = piece && (piece < "a" ? "w" : "b") === game.human;
    button.className = "square";
    button.classList.toggle("dark", (file + rank) % 2 === 1);
    button.classList.toggle("last", last.slice(0, 2) === name || last.slice(2, 4) === name);
    button.classList.toggle("selected", selected === name);
    button.classList.toggle("target", targets.includes(name));
    button.classList.toggle("occupied", !!piece);
    button.classList.toggle("movable", !!own && canMove());
    button.classList.toggle("check", status.check && piece === (status.turn === "w" ? "K" : "k"));
    button.innerHTML = (piece ? pieceSvg(piece) : "") +
      (i >= 56 ? `<span class="file" aria-hidden="true">${FILES[file]}</span>` : "") +
      (i % 8 === 0 ? `<span class="rank" aria-hidden="true">${rank}</span>` : "");
    button.setAttribute("aria-label", name +
      (piece ? `, ${piece < "a" ? "white" : "black"} ${NAMES[piece.toLowerCase()]}` : ", empty") +
      (targets.includes(name) ? ", can move here" : ""));
  });
  if (focus) squares[focus].focus({ preventScroll: true });

  if (animate) slide(animate);
  animate = null;
  drawMoves();
  drawStatus();
  drawBar();
  drawClocks();
}

function slide(move) {
  if (matchMedia("(prefers-reduced-motion: reduce)").matches) return;
  const from = squares[move.slice(0, 2)].getBoundingClientRect();
  const to = squares[move.slice(2, 4)];
  const end = to.getBoundingClientRect();
  to.style.zIndex = 4;
  to.querySelector(".piece")?.animate(
    [{ transform: `translate(${from.x - end.x}px, ${from.y - end.y}px)` }, { transform: "none" }],
    { duration: 160, easing: "ease-out" },
  ).finished.finally(() => { to.style.zIndex = ""; });
}

function drawStatus() {
  const { status } = game;
  let text;
  if (game.ended) text = game.ended;
  else if (game.thinking) text = "Strategos is thinking…";
  else if (!status) return;
  else if (status.result === "checkmate") text = status.turn === game.human ? "Checkmate. Strategos wins." : "Checkmate. You win!";
  else if (status.result) text = `Draw by ${status.result}.`;
  else if (status.turn === game.human) text = status.check ? "You're in check." : "Your move.";
  else return;
  $("status").textContent = text;
  $("undo").disabled = !!game.clock || !!game.ended || !humanMovesPlayed();
  $("resign").disabled = !!game.ended || !!status?.result || !humanMovesPlayed();
}

function drawMoves() {
  const list = $("moves"), { history } = game.status;
  list.replaceChildren();
  for (let i = 0; i < history.length; i += 2) {
    const row = document.createElement("li");
    for (const [name, text] of [["number", `${i / 2 + 1}.`], ["", history[i]], ["", history[i + 1] ?? ""]]) {
      const cell = document.createElement("span");
      cell.className = name;
      cell.textContent = text;
      row.append(cell);
    }
    list.append(row);
  }
  list.scrollTop = list.scrollHeight;
}

// ---------------------------------------------------------------- Input

// One tap handler for mouse, touch and keyboard: pick a piece, then a square.
function tap(name) {
  if (!canMove()) return;
  if (selected && targetsFrom(selected).includes(name)) return tryMove(selected, name);
  selected = targetsFrom(name).length && selected !== name ? name : null;
  draw();
}

function tryMove(from, to) {
  const options = game.status.legal.filter((m) => m.startsWith(from + to));
  if (options.length > 1) askPromotion(options);
  else if (options.length) play(options[0]);
}

function askPromotion(options) {
  const box = $("promotion");
  box.replaceChildren(...["q", "r", "b", "n"].map((kind) => {
    const button = document.createElement("button");
    button.type = "button";
    button.innerHTML = pieceSvg(game.human === "w" ? kind.toUpperCase() : kind);
    button.setAttribute("aria-label", NAMES[kind]);
    button.onclick = () => { closePromotion(); play(options.find((m) => m.endsWith(kind))); };
    return button;
  }));
  box.hidden = false;
  box.firstChild.focus();
}

const closePromotion = () => { $("promotion").hidden = true; };

const squareAt = (x, y) => document.elementFromPoint(x, y)?.closest(".square")?.dataset.square;

function onPointerDown(event) {
  const name = event.target.closest(".square")?.dataset.square;
  if (!$("promotion").hidden) return closePromotion();
  if (!name || event.button !== 0) return;
  if (!targetsFrom(name).length || (selected && targetsFrom(selected).includes(name))) return tap(name);

  const again = selected === name;
  selected = name;
  draw();

  // Follow the pointer; a release on the same square counts as a tap.
  const piece = squares[name].querySelector(".piece");
  const { clientX: x0, clientY: y0, pointerId } = event;
  let moved = false;
  const follow = (e) => {
    if (e.pointerId !== pointerId) return;
    if (!moved && Math.hypot(e.clientX - x0, e.clientY - y0) < 5) return;
    moved = true;
    squares[name].classList.add("dragging");
    piece.style.transform = `translate(${e.clientX - x0}px, ${e.clientY - y0}px)`;
  };
  const finish = (e) => {
    if (e.pointerId !== pointerId) return;
    removeEventListener("pointermove", follow);
    removeEventListener("pointerup", finish);
    removeEventListener("pointercancel", finish);
    piece.style.transform = "";
    squares[name].classList.remove("dragging");
    if (!canMove()) return;
    const over = e.type === "pointerup" && moved ? squareAt(e.clientX, e.clientY) : null;
    if (over && targetsFrom(name).includes(over)) {
      tryMove(name, over);
      animate = null;  // already dropped in place
    } else if (moved || again) {
      selected = null;
      draw();
    }
  };
  addEventListener("pointermove", follow);
  addEventListener("pointerup", finish);
  addEventListener("pointercancel", finish);
}

function onKeyDown(event) {
  const name = event.target.dataset?.square;
  if (!name) return;
  if (event.key === "Enter" || event.key === " ") {
    event.preventDefault();
    return tap(name);
  }
  const step = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, 1], ArrowDown: [0, -1] }[event.key];
  if (!step) return;
  event.preventDefault();
  const sign = game.flipped ? -1 : 1;
  const next = squares[FILES[FILES.indexOf(name[0]) + sign * step[0]] + (Number(name[1]) + sign * step[1])];
  if (!next) return;
  squares[name].tabIndex = -1;
  next.tabIndex = 0;
  next.focus();
}

// ---------------------------------------------------------------- Thinking panel

const LEGEND = $("note").textContent;
let evaluation = { score: 0, mate: 0 };

const formatScore = ({ score, mate }) =>
  mate ? `${mate > 0 ? "+" : "-"}M${Math.abs(mate)}` : `${score > 0 ? "+" : ""}${(score / 100).toFixed(2)}`;
const compact = new Intl.NumberFormat("en", { notation: "compact", maximumFractionDigits: 1 });

function showDepth(info) {
  evaluation = info;
  $("score").textContent = formatScore(info);
  $("depth").textContent = info.depth;
  $("nodes").textContent = compact.format(info.nodes);
  if (info.ms >= 5) $("speed").textContent = compact.format((info.nodes / info.ms) * 1000);

  const row = document.createElement("li");
  for (const [name, text] of [["deep", info.depth], ["value", formatScore(info)], ["line", info.line.join(" ")]]) {
    const cell = document.createElement("span");
    cell.className = name;
    cell.textContent = text;
    row.append(cell);
  }
  row.lastChild.title = info.line.join(" ");
  $("depths").prepend(row);
  drawBar();
}

function drawBar() {
  const { score, mate } = evaluation;
  const share = mate ? (mate > 0 ? 100 : 0) : 100 / (1 + Math.exp(-score / 300));
  $("bar-white").style.setProperty("--share", `${share}%`);
  $("bar").classList.toggle("flipped", game.flipped);
  $("bar").setAttribute("aria-label", `Evaluation: ${formatScore(evaluation)}`);
}

function clearThinking() {
  evaluation = { score: 0, mate: 0 };
  $("score").textContent = "0.00";
  for (const id of ["depth", "nodes", "speed"]) $(id).textContent = "–";
  $("depths").replaceChildren();
  $("note").textContent = LEGEND;
}

// ---------------------------------------------------------------- Start

buildBoard();
$("board").addEventListener("pointerdown", onPointerDown);
$("board").addEventListener("keydown", onKeyDown);
$("new-white").onclick = () => start("w");
$("new-black").onclick = () => start("b");
$("new-default").onclick = () => { choose(DEFAULTS); start("w"); };
$("setup-open").onclick = openSetup;
$("help-open").onclick = () => $("help").showModal();
$("panel-open").onclick = () => showPanel(!document.body.classList.contains("panel-shown"));
$("panel-close").onclick = () => showPanel(false);
$("resign").onclick = resign;
$("undo").onclick = undo;
$("flip").onclick = () => { game.flipped = !game.flipped; draw(); };
$("promotion").addEventListener("keydown", (e) => { if (e.key === "Escape") closePromotion(); });
for (const input of document.querySelectorAll("input[name=clock]")) input.onchange = drawChoices;
setInterval(() => { if (game.clock?.side) { checkTime(); drawClocks(); } }, 100);
phone.addEventListener("change", () => { showPanel(false); drawClocks(); });
document.addEventListener("visibilitychange", () => (document.hidden ? pause() : resume()));
addEventListener("pagehide", save);
const restored = restore();
if (!restored) newGame("w");  // either one starts the worker, so it loads behind the first screen

const small = matchMedia("(max-width: 700px), (max-height: 500px) and (pointer: coarse)");
const welcome = small.matches && !store.get("welcomed");
if (welcome) $("help").showModal();
else if (!restored) openSetup();
$("help").addEventListener("close", () => {
  store.set("welcomed", true);
  if (welcome && !restored && !game.moves.length) openSetup();
});

// The book is a bonus: the game works before it arrives, or without it.
fetch("Titans.bin")
  .then((response) => (response.ok ? response.arrayBuffer() : Promise.reject(response.status)))
  .then((bytes) => { book = bytes; worker.postMessage({ type: "book", bytes }); })
  .catch((reason) => console.warn("Playing without the opening book:", reason))
  // Keep a copy of the page for offline play, once it no longer competes for the connection.
  .then(() => navigator.serviceWorker?.register("sw.js"))
  .catch((reason) => console.warn("Offline play is not available:", reason));
