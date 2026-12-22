#pragma once

#include "quoridor/Bot.h"

class MinimaxBot : public Bot {
public:
    explicit MinimaxBot(int depth = 3) : depth_(depth) {}
    Move chooseMove(const GameState& state) override;

private:
    int minimax(GameState& state, int depth, char maxPlayer);
    int depth_;
};
