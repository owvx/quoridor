#pragma once

#include "quoridor/QuoridorHelpers.h"

// Common interface so the GUI and experiments can swap bots.
class Bot {
public:
    virtual ~Bot() = default;
    virtual Move chooseMove(const GameState& state) = 0;
};
