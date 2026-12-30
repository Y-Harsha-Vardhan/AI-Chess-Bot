// Runs the engine off the main thread, so the page never freezes.
//
// In:  {type: "book", bytes}             opening book, once downloaded
//      {type: "position", moves}         -> {type: "status", ...}
//      {type: "think", moves, ms}        -> {type: "depth", ...}* then {type: "move", ...}
//      {type: "think", moves, left}      the same, with `left` ms on the engine's game clock
// A search cannot be interrupted: the page stops one by terminating the worker.

importScripts("strategos.js");

const ready = createStrategos().then((engine) => {
  const api = {
    engine,
    setPosition: engine.cwrap("set_position", "number", ["string", "string"]),
    status: engine.cwrap("status", "string"),
    bookMove: engine.cwrap("book_move", "string"),
    loadBook: engine.cwrap("load_book", "number", ["number", "number"]),
    go: engine.cwrap("go", "string", ["number", "number"]),
    goOnClock: engine.cwrap("go_on_clock", "string", ["number"]),
  };
  engine.onDepth = (info) => postMessage({ type: "depth", ...info });
  postMessage({ type: "ready" });
  return api;
});

// Surface load failures as a worker error the page can show.
ready.catch((error) => setTimeout(() => { throw error; }));

onmessage = async ({ data }) => {
  const api = await ready;
  if (data.type === "book") {
    const bytes = new Uint8Array(data.bytes);
    const at = api.engine._malloc(bytes.length);
    api.engine.HEAPU8.set(bytes, at);
    api.loadBook(at, bytes.length);
    api.engine._free(at);
    return;
  }
  api.setPosition("", data.moves.join(" "));
  if (data.type === "position") {
    postMessage({ type: "status", ...JSON.parse(api.status()) });
  } else if (data.type === "think") {
    const best = api.bookMove();
    const search = () => JSON.parse(data.left === undefined ? api.go(data.ms, 32) : api.goOnClock(data.left));
    postMessage(best ? { type: "move", book: true, best } : { type: "move", book: false, ...search() });
  }
};
