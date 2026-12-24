#pragma once

#include "quoridor/Bot.h"

#include <cstdint>

// Fixed-depth minimax without pruning. Depth is counted in single turns.
class MinimaxBot : public Bot {
public:
    explicit MinimaxBot(int depth = 3) : depth_(depth) {}
    Move chooseMove(const GameState& state) override;
    std::uint64_t nodesSearched() const { return nodesSearched_; }
    std::uint64_t cacheHits() const { return cacheHits_; }

private:
    int depth_;
    std::uint64_t nodesSearched_ = 0;
    std::uint64_t cacheHits_ = 0;
};
