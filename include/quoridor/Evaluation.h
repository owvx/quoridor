#pragma once

#include "quoridor/QuoridorHelpers.h"

// Higher scores favor maxPlayer. Shared by Minimax and AlphaBeta.
int evaluateState(const GameState& state, char maxPlayer);
