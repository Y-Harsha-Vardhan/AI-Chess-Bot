// Turns the text positions from tune/generate.cpp into a compact file for train.py.
//
//     pack positions.packed < positions.txt
//
// Each record is 70 bytes: 32 piece numbers, the search score, the result and the
// score of the hand-written evaluation (for comparison), all as the side to move sees
// them. A piece number is colour * 384 + kind * 64 + square, where colour 0 is the side
// to move and squares are flipped for Black; unused places hold 768.

#define ENGINE_AS_LIB
#include "../engine/engine.cpp"

using namespace strategos;

struct Record {
    std::uint16_t pieces[32];
    std::int16_t score;
    std::int16_t result;  // 2 won, 1 drawn, 0 lost
    std::int16_t by_hand;
};
static_assert(sizeof(Record) == 70);

int main(int argc, char **argv) {
    std::ofstream out(argc == 2 ? argv[1] : "", std::ios::binary);
    if (!out) {
        std::cerr << "usage: pack OUTPUT < positions.txt\n";
        return 2;
    }
    std::ios::sync_with_stdio(false);
    long count = 0, skipped = 0;
    for (std::string line; std::getline(std::cin, line);) {
        const std::size_t first = line.find(';'), second = line.find(';', first + 1);
        if (first == std::string::npos || second == std::string::npos) {
            skipped++;
            continue;
        }
        const Board board(line.substr(0, first));
        const bool white = board.sideToMove() == Color::WHITE;
        const int score = std::stoi(line.substr(second + 1));
        const int result = int(std::stof(line.substr(first + 1)) * 2);
        Record r;
        std::fill(std::begin(r.pieces), std::end(r.pieces), std::uint16_t{768});
        int n = 0;
        for (Bitboard all = board.occ(); !all.empty();) {
            const int sq = all.pop();
            const auto piece = board.at(chess::Square(sq));
            const bool own = piece.color() == board.sideToMove();
            r.pieces[n++] = std::uint16_t((own ? 0 : 384) + 64 * int(piece.type()) + (white ? sq : sq ^ 56));
        }
        r.score = std::int16_t(white ? score : -score);
        r.result = std::int16_t(white ? result : 2 - result);
        r.by_hand = std::int16_t(evaluate(board));
        out.write(reinterpret_cast<const char *>(&r), sizeof r);
        count++;
    }
    std::cerr << count << " positions packed, " << skipped << " lines skipped\n";
}
