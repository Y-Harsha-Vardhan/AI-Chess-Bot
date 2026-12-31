// Plays fast games of the engine against itself and saves calm positions with the
// result of their game, as data for tuning the evaluation.
//
//     generate GAMES SEED [DEPTH] > positions.txt
//
// Each line is "FEN;R;S": R is White's result (1, 0.5 or 0) and S the score the search
// gave the position, in centipawns for White.

#define ENGINE_AS_LIB
#include "../engine/engine.cpp"

using namespace strategos;

namespace {

constexpr int MAX_PLIES = 400;     // counted as a draw
constexpr int BALANCED = 150;      // centipawns; openings outside this are thrown away
constexpr int DECIDED = 1500;      // a score this high for DECIDED_PLIES in a row ends the game
constexpr int DECIDED_PLIES = 6;
constexpr int RANDOM_PLIES = 4;
constexpr int KEEP_ONE_IN = 4;     // neighbouring positions are nearly the same

// A few book moves and four random ones. The engine always answers a position the same
// way, so the same opening means the same game: with two random moves half were repeats,
// with four only one in fifty.
Board random_opening(const OpeningBook &book, std::mt19937 &rng) {
    Board board(chess::constants::STARTPOS);
    const int book_plies = 2 + int(rng() % 9);
    for (int ply = 0; ply < book_plies + RANDOM_PLIES; ply++) {
        Move move = ply < book_plies ? book.pick(board, rng) : Move(Move::NO_MOVE);
        if (move == Move::NO_MOVE) {
            Movelist moves;
            chess::movegen::legalmoves(moves, board);
            if (moves.empty()) break;
            move = moves[int(rng() % unsigned(moves.size()))];
        }
        board.makeMove(move);
    }
    return board;
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::cerr << "usage: generate GAMES SEED [DEPTH]\n";
        return 2;
    }
    const int games = std::atoi(argv[1]);
    std::mt19937 rng(static_cast<unsigned>(std::atoi(argv[2])));
    const Limits limits{argc > 3 ? std::atoi(argv[3]) : 7, 0, 0};
    OpeningBook book;
    if (!book.load("engine/Titans.bin")) {
        std::cerr << "run from the repository root: engine/Titans.bin not found\n";
        return 1;
    }

    Searcher searcher(18);
    int won = 0, drawn = 0, lost = 0;
    while (won + drawn + lost < games) {
        Board board = random_opening(book, rng);
        searcher.clear();
        std::vector<std::pair<std::string, int>> kept;
        double result = 0.5;
        int decided = 0;
        for (int ply = 0;; ply++) {
            Movelist moves;
            chess::movegen::legalmoves(moves, board);
            const bool white = board.sideToMove() == Color::WHITE;
            if (moves.empty()) {
                if (board.inCheck()) result = white ? 0 : 1;
                break;
            }
            if (ply >= MAX_PLIES || board.isHalfMoveDraw() || board.isInsufficientMaterial() || board.isRepetition(2)) break;

            const SearchResult found = searcher.search(board, limits);
            if (ply == 0 && std::abs(found.score) > BALANCED) {
                result = -1;
                break;
            }
            decided = std::abs(found.score) >= DECIDED ? decided + 1 : 0;
            if (decided >= DECIDED_PLIES) {
                result = (found.score > 0) == white ? 1 : 0;
                break;
            }
            // Calm only: the evaluation is never asked to see a capture or a check coming.
            if (!board.inCheck() && !board.isCapture(found.best) && found.best.typeOf() == Move::NORMAL &&
                std::abs(found.score) < 1000 && rng() % KEEP_ONE_IN == 0)
                kept.push_back({board.getFen(), white ? found.score : -found.score});
            board.makeMove(found.best);
        }
        if (result < 0) continue;
        (result == 1 ? won : result == 0 ? lost : drawn)++;
        for (const auto &[fen, score] : kept)
            std::cout << fen << ';' << (result == 1 ? "1" : result == 0 ? "0" : "0.5") << ';' << score << '\n';
    }
    std::cerr << "White won " << won << ", drew " << drawn << ", lost " << lost << "\n";
}
