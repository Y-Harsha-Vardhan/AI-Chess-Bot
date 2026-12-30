// UCI front end for Strategos.
// Supports: uci, isready, ucinewgame, position fen <FEN> [moves ...],
//           position startpos [moves ...],
//           go [depth N] [movetime MS] [wtime MS btime MS [winc MS] [binc MS] [movestogo N]],
//           setoption name Move Overhead value MS, bench [depth], quit.

#define ENGINE_AS_LIB
#include "engine.cpp"

#include <sstream>

using namespace strategos;

// Fixed positions for `bench`. The node total is a fingerprint of the search:
// it must not move when a change is only meant to make the engine faster.
static const char *BENCH_POSITIONS[] = {
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
    "r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P1B2/2PBPN2/PP1N1PPP/R2QK2R w KQ - 0 8",
    "rnbqkbnr/ppp2ppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3",
    "r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3",
    "rnbqkb1r/pp2pppp/3p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R b KQkq - 2 5",
    "rnbq1rk1/ppp1ppbp/3p1np1/8/2PPP3/2N2N2/PP3PPP/R1BQKB1R w KQ - 2 6",
    "r2q1rk1/ppp2ppp/2np1n2/2b1p1B1/2B1P1b1/2NP1N2/PPP2PPP/R2Q1RK1 w - - 6 8",
    "r1b1kb1r/ppp1pppp/2n5/q2P4/4pB2/2P1Q3/P3PPPP/R3KBNR b KQkq - 0 11",
    "2rq1rk1/pb1n1ppN/4p3/1pb5/3P1Pn1/P1N5/1PQ1B1PP/R1B2RK1 b - - 0 16",
    "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    "8/pp3k2/2p2p2/3p1P2/3P2P1/2P1K3/PP6/8 w - - 0 40",
    "4rrk1/pp1n3p/3q2pQ/2p1pb2/2PP4/2P3N1/P2B2PP/4RRK1 b - - 7 19",
    "3r2k1/5ppp/p3p3/1p6/8/1P2P1P1/P4P1P/2R3K1 w - - 0 25",
};

static void bench(int depth) {
    Searcher searcher;
    std::uint64_t nodes = 0;
    double seconds = 0;
    for (const char *fen : BENCH_POSITIONS) {
        searcher.clear();
        const SearchResult r = searcher.search(Board(fen), {depth, 0});
        std::cout << chess::uci::moveToUci(r.best) << " " << r.nodes << "  " << fen << "\n";
        nodes += r.nodes;
        seconds += r.seconds;
    }
    std::cout << "bench depth " << depth << " nodes " << nodes << " nps "
              << static_cast<std::uint64_t>(nodes / std::max(seconds, 1e-9)) << "\n" << std::flush;
}

static void print_info(const SearchResult &r) {
    std::cout << "info depth " << r.depth << " score ";
    if (const int mate = mate_in(r.score)) std::cout << "mate " << mate;
    else std::cout << "cp " << r.score;
    std::cout << " nodes " << r.nodes << " time " << static_cast<int>(r.seconds * 1000) << " pv";
    for (const Move &move : r.line) std::cout << " " << chess::uci::moveToUci(move);
    std::cout << "\n" << std::flush;
}

static void set_position(Board &board, std::istringstream &args) {
    std::string word, fen;
    args >> word;
    if (word == "startpos") {
        fen = chess::constants::STARTPOS;
        args >> word;  // "moves", if present
    } else if (word == "fen") {
        while (args >> word && word != "moves") fen += (fen.empty() ? "" : " ") + word;
    } else {
        return;
    }
    board = Board(fen);
    while (args >> word) {
        const Move move = parse_move(board, word);
        if (move == Move::NO_MOVE) {
            std::cout << "info string illegal move " << word << "\n" << std::flush;
            return;
        }
        board.makeMove(move);
    }
}

static Limits parse_limits(std::istringstream &args, Color side, int overhead_ms) {
    Limits limits;
    bool has_clock = false;
    int time[2] = {0, 0}, inc[2] = {0, 0}, moves_to_go = 0;
    std::string word;
    while (args >> word) {
        if (word == "depth") args >> limits.depth;
        else if (word == "movetime") args >> limits.movetime_ms;
        else if (word == "wtime") { args >> time[0]; has_clock = true; }
        else if (word == "btime") { args >> time[1]; has_clock = true; }
        else if (word == "winc") args >> inc[0];
        else if (word == "binc") args >> inc[1];
        else if (word == "movestogo") args >> moves_to_go;
    }
    if (has_clock && limits.movetime_ms <= 0) {
        const int us = side == Color::WHITE ? 0 : 1;
        const int depth = limits.depth;
        limits = limits_from_clock(time[us], inc[us], moves_to_go, overhead_ms);
        limits.depth = depth;
    }
    return limits;
}

int main() {
    Searcher searcher;
    Board board(chess::constants::STARTPOS);
    int overhead_ms = 10;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream args(line);
        std::string command;
        args >> command;
        if (command == "uci") {
            std::cout << "id name Strategos\nid author Y-Harsha-Vardhan\n"
                      << "option name Move Overhead type spin default 10 min 0 max 5000\nuciok\n" << std::flush;
        } else if (command == "isready") {
            std::cout << "readyok\n" << std::flush;
        } else if (command == "setoption") {
            std::string name, move, overhead, value;  // setoption name Move Overhead value N
            int ms = 0;
            if (args >> name >> move >> overhead >> value >> ms && move == "Move" && overhead == "Overhead")
                overhead_ms = std::clamp(ms, 0, 5000);
        } else if (command == "ucinewgame") {
            searcher.clear();
        } else if (command == "position") {
            set_position(board, args);
        } else if (command == "go") {
            const SearchResult r = searcher.search(board, parse_limits(args, board.sideToMove(), overhead_ms), print_info);
            std::cout << "bestmove " << (r.best == Move::NO_MOVE ? "0000" : chess::uci::moveToUci(r.best)) << "\n"
                      << std::flush;
        } else if (command == "bench") {
            int depth = 5;
            args >> depth;
            bench(depth);
        } else if (command == "quit") {
            break;
        }
    }
}
