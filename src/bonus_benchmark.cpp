// Fixed-depth node counts: alpha-beta with/without move ordering and transposition table.
#include "quoridor/Evaluation.h"
#include "SearchCache.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
constexpr int INF = std::numeric_limits<int>::max();
constexpr std::uint32_t SEED = 0x514F5252U;
struct Entry { int score; int bound; }; // 0 exact, 1 lower, 2 upper
struct Search {
    bool ordering, table;
    char me;
    std::uint64_t nodes = 0;
    std::unordered_map<std::string, Entry> cache;
    int run(const GameState& state, int depth, int alpha, int beta) {
        ++nodes;
        char winner = '\0';
        if (depth == 0 || isGameOver(state, winner)) return evaluateState(state, me);
        std::string key;
        const int a0 = alpha, b0 = beta;
        if (table) {
            key = makeSearchKey(state, depth, me);
            const auto hit = cache.find(key);
            if (hit != cache.end()) {
                const Entry e = hit->second;
                if (e.bound == 0) return e.score;
                if (e.bound == 1) alpha = std::max(alpha, e.score);
                else beta = std::min(beta, e.score);
                if (alpha >= beta) return e.score;
            }
        }
        std::vector<Move> moves;
        if (ordering) { // same one-ply score order as the Hard bot
            auto scored = generateLegalMoves(state);
            std::stable_sort(scored.begin(), scored.end(),
                [](const auto& l, const auto& r) { return l.second > r.second; });
            for (const auto& s : scored) moves.push_back(s.first);
        } else {
            moves = generateLegalMovesUnscored(state);
        }
        const bool maximizing = state.currentPlayer == me;
        int best = maximizing ? -INF : INF;
        for (const Move& move : moves) {
            GameState child = state;
            applyMove(child, move);
            const int score = run(child, depth - 1, alpha, beta);
            if (maximizing) { best = std::max(best, score); alpha = std::max(alpha, best); }
            else { best = std::min(best, score); beta = std::min(beta, best); }
            if (alpha >= beta) break;
        }
        if (table) cache[key] = {best, best <= a0 ? 2 : best >= b0 ? 1 : 0};
        return best;
    }
};
std::vector<GameState> positions() { // same 20 positions as the pruning benchmark
    std::vector<GameState> out;
    for (std::uint32_t game = 0; out.size() < 20 && game < 100; ++game) {
        GameState state = makeInitialState();
        std::mt19937 gen(SEED + 0x9E3779B9U * (game + 1U));
        for (int ply = 1; ply <= 12; ++ply) {
            const auto moves = generateLegalMovesUnscored(state);
            if (moves.empty()) break;
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            applyMove(state, moves[pick(gen)]);
            char winner = '\0';
            if (isGameOver(state, winner)) break;
            if (ply % 3 == 0) out.push_back(state);
        }
    }
    out.resize(20);
    return out;
}
int main(int argc, char** argv) {
    const int depth = argc > 1 ? std::atoi(argv[1]) : 3;
    const int first = argc > 2 ? std::atoi(argv[2]) : 0;
    const int last = argc > 3 ? std::atoi(argv[3]) : 20;
    const auto all = positions();
    if (depth < 0 || first < 0 || last < first ||
        last > static_cast<int>(all.size())) {
        std::fprintf(stderr, "Invalid benchmark range\n");
        return 2;
    }
    if (last == first) {
        std::fprintf(stderr, "Benchmark position range is empty\n");
        return 2;
    }
    double total[4] = {0, 0, 0, 0};
    bool mismatch = false;
    for (int i = first; i < last; ++i) {
        int reference = 0;
        for (int config = 0; config < 4; ++config) {
            Search s{(config & 1) != 0, (config & 2) != 0, all[i].currentPlayer};
            const int score = s.run(all[i], depth, -INF, INF);
            if (config == 0) reference = score;
            total[config] += static_cast<double>(s.nodes);
            const bool matches = score == reference;
            mismatch = mismatch || !matches;
            std::printf("%d %d %d %llu %s\n", depth, i, config,
                        (unsigned long long)s.nodes,
                        matches ? "ok" : "MISMATCH");
            std::fflush(stdout);
        }
    }
    const char* names[4] = {"plain", "ordering", "table", "ordering + table"};
    for (int c = 0; c < 4; ++c)
        std::printf("Average, %s: %.1f nodes\n", names[c], total[c] / (last - first));
    return mismatch ? 1 : 0;
}
