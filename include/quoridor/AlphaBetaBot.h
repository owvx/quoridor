#pragma once

#include <chrono>

#include "quoridor/Bot.h"

class AlphaBetaBot : public Bot {
public:
    // Default leaves a margin under the 2 second limit.
    explicit AlphaBetaBot(int timeLimitMs = 1900) : timeLimitMs_(timeLimitMs) {}
    Move chooseMove(const GameState& state) override;

private:
    int alphaBeta(GameState& state, int depth, int alpha, int beta, char maxPlayer);
    bool timeUp() const;
    void orderMoves(const GameState& state, vector<pair<Move, int>>& moves) const;

    int timeLimitMs_;
    chrono::steady_clock::time_point deadline_;
};
