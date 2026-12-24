#pragma once

#include "quoridor/QuoridorHelpers.h"

// Score of an unfinished position, from path lengths and walls in hand.
inline int scorePosition(int playerDistance, int opponentDistance,
                         int playerWalls, int opponentWalls) {
    const int playerWallValue = playerWalls * 10;
    const int opponentWallValue = opponentWalls * 10;
    return (opponentDistance - playerDistance) * 100 +
           playerWallValue - opponentWallValue;
}

// Higher scores favor maxPlayer. Shared by Minimax and AlphaBeta.
int evaluateState(const GameState& state, char maxPlayer);
int evaluateStateWithDistances(const GameState& state, char maxPlayer,
                               int playerDistance, int opponentDistance);
