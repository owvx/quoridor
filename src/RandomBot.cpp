#include "quoridor/RandomBot.h"

#include <random>

Move RandomBot::chooseMove(const GameState& state) {
    const auto moves = generateLegalMovesUnscored(state);
    if (moves.empty()) {
        return {};
    }

    static thread_local mt19937 generator(random_device{}());
    uniform_int_distribution<size_t> pick(0, moves.size() - 1);
    return moves[pick(generator)];
}

