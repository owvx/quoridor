#include "quoridor/QuoridorHelpers.h"

#include "quoridor/Evaluation.h"

#include <algorithm>
#include <queue>

namespace {
constexpr int NO_PATH = 100000;

// Convert expanded-board coordinates to the board string's flat index.
int indexOf(int row, int col) {
    return row * BOARD_SIZE + col;
}

// Keep the cached position consistent with the pawn marker on the board.
bool isPlayerPositionValid(const GameState& state, char player,
                           const PlayerPosition& position) {
    return isValidCell(position.row, position.col) &&
           position.row % 2 == 0 && position.col % 2 == 0 &&
           state.board[indexOf(position.row, position.col)] == player;
}

int shortestPathDistanceImpl(const GameState& state, char player,
                             vector<int>* path) {
    if (path != nullptr) {
        path->clear();
    }
    if (state.board.size() != BOARD_SIZE * BOARD_SIZE) {
        return NO_PATH;
    }

    const PlayerPosition* start = nullptr;
    if (player == PLAYER_A) {
        start = &state.playerAPosition;
    } else if (player == PLAYER_B) {
        start = &state.playerBPosition;
    }
    if (start == nullptr || !isPlayerPositionValid(state, player, *start)) {
        return NO_PATH;
    }

    vector<int> distances(state.board.size(), -1);
    vector<int> previous;
    if (path != nullptr) {
        previous.assign(state.board.size(), -1);
    }
    queue<pair<int, int>> pending;
    const int startIndex = indexOf(start->row, start->col);
    distances[startIndex] = 0;
    pending.emplace(start->row, start->col);

    const int goalRow = player == PLAYER_A ? B.row : A.row;
    while (!pending.empty()) {
        const auto current = pending.front();
        pending.pop();
        const int row = current.first;
        const int col = current.second;
        const int currentIndex = indexOf(row, col);
        const int distance = distances[currentIndex];
        if (row == goalRow) {
            if (path != nullptr) {
                for (int position = currentIndex; position != -1;
                     position = previous[position]) {
                    path->push_back(position);
                    if (position == startIndex) {
                        break;
                    }
                }
                if (path->back() != startIndex) {
                    path->clear();
                    return NO_PATH;
                }
                reverse(path->begin(), path->end());
            }
            return distance;
        }

        for (int direction = 0; direction < 4; ++direction) {
            const int nextRow = row + dy[direction];
            const int nextCol = col + dx[direction];
            if (!isValidCell(nextRow, nextCol)) {
                continue;
            }

            const int edgeRow = row + dy[direction] / 2;
            const int edgeCol = col + dx[direction] / 2;
            const int nextIndex = indexOf(nextRow, nextCol);
            if (state.board[indexOf(edgeRow, edgeCol)] == WALL ||
                distances[nextIndex] != -1) {
                continue;
            }

            distances[nextIndex] = distance + 1;
            if (path != nullptr) {
                previous[nextIndex] = currentIndex;
            }
            pending.emplace(nextRow, nextCol);
        }
    }

    return NO_PATH;
}

bool wallIntersectsPath(const Move& wall, const vector<int>& path) {
    for (size_t step = 1; step < path.size(); ++step) {
        const int previousRow = path[step - 1] / BOARD_SIZE;
        const int previousCol = path[step - 1] % BOARD_SIZE;
        const int currentRow = path[step] / BOARD_SIZE;
        const int currentCol = path[step] % BOARD_SIZE;
        const int edgeRow = (previousRow + currentRow) / 2;
        const int edgeCol = (previousCol + currentCol) / 2;

        if (wall.type == MoveType::HorizontalWall &&
            edgeRow == wall.row && edgeCol >= wall.col - 1 &&
            edgeCol <= wall.col + 1) {
            return true;
        }
        if (wall.type == MoveType::VerticalWall &&
            edgeCol == wall.col && edgeRow >= wall.row - 1 &&
            edgeRow <= wall.row + 1) {
            return true;
        }
    }
    return false;
}
}

GameState makeInitialState() {
    GameState state;
    state.board.assign(BOARD_SIZE * BOARD_SIZE, EMPTY_GAP);
    for (int row = 0; row < BOARD_SIZE; row += 2) {
        for (int col = 0; col < BOARD_SIZE; col += 2) {
            state.board[indexOf(row, col)] = EMPTY_CELL;
        }
    }

    state.board[indexOf(A.row, A.col)] = PLAYER_A;
    state.board[indexOf(B.row, B.col)] = PLAYER_B;
    return state;
}

bool isValidState(const GameState& state) {
    return state.board.size() == BOARD_SIZE * BOARD_SIZE &&
           isPlayerPositionValid(state, PLAYER_A, state.playerAPosition) &&
           isPlayerPositionValid(state, PLAYER_B, state.playerBPosition) &&
           hasPathToGoal(state, PLAYER_A) &&
           hasPathToGoal(state, PLAYER_B);
}

namespace {
void generateLegalMovesImpl(const GameState& state,
                            vector<pair<Move, int>>* scoredMoves,
                            vector<Move>* unscoredMoves) {
    if (state.board.size() != BOARD_SIZE * BOARD_SIZE ||
        !isPlayerPositionValid(state, PLAYER_A, state.playerAPosition) ||
        !isPlayerPositionValid(state, PLAYER_B, state.playerBPosition)) {
        return;
    }

    char winner = '\0';
    if (isGameOver(state, winner)) {
        return;
    }

    vector<int> pathA;
    vector<int> pathB;
    const int distanceA =
        shortestPathDistanceImpl(state, PLAYER_A, &pathA);
    const int distanceB =
        shortestPathDistanceImpl(state, PLAYER_B, &pathB);
    if (distanceA == NO_PATH || distanceB == NO_PATH) {
        return;
    }

    const char player = state.currentPlayer;
    const char opponent = player == PLAYER_A ? PLAYER_B : PLAYER_A;
    const int wallsLeft = player == PLAYER_A ? state.wallsLeftA : state.wallsLeftB;
    const auto index = [](int row, int col) {
        return row * BOARD_SIZE + col;
    };
    if (player != PLAYER_A && player != PLAYER_B) {
        return;
    }
    const PlayerPosition& playerPosition =
        player == PLAYER_A ? state.playerAPosition : state.playerBPosition;
    const int playerRow = playerPosition.row;
    const int playerCol = playerPosition.col;

    // Apply candidates temporarily to validate walls and score when requested.
    GameState workingState = state;
    const auto addMove = [&](const Move& move, bool checkPaths) {
        applyMove(workingState, move);
        bool legal = true;
        int nextDistanceA = distanceA;
        int nextDistanceB = distanceB;
        if (checkPaths) {
            if (wallIntersectsPath(move, pathA)) {
                nextDistanceA =
                    shortestPathDistanceImpl(workingState, PLAYER_A, nullptr);
            }
            if (wallIntersectsPath(move, pathB)) {
                nextDistanceB =
                    shortestPathDistanceImpl(workingState, PLAYER_B, nullptr);
            }
            legal = nextDistanceA != NO_PATH && nextDistanceB != NO_PATH;
        }
        if (legal) {
            if (scoredMoves != nullptr) {
                if (!checkPaths) {
                    scoredMoves->emplace_back(
                        move, evaluateState(workingState, player));
                } else {
                    const int playerDistance =
                        player == PLAYER_A ? nextDistanceA : nextDistanceB;
                    const int opponentDistance =
                        player == PLAYER_A ? nextDistanceB : nextDistanceA;
                    scoredMoves->emplace_back(
                        move, evaluateStateWithDistances(
                                  workingState, player, playerDistance,
                                  opponentDistance));
                }
            } else {
                unscoredMoves->push_back(move);
            }
        }
        undoMove(workingState, move);
    };

    for (int direction = 0; direction < 4; ++direction) {
        const int nextRow = playerRow + dy[direction];
        const int nextCol = playerCol + dx[direction];
        if (!isValidCell(nextRow, nextCol)) {
            continue;
        }

        const int edgeRow = playerRow + dy[direction] / 2;
        const int edgeCol = playerCol + dx[direction] / 2;
        if (state.board[index(edgeRow, edgeCol)] == WALL) {
            continue;
        }

        const char adjacent = state.board[index(nextRow, nextCol)];
        if (adjacent == EMPTY_CELL) {
            addMove(
                {MoveType::Pawn, playerRow, playerCol, nextRow, nextCol}, false);
            continue;
        }
        if (adjacent != opponent) {
            continue;
        }

        // Move straight past an adjacent pawn when possible; otherwise try
        // the two side steps allowed when a wall or board edge blocks the jump.
        const int jumpRow = nextRow + dy[direction];
        const int jumpCol = nextCol + dx[direction];
        if (isValidCell(jumpRow, jumpCol) &&
            state.board[index(nextRow + dy[direction] / 2,
                              nextCol + dx[direction] / 2)] != WALL &&
            state.board[index(jumpRow, jumpCol)] == EMPTY_CELL) {
            addMove(
                {MoveType::Pawn, playerRow, playerCol, jumpRow, jumpCol}, false);
            continue;
        }

        const int sideDirections[] = {(direction + 1) % 4, (direction + 3) % 4};
        for (int side : sideDirections) {
            const int sideRow = nextRow + dy[side];
            const int sideCol = nextCol + dx[side];
            if (!isValidCell(sideRow, sideCol) ||
                state.board[index(sideRow, sideCol)] != EMPTY_CELL ||
                state.board[index(nextRow + dy[side] / 2,
                                  nextCol + dx[side] / 2)] == WALL) {
                continue;
            }
            addMove(
                {MoveType::Pawn, playerRow, playerCol, sideRow, sideCol}, false);
        }
    }

    if (wallsLeft == 0) {
        return;
    }

    // Wall anchors occupy odd coordinates; each candidate spans three gaps.
    // A wall is retained only if it leaves both players a route to their goal.
    for (int row = 1; row < BOARD_SIZE; row += 2) {
        for (int col = 1; col < BOARD_SIZE; col += 2) {
            const int horizontal[][2] = {
                {row, col - 1}, {row, col}, {row, col + 1}};
            bool empty = true;
            for (const auto& position : horizontal) {
                empty = empty &&
                    state.board[index(position[0], position[1])] == EMPTY_GAP;
            }
            if (empty) {
                addMove({MoveType::HorizontalWall, row, col}, true);
            }

            const int vertical[][2] = {
                {row - 1, col}, {row, col}, {row + 1, col}};
            empty = true;
            for (const auto& position : vertical) {
                empty = empty &&
                    state.board[index(position[0], position[1])] == EMPTY_GAP;
            }
            if (empty) {
                addMove({MoveType::VerticalWall, row, col}, true);
            }
        }
    }

}
}

vector<pair<Move, int>> generateLegalMoves(const GameState& state) {
    vector<pair<Move, int>> moves;
    generateLegalMovesImpl(state, &moves, nullptr);
    return moves;
}

vector<Move> generateLegalMovesUnscored(const GameState& state) {
    vector<Move> moves;
    generateLegalMovesImpl(state, nullptr, &moves);
    return moves;
}

bool hasPathToGoal(const GameState& state, char player) {
    return shortestPathDistance(state, player) != NO_PATH;
}

int shortestPathDistance(const GameState& state, char player) {
    return shortestPathDistanceImpl(state, player, nullptr);
}

bool isGameOver(const GameState& state, char& winner) {
    if (state.board.size() != BOARD_SIZE * BOARD_SIZE) {
        return false;
    }

    if (isPlayerPositionValid(state, PLAYER_A, state.playerAPosition) &&
        state.playerAPosition.row == B.row) {
        winner = PLAYER_A;
        return true;
    }
    if (isPlayerPositionValid(state, PLAYER_B, state.playerBPosition) &&
        state.playerBPosition.row == A.row) {
        winner = PLAYER_B;
        return true;
    }
    return false;
}

void applyMove(GameState& state, const Move& move) {
    if (state.board.size() != BOARD_SIZE * BOARD_SIZE) {
        return;
    }

    const auto index = [](int row, int col) {
        return row * BOARD_SIZE + col;
    };
    const char player = state.currentPlayer;
    if (move.type == MoveType::Pawn) {
        if (player != PLAYER_A && player != PLAYER_B) {
            return;
        }
        PlayerPosition& playerPosition =
            player == PLAYER_A ? state.playerAPosition : state.playerBPosition;
        if (!isValidCell(move.row, move.col) ||
            !isValidCell(move.toRow, move.toCol) ||
            move.row % 2 != 0 || move.col % 2 != 0 ||
            move.toRow % 2 != 0 || move.toCol % 2 != 0 ||
            move.row != playerPosition.row || move.col != playerPosition.col ||
            state.board[index(move.row, move.col)] != player ||
            state.board[index(move.toRow, move.toCol)] != EMPTY_CELL) {
            return;
        }
        state.board[index(move.row, move.col)] = EMPTY_CELL;
        state.board[index(move.toRow, move.toCol)] = player;
        // Update the cached position together with the board representation.
        playerPosition = {move.toRow, move.toCol};
    } else {
        if (move.row < 1 || move.row >= BOARD_SIZE - 1 ||
            move.col < 1 || move.col >= BOARD_SIZE - 1 ||
            move.row % 2 != 1 || move.col % 2 != 1) {
            return;
        }

        if (move.type == MoveType::HorizontalWall) {
            state.board[index(move.row, move.col - 1)] = WALL;
            state.board[index(move.row, move.col)] = WALL;
            state.board[index(move.row, move.col + 1)] = WALL;
        } else if (move.type == MoveType::VerticalWall) {
            state.board[index(move.row - 1, move.col)] = WALL;
            state.board[index(move.row, move.col)] = WALL;
            state.board[index(move.row + 1, move.col)] = WALL;
        } else {
            return;
        }

        if (player == PLAYER_A) {
            --state.wallsLeftA;
        } else {
            --state.wallsLeftB;
        }
    }

    state.currentPlayer = player == PLAYER_A ? PLAYER_B : PLAYER_A;
}

void undoMove(GameState& state, const Move& move) {
    if (state.board.size() != BOARD_SIZE * BOARD_SIZE) {
        return;
    }

    const auto index = [](int row, int col) {
        return row * BOARD_SIZE + col;
    };
    const char player = state.currentPlayer == PLAYER_A ? PLAYER_B : PLAYER_A;
    if (move.type == MoveType::Pawn) {
        if (player != PLAYER_A && player != PLAYER_B) {
            return;
        }
        PlayerPosition& playerPosition =
            player == PLAYER_A ? state.playerAPosition : state.playerBPosition;
        if (!isValidCell(move.row, move.col) ||
            !isValidCell(move.toRow, move.toCol)) {
            return;
        }
        if (move.toRow != playerPosition.row ||
            move.toCol != playerPosition.col ||
            state.board[index(move.toRow, move.toCol)] != player) {
            return;
        }
        state.board[index(move.toRow, move.toCol)] = EMPTY_CELL;
        state.board[index(move.row, move.col)] = player;
        // Restore the cached position as well as the pawn marker.
        playerPosition = {move.row, move.col};
    } else {
        if (move.row < 1 || move.row >= BOARD_SIZE - 1 ||
            move.col < 1 || move.col >= BOARD_SIZE - 1 ||
            move.row % 2 != 1 || move.col % 2 != 1) {
            return;
        }

        if (move.type == MoveType::HorizontalWall) {
            state.board[index(move.row, move.col - 1)] = EMPTY_GAP;
            state.board[index(move.row, move.col)] = EMPTY_GAP;
            state.board[index(move.row, move.col + 1)] = EMPTY_GAP;
        } else if (move.type == MoveType::VerticalWall) {
            state.board[index(move.row - 1, move.col)] = EMPTY_GAP;
            state.board[index(move.row, move.col)] = EMPTY_GAP;
            state.board[index(move.row + 1, move.col)] = EMPTY_GAP;
        } else {
            return;
        }

        if (player == PLAYER_A) {
            ++state.wallsLeftA;
        } else {
            ++state.wallsLeftB;
        }
    }

    state.currentPlayer = player;
}
