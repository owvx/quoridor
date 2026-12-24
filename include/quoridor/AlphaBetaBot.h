#pragma once

#include <chrono>
#include <cstdint>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "quoridor/Bot.h"

class AlphaBetaBot : public Bot {
public:
    explicit AlphaBetaBot(int timeLimitMs = 2000) : timeLimitMs_(timeLimitMs) {}
    Move chooseMove(const GameState& state) override;
    std::uint64_t nodesSearched() const { return nodesSearched_; }
    std::uint64_t cacheHits() const { return cacheHits_; }
    int lastCompletedDepth() const { return lastCompletedDepth_; }

private:
    // Unwinds an unfinished search without treating a timeout as a score.
    struct SearchTimeout {};
    enum class BoundType { Exact, Lower, Upper };
    struct TranspositionEntry {
        int score;
        BoundType bound;
    };

    int alphaBeta(GameState& state, int depth, int alpha, int beta, char maxPlayer);
    bool timeUp() const;
    void orderMoves(std::vector<std::pair<Move, int>>& moves);

    int timeLimitMs_;
    std::chrono::steady_clock::time_point deadline_;
    std::mt19937 generator_{std::random_device{}()};
    std::unordered_map<std::string, TranspositionEntry> transpositionTable_;
    std::uint64_t nodesSearched_ = 0;
    std::uint64_t cacheHits_ = 0;
    int lastCompletedDepth_ = 0;
};
