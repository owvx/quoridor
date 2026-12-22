#pragma once

#include "quoridor/QuoridorHelpers.h"

// Score from maxPlayer's perspective. Shared by Minimax and AlphaBeta.
int evaluateState(const GameState& state, char maxPlayer);
