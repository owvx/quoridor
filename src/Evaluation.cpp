#include "quoridor/Evaluation.h"

int evaluateState(const GameState& state, char maxPlayer) {
    const char opponent = maxPlayer == PLAYER_A ? PLAYER_B : PLAYER_A;
    return evaluateStateWithDistances(
        state, maxPlayer, shortestPathDistance(state, maxPlayer),
        shortestPathDistance(state, opponent));
}

int evaluateStateWithDistances(const GameState& state, char maxPlayer,
                               int playerDistance, int opponentDistance) {
    char winner = '\0';
    if (isGameOver(state, winner)) {
        return winner == maxPlayer ? 1000000 : -1000000;
    }

    const char opponent = maxPlayer == PLAYER_A ? PLAYER_B : PLAYER_A;
    const int playerWalls =
        maxPlayer == PLAYER_A ? state.wallsLeftA : state.wallsLeftB;
    const int opponentWalls =
        opponent == PLAYER_A ? state.wallsLeftA : state.wallsLeftB;

    return scorePosition(playerDistance, opponentDistance,
                         playerWalls, opponentWalls);
}
