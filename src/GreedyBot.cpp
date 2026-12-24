#include "quoridor/GreedyBot.h"

#include <algorithm>
#include <random>

Move GreedyBot::chooseMove(const GameState& state) {
    auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        return {};
    }

    static thread_local std::mt19937 generator(std::random_device{}());
    std::shuffle(moves.begin(), moves.end(), generator);
    const auto best = max_element(moves.begin(), moves.end(),
        [](const auto& a, const auto& b) {
            return a.second < b.second;
        });
    return best->first;
}
