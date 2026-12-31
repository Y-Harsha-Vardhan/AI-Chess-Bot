// Finds the evaluation numbers that best predict who won, from positions saved by
// tune/generate.cpp, and prints them as C++ for tune/apply.py to put in the engine.
//
//     tune positions.txt [ROUNDS] > weights.txt
//
// The score is turned into an expected result with 1 / (1 + 10^(-K * score / 400)).
// K is fitted once to the numbers now in the engine, which keeps the scale in
// centipawns; then all the numbers move downhill together (Adam) to shrink the squared
// error. One position in ten is held back to show whether the gain is real.

#define ENGINE_AS_LIB
#include "../engine/engine.cpp"

#include <cmath>
#include <thread>

using namespace strategos;

namespace {

struct Table {
    const char *name;
    const Score *data;
    int size;
};
#define TABLE(name) {#name, name, int(std::size(name))}
const Table TABLES[] = {
    TABLE(KNIGHT_MOBILITY), TABLE(BISHOP_MOBILITY), TABLE(ROOK_MOBILITY), TABLE(QUEEN_MOBILITY),
    TABLE(KING_PRESSURE), TABLE(KING_ATTACKERS), TABLE(KING_SHIELD), TABLE(KING_STORM), TABLE(KING_OPEN_FILE),
    TABLE(PASSED_PAWN), TABLE(PASSED_FREE), TABLE(PASSED_OWN_KING), TABLE(PASSED_ENEMY_KING),
    TABLE(PAWN_ISOLATED), TABLE(PAWN_DOUBLED), TABLE(PAWN_GUARDED), TABLE(PAWN_THREAT),
    TABLE(BISHOP_PAIR), TABLE(ROOK_FILE), TABLE(TO_MOVE)};

constexpr int PROFILE_SIZE = 13;  // rank 8, file 4, centre 1
constexpr int PROFILES = 6 * PROFILE_SIZE;
constexpr int THREADS = 4;
// Pulls every number gently towards where it started, so that one seen in only a
// thousand or so positions out of two million cannot run away.
constexpr double PULL = 3e-9;

int first_index(const Table &table) {
    int index = PROFILES;
    for (const Table &t : TABLES) {
        if (t.data == table.data) return index;
        index += t.size;
    }
    return index;
}

int number_count() {
    int count = PROFILES;
    for (const Table &t : TABLES) count += t.size;
    return count;
}

// Records how often each number is used, White's uses minus Black's.
struct TraceSink {
    std::vector<int> &uses;
    int sign;
    int material = 0;
    int phase = 0;
    void piece(int type, int square) {
        const int rank = square / 8, file = square % 8;
        const int from_mid_file = file < 4 ? 3 - file : file - 4, from_mid_rank = rank < 4 ? 3 - rank : rank - 4;
        const int base = type * PROFILE_SIZE;
        uses[base + rank] += sign;
        uses[base + 8 + from_mid_file] += sign;
        uses[base + 12] += sign * (3 - from_mid_file) * (3 - from_mid_rank);
        material += PIECE_VALUE[type];
        phase += PHASE_WEIGHT[type];
    }
    void add(const Score &term, int times = 1) {
        int index = PROFILES;
        for (const Table &t : TABLES) {
            if (&term >= t.data && &term < t.data + t.size) {
                uses[index + int(&term - t.data)] += sign * times;
                return;
            }
            index += t.size;
        }
        std::cerr << "a term is missing from TABLES\n";
        std::exit(1);
    }
};

struct Use {
    std::uint16_t index;
    std::int16_t count;
};
struct Position {
    std::uint32_t begin, end;  // its slice of `uses`
    float material, middle, result;
};
std::vector<Use> uses;
std::vector<Position> positions;

using Numbers = std::vector<double>;  // middlegame values, then endgame values

double score(const Position &p, const Numbers &x) {
    const int n = int(x.size()) / 2;
    double mg = 0, eg = 0;
    for (std::uint32_t i = p.begin; i < p.end; i++) {
        mg += uses[i].count * x[uses[i].index];
        eg += uses[i].count * x[n + uses[i].index];
    }
    return p.material + mg * p.middle + eg * (1 - p.middle);
}

// Mean squared error over positions [from, to), and its slope if asked for.
double error(std::size_t from, std::size_t to, const Numbers &x, double k, Numbers *slope = nullptr) {
    const int n = int(x.size()) / 2;
    std::vector<double> sums(THREADS);
    std::vector<Numbers> slopes(THREADS, Numbers(slope ? x.size() : 0));
    std::vector<std::thread> threads;
    for (int t = 0; t < THREADS; t++)
        threads.emplace_back([&, t] {
            double sum = 0;
            for (std::size_t i = from + (to - from) * t / THREADS; i < from + (to - from) * (t + 1) / THREADS; i++) {
                const Position &p = positions[i];
                const double expected = 1 / (1 + std::exp(-k * score(p, x)));
                const double miss = expected - p.result;
                sum += miss * miss;
                if (!slope) continue;
                const double push = 2 * miss * expected * (1 - expected) * k;
                for (std::uint32_t u = p.begin; u < p.end; u++) {
                    slopes[t][uses[u].index] += push * uses[u].count * p.middle;
                    slopes[t][n + uses[u].index] += push * uses[u].count * (1 - p.middle);
                }
            }
            sums[t] = sum;
        });
    for (std::thread &thread : threads) thread.join();
    double total = 0;
    for (int t = 0; t < THREADS; t++) {
        total += sums[t];
        if (slope)
            for (std::size_t i = 0; i < x.size(); i++) (*slope)[i] += slopes[t][i] / double(to - from);
    }
    return total / double(to - from);
}

Numbers current_numbers() {
    const int n = number_count();
    Numbers x(2 * n);
    for (int piece = 0; piece < 6; piece++)
        for (int phase = 0; phase < 2; phase++) {
            const Profile &p = (phase ? ENDGAME : MIDDLEGAME)[piece];
            double *out = &x[phase * n + piece * PROFILE_SIZE];
            for (int i = 0; i < 8; i++) out[i] = p.rank[i];
            for (int i = 0; i < 4; i++) out[8 + i] = p.file[i];
            out[12] = p.centre;
        }
    for (const Table &t : TABLES)
        for (int i = 0; i < t.size; i++) {
            x[first_index(t) + i] = t.data[i].mg;
            x[n + first_index(t) + i] = t.data[i].eg;
        }
    return x;
}

void print(const Numbers &x) {
    const int n = int(x.size()) / 2;
    const auto whole = [&](int i) { return int(std::lround(x[i])); };
    for (int phase = 0; phase < 2; phase++) {
        std::cout << (phase ? "ENDGAME" : "MIDDLEGAME");
        for (int i = 0; i < PROFILES; i++) std::cout << ' ' << whole(phase * n + i);
        std::cout << '\n';
    }
    for (const Table &t : TABLES) {
        std::cout << t.name;
        for (int i = 0; i < t.size; i++)
            std::cout << " {" << whole(first_index(t) + i) << "," << whole(n + first_index(t) + i) << "}";
        std::cout << '\n';
    }
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "usage: tune positions.txt [ROUNDS]\n";
        return 2;
    }
    const int rounds = argc > 2 ? std::atoi(argv[2]) : 1000;
    const int n = number_count();
    Numbers x = current_numbers();

    std::ifstream file(argv[1]);
    std::vector<int> counted(n);
    std::vector<int> seen(n);  // positions that use each number
    int disagreements = 0;
    for (std::string line; std::getline(file, line);) {
        const std::size_t split = line.find(';');
        if (split == std::string::npos) continue;
        const Board board(line.substr(0, split));
        std::fill(counted.begin(), counted.end(), 0);
        TraceSink white{counted, 1}, black{counted, -1};
        describe_pawns_and_king(board, Color::WHITE, white);
        describe_pawns_and_king(board, Color::BLACK, black);
        describe_pieces(board, Color::WHITE, white);
        describe_pieces(board, Color::BLACK, black);
        const bool white_to_move = board.sideToMove() == Color::WHITE;
        (white_to_move ? white : black).add(TO_MOVE[0]);
        Position p;
        p.begin = std::uint32_t(uses.size());
        for (int i = 0; i < n; i++)
            if (counted[i]) {
                uses.push_back({std::uint16_t(i), std::int16_t(counted[i])});
                seen[i]++;
            }
        p.end = std::uint32_t(uses.size());
        p.material = float(white.material - black.material);
        p.middle = float(std::min(white.phase + black.phase, FULL_PHASE)) / FULL_PHASE;
        p.result = std::stof(line.substr(split + 1));
        positions.push_back(p);
        // The trace must add up to what the engine says, give or take rounding.
        const int engine = white_to_move ? evaluate(board) : -evaluate(board);
        disagreements += !board.isInsufficientMaterial() && std::abs(engine - score(p, x)) > 1.01;
    }
    if (positions.size() < 100 || disagreements) {
        std::cerr << positions.size() << " positions, " << disagreements << " disagree with the engine: stopping\n";
        return 1;
    }
    std::shuffle(positions.begin(), positions.end(), std::mt19937(1));
    const std::size_t training = positions.size() * 9 / 10;

    double k = std::log(10) / 400;
    for (double step = k / 4; step > 1e-6; step /= 2)
        for (const double sign : {1.0, -1.0})
            while (k + sign * step > 0 && error(0, training, x, k + sign * step) < error(0, training, x, k)) k += sign * step;

    std::cerr << positions.size() << " positions, " << 2 * n << " numbers, K " << k * 400 / std::log(10) << "\n"
              << "before: training " << error(0, training, x, k) << ", held back "
              << error(training, positions.size(), x, k) << "\n";

    const Numbers start = x;
    Numbers speed(x.size()), size(x.size());
    for (int round = 1; round <= rounds; round++) {
        Numbers slope(x.size());
        error(0, training, x, k, &slope);
        const double rate = round < rounds * 2 / 3 ? 1.0 : 0.2;
        for (std::size_t i = 0; i < x.size(); i++) {
            if (seen[i % n] < 200) continue;  // too rare to learn from
            slope[i] += PULL * (x[i] - start[i]);
            speed[i] = 0.9 * speed[i] + 0.1 * slope[i];
            size[i] = 0.999 * size[i] + 0.001 * slope[i] * slope[i];
            x[i] -= rate * speed[i] / (1 - std::pow(0.9, round)) /
                    (std::sqrt(size[i] / (1 - std::pow(0.999, round))) + 1e-12);
        }
        if (round % std::max(1, rounds / 10) == 0)
            std::cerr << "round " << round << ": training " << error(0, training, x, k) << ", held back "
                      << error(training, positions.size(), x, k) << "\n";
    }
    print(x);
}
