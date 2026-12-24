#include "quoridor/MinimaxBot.h"
#include "quoridor/Evaluation.h"
#include "SearchCache.h"

#include <algorithm>
#include <limits>
#include <random>
#include <stdexcept>
#include <unordered_map>

namespace {
constexpr int WIN_SCORE = 1000000;

int minimax(const GameState& state, int depth, char maxPlayer,
            std::unordered_map<std::string, int>& cache,
            std::uint64_t& nodesSearched, std::uint64_t& cacheHits) {
    ++nodesSearched;
    char winner = '\0';
    if (isGameOver(state, winner)) {
        return winner == maxPlayer ? WIN_SCORE + depth : -WIN_SCORE - depth;
    }
    if (depth <= 0) {
        return evaluateState(state, maxPlayer);
    }

    const std::string key = makeSearchKey(state, depth, maxPlayer);
    const auto cached = cache.find(key);
    if (cached != cache.end()) {
        ++cacheHits;
        return cached->second;
    }

    const auto moves = generateLegalMovesUnscored(state);
    if (moves.empty()) {
        return evaluateState(state, maxPlayer);
    }

    const bool maximizing = state.currentPlayer == maxPlayer;
    int bestScore = maximizing
        ? std::numeric_limits<int>::min()
        : std::numeric_limits<int>::max();
    for (const auto& move : moves) {
        GameState child = state;
        applyMove(child, move);
        const int score =
            minimax(child, depth - 1, maxPlayer, cache, nodesSearched,
                    cacheHits);
        bestScore = maximizing ? std::max(bestScore, score)
                               : std::min(bestScore, score);
    }
    cache.emplace(key, bestScore);
    return bestScore;
}
}

Move MinimaxBot::chooseMove(const GameState& state) {
    nodesSearched_ = 0;
    cacheHits_ = 0;
    char winner = '\0';
    if (!isValidState(state) || isGameOver(state, winner)) {
        throw std::invalid_argument(
            "Cannot choose a move in an invalid or finished game");
    }

    const auto moves = generateLegalMovesUnscored(state);
    if (moves.empty()) {
        throw std::logic_error("No legal moves in a non-terminal game state");
    }

    const int depth = std::max(1, depth_);
    const char maxPlayer = state.currentPlayer;
    // Count the root separately; minimax() counts each recursive visit.
    nodesSearched_ = 1;
    int bestScore = std::numeric_limits<int>::min();
    std::size_t bestMoveCount = 0;
    Move bestMove;
    // Reuse only identical search states at the same remaining depth.
    std::unordered_map<std::string, int> cache;
    static thread_local std::mt19937 generator(std::random_device{}());

    for (const auto& move : moves) {
        GameState child = state;
        applyMove(child, move);
        const int score =
            minimax(child, depth - 1, maxPlayer, cache, nodesSearched_,
                    cacheHits_);
        if (score > bestScore) {
            bestScore = score;
            bestMove = move;
            bestMoveCount = 1;
        } else if (score == bestScore) {
            // Reservoir sampling gives every equally good move the same chance.
            ++bestMoveCount;
            std::uniform_int_distribution<std::size_t> pick(1, bestMoveCount);
            if (pick(generator) == 1) {
                bestMove = move;
            }
        }
    }
    return bestMove;
}
