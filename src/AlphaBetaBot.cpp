#include "quoridor/AlphaBetaBot.h"
#include "quoridor/Evaluation.h"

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
}

Move AlphaBetaBot::chooseMove(const GameState& state) {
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

    // Always keep a legal fallback, even if depth 1 cannot finish.
    Move bestCompletedMove = moves.front().first;
    const char maxPlayer = state.currentPlayer;

    try {
        orderMoves(state, moves);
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

    auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        throw std::logic_error("No legal moves in a non-terminal game state");
    }
    orderMoves(state, moves);

    const bool maximizing = state.currentPlayer == maxPlayer;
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
    return bestScore;
}

bool AlphaBetaBot::timeUp() const {
    return std::chrono::steady_clock::now() >= deadline_;
}

void AlphaBetaBot::orderMoves(const GameState& state,
                              std::vector<std::pair<Move, int>>& moves) const {
    (void)state;
    if (timeUp()) {
        throw SearchTimeout{};
    }
    // Assumption: larger helper scores mean better for the player to move.
    // Ordering affects speed only; all legal actions remain in the search.
    std::stable_sort(moves.begin(), moves.end(),
        [](const auto& left, const auto& right) {
            return left.second > right.second;
        });
    if (timeUp()) {
        throw SearchTimeout{};
    }
}
