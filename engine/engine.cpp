// Strategos: a small alpha-beta chess engine.
//
//   1. Evaluation     material + square profiles, tapered by phase
//   2. Hash table     fixed-size transposition table
//   3. Search         iterative-deepening negamax with a hard time limit
//   4. Opening book   Polyglot reader
//   5. Command line   play a game in the terminal
//
// Move generation, FEN and UCI notation come from chess.hpp (Disservin's
// chess-library, MIT). Define ENGINE_AS_LIB to include this file without main().

#include "chess.hpp"
#include "network.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace strategos {

using chess::Bitboard;
using chess::Board;
using chess::Color;
using chess::Move;
using chess::Movelist;
using chess::PieceType;

// ---------------------------------------------------------------------------
// 1. Evaluation
// ---------------------------------------------------------------------------

// Every positional term has a middlegame and an endgame value. The two totals
// are blended by how much material is left, so no term switches on abruptly.
struct Score {
    int mg = 0;
    int eg = 0;
    constexpr Score &operator+=(Score o) { mg += o.mg; eg += o.eg; return *this; }
    constexpr Score &operator-=(Score o) { mg -= o.mg; eg -= o.eg; return *this; }
};

// Indexed by PieceType: pawn, knight, bishop, rook, queen, king.
constexpr int PIECE_VALUE[6]  = {100, 300, 320, 500, 900, 0};
constexpr int PHASE_WEIGHT[6] = {0, 1, 1, 2, 4, 0};
constexpr int FULL_PHASE      = 24;

// Instead of a hand-typed 64-square table, a piece's taste in squares is
// described by a profile:
//   rank[r]   bonus for standing on rank r, counted from its own side
//   file[f]   bonus by distance from the middle: d/e, c/f, b/g, a/h
//   centre    extra pull towards the four central squares
struct Profile {
    int rank[8];
    int file[4];
    int centre;
};

constexpr Profile MIDDLEGAME[6] = {
    {{0, -20, -27, -28, -26, -3, 70, 0}, {-44, -34, -33, -26}, 5},  // pawn
    {{-8, -1, -4, 16, 20, 33, 2, -45}, {16, 13, -1, -13}, -1},  // knight
    {{-6, 7, -6, 1, -4, 3, -9, -17}, {-18, -9, -5, -2}, 3},  // bishop
    {{-29, -34, -35, -33, -8, 11, 14, -3}, {-16, -21, -30, -46}, -1},  // rook
    {{-3, 10, 2, 0, 3, 10, -2, 16}, {16, 12, 5, 2}, -1},  // queen
    {{-4, -18, -31, -31, -35, -35, -34, -43}, {2, -12, 12, 2}, 1},  // king
};

constexpr Profile ENDGAME[6] = {
    {{0, 0, 3, 6, 14, 27, 95, 0}, {6, 3, -4, -6}, -4},  // pawn
    {{-30, -28, -8, 3, 9, 1, -17, -38}, {-9, -14, -26, -39}, 1},  // knight
    {{-17, -24, -10, 0, 0, -7, -3, -5}, {-13, -14, -15, -23}, 1},  // bishop
    {{-12, -18, -10, 7, 13, 13, 10, 16}, {-8, -6, -4, 1}, 1},  // rook
    {{-19, -39, -2, 17, 26, 28, 26, 12}, {11, 11, 6, 10}, 5},  // queen
    {{-39, -13, 0, 4, 6, 23, 24, -9}, {2, 6, 3, -14}, 0},  // king
};

constexpr int profile_value(const Profile &p, int square) {
    const int rank = square / 8, file = square % 8;
    const int from_mid_file = file < 4 ? 3 - file : file - 4;
    const int from_mid_rank = rank < 4 ? 3 - rank : rank - 4;
    return p.rank[rank] + p.file[from_mid_file] +
           p.centre * (3 - from_mid_file) * (3 - from_mid_rank);
}

// Material and profile combined, from White's point of view. Black reads the
// same tables through a vertical flip (square ^ 56).
constexpr auto SQUARE_SCORE = [] {
    std::array<std::array<Score, 64>, 6> table{};
    for (int piece = 0; piece < 6; piece++)
        for (int sq = 0; sq < 64; sq++)
            table[piece][sq] = {PIECE_VALUE[piece] + profile_value(MIDDLEGAME[piece], sq),
                                PIECE_VALUE[piece] + profile_value(ENDGAME[piece], sq)};
    return table;
}();

// Everything below was tuned on self-play games by tune/tune.cpp.

constexpr Score KNIGHT_MOBILITY[9]  = {{-27,-21}, {-15,-22}, {-3,-19}, {0,-3}, {6,2}, {11,11}, {16,10}, {23,-5}, {21,-24}};  // by squares it can safely go to
constexpr Score BISHOP_MOBILITY[14] = {{-32,-70}, {-20,-31}, {-10,-26}, {-8,-15}, {-4,-3}, {-1,7}, {1,13}, {4,12}, {7,14}, {13,22}, {9,8}, {3,22}, {11,2}, {-6,-18}};
constexpr Score ROOK_MOBILITY[15]   = {{-42,-36}, {-33,-29}, {-25,-26}, {-22,-23}, {-24,-5}, {-16,1}, {-15,5}, {-10,10}, {-5,11}, {-3,16}, {-1,18}, {0,25}, {9,21}, {12,16}, {49,-20}};
constexpr Score QUEEN_MOBILITY[28]  = {{-8,1}, {-11,0}, {-11,-10}, {-6,-17}, {-8,-20}, {-6,-13}, {-5,-13}, {-3,-8}, {1,-8}, {3,-5}, {3,4}, {6,9}, {6,14}, {9,14}, {3,25}, {9,13}, {7,16}, {6,18}, {5,17}, {11,13}, {11,5}, {8,4}, {5,-2}, {0,-10}, {1,-2}, {0,-5}, {0,0}, {0,-1}};

constexpr Score KING_PRESSURE[4]  = {{9,-5}, {22,-8}, {16,-6}, {18,16}};  // per square next to the enemy king attacked by a N, B, R, Q
constexpr Score KING_ATTACKERS[5] = {{-4,-10}, {-22,-2}, {-6,-5}, {21,9}, {16,10}};  // by how many pieces attack those squares
constexpr Score KING_SHIELD[4]    = {{-18,12}, {15,-2}, {8,-4}, {3,-7}};  // per file by the king: no own pawn ahead, one step, two, further
constexpr Score KING_STORM[5]     = {{-5,6}, {20,22}, {-10,-13}, {1,-10}, {3,-6}};  // the same for enemy pawns: none, one step, two, three, further
constexpr Score KING_OPEN_FILE[1] = {{-5,-15}};  // per file by the king with no pawns ahead at all

constexpr Score PASSED_PAWN[8]       = {{0,0}, {13,9}, {-9,23}, {-26,14}, {2,43}, {17,55}, {20,20}, {0,0}};  // by rank
constexpr Score PASSED_FREE[8]       = {{0,0}, {-1,10}, {8,5}, {19,13}, {-2,24}, {0,53}, {51,38}, {0,0}};  // extra if the square in front is empty
constexpr Score PASSED_OWN_KING[8]   = {{17,60}, {5,61}, {-5,26}, {0,7}, {-4,-3}, {6,-10}, {18,-6}, {-24,6}};  // by the king's distance to that square, from rank 4 on
constexpr Score PASSED_ENEMY_KING[8] = {{-11,1}, {17,-41}, {16,-12}, {8,16}, {-5,41}, {-5,53}, {-2,52}, {-4,30}};

constexpr Score PAWN_ISOLATED[1] = {{-8,-5}};
constexpr Score PAWN_DOUBLED[1]  = {{-2,-16}};
constexpr Score PAWN_GUARDED[1]  = {{7,1}};  // by another pawn
constexpr Score PAWN_THREAT[1]   = {{35,29}};  // enemy piece attacked by a pawn
constexpr Score BISHOP_PAIR[1]   = {{22,48}};
constexpr Score ROOK_FILE[2]     = {{9,13}, {31,-4}};  // no own pawns on it, no pawns at all
constexpr Score TO_MOVE[1]       = {{9,1}};

using Bits = std::uint64_t;
constexpr Bits FILE_A = 0x0101010101010101ULL, FILE_H = FILE_A << 7;

constexpr Bits files_beside(int file) {
    return (file > 0 ? FILE_A << (file - 1) : 0) | (file < 7 ? FILE_A << (file + 1) : 0);
}
// Every square on the ranks ahead, as this side sees it.
constexpr Bits ranks_ahead(int sq, bool white) {
    const int rank = sq / 8;
    return white ? (rank == 7 ? 0 : ~Bits{0} << (8 * (rank + 1))) : (Bits{1} << (8 * rank)) - 1;
}
constexpr Bits pawn_attacks(Bits pawns, bool white) {
    return white ? ((pawns & ~FILE_A) << 7) | ((pawns & ~FILE_H) << 9) : ((pawns & ~FILE_A) >> 9) | ((pawns & ~FILE_H) >> 7);
}
inline int distance(int a, int b) { return std::max(std::abs(a / 8 - b / 8), std::abs(a % 8 - b % 8)); }

constexpr Bits fill_down(Bits b) { b |= b >> 8; b |= b >> 16; return b | b >> 32; }
constexpr Bits fill_up(Bits b) { b |= b << 8; b |= b << 16; return b | b << 32; }

inline Bits pieces_of(const Board &board, PieceType type, Color side) { return board.pieces(type, side).getBits(); }

// Pawns that no enemy pawn can block or capture on the way to the last rank.
inline Bits passed_pawns(Bits own, Bits enemy, bool white) {
    const Bits covered = enemy | pawn_attacks(enemy, !white);
    return own & ~(white ? fill_down(covered | enemy >> 8) : fill_up(covered | enemy << 8));
}

// The two functions below report every feature of one side's position to `sink`. The
// engine's sink adds up the scores; the tuner's records which numbers were used, so the
// two cannot differ.

// What depends only on where the pawns and kings are, which seldom changes.
template <class Sink>
inline void describe_pawns_and_king(const Board &board, Color side, Sink &sink) {
    const bool white = side == Color::WHITE;
    const Bits own = pieces_of(board, PieceType::PAWN, side), enemy = pieces_of(board, PieceType::PAWN, ~side);
    const Bits guarded = pawn_attacks(own, white), passed = passed_pawns(own, enemy, white);
    const int king = board.kingSq(side).index(), enemy_king = board.kingSq(~side).index();
    sink.piece(5, white ? king : king ^ 56);

    for (Bitboard pawns(own); !pawns.empty();) {
        const int sq = pawns.pop();
        const int file = sq % 8, rank = white ? sq / 8 : 7 - sq / 8;
        const Bits here = Bits{1} << sq;
        sink.piece(0, white ? sq : sq ^ 56);
        if (!(own & files_beside(file))) sink.add(PAWN_ISOLATED[0]);
        if (own & ranks_ahead(sq, white) & (FILE_A << file)) sink.add(PAWN_DOUBLED[0]);
        if (guarded & here) sink.add(PAWN_GUARDED[0]);
        if (passed & here) {
            sink.add(PASSED_PAWN[rank]);
            if (rank >= 3) {
                const int front = white ? sq + 8 : sq - 8;
                sink.add(PASSED_OWN_KING[distance(king, front)]);
                sink.add(PASSED_ENEMY_KING[distance(enemy_king, front)]);
            }
        }
    }

    // The three files around the king. At the edge of the board there are two.
    const Bits ahead = ranks_ahead(king, white);
    const auto steps_to_nearest = [&](Bits pawns) {
        if (!pawns) return 0;
        const int sq = white ? Bitboard(pawns).lsb() : Bitboard(pawns).msb();
        return std::abs(sq / 8 - king / 8);
    };
    for (int file = std::max(0, king % 8 - 1); file <= std::min(7, king % 8 + 1); file++) {
        const Bits path = ahead & (FILE_A << file);
        sink.add(KING_SHIELD[std::min(steps_to_nearest(own & path), 3)]);
        sink.add(KING_STORM[std::min(steps_to_nearest(enemy & path), 4)]);
        if (!((own | enemy) & path)) sink.add(KING_OPEN_FILE[0]);
    }
}

// Everything else: the other pieces, and what they do to the pawns and kings.
template <class Sink>
inline void describe_pieces(const Board &board, Color side, Sink &sink) {
    const bool white = side == Color::WHITE;
    const Bits own_pawns = pieces_of(board, PieceType::PAWN, side), enemy_pawns = pieces_of(board, PieceType::PAWN, ~side);
    const Bits safe = ~(board.us(side).getBits() | pawn_attacks(enemy_pawns, !white));
    const Bitboard occupied = board.occ();
    const int enemy_king = board.kingSq(~side).index();
    const Bits king_zone = chess::attacks::king(chess::Square(enemy_king)).getBits() | Bits{1} << enemy_king;

    int attackers = 0;
    const auto each = [&](PieceType::underlying type, const auto &mobility, auto reach_from) {
        const int piece = static_cast<int>(type);
        for (Bitboard squares = board.pieces(PieceType(type), side); !squares.empty();) {
            const int sq = squares.pop();
            const Bits reach = reach_from(chess::Square(sq)).getBits();
            sink.piece(piece, white ? sq : sq ^ 56);
            sink.add(mobility[Bitboard(reach & safe).count()]);
            if (reach & king_zone) {
                sink.add(KING_PRESSURE[piece - 1], Bitboard(reach & king_zone).count());
                attackers++;
            }
        }
    };
    each(PieceType::underlying::KNIGHT, KNIGHT_MOBILITY, [](chess::Square sq) { return chess::attacks::knight(sq); });
    each(PieceType::underlying::BISHOP, BISHOP_MOBILITY, [&](chess::Square sq) { return chess::attacks::bishop(sq, occupied); });
    each(PieceType::underlying::ROOK, ROOK_MOBILITY, [&](chess::Square sq) { return chess::attacks::rook(sq, occupied); });
    each(PieceType::underlying::QUEEN, QUEEN_MOBILITY, [&](chess::Square sq) { return chess::attacks::queen(sq, occupied); });
    sink.add(KING_ATTACKERS[std::min(attackers, 4)]);

    if (board.pieces(PieceType::BISHOP, side).count() >= 2) sink.add(BISHOP_PAIR[0]);
    for (Bitboard rooks = board.pieces(PieceType::ROOK, side); !rooks.empty();) {
        const Bits file = FILE_A << (rooks.pop() % 8);
        if (!(own_pawns & file)) sink.add(ROOK_FILE[enemy_pawns & file ? 0 : 1]);
    }
    const Bits enemy_pieces = board.us(~side).getBits() & ~enemy_pawns;
    if (const Bits hit = pawn_attacks(own_pawns, white) & enemy_pieces) sink.add(PAWN_THREAT[0], Bitboard(hit).count());
    for (Bitboard passed(passed_pawns(own_pawns, enemy_pawns, white)); !passed.empty();) {
        const int sq = passed.pop();
        const int front = white ? sq + 8 : sq - 8;
        if (!(occupied.getBits() >> front & 1)) sink.add(PASSED_FREE[white ? sq / 8 : 7 - sq / 8]);
    }
}

struct ScoreSink {
    Score total;
    int phase = 0;
    void piece(int type, int square) {
        total += SQUARE_SCORE[type][square];
        phase += PHASE_WEIGHT[type];
    }
    void add(const Score &term, int times = 1) { total += {term.mg * times, term.eg * times}; }
};

// White's share of the score that depends only on pawns and kings, minus Black's.
inline Score pawns_and_kings(const Board &board) {
    ScoreSink white, black;
    describe_pawns_and_king(board, Color::WHITE, white);
    describe_pawns_and_king(board, Color::BLACK, black);
    white.total -= black.total;
    return white.total;
}

// Static score in centipawns for the side to move, given that share.
inline int evaluate(const Board &board, Score shared) {
    if (board.isInsufficientMaterial()) return 0;
    ScoreSink white, black;
    describe_pieces(board, Color::WHITE, white);
    describe_pieces(board, Color::BLACK, black);
    const bool white_to_move = board.sideToMove() == Color::WHITE;
    (white_to_move ? white : black).add(TO_MOVE[0]);
    const int phase = std::min(white.phase + black.phase, FULL_PHASE);
    white.total += shared;
    white.total -= black.total;
    const int white_view = (white.total.mg * phase + white.total.eg * (FULL_PHASE - phase)) / FULL_PHASE;
    return white_to_move ? white_view : -white_view;
}

inline int evaluate(const Board &board) { return evaluate(board, pawns_and_kings(board)); }

// The same scores from memory where possible: the search often returns to a position,
// and even more often to the same pawns and kings.
class ScoreCache {
  public:
    int evaluate(const Board &board) {
        const Bits key = board.hash();
        Known &known = positions_[key % positions_.size()];
        if (known.key != key) known = {key, strategos::evaluate(board, shared(board))};
        return known.score;
    }

  private:
    struct Known {
        Bits key = 0;
        int score = 0;
    };
    struct Shared {
        Bits white_pawns = 0, black_pawns = 0;
        int kings = -1;
        Score score;
    };

    Score shared(const Board &board) {
        const Bits white = pieces_of(board, PieceType::PAWN, Color::WHITE), black = pieces_of(board, PieceType::PAWN, Color::BLACK);
        const int kings = board.kingSq(Color::WHITE).index() * 64 + board.kingSq(Color::BLACK).index();
        const Bits mixed = (white * 0x9E3779B97F4A7C15ULL ^ black * 0xC2B2AE3D27D4EB4FULL ^ Bits(kings) * 0x165667B19E3779F9ULL);
        Shared &found = shared_[(mixed >> 40) % shared_.size()];
        if (found.white_pawns != white || found.black_pawns != black || found.kings != kings)
            found = {white, black, kings, pawns_and_kings(board)};
        return found.score;
    }

    std::vector<Known> positions_ = std::vector<Known>(1 << 16);  // 1 MB
    std::vector<Shared> shared_ = std::vector<Shared>(1 << 13);   // a quarter of a megabyte
};

// The network: every piece on the board adds its own row of weights to a sum, once as
// White sees the board and once as Black does. The two sums, clipped to [0, 255] and
// squared, are weighed into one score. See nnue/train.py for the scales.
//
// Adding up 32 rows for every position would be slow, but positions met one after the
// other in a search differ by a few pieces. So each ply keeps its last sums with the
// pieces they stand for, and only the difference is added or taken away. As the
// difference is worked out from the board itself, the sums cannot get out of step.
class NetworkScorer {
  public:
    NetworkScorer() : slots_(PLIES) {
        for (Slot &slot : slots_)
            for (auto &sum : slot.sums) std::copy_n(OFFSETS, HIDDEN, sum.begin());
    }

    // Centipawns for the side to move. Any `ply` gives the same answer; the search's own
    // makes it fast.
    int score(const Board &board, int ply) {
        if (board.isInsufficientMaterial()) return 0;
        const Bits key = board.hash();
        Known &known = known_[key % known_.size()];
        if (known.key != key) known = {key, from_sums(update(board, ply % PLIES), board.sideToMove() == Color::WHITE)};
        return known.score;
    }

  private:
    static constexpr int HIDDEN = NETWORK_HIDDEN, PLIES = 128;
    static constexpr const std::int16_t *OFFSETS = NETWORK_WEIGHTS + 768 * HIDDEN;
    static constexpr const std::int16_t *OUTPUT = OFFSETS + HIDDEN;

    using Pieces = std::array<Bits, 12>;  // White's six kinds, then Black's
    struct Slot {
        alignas(64) std::array<std::array<std::int16_t, HIDDEN>, 2> sums;  // White's view, Black's view
        Pieces pieces{};
    };
    struct Known {
        Bits key = 0;
        int score = 0;
    };

    static int differences(const Pieces &a, const Pieces &b) {
        int count = 0;
        for (int i = 0; i < 12; i++) count += Bitboard(a[i] ^ b[i]).count();
        return count;
    }

    const Slot &update(const Board &board, int ply) {
        Pieces now;
        for (int kind = 0; kind < 6; kind++) {
            const PieceType type(static_cast<PieceType::underlying>(kind));
            now[kind] = pieces_of(board, type, Color::WHITE);
            now[6 + kind] = pieces_of(board, type, Color::BLACK);
        }
        // Start from this ply's last position or the one before, whichever is closer.
        Slot &slot = slots_[ply];
        const Slot &before = slots_[ply > 0 ? ply - 1 : 0];
        const Slot &from = differences(before.pieces, now) < differences(slot.pieces, now) ? before : slot;

        int added[2][64], removed[2][64], adds = 0, removes = 0;
        for (int piece = 0; piece < 12; piece++) {
            const auto list = [&](Bits squares, int (&rows)[2][64], int &count) {
                for (Bitboard b(squares); !b.empty(); count++) {
                    const int sq = b.pop();
                    rows[0][count] = 64 * piece + sq;
                    rows[1][count] = 64 * ((piece + 6) % 12) + (sq ^ 56);
                }
            };
            list(now[piece] & ~from.pieces[piece], added, adds);
            list(from.pieces[piece] & ~now[piece], removed, removes);
        }
        for (int view = 0; view < 2; view++) {
            const std::int16_t *in = from.sums[view].data();
            std::int16_t *out = slot.sums[view].data();
            int a = 0, r = 0;
            if (adds && removes) {  // nearly always: a piece leaves one square for another
                const std::int16_t *plus = row(added[view][a++]), *minus = row(removed[view][r++]);
                for (int i = 0; i < HIDDEN; i++) out[i] = std::int16_t(in[i] + plus[i] - minus[i]);
            } else if (in != out) {
                std::copy_n(in, HIDDEN, out);
            }
            for (; a < adds; a++) {
                const std::int16_t *plus = row(added[view][a]);
                for (int i = 0; i < HIDDEN; i++) out[i] = std::int16_t(out[i] + plus[i]);
            }
            for (; r < removes; r++) {
                const std::int16_t *minus = row(removed[view][r]);
                for (int i = 0; i < HIDDEN; i++) out[i] = std::int16_t(out[i] - minus[i]);
            }
        }
        slot.pieces = now;
        return slot;
    }

    static const std::int16_t *row(int feature) { return NETWORK_WEIGHTS + feature * HIDDEN; }

    static int from_sums(const Slot &slot, bool white_to_move) {
        std::int32_t total = 0;
        for (int half = 0; half < 2; half++) {  // the side to move first
            const std::int16_t *sum = slot.sums[white_to_move ? half : 1 - half].data();
            const std::int16_t *weight = OUTPUT + half * HIDDEN;
            for (int i = 0; i < HIDDEN; i++) {
                const std::int16_t x = std::min<std::int16_t>(std::max<std::int16_t>(sum[i], 0), 255);
                // x * weight fits 16 bits because train.py keeps output weights within 127.
                total += std::int32_t(std::int16_t(x * weight[i])) * x;
            }
        }
        const int score = int((std::int64_t(total) / 255 + NETWORK_OFFSET) * 400 / (255 * 64));
        return std::clamp(score, -20000, 20000);  // never mistaken for a forced mate
    }

    std::vector<Slot> slots_;
    std::vector<Known> known_ = std::vector<Known>(1 << 16);  // 1 MB of recent scores
};

// ---------------------------------------------------------------------------
// 2. Hash table
// ---------------------------------------------------------------------------

constexpr int MAX_DEPTH = 32;
constexpr int MAX_PLY   = 96;              // depth plus the longest capture sequence
constexpr int INFINITE  = 31000;
constexpr int MATE      = 30000;           // being mated right now scores -MATE
constexpr int MATE_ZONE = MATE - 1000;     // anything beyond this is a forced mate

enum class Bound : std::uint8_t { None, Exact, Lower, Upper };

struct HashEntry {
    std::uint64_t key   = 0;
    std::uint16_t move  = 0;
    std::int16_t  score = 0;
    std::uint8_t  depth = 0;
    Bound         bound = Bound::None;
    std::uint8_t  age   = 0;
};

// One slot per index, so memory is fixed at construction. A slot is kept only
// if it holds a deeper result for the same position from the current search.
class HashTable {
  public:
    explicit HashTable(int size_log2) : slots_(std::size_t{1} << size_log2) {}

    void clear() { std::fill(slots_.begin(), slots_.end(), HashEntry{}); }
    void new_search() { age_++; }

    const HashEntry *find(std::uint64_t key) const {
        const HashEntry &e = slots_[key & (slots_.size() - 1)];
        return e.bound != Bound::None && e.key == key ? &e : nullptr;
    }

    // Starts loading a slot that is about to be read; main memory is slow.
    void prefetch(std::uint64_t key) const { __builtin_prefetch(&slots_[key & (slots_.size() - 1)]); }

    void store(std::uint64_t key, Move move, int score, int depth, Bound bound) {
        HashEntry &e = slots_[key & (slots_.size() - 1)];
        if (e.key == key && e.age == age_ && e.depth > depth) return;
        e = {key, move.move(), static_cast<std::int16_t>(score), static_cast<std::uint8_t>(depth), bound, age_};
    }

  private:
    std::vector<HashEntry> slots_;
    std::uint8_t age_ = 0;
};

// ---------------------------------------------------------------------------
// 3. Search
// ---------------------------------------------------------------------------

// Ideas being tested, switched on with -DNAME=value. Only the ones that win stay.
#ifndef LOG_REDUCTION
#define LOG_REDUCTION 0
#endif
#ifndef DEEPER_NULL
#define DEEPER_NULL 0
#endif
#ifndef IMPROVING
#define IMPROVING 0
#endif
#ifndef NO_HASH_MOVE
#define NO_HASH_MOVE 0
#endif
#ifndef CHECK_EXTENSION
#define CHECK_EXTENSION 0
#endif
#ifndef REPLY_HISTORY
#define REPLY_HISTORY 0
#endif
#ifndef SINGULAR
#define SINGULAR 0
#endif
#ifndef SKIP_LOSING
#define SKIP_LOSING 0
#endif
#ifndef SKIP_SMALL
#define SKIP_SMALL 0
#endif
#ifndef MARGIN
#define MARGIN 80
#endif

struct Limits {
    int depth       = MAX_DEPTH;
    int movetime_ms = 0;  // stop here, even in the middle of a depth; 0 means no limit
    int enough_ms   = 0;  // do not start another depth after this; 0 means always do
};

// Splits a game clock into limits for one move: an even share over the moves to
// go (40 if unknown) plus most of the increment. Each depth takes a few times
// longer than the last, so one started late in the share would rarely finish;
// that time is saved. One started in time may run to three times the share to finish.
// `overhead_ms` is lost to the connection on every move, so once the share is hardly
// more than that, moves are almost instant: a long game must not end on time.
inline Limits limits_from_clock(int time_ms, int inc_ms = 0, int moves_to_go = 0, int overhead_ms = 0) {
    const int even = time_ms / (moves_to_go > 0 ? moves_to_go : 40) + inc_ms * 8 / 10;
    const int share = std::max(even / 10, even - overhead_ms);
    const int most = std::max(1, std::min(share * 3, (time_ms - overhead_ms) / 2));
    return {MAX_DEPTH, most, std::max(1, std::min(share * 6 / 10, most))};
}

struct SearchResult {
    Move best = Move(Move::NO_MOVE);
    int score = 0;               // centipawns for the side to move
    int depth = 0;               // last fully searched depth
    std::uint64_t nodes = 0;
    double seconds = 0;
    std::vector<Move> line;      // expected continuation, starting with `best`
};

// Moves until mate: positive if the side to move mates, negative if it is
// mated, 0 if the score is not a forced mate.
inline int mate_in(int score) {
    if (score > MATE_ZONE) return (MATE - score + 1) / 2;
    if (score < -MATE_ZONE) return -(MATE + score + 1) / 2;
    return 0;
}

// True if a capture loses material once both sides have made every sensible
// recapture on that square, each with its least valuable piece first.
inline bool loses_material(const Board &board, Move move) {
    static constexpr int VALUE[6] = {100, 320, 330, 500, 900, 20000};
    if (move.typeOf() != Move::NORMAL) return false;
    int on_square = int(board.at<PieceType>(move.from()));  // the piece that can be taken next
    const int victim = int(board.at<PieceType>(move.to()));
    if (VALUE[on_square] <= VALUE[victim]) return false;

    const chess::Square to = move.to();
    const Bitboard diagonal = board.pieces(PieceType::BISHOP) | board.pieces(PieceType::QUEEN);
    const Bitboard straight = board.pieces(PieceType::ROOK) | board.pieces(PieceType::QUEEN);
    const Bitboard steppers =
        (chess::attacks::pawn(Color::BLACK, to) & board.pieces(PieceType::PAWN, Color::WHITE)) |
        (chess::attacks::pawn(Color::WHITE, to) & board.pieces(PieceType::PAWN, Color::BLACK)) |
        (chess::attacks::knight(to) & board.pieces(PieceType::KNIGHT)) |
        (chess::attacks::king(to) & board.pieces(PieceType::KING));
    Bitboard occupied = board.occ() ^ Bitboard::fromSquare(move.from());
    Color side = ~board.sideToMove();

    // gain[n] is what the side making capture n has won so far if the exchange stops there.
    int gain[33];
    int n = 0;
    gain[0] = VALUE[victim];
    while (n < 32) {
        // Looked up again each time: a piece that has moved may uncover another behind it.
        const Bitboard attackers = (steppers | (chess::attacks::bishop(to, occupied) & diagonal) |
                                    (chess::attacks::rook(to, occupied) & straight)) & occupied;
        const Bitboard own = attackers & board.us(side);
        if (own.empty()) break;
        int piece = 0;
        Bitboard candidates = own & board.pieces(PieceType::PAWN);
        while (candidates.empty())
            candidates = own & board.pieces(PieceType(static_cast<PieceType::underlying>(++piece)));
        const bool king = piece == int(PieceType(PieceType::KING));
        if (king && !(attackers & board.us(~side)).empty()) break;  // it would step into check

        n++;
        gain[n] = VALUE[on_square] - gain[n - 1];
        on_square = piece;
        occupied ^= Bitboard::fromSquare(chess::Square(candidates.lsb()));
        side = ~side;
    }
    // Work backwards: either side may stop recapturing when going on would cost more.
    for (; n > 0; n--) gain[n - 1] = -std::max(-gain[n - 1], gain[n]);
    return gain[0] < 0;
}

// Tells which quiet moves cannot give check without playing them on the board.
class CheckFilter {
  public:
    explicit CheckFilter(const Board &board) {
        const Color them = ~board.sideToMove();
        const chess::Square king = board.kingSq(them);
        const Bitboard diagonal = chess::attacks::bishop(king, board.occ());
        const Bitboard straight = chess::attacks::rook(king, board.occ());
        from_ = {chess::attacks::pawn(them, king), chess::attacks::knight(king), diagonal, straight,
                 diagonal | straight, Bitboard(0)};
        lines_ = diagonal | straight;
    }
    // A piece already on a line to the king may uncover a check when it leaves.
    bool may_check(const Board &board, Move move) const {
        return move.typeOf() != Move::NORMAL || lines_.check(move.from().index()) ||
               from_[int(board.at<PieceType>(move.from()))].check(move.to().index());
    }

  private:
    std::array<Bitboard, 6> from_;  // squares from which each kind of piece attacks the king
    Bitboard lines_;
};

class Searcher {
  public:
    using Report = std::function<void(const SearchResult &)>;

    explicit Searcher(int hash_size_log2 = 20) : hash_(hash_size_log2) {}  // 2^20 slots = 16 MB

    void clear() {
        hash_.clear();
        history_ = {};
        std::fill(replies_.begin(), replies_.end(), std::int16_t(0));
    }

    // Deepens one ply at a time until a limit is hit and returns the last
    // completed depth. `report` is called after each completed depth.
    SearchResult search(Board board, Limits limits, const Report &report = {}) {
        start_ = Clock::now();
        limit_ms_ = limits.movetime_ms;
        nodes_ = 0;
        stopped_ = false;
        killers_ = {};
        best_so_far_ = 0;
        for (auto &side : history_)
            for (auto &from : side)
                for (int &value : from) value /= 2;  // older games' habits count for less
        hash_.new_search();

        SearchResult result;
        const int max_depth = std::clamp(limits.depth, 1, MAX_DEPTH);
        for (int depth = 1; depth <= max_depth; depth++) {
            may_stop_ = depth > 1;  // depth 1 always finishes, so there is always a move
            const int score = search_near(board, result.score, depth);
            if (stopped_) {
                // The last depth's best move is searched first, so whatever leads an
                // unfinished depth is that move or one that beat it.
                if (line_length_[0] > 0) {
                    result.line.assign(line_[0].begin(), line_[0].begin() + line_length_[0]);
                    result.best = result.line.front();
                }
                break;
            }

            result.score = score;
            result.depth = depth;
            result.line.assign(line_[0].begin(), line_[0].begin() + line_length_[0]);
            if (result.line.empty()) break;  // checkmate or stalemate on the board
            result.best = result.line.front();
            best_so_far_ = result.best.move();
            result.nodes = nodes_;
            result.seconds = elapsed_ms() / 1000.0;
            if (report) report(result);
            if (limits.enough_ms > 0 && elapsed_ms() >= limits.enough_ms) break;

            // A mate that fits inside the searched depth cannot be improved on.
            if (std::abs(score) > MATE_ZONE && MATE - std::abs(score) <= depth) break;
        }
        result.nodes = nodes_;
        result.seconds = elapsed_ms() / 1000.0;
        return result;
    }

  private:
    using Clock = std::chrono::steady_clock;

    double elapsed_ms() const {
        return std::chrono::duration<double, std::milli>(Clock::now() - start_).count();
    }

    bool out_of_time() {
        if (!stopped_ && may_stop_ && limit_ms_ > 0 && nodes_ % 1024 == 0) stopped_ = elapsed_ms() >= limit_ms_;
        return stopped_;
    }

    // Mate scores count plies from the root, but a hash entry can be reached at
    // any ply. Store them relative to the entry's own position instead.
    static int to_hash(int score, int ply) {
        return score > MATE_ZONE ? score + ply : score < -MATE_ZONE ? score - ply : score;
    }
    static int from_hash(int score, int ply) {
        return score > MATE_ZONE ? score - ply : score < -MATE_ZONE ? score + ply : score;
    }

    // Aspiration window: a score rarely moves far from one depth to the next, and
    // a narrow window cuts off more. If the score falls outside, widen and repeat.
    int search_near(Board &board, int expected, int depth) {
        if (depth < ASPIRATION_DEPTH || std::abs(expected) >= MATE_ZONE)
            return negamax(board, -INFINITE, INFINITE, depth, 0);
        int margin = ASPIRATION_MARGIN;
        int low = expected - margin, high = expected + margin;
        while (true) {
            const int score = negamax(board, low, high, depth, 0);
            if (stopped_) return score;
            margin *= 4;
            const bool give_up = margin > ASPIRATION_LIMIT;
            if (score <= low && low > -INFINITE) low = give_up ? -INFINITE : score - margin;
            else if (score >= high && high < INFINITE) high = give_up ? INFINITE : score + margin;
            else return score;
        }
    }

    // Order: hash move, captures that do not lose material (biggest victim, then
    // smallest attacker), killers, quiet moves by history, losing captures.
    void score_moves(const Board &board, Movelist &moves, std::uint16_t hash_move, int ply) const {
        for (Move &move : moves) {
            int order = 0;
            if (move.move() == hash_move) {
                order = HASH_MOVE;
            } else if (board.isCapture(move)) {
                const int victim = move.typeOf() == Move::ENPASSANT ? 0 : int(board.at<PieceType>(move.to()));
                const int attacker = int(board.at<PieceType>(move.from()));
                order = CAPTURE + 10 * victim - attacker + 6;
            } else if (move == killers_[ply][0]) {
                order = 9000;
            } else if (move == killers_[ply][1]) {
                order = 8000;
            } else {
                order = quiet_order(board, move, ply);
            }
            move.setScore(static_cast<std::int16_t>(order));
        }
    }

    // Selection sort, one step at a time: a cutoff usually comes early, so
    // sorting the whole list would be wasted work.
    // Likewise a capture is only tested for losing material when its turn comes;
    // if it does, it goes to the back and the next best is taken.
    static Move take_best(const Board &board, Movelist &moves, int from) {
        while (true) {
            int best = from;
            for (int i = from + 1; i < moves.size(); i++)
                if (moves[i].score() > moves[best].score()) best = i;
            const int order = moves[best].score();
            if (order >= CAPTURE && order < HASH_MOVE && loses_material(board, moves[best])) {
                moves[best].setScore(static_cast<std::int16_t>(order - 2 * CAPTURE));
                continue;
            }
            std::swap(moves[from], moves[best]);
            return moves[from];
        }
    }

    // History: a quiet move that caused a cutoff is tried earlier from now on, and
    // the quiet moves tried before it later. The closer a value is to the limit, the
    // less it still moves, so it always stays below the killers.
    // With REPLY_HISTORY the order also depends on the move being answered.
    static int piece_to(const Board &board, Move move) {
        return 64 * int(board.at(move.from())) + move.to().index();
    }
    int quiet_order(const Board &board, Move move, int ply) const {
        const int habit = history_[int(board.sideToMove())][move.from().index()][move.to().index()];
        if (!REPLY_HISTORY || ply == 0 || played_[ply - 1] < 0) return habit;
        return (habit + replies_[768 * played_[ply - 1] + piece_to(board, move)]) / 2;
    }

    void learn(const Board &board, const Movelist &moves, int cutoff, int depth, int ply) {
        auto &table = history_[int(board.sideToMove())];
        const int bonus = std::min(16 * depth * depth, 1200);
        for (int i = 0; i <= cutoff; i++) {
            if (board.isCapture(moves[i])) continue;
            int &value = table[moves[i].from().index()][moves[i].to().index()];
            value += (i == cutoff ? bonus : -bonus) - value * bonus / HISTORY_LIMIT;
            if (REPLY_HISTORY && ply > 0 && played_[ply - 1] >= 0) {
                std::int16_t &reply = replies_[768 * played_[ply - 1] + piece_to(board, moves[i])];
                reply = std::int16_t(reply + (i == cutoff ? bonus : -bonus) - reply * bonus / HISTORY_LIMIT);
            }
        }
    }

    void extend_line(int ply, Move move) {
        line_[ply][0] = move;
        std::copy_n(line_[ply + 1].begin(), line_length_[ply + 1], line_[ply].begin() + 1);
        line_length_[ply] = line_length_[ply + 1] + 1;
    }

    int negamax(Board &board, int alpha, int beta, int depth, int ply, bool may_pass = true,
                std::uint16_t excluded = 0) {
        line_length_[ply] = 0;
        if (ply > 0 && board.isRepetition(1)) return 0;
        if (depth == 0 && !board.isHalfMoveDraw()) return quiesce(board, alpha, beta, ply);
        nodes_++;
        if (out_of_time()) return 0;

        const std::uint64_t key = board.hash();
        const int original_alpha = alpha;
        std::uint16_t hash_move = 0;
        HashEntry known;
        if (const HashEntry *entry = hash_.find(key)) {
            known = *entry;
            hash_move = entry->move;
            if (ply > 0 && !excluded && entry->depth >= depth && !board.isHalfMoveDraw()) {
                const int score = from_hash(entry->score, ply);
                if (entry->bound == Bound::Exact) return score;
                if (entry->bound == Bound::Lower) alpha = std::max(alpha, score);
                if (entry->bound == Bound::Upper) beta = std::min(beta, score);
                if (alpha >= beta) return score;
            }
        }
        const bool in_check = board.inCheck();

        // With a window one point wide the only question is whether this position beats
        // alpha, so a guess is allowed. Exact scores are needed only where it is wider.
        const bool exact = beta - alpha > 1;
        const int standing = in_check ? 0 : network_.score(board, ply);
        standing_[ply] = in_check ? INFINITE : standing;  // in check counts as not improving
        const bool improving = IMPROVING && !in_check && ply >= 2 && standing > standing_[ply - 2];
        if (NO_HASH_MOVE && !hash_move && ply > 0 && depth >= 4) depth--;

        // Reverse futility: so far ahead this close to the horizon that the opponent
        // would not have allowed the position. Comes before the moves are listed to save
        // the work, so a side with only king and pawns, which might be stalemated, is left out.
        if (!exact && !in_check && ply > 0 && !excluded && !board.isHalfMoveDraw() && depth <= FUTILE_DEPTH &&
            std::abs(beta) < MATE_ZONE && piece_count(board, board.sideToMove()) > 0 &&
            standing - FUTILE_MARGIN * (depth - improving) >= beta) return standing;

        Movelist moves;
        chess::movegen::legalmoves(moves, board);
        if (moves.empty()) return in_check ? -MATE + ply : 0;
        if (ply > 0 && board.isHalfMoveDraw()) return 0;

        const int searched_beta = beta;
        if (ply == 0 && best_so_far_) hash_move = best_so_far_;

        // Null move: if we could pass and still be too good for the opponent to
        // allow this position, a real move will be too. Not when in check, not
        // twice in a row, and not with fewer than two pieces besides king and
        // pawns: that is where zugzwang lives, and passing would beat any move.
        if (may_pass && ply > 0 && !in_check && depth >= NULL_MOVE_DEPTH && beta < MATE_ZONE &&
            piece_count(board, board.sideToMove()) >= 2 && standing >= beta) {
            const int more = DEEPER_NULL ? depth / 4 + std::min(2, (standing - beta) / 200) : 0;
            const int reduced = std::max(0, depth - 1 - NULL_MOVE_REDUCTION - more);
            played_[ply] = -1;
            board.makeNullMove();
            const int score = -negamax(board, -beta, -beta + 1, reduced, ply + 1, false);
            board.unmakeNullMove();
            if (stopped_) return 0;
            if (score >= beta) return score > MATE_ZONE ? beta : score;  // a mate after passing is not proof
        }

        // Singular move: if every other move falls well short of the hash move's score, this
        // position hangs on that one move, so it is searched one ply deeper.
        int singular = 0;
        if (SINGULAR && ply > 0 && ply < MAX_PLY / 2 && !excluded && depth >= 7 && hash_move &&
            known.bound != Bound::Upper && known.depth >= depth - 3 && std::abs(int(known.score)) < MATE_ZONE) {
            const int target = known.score - 2 * depth;
            const int others = negamax(board, target - 1, target, (depth - 1) / 2, ply, false, hash_move);
            line_length_[ply] = 0;
            if (stopped_) return 0;
            if (others < target) singular = 1;
            else if (!exact && target >= beta) return target;  // several moves are good enough
        }

        score_moves(board, moves, hash_move, ply);
        int best_score = -INFINITE;
        Move best_move = moves[0];
        bool filtered = false;
        for (int i = 0; i < moves.size(); i++) {
            const Move move = take_best(board, moves, i);
            if (excluded && move.move() == excluded) continue;
            // Late move reduction: good ordering puts the best move early, so late
            // quiet moves get a shallower look first. Any that beats alpha anyway
            // is searched again at full depth.
            const bool quiet = !board.isCapture(move) && move.typeOf() != Move::PROMOTION && move.move() != hash_move &&
                               move != killers_[ply][0] && move != killers_[ply][1];
            // Near the horizon, skip quiet moves that come very late or are too far behind
            // to catch up. Never a check, which might be mate.
            const bool hopeless = quiet && !exact && !in_check && depth <= SKIP_DEPTH && best_score > -MATE_ZONE &&
                                  std::abs(alpha) < MATE_ZONE &&
                                  (i >= (4 + depth * depth) / (IMPROVING && !improving ? 2 : 1) || standing + 100 + 90 * depth <= alpha);
            if (hopeless && !filtered) {
                // Every quiet move still to come is as hopeless, so pass over all of
                // those that cannot give check at once instead of sorting them.
                filtered = true;
                const CheckFilter checks(board);
                int kept = i;
                for (int j = i; j < moves.size(); j++) {
                    const bool skip = !board.isCapture(moves[j]) && moves[j].typeOf() != Move::PROMOTION &&
                                      !checks.may_check(board, moves[j]);
                    if (skip) std::swap(moves[j], moves[kept++]);
                }
                if (kept > i) {
                    i = kept - 1;
                    continue;
                }
            }
            const bool losing = SKIP_LOSING && !exact && !in_check && depth <= SKIP_DEPTH && best_score > -MATE_ZONE &&
                                std::abs(alpha) < MATE_ZONE && move.score() < -CAPTURE / 2 && board.isCapture(move);
            const int habit = quiet ? quiet_order(board, move, ply) : 0;
            played_[ply] = piece_to(board, move);
            board.makeMove(move);
            if ((hopeless || losing) && !board.inCheck()) {
                board.unmakeMove(move);
                continue;
            }
            hash_.prefetch(board.hash());
            int score = alpha + 1;
            int next = depth - 1;
            if (move.move() == hash_move) next += singular;
            if (CHECK_EXTENSION && board.inCheck() && ply < MAX_PLY / 2 && next == depth - 1) next++;
            if (LOG_REDUCTION) {
                if (quiet && i >= 3 && depth >= LATE_MOVE_DEPTH && !in_check && !board.inCheck()) {
                    int reduction = reduction_[std::min(depth, 31)][std::min<int>(i, 63)] - exact - habit / 3500;
                    if (IMPROVING && !improving) reduction++;
                    reduction = std::clamp(reduction, 0, depth - 2);
                    if (reduction > 0) score = -negamax(board, -alpha - 1, -alpha, depth - 1 - reduction, ply + 1);
                }
            } else if (quiet && i >= LATE_MOVE && depth >= LATE_MOVE_DEPTH && !in_check && !board.inCheck()) {
                const int reduction = i >= VERY_LATE_MOVE && depth > LATE_MOVE_DEPTH ? 2 : 1;
                score = -negamax(board, -alpha - 1, -alpha, depth - 1 - reduction, ply + 1);
            }
            // Null window: after the first move, only ask whether this one is better. The
            // exact score is worked out only if it is.
            if (score > alpha && exact && i > 0) score = -negamax(board, -alpha - 1, -alpha, next, ply + 1);
            if (score > alpha) score = -negamax(board, -beta, -alpha, next, ply + 1);
            board.unmakeMove(move);
            if (stopped_) return 0;  // unfinished: must not reach the hash table

            if (score > best_score) {
                best_score = score;
                best_move = move;
                if (score > alpha) {
                    alpha = score;
                    extend_line(ply, move);
                }
            }
            if (alpha >= beta) {
                if (!board.isCapture(move)) {
                    learn(board, moves, i, depth, ply);
                    if (move != killers_[ply][0]) {
                        killers_[ply][1] = killers_[ply][0];
                        killers_[ply][0] = move;
                    }
                }
                break;
            }
        }

        if (excluded) return best_score > -INFINITE ? best_score : original_alpha;  // not the whole position
        const Bound bound = best_score >= searched_beta    ? Bound::Lower
                            : best_score <= original_alpha ? Bound::Upper
                                                           : Bound::Exact;
        hash_.store(key, best_move, to_hash(best_score, ply), depth, bound);
        return best_score;
    }

    // At the horizon, play out captures until the position is quiet, so a piece
    // is never counted as won when it can be taken straight back. The side to
    // move may also decline every capture, unless it is in check: then it has
    // to answer, and all its moves are searched.
    int quiesce(Board &board, int alpha, int beta, int ply) {
        nodes_++;
        if (out_of_time()) return 0;
        if (ply >= MAX_PLY) return network_.score(board, ply);

        const bool in_check = board.inCheck();
        int best_score = -INFINITE;
        Movelist moves;
        if (in_check) {
            chess::movegen::legalmoves(moves, board);
            if (moves.empty()) return -MATE + ply;
        } else {
            best_score = network_.score(board, ply);
            if (best_score >= beta) return best_score;
            alpha = std::max(alpha, best_score);
            chess::movegen::legalmoves<chess::movegen::MoveGenType::CAPTURE>(moves, board);
        }

        const int standing_pat = best_score;
        score_moves(board, moves, 0, ply);
        for (int i = 0; i < moves.size(); i++) {
            const Move move = take_best(board, moves, i);
            if (!in_check && move.score() < 0) break;  // only losing captures are left
            if (SKIP_SMALL && !in_check && move.typeOf() == Move::NORMAL && std::abs(alpha) < MATE_ZONE) {
                static constexpr int VALUE[6] = {100, 320, 330, 500, 900, 0};
                const int hope = standing_pat + VALUE[int(board.at<PieceType>(move.to()))] + 200;
                if (hope <= alpha) {
                    best_score = std::max(best_score, hope);
                    continue;
                }
            }
            played_[ply] = piece_to(board, move);
            board.makeMove(move);
            const int score = -quiesce(board, -beta, -alpha, ply + 1);
            board.unmakeMove(move);
            if (stopped_) return 0;

            best_score = std::max(best_score, score);
            alpha = std::max(alpha, score);
            if (alpha >= beta) break;
        }
        return best_score;
    }

    // Pieces other than king and pawns.
    static int piece_count(const Board &board, Color side) {
        return board.us(side).count() - board.pieces(PieceType::PAWN, side).count() - 1;
    }

    static constexpr int HASH_MOVE = 30000;    // move ordering scores
    static constexpr int CAPTURE = 10000;
    static constexpr int NULL_MOVE_DEPTH = 3;
    static constexpr int NULL_MOVE_REDUCTION = 2;
    static constexpr int LATE_MOVE = 4;        // moves searched normally before reducing
    static constexpr int VERY_LATE_MOVE = 12;  // from here on, reduce by two
    static constexpr int LATE_MOVE_DEPTH = 3;
    static constexpr int ASPIRATION_DEPTH = 5;
    static constexpr int ASPIRATION_MARGIN = 25;
    static constexpr int ASPIRATION_LIMIT = 500;  // past this, search the full range
    static constexpr int FUTILE_DEPTH = 6;
    static constexpr int FUTILE_MARGIN = MARGIN;      // centipawns per ply left
    static constexpr int SKIP_DEPTH = 4;
    static constexpr int HISTORY_LIMIT = 7000;

    HashTable hash_;
    NetworkScorer network_;
    std::array<std::array<Move, 2>, MAX_PLY + 1> killers_{};
    std::array<std::array<std::array<int, 64>, 64>, 2> history_{};  // side, from, to
    std::array<int, MAX_PLY + 1> standing_{};                        // score before moving, by ply
    std::array<int, MAX_PLY + 1> played_{};                          // piece and target square, by ply
    std::vector<std::int16_t> replies_ = std::vector<std::int16_t>(768 * 768);
    std::array<std::array<int, 64>, 32> reduction_ = [] {
        std::array<std::array<int, 64>, 32> table{};
        for (int d = 1; d < 32; d++)
            for (int i = 1; i < 64; i++) table[d][i] = int(0.8 + std::log(d) * std::log(i) / 2.3);
        return table;
    }();
    std::uint16_t best_so_far_ = 0;                                  // best move of the last finished depth
    std::array<std::array<Move, MAX_PLY + 2>, MAX_PLY + 2> line_{};
    std::array<int, MAX_PLY + 2> line_length_{};
    Clock::time_point start_;
    int limit_ms_ = 0;
    std::uint64_t nodes_ = 0;
    bool stopped_ = false;
    bool may_stop_ = false;
};

// ---------------------------------------------------------------------------
// 4. Opening book
// ---------------------------------------------------------------------------

// Polyglot format: 16-byte big-endian records (key, move, weight, learn),
// sorted by key. Keys match Board::hash().
class OpeningBook {
  public:
    struct Entry {
        std::uint64_t key;
        std::uint16_t move;
        std::uint16_t weight;
    };

    bool load(const std::string &path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) return false;
        const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return load(reinterpret_cast<const unsigned char *>(bytes.data()), bytes.size());
    }

    bool load(const unsigned char *data, std::size_t size) {
        entries_.clear();
        for (std::size_t at = 0; at + RECORD_SIZE <= size; at += RECORD_SIZE)
            entries_.push_back({read_big_endian(data + at, 8),
                                static_cast<std::uint16_t>(read_big_endian(data + at + 8, 2)),
                                static_cast<std::uint16_t>(read_big_endian(data + at + 10, 2))});
        const auto by_key = [](const Entry &a, const Entry &b) { return a.key < b.key; };
        if (!std::is_sorted(entries_.begin(), entries_.end(), by_key))
            std::stable_sort(entries_.begin(), entries_.end(), by_key);
        return !entries_.empty();
    }

    const std::vector<Entry> &entries() const { return entries_; }

    // Legal book moves for this position with their weights.
    std::vector<std::pair<Move, int>> moves(const Board &board) const {
        std::vector<std::pair<Move, int>> found;
        Movelist legal;
        chess::movegen::legalmoves(legal, board);
        const std::uint64_t key = board.hash();
        auto it = std::lower_bound(entries_.begin(), entries_.end(), key,
                                   [](const Entry &e, std::uint64_t k) { return e.key < k; });
        for (; it != entries_.end() && it->key == key; ++it)
            for (const Move &move : legal)
                if (matches(move, it->move)) found.emplace_back(move, it->weight);
        return found;
    }

    // The most popular move, or NO_MOVE when out of book.
    Move best(const Board &board) const {
        Move choice(Move::NO_MOVE);
        int top = -1;
        for (const auto &[move, weight] : moves(board))
            if (weight > top) { choice = move; top = weight; }
        return choice;
    }

    // A random move, in proportion to its weight, or NO_MOVE when out of book.
    template <typename Rng>
    Move pick(const Board &board, Rng &rng) const {
        const auto options = moves(board);
        int total = 0;
        for (const auto &option : options) total += option.second;
        if (total == 0) return best(board);
        int ticket = std::uniform_int_distribution<int>(0, total - 1)(rng);
        for (const auto &[move, weight] : options)
            if ((ticket -= weight) < 0) return move;
        return best(board);
    }

  private:
    static constexpr std::size_t RECORD_SIZE = 16;

    static std::uint64_t read_big_endian(const unsigned char *p, int bytes) {
        std::uint64_t value = 0;
        while (bytes--) value = value << 8 | *p++;
        return value;
    }

    // Book moves pack promotion (3 bits), from (6) and to (6). Castling is
    // king-takes-rook, which is also how chess.hpp represents it.
    static bool matches(const Move &move, int packed) {
        const int promotion = move.typeOf() == Move::PROMOTION ? int(move.promotionType()) : 0;
        return packed == (promotion << 12 | move.from().index() << 6 | move.to().index());
    }

    std::vector<Entry> entries_;
};

// ---------------------------------------------------------------------------
// 5. Command line
// ---------------------------------------------------------------------------

inline bool game_over(const Board &board) {
    return board.isGameOver().second != chess::GameResult::NONE;
}

// The legal move written as `text` in UCI notation, or NO_MOVE.
inline Move parse_move(const Board &board, const std::string &text) {
    Movelist legal;
    chess::movegen::legalmoves(legal, board);
    for (const Move &move : legal)
        if (chess::uci::moveToUci(move) == text) return move;
    return Move(Move::NO_MOVE);
}

class Game {
  public:
    explicit Game(const std::string &fen) : board_(fen), rng_(std::random_device{}()) {
        // Works from the repository root as well as from engine/.
        if (!book_.load("Titans.bin") && !book_.load("engine/Titans.bin"))
            std::cout << "Titans.bin not found, playing without an opening book\n";
    }

    void play() {
        std::cout << "Do you want to play the first move (Enter y/n): ";
        std::string answer;
        if (!(std::cin >> answer)) return;
        bool engine_to_move = answer[0] == 'n' || answer[0] == 'N';
        std::cout << "Enter your moves in UCI Notation\n";

        while (!game_over(board_)) {
            const Move move = engine_to_move ? engine_move() : player_move();
            if (move == Move::NO_MOVE) return;  // input closed
            board_.makeMove(move);
            std::cout << board_;
            engine_to_move = !engine_to_move;
        }
        announce_result();
    }

  private:
    static constexpr int FIRST_THINK_MS = 15000;  // first move out of book
    static constexpr int THINK_MS       = 8000;

    Move engine_move() {
        Move move(Move::NO_MOVE);
        if (in_book_) move = book_.pick(board_, rng_);
        if (move == Move::NO_MOVE) {
            const int budget = in_book_ ? FIRST_THINK_MS : THINK_MS;
            in_book_ = false;
            const SearchResult result = searcher_.search(board_, {MAX_DEPTH, budget}, [](const SearchResult &r) {
                std::cout << r.depth << " " << chess::uci::moveToUci(r.best) << "\n" << std::flush;
            });
            std::cout << "Number of nodes visited is " << result.nodes << "\n";
            move = result.best;
        }
        std::cout << chess::uci::moveToUci(move) << "\n";
        return move;
    }

    Move player_move() {
        std::cout << "Enter your move: ";
        std::string text;
        while (std::cin >> text) {
            const Move move = parse_move(board_, text);
            if (move != Move::NO_MOVE) return move;
            std::cout << "Invalid Move\nEnter move again: ";
        }
        return Move(Move::NO_MOVE);
    }

    void announce_result() const {
        if (board_.isGameOver().second == chess::GameResult::DRAW) std::cout << "Game is a draw\n";
        else std::cout << (board_.sideToMove() == Color::WHITE ? "Black" : "White") << " wins by checkmate\n";
    }

    Board board_;
    Searcher searcher_;
    OpeningBook book_;
    std::mt19937 rng_;
    bool in_book_ = true;
};

}  // namespace strategos

#ifndef ENGINE_AS_LIB
// Usage: engine ["<FEN>"]
int main(int argc, char **argv) {
    strategos::Game(argc > 1 ? argv[1] : chess::constants::STARTPOS).play();
}
#endif
