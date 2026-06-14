// Minimal UCI wrapper around the Strategos engine.
// Supports: uci, isready, ucinewgame, position fen <FEN> [moves ...],
//           position startpos [moves ...],
//           go [depth N] [movetime MS] [wtime MS btime MS [winc MS] [binc MS] [movestogo N]],
//           quit.
// Reuses init(), init_eval_masks(), alpha_beta(), hash_table from engine.cpp.

#define ENGINE_AS_LIB
#include "engine.cpp"
#include <sstream>

static void apply_trailing_moves(chess::Board &board, const std::string &tail) {
    std::istringstream iss(tail);
    std::string tok;
    while (iss >> tok) {
        board.makeMove(chess::uci::uciToMove(board, tok));
    }
}

// Parse "<token> N" out of `line`, return N or -1 if absent.
static int parse_int_after(const std::string &line, const std::string &token) {
    size_t p = line.find(token);
    if (p == std::string::npos) return -1;
    p += token.size();
    while (p < line.size() && line[p] == ' ') ++p;
    if (p >= line.size()) return -1;
    try { return std::stoi(line.substr(p)); }
    catch (...) { return -1; }
}

// Convert UCI clock info (wtime/btime/winc/binc/movestogo) into a per-move
// budget in ms. Heuristic: divide our remaining time by `movestogo` (or 30
// for sudden-death), add ~80% of our increment, then cap at 80% of remaining
// time to leave a flag-safety margin.
static int budget_from_clock(int our_time_ms, int our_inc_ms, int movestogo) {
    if (our_time_ms <= 0) return 1000;
    int slots = movestogo > 0 ? movestogo : 30;
    int budget = our_time_ms / slots;
    if (our_inc_ms > 0) budget += (our_inc_ms * 8) / 10;
    int cap = (our_time_ms * 8) / 10;
    if (budget > cap) budget = cap;
    if (budget < 50) budget = 50;
    return budget;
}

int main() {
    init();
    init_eval_masks();
    chess::Board board(chess::constants::STARTPOS);
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "uci") {
            std::cout << "id name Strategos\n"
                      << "id author Y-Harsha-Vardhan\n"
                      << "uciok\n" << std::flush;
        } else if (line == "isready") {
            std::cout << "readyok\n" << std::flush;
        } else if (line == "ucinewgame") {
            hash_table.clear();
            clear_data();
        } else if (line.rfind("position", 0) == 0) {
            size_t fp = line.find("fen ");
            size_t sp = line.find("startpos");
            size_t mp = line.find(" moves ");
            if (fp != std::string::npos) {
                std::string fen = (mp != std::string::npos)
                    ? line.substr(fp + 4, mp - (fp + 4))
                    : line.substr(fp + 4);
                board = chess::Board(fen);
            } else if (sp != std::string::npos) {
                board = chess::Board(chess::constants::STARTPOS);
            }
            if (mp != std::string::npos) {
                apply_trailing_moves(board, line.substr(mp + 7));
            }
        } else if (line.rfind("go", 0) == 0) {
            int depth        = parse_int_after(line, "depth");
            int movetime_ms  = parse_int_after(line, "movetime");
            int wtime        = parse_int_after(line, "wtime");
            int btime        = parse_int_after(line, "btime");
            int winc         = parse_int_after(line, "winc");
            int binc         = parse_int_after(line, "binc");
            int movestogo    = parse_int_after(line, "movestogo");

            // Resolve effective per-move budget.
            if (movetime_ms < 0 && (wtime > 0 || btime > 0)) {
                bool we_are_white = board.sideToMove() == chess::Color::WHITE;
                int our_time = we_are_white ? wtime : btime;
                int our_inc  = we_are_white ? winc  : binc;
                if (our_inc < 0) our_inc = 0;
                movetime_ms = budget_from_clock(our_time, our_inc, movestogo);
            }
            if (depth < 0) depth = MAX_DEPTH;

            hash_table.clear();
            clear_data();
            int num_nodes = 0;
            auto t0 = std::chrono::system_clock::now();
            chess::Move best;
            int max_d = (depth > MAX_DEPTH) ? MAX_DEPTH : depth;
            for (int cd = 1; cd <= max_d; cd++) {
                alpha_beta(-INFINITE, INFINITE, cd, board, num_nodes);
                best = hash_table[board.zobrist()].first.first.first;
                if (movetime_ms > 0) {
                    auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now() - t0).count();
                    if (dt >= movetime_ms) break;
                }
            }
            std::cout << "bestmove " << chess::uci::moveToUci(best) << "\n" << std::flush;
        } else if (line == "quit") {
            break;
        }
    }
    return 0;
}
