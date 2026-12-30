// Standalone Polyglot opening book probe.
// Loads Titans.bin and queries it for a handful of standard opening
// positions, printing the book move (if any) for each one.

#define ENGINE_AS_LIB
#include "engine.cpp"

struct Probe {
    const char* name;
    const char* fen;
};

int main() {
    strategos::OpeningBook book;
    if (!book.load("Titans.bin")) {
        std::cout << "Titans.bin not found\n";
        return 1;
    }
    std::cout << "Book entries loaded: " << book.entries().size() << "\n\n";

    Probe probes[] = {
        {"Startpos",                "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"},
        {"After 1.e4",              "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1"},
        {"After 1.d4",              "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq - 0 1"},
        {"After 1.e4 e5",           "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2"},
        {"After 1.e4 c5 (Sicilian)","rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2"},
        {"After 1.d4 d5",           "rnbqkbnr/ppp1pppp/8/3p4/3P4/8/PPP1PPPP/RNBQKBNR w KQkq - 0 2"},
        {"After 1.d4 Nf6",          "rnbqkb1r/pppppppp/5n2/8/3P4/8/PPP1PPPP/RNBQKBNR w KQkq - 0 2"},
        {"After 1.c4 (English)",    "rnbqkbnr/pppppppp/8/8/2P5/8/PP1PPPPP/RNBQKBNR b KQkq - 0 1"},
        {"After 1.Nf3",             "rnbqkbnr/pppppppp/8/8/8/5N2/PPPPPPPP/RNBQKB1R b KQkq - 0 1"},
    };

    for (const auto& p : probes) {
        const chess::Move move = book.best(chess::Board(p.fen));
        std::cout << "  " << p.name << ": "
                  << (move == chess::Move::NO_MOVE ? "(not in book)" : chess::uci::moveToUci(move)) << "\n";
    }
}
