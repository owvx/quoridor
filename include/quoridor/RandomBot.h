#pragma once

#include "quoridor/Bot.h"

class RandomBot : public Bot {
public:
    Move chooseMove(const GameState& state) override;
};
