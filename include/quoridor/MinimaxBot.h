#pragma once

#include "quoridor/Bot.h"

// Fixed-depth minimax without pruning. Depth is counted in single turns.
class MinimaxBot : public Bot {
public:
    explicit MinimaxBot(int depth = 4) : depth_(depth) {}
    Move chooseMove(const GameState& state) override;

private:
    int depth_;
};
