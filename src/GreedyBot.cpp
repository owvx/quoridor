#include "quoridor/GreedyBot.h"

#include <algorithm>

Move GreedyBot::chooseMove(const GameState& state) {
    const auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        return {};
    }

    const auto best = max_element(moves.begin(), moves.end(),
        [](const auto& a, const auto& b) {
            return a.second < b.second;
        });
    return best->first;
}
