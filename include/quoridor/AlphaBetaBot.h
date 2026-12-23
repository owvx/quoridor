#pragma once

#include <chrono>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "quoridor/Bot.h"

class AlphaBetaBot : public Bot {
public:
    explicit AlphaBetaBot(int timeLimitMs = 2000) : timeLimitMs_(timeLimitMs) {}
    Move chooseMove(const GameState& state) override;
    std::uint64_t nodesSearched() const { return nodesSearched_; }
    int lastCompletedDepth() const { return lastCompletedDepth_; }

private:
    // Unwinds an unfinished search without treating a timeout as a score.
    struct SearchTimeout {};

    int alphaBeta(GameState& state, int depth, int alpha, int beta, char maxPlayer);
    bool timeUp() const;
    void orderMoves(std::vector<std::pair<Move, int>>& moves);

    int timeLimitMs_;
    std::chrono::steady_clock::time_point deadline_;
    std::mt19937 generator_{std::random_device{}()};
    std::uint64_t nodesSearched_ = 0;
    int lastCompletedDepth_ = 0;
};
