#pragma once

#include <chrono>
#include <utility>
#include <vector>

#include "quoridor/Bot.h"

class AlphaBetaBot : public Bot {
public:
    // Default leaves a margin under the 2 second limit.
    explicit AlphaBetaBot(int timeLimitMs = 1900) : timeLimitMs_(timeLimitMs) {}
    Move chooseMove(const GameState& state) override;

private:
    // Unwinds an unfinished search without treating a timeout as a score.
    struct SearchTimeout {};

    int alphaBeta(GameState& state, int depth, int alpha, int beta, char maxPlayer);
    bool timeUp() const;
    void orderMoves(const GameState& state,
                    std::vector<std::pair<Move, int>>& moves) const;

    int timeLimitMs_;
    std::chrono::steady_clock::time_point deadline_;
};
