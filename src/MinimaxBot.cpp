#include "quoridor/MinimaxBot.h"
#include "quoridor/Evaluation.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <unordered_map>

// A depth-4 search visits hundreds of millions of positions, far too many for
// the string board in GameState. Two things make it practical, and neither
// changes the minimax result:
//   1. The search uses a compact bit-per-cell board.
//   2. Positions reached again through another move order are looked up in a
//      table instead of being searched again.

namespace {
constexpr int NO_PATH = -1;
constexpr int WIN_SCORE = 1000000;

// One bit per pawn cell: rows 0-6 in low, rows 7-8 in high.
struct CellSet {
    std::uint64_t low = 0;
    std::uint64_t high = 0;
};

constexpr int LOW_CELLS = 7 * CELL_COUNT;
constexpr std::uint64_t LOW_MASK = (std::uint64_t{1} << LOW_CELLS) - 1;
constexpr std::uint64_t ROW_MASK = (std::uint64_t{1} << CELL_COUNT) - 1;

CellSet operator|(CellSet a, CellSet b) { return {a.low | b.low, a.high | b.high}; }
CellSet operator&(CellSet a, CellSet b) { return {a.low & b.low, a.high & b.high}; }
CellSet without(CellSet a, CellSet b) { return {a.low & ~b.low, a.high & ~b.high}; }
bool any(CellSet cells) { return (cells.low | cells.high) != 0; }

CellSet cellBit(int cell) {
    return cell < LOW_CELLS
        ? CellSet{std::uint64_t{1} << cell, 0}
        : CellSet{0, std::uint64_t{1} << (cell - LOW_CELLS)};
}
bool contains(CellSet cells, int cell) { return any(cells & cellBit(cell)); }

// Moves every cell in the set one step. Row ends are handled by the caller's
// open-edge masks; bits pushed past the last row are never open either.
CellSet shiftDown(CellSet s) {
    return {(s.low << CELL_COUNT) & LOW_MASK,
            (s.high << CELL_COUNT) | (s.low >> (LOW_CELLS - CELL_COUNT))};
}
CellSet shiftUp(CellSet s) {
    return {(s.low >> CELL_COUNT) |
                ((s.high & ROW_MASK) << (LOW_CELLS - CELL_COUNT)),
            s.high >> CELL_COUNT};
}
CellSet shiftRight(CellSet s) { return {s.low << 1, s.high << 1}; }
CellSet shiftLeft(CellSet s) { return {s.low >> 1, s.high >> 1}; }

// Player index 0 is A (goal: bottom row), 1 is B (goal: top row).
struct Position {
    CellSet openDown;              // Cells with no wall on their lower edge
    CellSet openRight;             // Cells with no wall on their right edge
    std::uint64_t usedAnchors = 0; // Wall centers already occupied
    std::uint64_t newHorizontal = 0; // Walls added since the search root
    std::uint64_t newVertical = 0;
    int pawn[2] = {};
    int wallsLeft[2] = {};
    int distance[2] = {};          // Shortest path to goal; 0 means won
    int player = 0;                // Side to move
};

CellSet goalCells(int player) {
    return player == 0 ? CellSet{0, ROW_MASK << CELL_COUNT} : CellSet{ROW_MASK, 0};
}

CellSet neighbours(const Position& p, CellSet cells) {
    return shiftDown(cells & p.openDown) | (shiftUp(cells) & p.openDown) |
           shiftRight(cells & p.openRight) | (shiftLeft(cells) & p.openRight);
}

// Breadth-first search that advances the whole frontier at once. Optionally
// records each frontier so a path can be traced back.
int pathDistance(const Position& p, int player, CellSet* layers = nullptr) {
    const CellSet goal = goalCells(player);
    CellSet frontier = cellBit(p.pawn[player]);
    CellSet visited = frontier;
    for (int distance = 0; any(frontier); ++distance) {
        if (layers != nullptr) {
            layers[distance] = frontier;
        }
        if (any(frontier & goal)) {
            return distance;
        }
        frontier = without(neighbours(p, frontier), visited);
        visited = visited | frontier;
    }
    return NO_PATH;
}

// Edges crossed by one shortest path. Any wall that avoids them leaves the
// player's distance unchanged, so it needs no new path search.
struct PathEdges {
    CellSet down;
    CellSet right;
};

PathEdges shortestPathEdges(const Position& p, int player) {
    CellSet layers[CELL_COUNT * CELL_COUNT];
    const int distance = pathDistance(p, player, layers);
    PathEdges edges;
    if (distance <= 0) {
        return edges;
    }

    const CellSet reachedGoal = layers[distance] & goalCells(player);
    int cell = 0;
    while (!contains(reachedGoal, cell)) {
        ++cell;
    }
    for (int step = distance - 1; step >= 0; --step) {
        const CellSet previous = layers[step];
        const int row = cell / CELL_COUNT;
        const int col = cell % CELL_COUNT;
        if (row > 0 && contains(previous & p.openDown, cell - CELL_COUNT)) {
            cell -= CELL_COUNT;
            edges.down = edges.down | cellBit(cell);
        } else if (col > 0 && contains(previous & p.openRight, cell - 1)) {
            cell -= 1;
            edges.right = edges.right | cellBit(cell);
        } else if (row < CELL_COUNT - 1 && contains(p.openDown, cell) &&
                   contains(previous, cell + CELL_COUNT)) {
            edges.down = edges.down | cellBit(cell);
            cell += CELL_COUNT;
        } else {
            edges.right = edges.right | cellBit(cell);
            cell += 1;
        }
    }
    return edges;
}

// Cell reached by one step, or -1 if a wall or the board edge is in the way.
// Directions follow dx/dy in QuoridorHelpers.h: up, right, down, left.
int stepFrom(const Position& p, int cell, int direction) {
    const int row = cell / CELL_COUNT;
    const int col = cell % CELL_COUNT;
    switch (direction) {
    case 0:
        return row > 0 && contains(p.openDown, cell - CELL_COUNT)
            ? cell - CELL_COUNT : -1;
    case 1:
        return contains(p.openRight, cell) ? cell + 1 : -1;
    case 2:
        return contains(p.openDown, cell) ? cell + CELL_COUNT : -1;
    default:
        return col > 0 && contains(p.openRight, cell - 1) ? cell - 1 : -1;
    }
}

Move pawnMove(int from, int to) {
    return {MoveType::Pawn, from / CELL_COUNT * 2, from % CELL_COUNT * 2,
            to / CELL_COUNT * 2, to % CELL_COUNT * 2};
}

// Calls visit(move, child) for every legal move, in the same order as
// generateLegalMoves().
template <typename Visitor>
void forEachMove(const Position& p, Visitor&& visit) {
    const int player = p.player;
    const int opponent = 1 - player;
    const int from = p.pawn[player];

    const auto tryPawn = [&](int to) {
        Position child = p;
        child.pawn[player] = to;
        child.distance[player] = pathDistance(child, player);
        child.player = opponent;
        visit(pawnMove(from, to), child);
    };
    for (int direction = 0; direction < 4; ++direction) {
        const int next = stepFrom(p, from, direction);
        if (next == -1) {
            continue;
        }
        if (next != p.pawn[opponent]) {
            tryPawn(next);
            continue;
        }
        const int jump = stepFrom(p, next, direction);
        if (jump != -1) {
            tryPawn(jump);
            continue;
        }
        for (int side : {(direction + 1) % 4, (direction + 3) % 4}) {
            const int diagonal = stepFrom(p, next, side);
            if (diagonal != -1) {
                tryPawn(diagonal);
            }
        }
    }

    if (p.wallsLeft[player] == 0) {
        return;
    }

    const PathEdges paths[2] = {shortestPathEdges(p, 0), shortestPathEdges(p, 1)};
    const auto tryWall = [&](int row, int col, bool horizontal) {
        const int cell = row * CELL_COUNT + col;
        const CellSet edges = cellBit(cell) |
            cellBit(horizontal ? cell + 1 : cell + CELL_COUNT);
        const CellSet open = horizontal ? p.openDown : p.openRight;
        if (any(without(edges, open))) {
            return; // Overlaps an existing wall.
        }

        const std::uint64_t anchor = std::uint64_t{1} << (row * 8 + col);
        Position child = p;
        (horizontal ? child.openDown : child.openRight) = without(open, edges);
        (horizontal ? child.newHorizontal : child.newVertical) |= anchor;
        child.usedAnchors |= anchor;
        --child.wallsLeft[player];
        child.player = opponent;
        for (int i = 0; i < 2; ++i) {
            if (any(edges & (horizontal ? paths[i].down : paths[i].right))) {
                child.distance[i] = pathDistance(child, i);
                if (child.distance[i] == NO_PATH) {
                    return; // Walls may not cut a player off from the goal.
                }
            }
        }
        visit(Move{horizontal ? MoveType::HorizontalWall : MoveType::VerticalWall,
                   row * 2 + 1, col * 2 + 1}, child);
    };
    for (int row = 0; row < CELL_COUNT - 1; ++row) {
        for (int col = 0; col < CELL_COUNT - 1; ++col) {
            if ((p.usedAnchors >> (row * 8 + col)) & 1) {
                continue;
            }
            tryWall(row, col, true);
            tryWall(row, col, false);
        }
    }
}

Position toPosition(const GameState& state) {
    const auto at = [&](int row, int col) {
        return state.board[row * BOARD_SIZE + col];
    };
    Position p;
    for (int row = 0; row < CELL_COUNT; ++row) {
        for (int col = 0; col < CELL_COUNT; ++col) {
            const CellSet cell = cellBit(row * CELL_COUNT + col);
            const bool hasBelow = row < CELL_COUNT - 1;
            const bool hasRight = col < CELL_COUNT - 1;
            if (hasBelow && at(row * 2 + 1, col * 2) != WALL) {
                p.openDown = p.openDown | cell;
            }
            if (hasRight && at(row * 2, col * 2 + 1) != WALL) {
                p.openRight = p.openRight | cell;
            }
            if (hasBelow && hasRight && at(row * 2 + 1, col * 2 + 1) == WALL) {
                p.usedAnchors |= std::uint64_t{1} << (row * 8 + col);
            }
        }
    }
    const auto cellOf = [](const PlayerPosition& position) {
        return position.row / 2 * CELL_COUNT + position.col / 2;
    };
    p.pawn[0] = cellOf(state.playerAPosition);
    p.pawn[1] = cellOf(state.playerBPosition);
    p.wallsLeft[0] = state.wallsLeftA;
    p.wallsLeft[1] = state.wallsLeftB;
    p.distance[0] = pathDistance(p, 0);
    p.distance[1] = pathDistance(p, 1);
    p.player = state.currentPlayer == PLAYER_A ? 0 : 1;
    return p;
}

// Identifies a position within one search at one depth. The side to move and
// the other player's wall count follow from these fields.
struct PositionKey {
    std::uint64_t horizontal;
    std::uint64_t vertical;
    std::uint64_t pawnsAndWalls;

    bool operator==(const PositionKey& other) const {
        return horizontal == other.horizontal && vertical == other.vertical &&
               pawnsAndWalls == other.pawnsAndWalls;
    }
};

struct PositionKeyHash {
    std::size_t operator()(const PositionKey& key) const {
        std::uint64_t hash = key.horizontal;
        for (std::uint64_t part : {key.vertical, key.pawnsAndWalls}) {
            hash = (hash ^ (hash >> 32)) * 0x9E3779B97F4A7C15ULL + part;
        }
        hash = (hash ^ (hash >> 32)) * 0x9E3779B97F4A7C15ULL;
        return static_cast<std::size_t>(hash ^ (hash >> 32));
    }
};

class Search {
public:
    Search(int depth, int maxPlayer) : seen_(depth), maxPlayer_(maxPlayer) {}

    int minimax(const Position& p, int depth) {
        // Adding the remaining depth prefers quick wins and slow losses.
        if (p.distance[maxPlayer_] == 0) {
            return WIN_SCORE + depth;
        }
        if (p.distance[1 - maxPlayer_] == 0) {
            return -WIN_SCORE - depth;
        }
        if (depth == 0) {
            return evaluate(p);
        }

        const PositionKey key{p.newHorizontal, p.newVertical,
            static_cast<std::uint64_t>(p.pawn[0]) |
            static_cast<std::uint64_t>(p.pawn[1]) << 8 |
            static_cast<std::uint64_t>(p.wallsLeft[0]) << 16};
        auto& seen = seen_[depth];
        const auto found = seen.find(key);
        if (found != seen.end()) {
            return found->second;
        }

        const bool maximizing = p.player == maxPlayer_;
        bool hasMove = false;
        int best = maximizing ? std::numeric_limits<int>::min()
                              : std::numeric_limits<int>::max();
        forEachMove(p, [&](const Move&, const Position& child) {
            const int score = minimax(child, depth - 1);
            best = maximizing ? std::max(best, score) : std::min(best, score);
            hasMove = true;
        });
        if (!hasMove) {
            best = evaluate(p); // A fully blocked pawn with no walls left.
        }
        seen.emplace(key, best);
        return best;
    }

    int evaluate(const Position& p) const {
        const int opponent = 1 - maxPlayer_;
        return scorePosition(p.distance[maxPlayer_], p.distance[opponent],
                             p.wallsLeft[maxPlayer_], p.wallsLeft[opponent]);
    }

private:
    // One table per remaining depth; depth 0 is scored directly.
    std::vector<std::unordered_map<PositionKey, int, PositionKeyHash>> seen_;
    int maxPlayer_;
};
}

Move MinimaxBot::chooseMove(const GameState& state) {
    char winner = '\0';
    if (!isValidState(state) || isGameOver(state, winner)) {
        throw std::invalid_argument(
            "Cannot choose a move in an invalid or finished game");
    }

    const int depth = std::max(1, depth_);
    const Position root = toPosition(state);
    Search search(depth, root.player);

    Move bestMove;
    bool hasMove = false;
    std::pair<int, int> bestScore;
    forEachMove(root, [&](const Move& move, const Position& child) {
        // Equal results are common, so prefer the move that helps right away;
        // otherwise the bot can keep postponing progress.
        const std::pair<int, int> score{search.minimax(child, depth - 1),
                                        search.evaluate(child)};
        if (!hasMove || score > bestScore) {
            hasMove = true;
            bestScore = score;
            bestMove = move;
        }
    });
    if (!hasMove) {
        throw std::logic_error("No legal moves in a non-terminal game state");
    }
    return bestMove;
}
