// A two-sided chess clock. It stores when the current turn began instead of
// counting ticks, so a slow or hidden tab cannot make it drift.

class ChessClock {
  constructor(ms, now = () => performance.now()) {
    this.left = { w: ms, b: ms };
    this.side = null;  // whose time is running, or null when stopped
    this.now = now;
    this.since = 0;
  }

  // Run the clock of "w" or "b", or pass null to stop.
  run(side) {
    if (this.side) this.left[this.side] = this.remaining(this.side);
    this.side = side;
    this.since = this.now();
  }

  remaining(side) {
    const spent = side === this.side ? this.now() - this.since : 0;
    return Math.max(0, this.left[side] - spent);
  }

  // How long the engine may think: the same even split it uses on Lichess,
  // less a little for the page's own work.
  budget(side) {
    return Math.max(20, Math.floor((this.remaining(side) - 200) / 30));
  }

  // 5:00, or 0:09.4 once every tenth counts.
  static format(ms) {
    if (ms < 20000) {
      const tenths = Math.ceil(ms / 100);
      return `0:${String(Math.floor(tenths / 10)).padStart(2, "0")}.${tenths % 10}`;
    }
    const seconds = Math.ceil(ms / 1000);
    return `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`;
  }

  // Running out of time only loses if the other side could still mate: not with
  // a bare king, or a king and one knight or bishop.
  static canMate(fen, side) {
    const own = fen.split(" ")[0].replace(side === "w" ? /[^A-Z]/g : /[^a-z]/g, "").toLowerCase().replace("k", "");
    return !["", "n", "b"].includes(own);
  }
}

if (typeof module !== "undefined") module.exports = ChessClock;
