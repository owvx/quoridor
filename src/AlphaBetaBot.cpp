#include "quoridor/AlphaBetaBot.h"
#include "quoridor/Evaluation.h"
#include "SearchCache.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {
constexpr int INF = std::numeric_limits<int>::max();
constexpr int WIN_SCORE = INF - 1;

bool sameMove(const Move& left, const Move& right) {
    return left.type == right.type && left.row == right.row
        && left.col == right.col && left.toRow == right.toRow
        && left.toCol == right.toCol;
}

int goalProgress(const Move& move, char player) {
    if (move.type != MoveType::Pawn) {
        return std::numeric_limits<int>::min();
    }
    return player == PLAYER_A ? move.toRow - move.row
                              : move.row - move.toRow;
}
}

Move AlphaBetaBot::chooseMove(const GameState& state) {
    nodesSearched_ = 1;
    cacheHits_ = 0;
    lastCompletedDepth_ = 0;
    transpositionTable_.clear();
    deadline_ = std::chrono::steady_clock::now()
              + std::chrono::milliseconds(timeLimitMs_);

    char winner = '\0';
    if (isGameOver(state, winner)) {
        throw std::invalid_argument("Cannot choose a move in a finished game");
    }

    auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        throw std::logic_error("No legal moves in a non-terminal game state");
    }

    std::shuffle(moves.begin(), moves.end(), generator_);
    const char maxPlayer = state.currentPlayer;
    // Keep the strongest heuristic fallback if the time budget expires early.
    const auto fallback = std::max_element(
        moves.begin(), moves.end(),
        [maxPlayer](const auto& left, const auto& right) {
            if (left.second != right.second) {
                return left.second < right.second;
            }
            return goalProgress(left.first, maxPlayer) <
                   goalProgress(right.first, maxPlayer);
        });
    Move bestCompletedMove = fallback->first;

    try {
        orderMoves(moves);
        for (int depth = 1; ; ++depth) {
            if (timeUp()) {
                throw SearchTimeout{};
            }

            // Search the previous completed depth's best move first.
            auto previousBest = std::find_if(moves.begin(), moves.end(),
                [&](const auto& entry) {
                    return sameMove(entry.first, bestCompletedMove);
                });
            std::rotate(moves.begin(), previousBest, previousBest + 1);

            int bestScore = -INF;
            int alpha = -INF;
            Move bestAtThisDepth = bestCompletedMove;

            for (const auto& entry : moves) {
                if (timeUp()) {
                    throw SearchTimeout{};
                }

                // Copies keep the input safe, including when a timeout unwinds.
                GameState child = state;
                applyMove(child, entry.first);
                int score = alphaBeta(child, depth - 1, alpha, INF, maxPlayer);

                if (timeUp()) {
                    throw SearchTimeout{};
                }
                if (score > bestScore) {
                    bestScore = score;
                    bestAtThisDepth = entry.first;
                }
                alpha = std::max(alpha, bestScore);
            }

            // Commit only after every root action has been searched.
            bestCompletedMove = bestAtThisDepth;
            lastCompletedDepth_ = depth;
            if (bestScore == WIN_SCORE || bestScore == -WIN_SCORE
                || depth == std::numeric_limits<int>::max()) {
                break; // A terminal result is proven, or depth cannot increase.
            }
        }
    } catch (const SearchTimeout&) {
        // Keep the last fully completed result, not the partial current one.
    }
    return bestCompletedMove;
}

int AlphaBetaBot::alphaBeta(GameState& state, int depth,
                            int alpha, int beta, char maxPlayer) {
    ++nodesSearched_;
    if (timeUp()) {
        throw SearchTimeout{};
    }

    char winner = '\0';
    if (isGameOver(state, winner)) {
        return winner == maxPlayer ? WIN_SCORE : -WIN_SCORE;
    }
    if (depth == 0) {
        // Reserve the terminal scores exclusively for proven wins/losses.
        return std::clamp(evaluateState(state, maxPlayer),
                          -WIN_SCORE + 1, WIN_SCORE - 1);
    }

    const std::string key = makeSearchKey(state, depth, maxPlayer);
    const int originalAlpha = alpha;
    const int originalBeta = beta;
    const auto cached = transpositionTable_.find(key);
    if (cached != transpositionTable_.end()) {
        ++cacheHits_;
        if (cached->second.bound == BoundType::Exact) {
            return cached->second.score;
        }
        if (cached->second.bound == BoundType::Lower) {
            alpha = std::max(alpha, cached->second.score);
        } else {
            beta = std::min(beta, cached->second.score);
        }
        if (alpha >= beta) {
            return cached->second.score;
        }
    }

    const bool maximizing = state.currentPlayer == maxPlayer;
    auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        throw std::logic_error("No legal moves in a non-terminal game state");
    }
    orderMoves(moves);

    int bestScore = maximizing ? -INF : INF;

    for (const auto& entry : moves) {
        if (timeUp()) {
            throw SearchTimeout{};
        }
        GameState child = state;
        applyMove(child, entry.first);
        int score = alphaBeta(child, depth - 1, alpha, beta, maxPlayer);

        if (maximizing) {
            bestScore = std::max(bestScore, score);
            alpha = std::max(alpha, bestScore);
        } else {
            bestScore = std::min(bestScore, score);
            beta = std::min(beta, bestScore);
        }
        if (alpha >= beta) {
            break; // Remaining actions cannot improve the ancestor's decision.
        }
    }
    const BoundType bound = bestScore <= originalAlpha
        ? BoundType::Upper
        : bestScore >= originalBeta ? BoundType::Lower : BoundType::Exact;
    transpositionTable_[key] = {bestScore, bound};
    return bestScore;
}

bool AlphaBetaBot::timeUp() const {
    return std::chrono::steady_clock::now() >= deadline_;
}

void AlphaBetaBot::orderMoves(
    std::vector<std::pair<Move, int>>& moves) {
    if (timeUp()) {
        throw SearchTimeout{};
    }
    std::shuffle(moves.begin(), moves.end(), generator_);
    std::stable_sort(moves.begin(), moves.end(),
        [](const auto& left, const auto& right) {
            return left.second > right.second;
        });
    if (timeUp()) {
        throw SearchTimeout{};
    }
}
