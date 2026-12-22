#include "quoridor/AlphaBetaBot.h"
#include "quoridor/Evaluation.h"

Move AlphaBetaBot::chooseMove(const GameState& state) {
    // TODO: iterative deepening (depth 1, 2, 3...) until timeUp().
    // Keep the best move from the last fully completed depth.
    return {};
}

int AlphaBetaBot::alphaBeta(GameState& state, int depth,
                            int alpha, int beta, char maxPlayer) {
    // TODOsd
    
    return 0;
}

bool AlphaBetaBot::timeUp() const {
    // TODO
    
    return false;
}

void AlphaBetaBot::orderMoves(const GameState& state,
                              vector<pair<Move, int>>& moves) const {
    // TODO: try promising moves first.
}
