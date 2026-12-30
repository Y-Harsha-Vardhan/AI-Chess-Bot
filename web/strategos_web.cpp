// WebAssembly front end for Strategos, built by web/build.sh.
//
// JavaScript calls the functions below. Structured answers are JSON strings,
// valid until the next call. While searching, each finished depth is passed to
// Module.onDepth, if the page has set it.

#define ENGINE_AS_LIB
#include "../engine/engine.cpp"

#include <emscripten.h>

#include <sstream>

using namespace strategos;

EM_JS(void, report_depth, (const char *json), {
    if (Module["onDepth"]) Module["onDepth"](JSON.parse(UTF8ToString(json)));
});

namespace {

Board board(chess::constants::STARTPOS);
std::vector<std::string> history;  // the game so far, in standard notation
Searcher searcher;
OpeningBook book;
std::mt19937 rng(std::random_device{}());
std::string answer;

const char *reply(std::string text) {
    answer = std::move(text);
    return answer.c_str();
}

std::string quoted(const std::string &text) { return "\"" + text + "\""; }

template <typename Moves>
std::string move_list(const Moves &moves) {
    std::string out = "[";
    for (const Move &move : moves) out += (out.size() > 1 ? "," : "") + quoted(chess::uci::moveToUci(move));
    return out + "]";
}

std::string text_list(const std::vector<std::string> &items) {
    std::string out = "[";
    for (const std::string &item : items) out += (out.size() > 1 ? "," : "") + quoted(item);
    return out + "]";
}

// Moves in standard notation, such as Nf3, played on from the current board.
std::vector<std::string> to_san(const std::vector<Move> &line) {
    std::vector<std::string> out;
    Board copy = board;
    for (const Move &move : line) {
        out.push_back(chess::uci::moveToSan(copy, move));
        copy.makeMove(move);
    }
    return out;
}

// Scores are given from White's side, which is what an evaluation bar shows.
std::string to_json(const SearchResult &r) {
    const int sign = board.sideToMove() == Color::WHITE ? 1 : -1;
    std::ostringstream out;
    out << "{\"best\":" << quoted(r.best == Move::NO_MOVE ? "" : chess::uci::moveToUci(r.best))
        << ",\"depth\":" << r.depth << ",\"score\":" << sign * r.score << ",\"mate\":" << sign * mate_in(r.score)
        << ",\"nodes\":" << r.nodes << ",\"ms\":" << static_cast<int>(r.seconds * 1000)
        << ",\"line\":" << text_list(to_san(r.line)) << "}";
    return out.str();
}

const char *result_name(chess::GameResultReason reason) {
    switch (reason) {
        case chess::GameResultReason::CHECKMATE: return "checkmate";
        case chess::GameResultReason::STALEMATE: return "stalemate";
        case chess::GameResultReason::INSUFFICIENT_MATERIAL: return "insufficient material";
        case chess::GameResultReason::FIFTY_MOVE_RULE: return "fifty-move rule";
        case chess::GameResultReason::THREEFOLD_REPETITION: return "threefold repetition";
        default: return "";
    }
}

}  // namespace

extern "C" {

// Sets the board to `fen` (empty for the normal start) and plays `moves`, a
// space-separated list in UCI notation. The whole game is replayed each time so
// that repetitions are known. Returns 0 and leaves the board alone if a move is
// illegal.
EMSCRIPTEN_KEEPALIVE int set_position(const char *fen, const char *moves) {
    Board next(*fen ? fen : chess::constants::STARTPOS);
    std::vector<std::string> played;
    std::istringstream words(moves);
    std::string word;
    while (words >> word) {
        const Move move = parse_move(next, word);
        if (move == Move::NO_MOVE) return 0;
        played.push_back(chess::uci::moveToSan(next, move));
        next.makeMove(move);
    }
    board = next;
    history = std::move(played);
    return 1;
}

// {fen, turn: "w"|"b", check, legal: [uci...], history: [san...], result: "" | reason}
EMSCRIPTEN_KEEPALIVE const char *status() {
    Movelist legal;
    chess::movegen::legalmoves(legal, board);
    const auto [reason, result] = board.isGameOver();
    return reply("{\"fen\":" + quoted(board.getFen()) +
                 ",\"turn\":" + (board.sideToMove() == Color::WHITE ? "\"w\"" : "\"b\"") +
                 ",\"check\":" + (board.inCheck() ? "true" : "false") + ",\"legal\":" + move_list(legal) +
                 ",\"history\":" + text_list(history) +
                 ",\"result\":" + quoted(result == chess::GameResult::NONE ? "" : result_name(reason)) + "}");
}

// Loads a Polyglot book from memory. The engine plays without one until then.
EMSCRIPTEN_KEEPALIVE int load_book(const unsigned char *data, int size) { return book.load(data, size); }

// A weighted random book move, or "" when out of book.
EMSCRIPTEN_KEEPALIVE const char *book_move() {
    const Move move = book.pick(board, rng);
    return reply(move == Move::NO_MOVE ? "" : chess::uci::moveToUci(move));
}

static const char *search_with(const Limits &limits) {
    return reply(to_json(searcher.search(board, limits, [](const SearchResult &r) {
        report_depth(to_json(r).c_str());
    })));
}

// Searches for `movetime_ms` (0 for no limit) or to `depth`, whichever comes
// first. Blocks, so call it from a worker.
EMSCRIPTEN_KEEPALIVE const char *go(int movetime_ms, int depth) {
    return search_with({depth, movetime_ms});
}

// Searches with `left_ms` on the engine's game clock, keeping a little back for
// the page's own work.
EMSCRIPTEN_KEEPALIVE const char *go_on_clock(int left_ms) {
    return search_with(limits_from_clock(left_ms, 0, 0, 200));
}

EMSCRIPTEN_KEEPALIVE void new_game() { searcher.clear(); }

}  // extern "C"
