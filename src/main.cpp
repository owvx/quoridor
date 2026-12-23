#include "quoridor/AlphaBetaBot.h"
#include "quoridor/Evaluation.h"
#include "quoridor/GreedyBot.h"
#include "quoridor/QuoridorHelpers.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr int GAMES_PER_MATCHUP = 50;
constexpr int ALPHA_BETA_TIME_LIMIT_MS = 2000;
constexpr int MAX_PLIES_PER_GAME = 300;
constexpr int PRUNING_POSITION_COUNT = 20;
constexpr int PRUNING_DEPTH = 2;
constexpr std::uint32_t RANDOM_SEED = 0x514F5252U;
constexpr char REPORT_FILE[] = "quoridor_analysis.html";
constexpr int SEARCH_INFINITY = std::numeric_limits<int>::max();

enum class Policy { Random, Greedy, AlphaBeta };

struct DepthStatistics {
    std::uint64_t totalDepth = 0;
    std::uint64_t totalNodes = 0;
    std::uint64_t hardMoves = 0;
};

struct GameResult {
    char winner = '\0';
    int plies = 0;
};

struct MatchResult {
    std::string opponentName;
    int games = 0;
    int hardWins = 0;
    int opponentWins = 0;
    int draws = 0;
    int hardGamesAsA = 0;
    int hardGamesAsB = 0;
    int hardWinsAsA = 0;
    int hardWinsAsB = 0;
    int opponentWinsWithHardAsA = 0;
    int opponentWinsWithHardAsB = 0;
    std::uint64_t totalPlies = 0;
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

class AnalysisAgent {
public:
    AnalysisAgent(Policy policy, std::uint32_t seed)
        : policy_(policy), generator_(seed),
          alphaBeta_(ALPHA_BETA_TIME_LIMIT_MS) {}

    Policy policy() const { return policy_; }

    Move chooseMove(const GameState& state) {
        switch (policy_) {
        case Policy::Random: {
            const auto moves = generateLegalMoves(state);
            if (moves.empty()) {
                throw std::logic_error("Random policy found no legal move");
            }
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            return moves[pick(generator_)].first;
        }
        case Policy::Greedy:
            return greedy_.chooseMove(state);
        case Policy::AlphaBeta:
            return alphaBeta_.chooseMove(state);
        }
        throw std::logic_error("Unknown tournament policy");
    }

    int completedDepth() const { return alphaBeta_.lastCompletedDepth(); }
    std::uint64_t nodesSearched() const { return alphaBeta_.nodesSearched(); }

private:
    Policy policy_;
    std::mt19937 generator_;
    GreedyBot greedy_;
    AlphaBetaBot alphaBeta_;
};

double percent(std::uint64_t part, std::uint64_t whole) {
    return whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / whole;
}

void recordSearch(const AnalysisAgent& agent, DepthStatistics& statistics) {
    if (agent.policy() == Policy::AlphaBeta) {
        statistics.totalDepth +=
            static_cast<std::uint64_t>(agent.completedDepth());
        statistics.totalNodes += agent.nodesSearched();
        ++statistics.hardMoves;
    }
}

GameResult playGame(AnalysisAgent& playerA, AnalysisAgent& playerB,
                    DepthStatistics& depthStatistics) {
    GameState state = makeInitialState();
    for (int ply = 1; ply <= MAX_PLIES_PER_GAME; ++ply) {
        AnalysisAgent& currentAgent =
            state.currentPlayer == PLAYER_A ? playerA : playerB;
        const char movingPlayer = state.currentPlayer;
        const Move move = currentAgent.chooseMove(state);
        recordSearch(currentAgent, depthStatistics);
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

MatchResult runMatchup(Policy opponentPolicy, const std::string& opponentName,
                       std::uint32_t matchupSeed,
                       DepthStatistics& depthStatistics) {
    MatchResult result;
    result.opponentName = opponentName;

    std::cout << "Playing " << GAMES_PER_MATCHUP << " Hard vs " << opponentName
              << " games, alternating sides...\n";
    for (int game = 0; game < GAMES_PER_MATCHUP; ++game) {
        const bool hardIsA = game % 2 == 0;
        const std::uint32_t gameSeed =
            matchupSeed + static_cast<std::uint32_t>(game * 2);
        AnalysisAgent hard(Policy::AlphaBeta, gameSeed);
        AnalysisAgent opponent(opponentPolicy, gameSeed + 1U);

        const GameResult gameResult =
            hardIsA ? playGame(hard, opponent, depthStatistics)
                    : playGame(opponent, hard, depthStatistics);

        ++result.games;
        result.totalPlies += static_cast<std::uint64_t>(gameResult.plies);
        if (hardIsA) {
            ++result.hardGamesAsA;
        } else {
            ++result.hardGamesAsB;
        }

        if (gameResult.winner == '\0') {
            ++result.draws;
        } else if (gameResult.winner == (hardIsA ? PLAYER_A : PLAYER_B)) {
            ++result.hardWins;
            if (hardIsA) {
                ++result.hardWinsAsA;
            } else {
                ++result.hardWinsAsB;
            }
        } else {
            ++result.opponentWins;
            if (hardIsA) {
                ++result.opponentWinsWithHardAsA;
            } else {
                ++result.opponentWinsWithHardAsB;
            }
        }

        if ((game + 1) % 10 == 0 || game + 1 == GAMES_PER_MATCHUP) {
            std::cout << "  " << game + 1 << "/" << GAMES_PER_MATCHUP
                      << " complete; Hard wins " << result.hardWins
                      << ", opponent wins " << result.opponentWins
                      << ", draws " << result.draws << '\n';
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
            const auto moves = generateLegalMoves(state);
            if (moves.empty()) {
                break;
            }
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            applyMove(state, moves[pick(generator)].first);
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

std::string barWidth(double value) {
    std::ostringstream width;
    width << std::fixed << std::setprecision(1)
          << std::clamp(value, 0.0, 100.0) << '%';
    return width.str();
}

void writeChartRow(std::ostream& report, const std::string& label,
                   double winRate, int target) {
    report << "<div class=\"chart-row\"><span>" << label
           << "</span><div class=\"track\"><div class=\"bar\" style=\"width:"
           << barWidth(winRate)
           << "\"></div><div class=\"target\" style=\"left:"
           << target << "%\"></div></div><b>" << std::fixed
           << std::setprecision(1) << winRate << "%</b><small>target "
           << target << "%</small></div>\n";
}

bool writeReport(const MatchResult& randomMatch, const MatchResult& greedyMatch,
                 const DepthStatistics& depthStatistics,
                 const PruningResult& pruning) {
    std::ofstream report(REPORT_FILE, std::ios::binary);
    if (!report) {
        std::cerr << "Could not open " << REPORT_FILE << " for writing.\n";
        return false;
    }

    const double hardVsRandom = percent(
        static_cast<std::uint64_t>(randomMatch.hardWins),
        static_cast<std::uint64_t>(randomMatch.games));
    const double hardVsGreedy = percent(
        static_cast<std::uint64_t>(greedyMatch.hardWins),
        static_cast<std::uint64_t>(greedyMatch.games));
    const double averageDepth = depthStatistics.hardMoves == 0
        ? 0.0
        : static_cast<double>(depthStatistics.totalDepth) /
              depthStatistics.hardMoves;
    const double averageNodes = depthStatistics.hardMoves == 0
        ? 0.0
        : static_cast<double>(depthStatistics.totalNodes) /
              depthStatistics.hardMoves;

    const double rateDifference = std::abs(hardVsRandom - hardVsGreedy);
    std::string notable;
    if (hardVsRandom > hardVsGreedy) {
        notable = "Hard's win rate was higher against Random than Greedy, by ";
    } else if (hardVsGreedy > hardVsRandom) {
        notable = "Hard's win rate was higher against Greedy than Random, by ";
    } else {
        notable = "Hard had equal win rates against Random and Greedy";
    }
    const std::string sideObservation =
        greedyMatch.hardWinsAsA == greedyMatch.hardWinsAsB &&
                greedyMatch.opponentWinsWithHardAsA ==
                    greedyMatch.opponentWinsWithHardAsB
            ? "Hard's Greedy results were balanced across sides."
            : "Hard's Greedy results varied by side, which is worth investigating.";
    const bool randomTargetMet = hardVsRandom >= 90.0;
    const bool greedyTargetMet = hardVsGreedy >= 70.0;

    report << "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
              "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
              "<title>Quoridor bot analysis</title><style>"
              "body{font:16px/1.5 system-ui,sans-serif;max-width:1000px;"
              "margin:2rem auto;padding:0 1rem;color:#20242a}"
              "table{border-collapse:collapse;width:100%;margin:1rem 0 2rem}"
              "th,td{border:1px solid #cbd1d8;padding:.5rem;text-align:left}"
              "th{background:#edf1f5}.note{color:#4d5865}"
              ".chart-row{display:grid;grid-template-columns:150px 1fr 60px 100px;"
              "gap:12px;align-items:center;margin:.9rem 0}"
              ".track{height:22px;background:#e8edf2;position:relative}"
              ".bar{height:100%;background:#4378b8}"
              ".target{position:absolute;top:-4px;bottom:-4px;border-left:2px dashed #c34d46}"
              ".chart-legend{color:#4d5865;font-size:.9rem}"
              "details{margin:1rem 0 2rem}code{background:#f1f3f5;padding:.1rem .3rem}"
              "</style></head><body>";
    report << "<h1>Quoridor bot analysis</h1><p>Generated by the CLI analysis "
              "runner using a fixed seed for random move selection. Wall-clock "
              "search cutoffs can still make results vary slightly between runs.</p>"
              "<h2>Run settings</h2><table><tr><th>Setting</th><th>Value</th></tr>"
              "<tr><td>Games per implemented matchup</td><td>"
           << GAMES_PER_MATCHUP
           << "</td></tr><tr><td>Side assignment</td><td>Alternating; "
              "Hard is Player A in the first game, then Player B</td></tr>"
              "<tr><td>Alpha-Beta time budget</td><td>"
           << ALPHA_BETA_TIME_LIMIT_MS
           << " ms per move</td></tr><tr><td>Maximum plies per game</td><td>"
           << MAX_PLIES_PER_GAME
           << " (reaching this harness cap is scored as a draw)</td></tr>"
              "<tr><td>Random seed</td><td>0x"
           << std::hex << RANDOM_SEED << std::dec
           << "</td></tr><tr><td>Pruning benchmark</td><td>"
           << PRUNING_POSITION_COUNT << " positions at fixed depth "
           << PRUNING_DEPTH << "</td></tr></table>";

    report << "<h2>Pairwise win rates</h2><table><tr><th>Matchup</th>"
              "<th>Games</th><th>First-named bot wins</th>"
              "<th>Second-named bot wins</th><th>Draws</th><th>Notes</th></tr>"
              "<tr><td>Easy (Random) vs Medium (Minimax)</td><td>Not run</td>"
              "<td colspan=\"3\">Unavailable</td><td>MinimaxBot is an unimplemented "
              "stub; Medium comparisons are intentionally omitted.</td></tr>"
              "<tr><td>Easy (Random) vs Hard (Alpha-Beta)</td><td>"
           << randomMatch.games << "</td><td>" << randomMatch.opponentWins
           << " (" << std::fixed << std::setprecision(1)
           << percent(static_cast<std::uint64_t>(randomMatch.opponentWins),
                      static_cast<std::uint64_t>(randomMatch.games))
           << "%)</td><td>" << randomMatch.hardWins << " ("
           << percent(static_cast<std::uint64_t>(randomMatch.hardWins),
                      static_cast<std::uint64_t>(randomMatch.games))
           << "%)</td><td>" << randomMatch.draws << "</td><td>Hard as A/B: "
           << randomMatch.hardGamesAsA << "/" << randomMatch.hardGamesAsB
           << " games; Hard wins as A/B: " << randomMatch.hardWinsAsA << "/"
           << randomMatch.hardWinsAsB
           << "</td></tr><tr><td>Medium (Minimax) vs Hard (Alpha-Beta)</td>"
              "<td>Not run</td><td colspan=\"3\">Unavailable</td><td>MinimaxBot "
              "is an unimplemented stub.</td></tr></table>";

    report << "<h2>Hard strength targets</h2><table><tr><th>Opponent</th>"
              "<th>Hard wins</th><th>Games</th><th>Hard win rate</th>"
              "<th>Target</th><th>Result</th><th>Hard wins A/B</th>"
              "<th>Opponent wins when Hard A/B</th></tr>"
              "<tr><td>Random (Easy)</td><td>" << randomMatch.hardWins
           << "</td><td>" << randomMatch.games << "</td><td>"
           << std::fixed << std::setprecision(1) << hardVsRandom
           << "%</td><td>&ge; 90%</td><td>"
           << (randomTargetMet ? "MET" : "MISSED") << "</td><td>"
           << randomMatch.hardWinsAsA << "/" << randomMatch.hardWinsAsB
           << "</td><td>" << randomMatch.opponentWinsWithHardAsA << "/"
           << randomMatch.opponentWinsWithHardAsB
           << "</td></tr><tr><td>Greedy</td><td>" << greedyMatch.hardWins
           << "</td><td>" << greedyMatch.games << "</td><td>" << hardVsGreedy
           << "%</td><td>&ge; 70%</td><td>"
           << (greedyTargetMet ? "MET" : "MISSED") << "</td><td>"
           << greedyMatch.hardWinsAsA << "/" << greedyMatch.hardWinsAsB
           << "</td><td>" << greedyMatch.opponentWinsWithHardAsA << "/"
           << greedyMatch.opponentWinsWithHardAsB
           << "</td></tr></table>";

    report << "<h2>Hard win-rate chart</h2><p class=\"chart-legend\">"
              "Dashed red marker is the target threshold.</p>";
    writeChartRow(report, "vs Random", hardVsRandom, 90);
    writeChartRow(report, "vs Greedy", hardVsGreedy, 70);

    report << "<h2>Alpha-Beta pruning</h2><p>Each row is one decision position. "
              "Both searches use the same evaluation, move ordering, and fixed "
              "depth; the plain minimax version disables only alpha-beta cutoffs.</p>"
              "<table><tr><th>Positions</th><th>Depth</th>"
              "<th>Avg nodes without pruning</th><th>Avg nodes with Alpha-Beta</th>"
              "<th>Node savings</th></tr><tr><td>"
           << pruning.positions.size() << "</td><td>" << PRUNING_DEPTH
           << "</td><td>" << std::fixed << std::setprecision(1)
           << pruning.averagePlainNodes << "</td><td>"
           << pruning.averageAlphaBetaNodes << "</td><td>"
           << pruning.savingsPercent << "%</td></tr></table>"
              "<details><summary>Per-position node counts</summary><table>"
              "<tr><th>Position</th><th>Without pruning</th>"
              "<th>With Alpha-Beta</th><th>Saved</th></tr>";
    for (std::size_t i = 0; i < pruning.positions.size(); ++i) {
        const auto& position = pruning.positions[i];
        const double saved = percent(
            position.plainNodes - position.alphaBetaNodes,
            position.plainNodes);
        report << "<tr><td>" << i + 1 << "</td><td>" << position.plainNodes
               << "</td><td>" << position.alphaBetaNodes << "</td><td>"
               << std::fixed << std::setprecision(1) << saved << "%</td></tr>";
    }
    report << "</table></details><p>At this fixed depth, Alpha-Beta visited "
           << std::fixed << std::setprecision(1) << pruning.savingsPercent
           << "% fewer nodes on average. This measures node-count savings, not "
              "a direct wall-clock speedup.</p>";

    report << "<h2>Iterative deepening</h2><table><tr><th>Hard moves measured</th>"
              "<th>Time budget per move</th><th>Average fully completed depth</th>"
              "<th>Average nodes searched per move</th></tr><tr><td>"
           << depthStatistics.hardMoves << "</td><td>"
           << ALPHA_BETA_TIME_LIMIT_MS << " ms</td><td>"
           << std::fixed << std::setprecision(2) << averageDepth
           << "</td><td>" << std::setprecision(1) << averageNodes
           << "</td></tr></table><p>Depth counts only iterations completed in "
              "full; an interrupted iteration is not counted.</p>";

    report << "<h2>Discussion</h2><p><b>Notable result:</b> " << notable;
    if (hardVsRandom != hardVsGreedy) {
        report << std::fixed << std::setprecision(1) << rateDifference
               << " percentage points";
    }
    report << " in this sample. Hard "
           << (randomTargetMet ? "met" : "missed")
           << " the 90% Random target and "
           << (greedyTargetMet ? "met" : "missed")
           << " the 70% Greedy target in these samples. "
           << sideObservation << " "
           << (pruning.savingsPercent >= 50.0
                   ? "The fixed-depth pruning benchmark showed substantial node savings."
                   : "The fixed-depth node savings were modest at this depth.")
           << "</p><p><b>Next improvements:</b> implement the Minimax bot to "
              "complete the omitted pairwise comparisons; evaluate more seeded "
              "games and varied positions; then tune the evaluation function "
              "and time budget against those measured results.</p>"
              "<p class=\"note\">A 300-ply cap is used only to prevent endless "
              "non-winning cycles in this analysis harness; capped games count "
              "as draws. Win rates use total games as the denominator, so draws "
              "do not count as Hard wins. The fixed random seed does not make "
              "wall-clock-limited Alpha-Beta searches bit-for-bit repeatable.</p>"
              "</body></html>";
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
    if (argc == 2 && std::string(argv[1]) == "--depth-probe") {
        return runDepthProbe();
    }

    std::cout << "Quoridor automated bot analysis\n"
              << "Alpha-Beta budget: " << ALPHA_BETA_TIME_LIMIT_MS
              << " ms per move; games per matchup: " << GAMES_PER_MATCHUP
              << ".\n";

    DepthStatistics depthStatistics;
    const MatchResult randomMatch =
        runMatchup(Policy::Random, "Random", RANDOM_SEED + 0x10000U,
                   depthStatistics);
    const MatchResult greedyMatch =
        runMatchup(Policy::Greedy, "Greedy", RANDOM_SEED + 0x20000U,
                   depthStatistics);

    std::cout << "Generating " << PRUNING_POSITION_COUNT
              << " fixed-depth pruning positions...\n";
    const auto positions = makePruningPositions();
    const PruningResult pruning = analyzePruning(positions);

    if (!writeReport(randomMatch, greedyMatch, depthStatistics, pruning)) {
        return 1;
    }

    const double hardVsRandom =
        percent(static_cast<std::uint64_t>(randomMatch.hardWins),
                static_cast<std::uint64_t>(randomMatch.games));
    const double hardVsGreedy =
        percent(static_cast<std::uint64_t>(greedyMatch.hardWins),
                static_cast<std::uint64_t>(greedyMatch.games));
    const double averageDepth =
        depthStatistics.hardMoves == 0
            ? 0.0
            : static_cast<double>(depthStatistics.totalDepth) /
                  depthStatistics.hardMoves;

    std::cout << "\nResults\n"
              << "  Easy/Random vs Hard: " << randomMatch.opponentWins << "/"
              << randomMatch.games << " Easy wins; " << randomMatch.hardWins
              << " Hard wins; " << randomMatch.draws << " draws.\n"
              << "  Hard vs Random target (90%): " << std::fixed
              << std::setprecision(1) << hardVsRandom << "% "
              << (hardVsRandom >= 90.0 ? "MET" : "MISSED") << ".\n"
              << "  Hard vs Greedy target (70%): " << hardVsGreedy << "% "
              << (hardVsGreedy >= 70.0 ? "MET" : "MISSED") << ".\n"
              << "  Alternating sides: " << randomMatch.hardGamesAsA << "/"
              << randomMatch.hardGamesAsB << " Hard-as-A/B vs Random; "
              << greedyMatch.hardGamesAsA << "/" << greedyMatch.hardGamesAsB
              << " vs Greedy. Hard wins as A/B: "
              << greedyMatch.hardWinsAsA << "/" << greedyMatch.hardWinsAsB
              << " vs Greedy.\n"
              << "  Pruning savings: " << pruning.savingsPercent
              << "% average nodes across " << pruning.positions.size()
              << " positions at depth " << PRUNING_DEPTH << ".\n"
              << "  Average completed Alpha-Beta depth: " << averageDepth
              << " over " << depthStatistics.hardMoves << " Hard moves.\n"
              << "  Medium matchups skipped: MinimaxBot is an unimplemented stub.\n"
              << "Report written to " << REPORT_FILE << '\n';
    return 0;
}
