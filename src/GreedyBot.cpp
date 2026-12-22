#include "quoridor/GreedyBot.h"

#include <limits>

Move GreedyBot::chooseMove(const GameState& state) {
    const auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        return {};
    }

    // Fall back to a legal move if no pawn move is available.
    Move bestMove = moves.front().first;
    int bestDistance = numeric_limits<int>::max();

    for (const auto& entry : moves) {
        const Move& move = entry.first;
        if (move.type != MoveType::Pawn) {
            continue;
        }

        GameState next = state;
        applyMove(next, move);
        const int distance = shortestPathDistance(next, state.currentPlayer);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestMove = move;
        }
    }
    return bestMove;
}
