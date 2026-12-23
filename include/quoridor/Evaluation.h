#pragma once

#include "quoridor/QuoridorHelpers.h"

// Score of an unfinished position, from path lengths and walls in hand.
inline int scorePosition(int playerDistance, int opponentDistance,
                         int playerWalls, int opponentWalls) {
    return (opponentDistance - playerDistance) * 100 +
           (playerWalls - opponentWalls) * 10;
}

// Higher scores favor maxPlayer. Shared by Minimax and AlphaBeta.
int evaluateState(const GameState& state, char maxPlayer);
