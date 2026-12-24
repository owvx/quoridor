#include "quoridor/AlphaBetaBot.h"
#include "quoridor/Evaluation.h"
#include "quoridor/GreedyBot.h"
#include "quoridor/MinimaxBot.h"
#include "quoridor/QuoridorHelpers.h"
#include "SearchCache.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <future>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
constexpr int GAMES_PER_MATCHUP = 50;
constexpr int ALPHA_BETA_TIME_LIMIT_MS = 2000;
constexpr int MAX_PLIES_PER_GAME = 300;
constexpr int PRUNING_POSITION_COUNT = 20;
constexpr int PRUNING_DEPTH = 2;
constexpr int BONUS_BENCHMARK_DEPTH = 2;
constexpr std::uint32_t RANDOM_SEED = 0x514F5252U;
constexpr char REPORT_FILE[] = "quoridor_analysis.html";
constexpr int SEARCH_INFINITY = std::numeric_limits<int>::max();

enum class Policy { Random, Greedy, Minimax, AlphaBeta };

struct SearchStatistics {
    std::uint64_t alphaBetaNodes = 0;
    std::uint64_t alphaBetaCacheHits = 0;
    std::uint64_t alphaBetaMoves = 0;
    std::uint64_t alphaBetaDepth = 0;
    std::uint64_t minimaxNodes = 0;
    std::uint64_t minimaxCacheHits = 0;
    std::uint64_t minimaxMoves = 0;
};

struct GameResult {
    char winner = '\0';
    int plies = 0;
};

struct MatchGameResult {
    GameResult game;
    SearchStatistics searchStatistics;
};

struct MatchResult {
    Policy firstPolicy;
    std::string firstName;
    Policy secondPolicy;
    std::string secondName;
    int games = 0;
    int firstWins = 0;
    int secondWins = 0;
    int draws = 0;
    int firstGamesAsA = 0;
    int firstGamesAsB = 0;
    int firstWinsAsA = 0;
    int firstWinsAsB = 0;
    int secondWinsWithFirstAsA = 0;
    int secondWinsWithFirstAsB = 0;
    std::uint64_t totalPlies = 0;
    SearchStatistics search;
};

struct PruningPositionResult {
    std::uint64_t plainNodes = 0;
    std::uint64_t alphaBetaNodes = 0;
};

struct PruningResult {
    std::vector<PruningPositionResult> positions;
    double averagePlainNodes = 0.0;
    double averageAlphaBetaNodes = 0.0;
    double savingsPercent = 0.0;
};

struct BonusBenchmarkPositionResult {
    std::uint64_t nodes[4] = {0, 0, 0, 0};
};

struct BonusBenchmarkResult {
    std::vector<BonusBenchmarkPositionResult> positions;
    double averages[4] = {0.0, 0.0, 0.0, 0.0};
};

class AnalysisAgent {
public:
    AnalysisAgent(Policy policy, std::uint32_t seed)
        : policy_(policy), generator_(seed),
          alphaBeta_(ALPHA_BETA_TIME_LIMIT_MS) {}

    Policy policy() const { return policy_; }

    Move chooseMove(const GameState& state) {
        switch (policy_) {
        case Policy::Random: {
            const auto moves = generateLegalMovesUnscored(state);
            if (moves.empty()) {
                throw std::logic_error("Random policy found no legal move");
            }
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            return moves[pick(generator_)];
        }
        case Policy::Greedy:
            return greedy_.chooseMove(state);
        case Policy::Minimax:
            return minimax_.chooseMove(state);
        case Policy::AlphaBeta:
            return alphaBeta_.chooseMove(state);
        }
        throw std::logic_error("Unknown tournament policy");
    }

    int completedDepth() const { return alphaBeta_.lastCompletedDepth(); }
    std::uint64_t nodesSearched() const {
        if (policy_ == Policy::Minimax) {
            return minimax_.nodesSearched();
        }
        if (policy_ == Policy::AlphaBeta) {
            return alphaBeta_.nodesSearched();
        }
        return 0;
    }
    std::uint64_t cacheHits() const {
        if (policy_ == Policy::Minimax) {
            return minimax_.cacheHits();
        }
        if (policy_ == Policy::AlphaBeta) {
            return alphaBeta_.cacheHits();
        }
        return 0;
    }

private:
    Policy policy_;
    std::mt19937 generator_;
    GreedyBot greedy_;
    MinimaxBot minimax_;
    AlphaBetaBot alphaBeta_;
};

double percent(std::uint64_t part, std::uint64_t whole) {
    return whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / whole;
}

void recordSearch(const AnalysisAgent& agent, SearchStatistics& statistics) {
    if (agent.policy() == Policy::AlphaBeta) {
        statistics.alphaBetaDepth +=
            static_cast<std::uint64_t>(agent.completedDepth());
        statistics.alphaBetaNodes += agent.nodesSearched();
        statistics.alphaBetaCacheHits += agent.cacheHits();
        ++statistics.alphaBetaMoves;
    } else if (agent.policy() == Policy::Minimax) {
        statistics.minimaxNodes += agent.nodesSearched();
        statistics.minimaxCacheHits += agent.cacheHits();
        ++statistics.minimaxMoves;
    }
}

GameResult playGame(AnalysisAgent& playerA, AnalysisAgent& playerB,
                    SearchStatistics& searchStatistics) {
    GameState state = makeInitialState();
    for (int ply = 1; ply <= MAX_PLIES_PER_GAME; ++ply) {
        AnalysisAgent& currentAgent =
            state.currentPlayer == PLAYER_A ? playerA : playerB;
        const char movingPlayer = state.currentPlayer;
        const Move move = currentAgent.chooseMove(state);
        recordSearch(currentAgent, searchStatistics);
        applyMove(state, move);
        if (state.currentPlayer == movingPlayer) {
            throw std::logic_error("A tournament bot returned an illegal move");
        }

        char winner = '\0';
        if (isGameOver(state, winner)) {
            return {winner, ply};
        }
    }
    return {'\0', MAX_PLIES_PER_GAME};
}

MatchResult runMatchup(Policy firstPolicy, const std::string& firstName,
                       Policy secondPolicy, const std::string& secondName,
                       std::uint32_t matchupSeed) {
    MatchResult result;
    result.firstPolicy = firstPolicy;
    result.firstName = firstName;
    result.secondPolicy = secondPolicy;
    result.secondName = secondName;

    constexpr int MAX_PARALLEL_GAMES = 4;
    std::cout << "Playing " << GAMES_PER_MATCHUP << " " << firstName << " vs "
              << secondName << " games, alternating sides, up to "
              << MAX_PARALLEL_GAMES << " in parallel...\n";
    std::vector<MatchGameResult> gameResults(GAMES_PER_MATCHUP);
    for (int batchStart = 0; batchStart < GAMES_PER_MATCHUP;
         batchStart += MAX_PARALLEL_GAMES) {
        const int batchEnd =
            std::min(batchStart + MAX_PARALLEL_GAMES, GAMES_PER_MATCHUP);
        std::vector<std::future<MatchGameResult>> pending;
        pending.reserve(batchEnd - batchStart);
        for (int game = batchStart; game < batchEnd; ++game) {
            pending.emplace_back(std::async(
                std::launch::async,
                [firstPolicy, secondPolicy, matchupSeed, game] {
                    const bool firstIsA = game % 2 == 0;
                    const std::uint32_t gameSeed =
                        matchupSeed + static_cast<std::uint32_t>(game * 2);
                    AnalysisAgent first(firstPolicy, gameSeed);
                    AnalysisAgent second(secondPolicy, gameSeed + 1U);
                    SearchStatistics searchStatistics;
                    const GameResult gameResult =
                        firstIsA
                            ? playGame(first, second, searchStatistics)
                            : playGame(second, first, searchStatistics);
                    return MatchGameResult{gameResult, searchStatistics};
                }));
        }
        for (int game = batchStart; game < batchEnd; ++game) {
            gameResults[game] = pending[game - batchStart].get();
        }
        std::cout << "  " << batchEnd << "/" << GAMES_PER_MATCHUP
                  << " games complete.\n";
    }

    for (int game = 0; game < GAMES_PER_MATCHUP; ++game) {
        const bool firstIsA = game % 2 == 0;
        const GameResult& gameResult = gameResults[game].game;
        const SearchStatistics& gameSearchStatistics =
            gameResults[game].searchStatistics;
        result.search.alphaBetaNodes += gameSearchStatistics.alphaBetaNodes;
        result.search.alphaBetaCacheHits +=
            gameSearchStatistics.alphaBetaCacheHits;
        result.search.alphaBetaMoves += gameSearchStatistics.alphaBetaMoves;
        result.search.alphaBetaDepth += gameSearchStatistics.alphaBetaDepth;
        result.search.minimaxNodes += gameSearchStatistics.minimaxNodes;
        result.search.minimaxCacheHits +=
            gameSearchStatistics.minimaxCacheHits;
        result.search.minimaxMoves += gameSearchStatistics.minimaxMoves;

        ++result.games;
        result.totalPlies += static_cast<std::uint64_t>(gameResult.plies);
        if (firstIsA) {
            ++result.firstGamesAsA;
        } else {
            ++result.firstGamesAsB;
        }

        if (gameResult.winner == '\0') {
            ++result.draws;
        } else if (gameResult.winner == (firstIsA ? PLAYER_A : PLAYER_B)) {
            ++result.firstWins;
            if (firstIsA) {
                ++result.firstWinsAsA;
            } else {
                ++result.firstWinsAsB;
            }
        } else {
            ++result.secondWins;
            if (firstIsA) {
                ++result.secondWinsWithFirstAsA;
            } else {
                ++result.secondWinsWithFirstAsB;
            }
        }
    }
    return result;
}

void orderMoves(std::vector<std::pair<Move, int>>& moves) {
    std::stable_sort(moves.begin(), moves.end(),
        [](const auto& left, const auto& right) {
            return left.second > right.second;
        });
}

int minimaxWithoutPruning(GameState& state, int depth, char maxPlayer,
                          std::uint64_t& nodes) {
    ++nodes;
    char winner = '\0';
    if (depth == 0 || isGameOver(state, winner)) {
        return evaluateState(state, maxPlayer);
    }

    const bool maximizing = state.currentPlayer == maxPlayer;
    auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        return evaluateState(state, maxPlayer);
    }
    orderMoves(moves);

    int bestScore = maximizing ? -SEARCH_INFINITY : SEARCH_INFINITY;
    for (const auto& entry : moves) {
        GameState child = state;
        applyMove(child, entry.first);
        const int score =
            minimaxWithoutPruning(child, depth - 1, maxPlayer, nodes);
        bestScore = maximizing ? std::max(bestScore, score)
                               : std::min(bestScore, score);
    }
    return bestScore;
}

int minimaxWithAlphaBeta(GameState& state, int depth, int alpha, int beta,
                         char maxPlayer, std::uint64_t& nodes) {
    ++nodes;
    char winner = '\0';
    if (depth == 0 || isGameOver(state, winner)) {
        return evaluateState(state, maxPlayer);
    }

    const bool maximizing = state.currentPlayer == maxPlayer;
    auto moves = generateLegalMoves(state);
    if (moves.empty()) {
        return evaluateState(state, maxPlayer);
    }
    orderMoves(moves);

    int bestScore = maximizing ? -SEARCH_INFINITY : SEARCH_INFINITY;
    for (const auto& entry : moves) {
        GameState child = state;
        applyMove(child, entry.first);
        const int score = minimaxWithAlphaBeta(
            child, depth - 1, alpha, beta, maxPlayer, nodes);
        if (maximizing) {
            bestScore = std::max(bestScore, score);
            alpha = std::max(alpha, bestScore);
        } else {
            bestScore = std::min(bestScore, score);
            beta = std::min(beta, bestScore);
        }
        if (alpha >= beta) {
            break;
        }
    }
    return bestScore;
}

std::vector<GameState> makePruningPositions() {
    std::vector<GameState> positions;
    for (std::uint32_t game = 0;
         positions.size() < PRUNING_POSITION_COUNT && game < 100;
         ++game) {
        GameState state = makeInitialState();
        std::mt19937 generator(RANDOM_SEED + 0x9E3779B9U * (game + 1U));
        for (int ply = 1; ply <= 12; ++ply) {
            const auto moves = generateLegalMovesUnscored(state);
            if (moves.empty()) {
                break;
            }
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            applyMove(state, moves[pick(generator)]);
            char winner = '\0';
            if (isGameOver(state, winner)) {
                break;
            }
            if (ply % 3 == 0) {
                positions.push_back(state);
            }
        }
    }
    if (positions.size() < PRUNING_POSITION_COUNT) {
        throw std::runtime_error("Could not generate 20 benchmark positions");
    }
    return positions;
}

PruningResult analyzePruning(const std::vector<GameState>& positions) {
    PruningResult result;
    for (const GameState& position : positions) {
        const char maxPlayer = position.currentPlayer;
        GameState plainState = position;
        GameState alphaBetaState = position;
        PruningPositionResult counts;
        minimaxWithoutPruning(plainState, PRUNING_DEPTH, maxPlayer,
                              counts.plainNodes);
        minimaxWithAlphaBeta(alphaBetaState, PRUNING_DEPTH, -SEARCH_INFINITY,
                             SEARCH_INFINITY, maxPlayer, counts.alphaBetaNodes);
        result.averagePlainNodes +=
            static_cast<double>(counts.plainNodes) / positions.size();
        result.averageAlphaBetaNodes +=
            static_cast<double>(counts.alphaBetaNodes) / positions.size();
        result.positions.push_back(counts);
    }
    result.savingsPercent =
        100.0 * (result.averagePlainNodes - result.averageAlphaBetaNodes) /
        result.averagePlainNodes;
    return result;
}

BonusBenchmarkResult analyzeBonusBenchmark(
    const std::vector<GameState>& positions) {
    struct Entry {
        int score;
        int bound;
    };

    BonusBenchmarkResult result;
    for (const GameState& position : positions) {
        BonusBenchmarkPositionResult positionResult;
        for (int configuration = 0; configuration < 4; ++configuration) {
            const bool useOrdering = (configuration & 1) != 0;
            const bool useTable = (configuration & 2) != 0;
            const char maxPlayer = position.currentPlayer;
            std::unordered_map<std::string, Entry> cache;
            std::uint64_t nodes = 0;

            std::function<int(const GameState&, int, int, int)> search;
            search = [&](const GameState& state, int depth, int alpha, int beta) {
                ++nodes;
                char winner = '\0';
                if (depth == 0 || isGameOver(state, winner)) {
                    return evaluateState(state, maxPlayer);
                }

                std::string key;
                const int originalAlpha = alpha;
                const int originalBeta = beta;
                if (useTable) {
                    key = makeSearchKey(state, depth, maxPlayer);
                    const auto hit = cache.find(key);
                    if (hit != cache.end()) {
                        const Entry entry = hit->second;
                        if (entry.bound == 0) {
                            return entry.score;
                        }
                        if (entry.bound == 1) {
                            alpha = std::max(alpha, entry.score);
                        } else {
                            beta = std::min(beta, entry.score);
                        }
                        if (alpha >= beta) {
                            return entry.score;
                        }
                    }
                }

                std::vector<Move> moves;
                if (useOrdering) {
                    auto scoredMoves = generateLegalMoves(state);
                    orderMoves(scoredMoves);
                    moves.reserve(scoredMoves.size());
                    for (const auto& entry : scoredMoves) {
                        moves.push_back(entry.first);
                    }
                } else {
                    moves = generateLegalMovesUnscored(state);
                }

                const bool maximizing = state.currentPlayer == maxPlayer;
                int best = maximizing ? -SEARCH_INFINITY : SEARCH_INFINITY;
                for (const Move& move : moves) {
                    GameState child = state;
                    applyMove(child, move);
                    const int score =
                        search(child, depth - 1, alpha, beta);
                    if (maximizing) {
                        best = std::max(best, score);
                        alpha = std::max(alpha, best);
                    } else {
                        best = std::min(best, score);
                        beta = std::min(beta, best);
                    }
                    if (alpha >= beta) {
                        break;
                    }
                }
                if (useTable) {
                    const int bound =
                        best <= originalAlpha ? 2
                        : best >= originalBeta ? 1
                        : 0;
                    cache[key] = {best, bound};
                }
                return best;
            };

            const int score =
                search(position, BONUS_BENCHMARK_DEPTH,
                       -SEARCH_INFINITY, SEARCH_INFINITY);
            (void)score;
            positionResult.nodes[configuration] = nodes;
            result.averages[configuration] +=
                static_cast<double>(nodes) / positions.size();
        }
        result.positions.push_back(positionResult);
    }
    return result;
}

std::uint64_t searchNodesFor(const MatchResult& match, Policy policy) {
    if (policy == Policy::Minimax) {
        return match.search.minimaxNodes;
    }
    if (policy == Policy::AlphaBeta) {
        return match.search.alphaBetaNodes;
    }
    return 0;
}

std::uint64_t searchMovesFor(const MatchResult& match, Policy policy) {
    if (policy == Policy::Minimax) {
        return match.search.minimaxMoves;
    }
    if (policy == Policy::AlphaBeta) {
        return match.search.alphaBetaMoves;
    }
    return 0;
}

std::uint64_t searchCacheHitsFor(const MatchResult& match, Policy policy) {
    if (policy == Policy::Minimax) {
        return match.search.minimaxCacheHits;
    }
    if (policy == Policy::AlphaBeta) {
        return match.search.alphaBetaCacheHits;
    }
    return 0;
}

bool writeReport(const std::vector<MatchResult>& matchups,
                 const PruningResult& pruning,
                 const BonusBenchmarkResult& bonus) {
    std::ofstream report(REPORT_FILE, std::ios::binary);
    if (!report) {
        std::cerr << "Could not open " << REPORT_FILE << " for writing.\n";
        return false;
    }

    report << "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
              "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
              "<title>Quoridor bot analysis</title><style>"
              "body{font:16px/1.5 system-ui,sans-serif;max-width:1100px;"
              "margin:2rem auto;padding:0 1rem;color:#20242a}"
              "table{border-collapse:collapse;width:100%;margin:1rem 0 2rem}"
              "th,td{border:1px solid #cbd1d8;padding:.5rem;text-align:left}"
              "th{background:#edf1f5}.note{color:#4d5865}"
              "details{margin:1rem 0 2rem}code{background:#f1f3f5;padding:.1rem .3rem}"
              "</style></head><body>"
              "<h1>Quoridor bot analysis</h1>"
              "<p>Generated from the complete current run. Results include all five "
              "requested pairings, alternating player sides, and search-node "
              "statistics collected during bot turns.</p>"
              "<h2>Run settings</h2><table><tr><th>Setting</th><th>Value</th></tr>"
              "<tr><td>Matchups</td><td>5</td></tr><tr><td>Games per matchup</td><td>"
           << GAMES_PER_MATCHUP
           << "</td></tr><tr><td>Total games</td><td>"
           << GAMES_PER_MATCHUP * static_cast<int>(matchups.size())
           << "</td></tr><tr><td>Side assignment</td><td>Alternating; first-named "
              "bot is Player A in game 1</td></tr>"
              "<tr><td>Games run concurrently</td><td>Up to 4 per matchup</td></tr>"
              "<tr><td>Alpha-Beta time budget</td><td>"
           << ALPHA_BETA_TIME_LIMIT_MS
           << " ms per move</td></tr><tr><td>Minimax depth</td><td>3 plies</td></tr>"
              "<tr><td>Maximum plies per game</td><td>"
           << MAX_PLIES_PER_GAME
           << " (capped games count as draws)</td></tr><tr><td>Random seed base</td><td>0x"
           << std::hex << RANDOM_SEED << std::dec
           << "</td></tr><tr><td>Move score</td><td>100 × (opponent path distance "
              "− own path distance) + 10 × (own walls − opponent walls)</td></tr>"
              "<tr><td>Transposition cache</td><td>State and remaining depth must "
              "match; Alpha-Beta records exact/lower/upper bounds</td></tr></table>";

    report << "<h2>Pairwise results</h2><table><tr><th>Matchup</th>"
              "<th>Games</th><th>First wins</th><th>Second wins</th><th>Draws</th>"
              "<th>Average plies</th><th>First wins as A/B</th>"
              "<th>Second wins when first bot is A/B</th></tr>";
    for (const MatchResult& match : matchups) {
        const double firstWinRate = percent(
            static_cast<std::uint64_t>(match.firstWins),
            static_cast<std::uint64_t>(match.games));
        const double secondWinRate = percent(
            static_cast<std::uint64_t>(match.secondWins),
            static_cast<std::uint64_t>(match.games));
        const double averagePlies = match.games == 0
            ? 0.0
            : static_cast<double>(match.totalPlies) / match.games;
        report << "<tr><td>" << match.firstName << " vs " << match.secondName
               << "</td><td>" << match.games << "</td><td>" << match.firstWins
               << " (" << std::fixed << std::setprecision(1) << firstWinRate
               << "%)</td><td>" << match.secondWins << " (" << secondWinRate
               << "%)</td><td>" << match.draws << "</td><td>"
               << std::fixed << std::setprecision(1) << averagePlies
               << "</td><td>" << match.firstWinsAsA << "/"
               << match.firstWinsAsB << "</td><td>"
               << match.secondWinsWithFirstAsA << "/"
               << match.secondWinsWithFirstAsB << "</td></tr>";
    }
    report << "</table><p class=\"note\">Win percentages use all games, including "
              "draws, as the denominator. The 300-ply cap prevents non-winning "
              "cycles from running indefinitely.</p>";

    report << "<h2>Search workload by matchup</h2><table><tr><th>Matchup</th>"
              "<th>Search bot</th><th>Bot turns</th><th>Total nodes visited</th>"
              "<th>Average nodes per turn</th><th>Cache hits</th>"
              "<th>Average completed depth</th></tr>";
    for (const MatchResult& match : matchups) {
        const auto writeSearchRow = [&](Policy policy, const std::string& name) {
            if (policy != Policy::Minimax && policy != Policy::AlphaBeta) {
                return;
            }
            const std::uint64_t nodes = searchNodesFor(match, policy);
            const std::uint64_t turns = searchMovesFor(match, policy);
            const std::uint64_t cacheHits = searchCacheHitsFor(match, policy);
            report << "<tr><td>" << match.firstName << " vs "
                   << match.secondName << "</td><td>" << name << "</td><td>"
                   << turns << "</td><td>" << nodes << "</td><td>"
                   << std::fixed << std::setprecision(1)
                   << (turns == 0 ? 0.0
                                  : static_cast<double>(nodes) / turns)
                   << "</td><td>" << cacheHits << "</td><td>";
            if (policy == Policy::Minimax) {
                report << "3 (fixed)";
            } else if (turns == 0) {
                report << "n/a";
            } else {
                report << std::fixed << std::setprecision(2)
                       << static_cast<double>(match.search.alphaBetaDepth) /
                              turns;
            }
            report << "</td></tr>";
        };
        writeSearchRow(match.firstPolicy, match.firstName);
        writeSearchRow(match.secondPolicy, match.secondName);
    }
    report << "</table><p class=\"note\">Node counts are search-node visits, "
              "including transposition-cache probes/hits. Cache hits are shown "
              "separately. Minimax counts its root and recursive calls; Alpha-Beta "
              "counts its root and recursive visits.</p>";

    report << "<h2>Minimax vs Alpha-Beta node comparison</h2>";
    const auto mediumHard = std::find_if(
        matchups.begin(), matchups.end(), [](const MatchResult& match) {
            return (match.firstPolicy == Policy::Minimax &&
                    match.secondPolicy == Policy::AlphaBeta) ||
                   (match.firstPolicy == Policy::AlphaBeta &&
                    match.secondPolicy == Policy::Minimax);
        });
    if (mediumHard != matchups.end()) {
        report << "<p>In the " << mediumHard->games
               << " Medium vs Hard games, Minimax visited "
               << mediumHard->search.minimaxNodes << " nodes across "
               << mediumHard->search.minimaxMoves << " turns ("
               << std::fixed << std::setprecision(1)
               << (mediumHard->search.minimaxMoves == 0
                       ? 0.0
                       : static_cast<double>(mediumHard->search.minimaxNodes) /
                             mediumHard->search.minimaxMoves)
               << " per turn), while Alpha-Beta visited "
               << mediumHard->search.alphaBetaNodes << " nodes across "
               << mediumHard->search.alphaBetaMoves << " turns ("
               << (mediumHard->search.alphaBetaMoves == 0
                       ? 0.0
                       : static_cast<double>(mediumHard->search.alphaBetaNodes) /
                             mediumHard->search.alphaBetaMoves)
               << " per turn). Alpha-Beta's average completed depth was "
               << (mediumHard->search.alphaBetaMoves == 0
                       ? 0.0
                       : static_cast<double>(mediumHard->search.alphaBetaDepth) /
                             mediumHard->search.alphaBetaMoves)
               << ".</p>";
    }

    report << "<h2>Fixed-depth pruning benchmark</h2>"
              "<p>This separate 20-position benchmark compares unpruned and "
              "Alpha-Beta searches at the same fixed depth.</p>"
              "<table><tr><th>Positions</th><th>Depth</th>"
              "<th>Average nodes, unpruned</th><th>Average nodes, Alpha-Beta</th>"
              "<th>Node reduction</th></tr><tr><td>"
           << pruning.positions.size() << "</td><td>" << PRUNING_DEPTH
           << "</td><td>" << std::fixed << std::setprecision(1)
           << pruning.averagePlainNodes << "</td><td>"
           << pruning.averageAlphaBetaNodes << "</td><td>"
           << pruning.savingsPercent << "%</td></tr></table>"
              "<details><summary>Per-position node counts</summary><table>"
              "<tr><th>Position</th><th>Unpruned nodes</th>"
              "<th>Alpha-Beta nodes</th><th>Reduction</th></tr>";
    for (std::size_t i = 0; i < pruning.positions.size(); ++i) {
        const auto& position = pruning.positions[i];
        const double saved = percent(
            position.plainNodes - position.alphaBetaNodes,
            position.plainNodes);
        report << "<tr><td>" << i + 1 << "</td><td>" << position.plainNodes
               << "</td><td>" << position.alphaBetaNodes << "</td><td>"
               << std::fixed << std::setprecision(1) << saved << "%</td></tr>";
    }
    report << "</table></details>";

    report << "<h2>Bonus benchmark: ordering and transposition table</h2>"
              "<p>This separate 20-position benchmark compares four fixed-depth "
              "Alpha-Beta configurations at depth " << BONUS_BENCHMARK_DEPTH
           << ".</p><table><tr><th>Configuration</th>"
              "<th>Average nodes</th><th>Node reduction vs plain</th></tr>";
    const char* bonusNames[4] = {
        "Plain", "Move ordering", "Transposition table",
        "Ordering + transposition table"};
    for (int configuration = 0; configuration < 4; ++configuration) {
        const double reduction = percent(
            bonus.averages[0] - bonus.averages[configuration],
            bonus.averages[0]);
        report << "<tr><td>" << bonusNames[configuration] << "</td><td>"
               << std::fixed << std::setprecision(1)
               << bonus.averages[configuration] << "</td><td>"
               << std::setprecision(1) << reduction << "%</td></tr>";
    }
    report << "</table><details><summary>Per-position node counts</summary>"
              "<table><tr><th>Position</th><th>Plain</th><th>Ordering</th>"
              "<th>Table</th><th>Ordering + table</th></tr>";
    for (std::size_t i = 0; i < bonus.positions.size(); ++i) {
        report << "<tr><td>" << i + 1 << "</td>";
        for (int configuration = 0; configuration < 4; ++configuration) {
            report << "<td>" << bonus.positions[i].nodes[configuration]
                   << "</td>";
        }
        report << "</tr>";
    }
    report << "</table></details>"
              "<p>Node reduction is not the same as wall-clock speedup.</p>"
              "<h2>Interpretation notes</h2>"
              "<ul><li>Alpha-Beta depth is the mean of fully completed "
              "iterations; incomplete iterations are excluded.</li>"
              "<li>Search node totals aggregate bot decisions across all games "
              "in that matchup.</li>"
              "<li>Games were run in parallel batches of up to four. "
              "Wall-clock limits and randomized tie-breaking can vary results "
              "between runs.</li></ul></body></html>";
    return static_cast<bool>(report);
}

int runDepthProbe() {
    const auto positions = makePruningPositions();
    std::uint64_t totalDepth = 0;
    int minimumDepth = std::numeric_limits<int>::max();
    int maximumDepth = 0;

    for (std::size_t index = 0; index < positions.size(); ++index) {
        AlphaBetaBot bot(ALPHA_BETA_TIME_LIMIT_MS);
        bot.chooseMove(positions[index]);
        const int depth = bot.lastCompletedDepth();
        totalDepth += static_cast<std::uint64_t>(depth);
        minimumDepth = std::min(minimumDepth, depth);
        maximumDepth = std::max(maximumDepth, depth);
        std::cout << "Position " << index + 1 << ": depth " << depth
                  << ", nodes " << bot.nodesSearched() << '\n';
    }

    const double averageDepth =
        static_cast<double>(totalDepth) / positions.size();
    std::cout << "Average completed depth across " << positions.size()
              << " positions at " << ALPHA_BETA_TIME_LIMIT_MS
              << " ms: " << std::fixed << std::setprecision(2)
              << averageDepth << " (range " << minimumDepth << '-'
              << maximumDepth << ")\n";
    return averageDepth > 3.0 ? 0 : 2;
}
}

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;
    if (argc == 2 && std::string(argv[1]) == "--depth-probe") {
        return runDepthProbe();
    }
    if (argc == 2 && std::string(argv[1]) == "--minimax-vs-hard") {
        const MatchResult match = runMatchup(
            Policy::Minimax, "Medium (Minimax)", Policy::AlphaBeta,
            "Hard (Alpha-Beta)", RANDOM_SEED + 0x30000U);
        std::cout << match.firstName << " wins: " << match.firstWins
                  << "; " << match.secondName << " wins: "
                  << match.secondWins << "; draws: " << match.draws << ".\n"
                  << "Minimax nodes: " << match.search.minimaxNodes
                  << "; Alpha-Beta nodes: " << match.search.alphaBetaNodes
                  << ".\n";
        return 0;
    }

    std::cout << "Quoridor automated bot analysis\n"
              << "Alpha-Beta budget: " << ALPHA_BETA_TIME_LIMIT_MS
              << " ms per move; games per matchup: " << GAMES_PER_MATCHUP
              << ".\n";

    std::vector<MatchResult> matchups;
    matchups.push_back(runMatchup(
        Policy::AlphaBeta, "Hard (Alpha-Beta)", Policy::Random,
        "Easy (Random)", RANDOM_SEED + 0x10000U));
    matchups.push_back(runMatchup(
        Policy::AlphaBeta, "Hard (Alpha-Beta)", Policy::Greedy,
        "Greedy", RANDOM_SEED + 0x20000U));
    matchups.push_back(runMatchup(
        Policy::Minimax, "Medium (Minimax)", Policy::AlphaBeta,
        "Hard (Alpha-Beta)", RANDOM_SEED + 0x30000U));
    matchups.push_back(runMatchup(
        Policy::Minimax, "Medium (Minimax)", Policy::Greedy,
        "Greedy", RANDOM_SEED + 0x40000U));
    matchups.push_back(runMatchup(
        Policy::Minimax, "Medium (Minimax)", Policy::Random,
        "Easy (Random)", RANDOM_SEED + 0x50000U));

    std::cout << "Generating " << PRUNING_POSITION_COUNT
              << " fixed-depth pruning positions...\n";
    const auto positions = makePruningPositions();
    const PruningResult pruning = analyzePruning(positions);
    const BonusBenchmarkResult bonus = analyzeBonusBenchmark(positions);

    if (!writeReport(matchups, pruning, bonus)) {
        return 1;
    }

    std::cout << "\nResults\n";
    for (const MatchResult& match : matchups) {
        std::cout << "  " << match.firstName << " vs " << match.secondName
                  << ": " << match.firstWins << " / " << match.secondWins
                  << " / " << match.draws << " (first / second / draws)\n";
        if (match.search.minimaxMoves > 0 ||
            match.search.alphaBetaMoves > 0) {
            std::cout << "    Minimax nodes: " << match.search.minimaxNodes
                      << " across " << match.search.minimaxMoves
                      << " turns; Alpha-Beta nodes: "
                      << match.search.alphaBetaNodes << " across "
                      << match.search.alphaBetaMoves << " turns.\n";
        }
    }
    std::cout << "  Pruning savings: " << pruning.savingsPercent
              << "% average nodes across " << pruning.positions.size()
              << " positions at depth " << PRUNING_DEPTH << ".\n"
              << "  Bonus benchmark: plain " << bonus.averages[0]
              << ", ordering " << bonus.averages[1]
              << ", table " << bonus.averages[2]
              << ", ordering + table " << bonus.averages[3]
              << " average nodes at depth " << BONUS_BENCHMARK_DEPTH << ".\n"
              << "Report written to " << REPORT_FILE << '\n';
    return 0;
}
