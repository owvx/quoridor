#pragma once

#include "quoridor/Bot.h"

class GreedyBot : public Bot {
public:
    Move chooseMove(const GameState& state) override;
};
