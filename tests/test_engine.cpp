// Unit tests for the engine internals. Run with `make check`.

#define ENGINE_AS_LIB
#include "../engine/engine.cpp"

using namespace strategos;

static int failures = 0;
#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::cout << "FAIL line " << __LINE__ << ": " << #condition << "\n"; \
            failures++;                                                         \
        }                                                                       \
    } while (0)

static SearchResult search(const std::string &fen, int depth) {
    Searcher searcher(16);
    return searcher.search(Board(fen), {depth, 0});
}

static void evaluation_is_colour_blind() {
    // Each pair is the same position with colours swapped and the board flipped.
    const char *pairs[][2] = {
        {"r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3",
         "rnbqkb1r/pppp1ppp/5n2/4p3/4P3/2N5/PPPP1PPP/R1BQKBNR b KQkq - 0 3"},
        {"6k1/8/3P4/8/8/7p/8/R5K1 w - - 0 1", "r5k1/8/7P/8/8/3p4/8/6K1 b - - 0 1"},
    };
    for (const auto &pair : pairs) CHECK(evaluate(Board(pair[0])) == evaluate(Board(pair[1])));
    CHECK(evaluate(Board(chess::constants::STARTPOS)) == TO_MOVE[0].mg);  // equal but for the move
}

static void evaluation_follows_the_phase() {
    // With queens and rooks on, the king belongs in the corner; in a pawn ending, in the centre.
    CHECK(evaluate(Board("r2q1rk1/8/8/8/8/8/8/R2Q1RK1 w - - 0 1")) > evaluate(Board("r2q1rk1/8/8/8/3K4/8/8/R2Q1R2 w - - 0 1")));
    CHECK(evaluate(Board("6k1/p7/8/8/3K4/8/P7/8 w - - 0 1")) > evaluate(Board("6k1/p7/8/8/8/8/P7/6K1 w - - 0 1")));
}

static void search_handles_game_endings() {
    const SearchResult mate = search("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", 4);
    CHECK(chess::uci::moveToUci(mate.best) == "a1a8");
    CHECK(mate_in(mate.score) == 1);
    // Mate delivered by the 100th half-move still wins.
    CHECK(mate_in(search("6k1/5ppp/8/8/8/8/8/R5K1 w - - 99 80", 3).score) == 1);
    // Any quiet move on the 100th half-move draws.
    CHECK(search("6k1/8/8/8/8/8/8/R5K1 w - - 99 80", 3).score == 0);
    // Already mated, already stalemated: no move to return.
    CHECK(search("R5k1/5ppp/8/8/8/8/8/6K1 b - - 0 1", 3).best == Move::NO_MOVE);
    CHECK(search("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", 3).best == Move::NO_MOVE);
}

static void repetition_uses_game_history() {
    // White is lost but can bring back an earlier position.
    Board board("6k1/5ppp/8/8/8/8/q7/6K1 w - - 0 1");
    for (const char *move : {"g1f1", "g8f8", "f1g1", "f8g8", "g1f1", "g8f8", "f1g1", "f8g8"})
        board.makeMove(parse_move(board, move));
    CHECK(game_over(board));
}

static void search_sees_recaptures() {
    // One ply deep, the knight on d5 looks free, but the pawn on c6 takes the queen back.
    const SearchResult guarded = search("r4rk1/pp3ppp/2p5/3n4/8/8/PPPQ1PPP/R4RK1 w - - 0 1", 1);
    CHECK(chess::uci::moveToUci(guarded.best) != "d2d5");
    // With that pawn still on c7 it really is free.
    CHECK(chess::uci::moveToUci(search("r4rk1/ppp2ppp/8/3n4/8/8/PPPQ1PPP/R4RK1 w - - 0 1", 1).best) == "d2d5");
    // A side in check may not stand still: 1.Qxf7 is mate, found at depth 1.
    CHECK(mate_in(search("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", 1).score) == 1);
}

static void null_move_respects_zugzwang() {
    // After 1.Ra6 any Black move allows mate, but passing would hold.
    // Late move reductions may delay finding it by a ply or two, never for good.
    for (int depth = 5; depth <= 9; depth++) {
        const SearchResult r = search("kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1", depth);
        CHECK(chess::uci::moveToUci(r.best) == "a1a6");
        CHECK(mate_in(r.score) == 2);
    }
}

static void line_is_legal() {
    const char *fen = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    const SearchResult r = search(fen, 5);
    Board board(fen);
    CHECK(!r.line.empty() && r.line.front() == r.best);
    for (const Move &move : r.line) {
        const Move legal = parse_move(board, chess::uci::moveToUci(move));
        CHECK(legal == move);
        if (legal != move) break;
        board.makeMove(move);
    }
}

static void search_is_repeatable_and_on_time() {
    // En passant positions used to read past an array and vary between runs.
    const char *fen = "rnbqkbnr/ppp2ppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3";
    CHECK(search(fen, 5).nodes == search(fen, 5).nodes);

    Searcher searcher;
    for (const char *busy : {"r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P1B2/2PBPN2/PP1N1PPP/R2QK2R w KQ - 0 8",
                             "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"}) {
        const SearchResult r = searcher.search(Board(busy), {MAX_DEPTH, 300});
        CHECK(r.best != Move::NO_MOVE);
        CHECK(r.seconds < 0.35);
    }
}

static void clock_is_shared_sensibly() {
    for (int time : {-50, 0, 1, 40, 500, 10000, 600000}) {
        for (int inc : {0, 1000}) {
            for (int moves_to_go : {0, 1, 40}) {
                for (int overhead : {0, 10, 1000}) {
                    const Limits limits = limits_from_clock(time, inc, moves_to_go, overhead);
                    CHECK(limits.enough_ms >= 1);
                    CHECK(limits.enough_ms <= limits.movetime_ms);
                    CHECK(limits.movetime_ms <= std::max(1, time / 2));
                }
            }
        }
    }
    // A long game with no increment, on a connection that costs 200 ms a move.
    int left = 600000;
    for (int move = 0; move < 130; move++) left -= limits_from_clock(left, 0, 0, 200).movetime_ms / 2 + 200;
    CHECK(left > 0);
    // More time on the clock means more time for the move.
    CHECK(limits_from_clock(600000).movetime_ms > limits_from_clock(60000).movetime_ms);
}

static void book_is_complete(const std::string &path) {
    OpeningBook book;
    CHECK(book.load(path));
    CHECK(book.entries().size() == 121160);

    // Walk the book from the start: every known position must yield a move.
    std::vector<std::uint64_t> keys;
    for (const auto &entry : book.entries()) keys.push_back(entry.key);
    std::vector<Board> frontier{Board(chess::constants::STARTPOS)};
    std::vector<std::uint64_t> seen;
    int visited = 0, missed = 0, castles = 0;
    for (int ply = 0; ply < 10; ply++) {
        std::vector<Board> next;
        for (const Board &board : frontier) {
            for (const auto &[move, weight] : book.moves(board)) {
                castles += move.typeOf() == Move::CASTLING;
                Board child = board;
                child.makeMove(move);
                if (!std::binary_search(keys.begin(), keys.end(), child.hash())) continue;
                const auto at = std::lower_bound(seen.begin(), seen.end(), child.hash());
                if (at != seen.end() && *at == child.hash()) continue;
                seen.insert(at, child.hash());
                visited++;
                missed += book.best(child) == Move::NO_MOVE;
                next.push_back(child);
            }
        }
        frontier = std::move(next);
    }
    std::cout << "book walk: " << visited << " positions, " << missed << " missed, " << castles << " castling moves\n";
    CHECK(visited > 1000);
    CHECK(missed == 0);
    CHECK(castles > 0);

    std::mt19937 rng(1);
    Movelist legal;
    const Board start(chess::constants::STARTPOS);
    chess::movegen::legalmoves(legal, start);
    for (int i = 0; i < 50; i++) {
        const Move move = book.pick(start, rng);
        CHECK(std::find(legal.begin(), legal.end(), move) != legal.end());
    }
    CHECK(book.best(Board("6k1/8/8/8/8/8/8/R5K1 w - - 0 1")) == Move::NO_MOVE);
}

static void exchanges_are_counted() {
    const auto loses = [](const char *fen, const char *move) {
        const Board board(fen);
        return loses_material(board, chess::uci::uciToMove(board, move));
    };
    CHECK(loses("k7/8/3p4/4p3/8/8/8/K3Q3 w - - 0 1", "e1e5"));           // pawn guarded by a pawn
    CHECK(!loses("k7/8/8/4p3/8/8/8/K3Q3 w - - 0 1", "e1e5"));            // unguarded
    CHECK(!loses("k3r3/8/8/4p3/8/8/4R3/K3R3 w - - 0 1", "e2e5"));        // second rook behind the first
    CHECK(loses("k3r3/4r3/8/4p3/8/8/4R3/K3R3 w - - 0 1", "e2e5"));       // but they have two as well
    CHECK(!loses("8/8/3k4/4p3/8/8/4R3/K3Q3 w - - 0 1", "e2e5"));         // king may not take a guarded rook
    CHECK(loses("8/8/3k4/4p3/8/8/4R3/K7 w - - 0 1", "e2e5"));            // but takes a lone one
}

// The network's sums are updated piece by piece; they must equal sums made from nothing,
// whatever order positions come in. Swapping colours must not change a score either.
static void network_keeps_in_step() {
    std::mt19937 rng(5);
    NetworkScorer kept;
    int wrong = 0, scores = 0;
    for (int game = 0; game < 40; game++) {
        Board board(chess::constants::STARTPOS);
        for (int ply = 0; ply < 120; ply++) {
            Movelist moves;
            chess::movegen::legalmoves(moves, board);
            if (moves.empty()) break;
            board.makeMove(moves[int(rng() % unsigned(moves.size()))]);
            const int score = kept.score(board, ply % 3 ? ply : int(rng() % 96));
            scores += score != 0;
            wrong += score != NetworkScorer().score(board, 0);
        }
    }
    CHECK(wrong == 0);
    CHECK(scores > 1000);
    NetworkScorer network;
    CHECK(network.score(Board("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3"), 0) ==
          network.score(Board("rnbqkb1r/pppp1ppp/5n2/4p3/4P3/2N5/PPPP1PPP/R1BQKBNR b KQkq - 0 3"), 0));
}

static void remembered_scores_are_right() {
    std::mt19937 rng(11);
    ScoreCache cache;
    int wrong = 0;
    for (int game = 0; game < 200; game++) {
        Board board(chess::constants::STARTPOS);
        for (int ply = 0; ply < 150; ply++) {
            Movelist moves;
            chess::movegen::legalmoves(moves, board);
            if (moves.empty()) break;
            board.makeMove(moves[int(rng() % unsigned(moves.size()))]);
            wrong += cache.evaluate(board) != evaluate(board);
            wrong += cache.evaluate(board) != evaluate(board);
        }
    }
    CHECK(wrong == 0);
}

// The filter may be unsure, but it must never rule out a move that does give check.
static void no_check_is_filtered_out() {
    std::mt19937 rng(7);
    int checks = 0, wrong = 0, sure = 0, moves_seen = 0;
    for (int game = 0; game < 300; game++) {
        Board board(chess::constants::STARTPOS);
        for (int ply = 0; ply < 120; ply++) {
            Movelist moves;
            chess::movegen::legalmoves(moves, board);
            if (moves.empty()) break;
            const CheckFilter filter(board);
            for (const Move &move : moves) {
                const bool possible = filter.may_check(board, move);
                board.makeMove(move);
                const bool check = board.inCheck();
                board.unmakeMove(move);
                moves_seen++;
                checks += check;
                sure += !possible;
                wrong += check && !possible;
            }
            board.makeMove(moves[int(rng() % unsigned(moves.size()))]);
        }
    }
    CHECK(checks > 1000);
    CHECK(wrong == 0);
    CHECK(sure > moves_seen / 2);  // otherwise it saves nothing
}

int main(int argc, char **argv) {
    evaluation_is_colour_blind();
    evaluation_follows_the_phase();
    search_handles_game_endings();
    repetition_uses_game_history();
    search_sees_recaptures();
    null_move_respects_zugzwang();
    line_is_legal();
    search_is_repeatable_and_on_time();
    clock_is_shared_sensibly();
    exchanges_are_counted();
    no_check_is_filtered_out();
    remembered_scores_are_right();
    network_keeps_in_step();
    book_is_complete(argc > 1 ? argv[1] : "engine/Titans.bin");
    std::cout << (failures ? "FAILED\n" : "all engine tests passed\n");
    return failures ? 1 : 0;
}
