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
    init_book();
    std::cout << "Book entries loaded: " << opening_entries_count << "\n\n";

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
        chess::Board b(p.fen);
        int idx = get_move_from_book(b);
        if (idx == -1) {
            std::cout << "  " << p.name << ": (not in book)\n";
        } else {
            std::string mv = get_uci_from_polyglot_move(
                bigEndianToLittleEndian16(entries[idx].move));
            std::cout << "  " << p.name << ": " << mv << "\n";
        }
    }
    free_book();
    return 0;
}
