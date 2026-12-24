#pragma once

#include "quoridor/QuoridorHelpers.h"

#include <cstdint>
#include <string>

inline void appendSearchKeyInt(std::string& key, int value) {
    const std::uint32_t bits = static_cast<std::uint32_t>(value);
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        key.push_back(static_cast<char>((bits >> shift) & 0xffU));
    }
}

inline std::string makeSearchKey(const GameState& state, int depth,
                                char maxPlayer) {
    std::string key = state.board;
    key.reserve(key.size() + 30);
    key.push_back(state.currentPlayer);
    key.push_back(maxPlayer);
    appendSearchKeyInt(key, depth);
    appendSearchKeyInt(key, state.wallsLeftA);
    appendSearchKeyInt(key, state.wallsLeftB);
    appendSearchKeyInt(key, state.playerAPosition.row);
    appendSearchKeyInt(key, state.playerAPosition.col);
    appendSearchKeyInt(key, state.playerBPosition.row);
    appendSearchKeyInt(key, state.playerBPosition.col);
    return key;
}
