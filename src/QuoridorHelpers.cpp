#include "quoridor/QuoridorHelpers.h"

#include "quoridor/Evaluation.h"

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

vector<pair<Move, int>> generateLegalMoves(const GameState& state) {
    vector<pair<Move, int>> moves;
    if (!isValidState(state)) {
        return moves;
    }

    char winner = '\0';
    if (isGameOver(state, winner)) {
        return moves;
    }

    const char player = state.currentPlayer;
    const char opponent = player == PLAYER_A ? PLAYER_B : PLAYER_A;
    const int wallsLeft = player == PLAYER_A ? state.wallsLeftA : state.wallsLeftB;
    const auto index = [](int row, int col) {
        return row * BOARD_SIZE + col;
    };
    if (player != PLAYER_A && player != PLAYER_B) {
        return moves;
    }
    const PlayerPosition& playerPosition =
        player == PLAYER_A ? state.playerAPosition : state.playerBPosition;
    const int playerRow = playerPosition.row;
    const int playerCol = playerPosition.col;

    // Apply each candidate temporarily so its score reflects the resulting state.
    GameState workingState = state;
    const auto addScoredMove = [&](const Move& move, bool checkPaths) {
        applyMove(workingState, move);
        if (!checkPaths || isValidState(workingState)) {
            moves.emplace_back(move, evaluateState(workingState, player));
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
            addScoredMove(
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
            addScoredMove(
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
            addScoredMove(
                {MoveType::Pawn, playerRow, playerCol, sideRow, sideCol}, false);
        }
    }

    if (wallsLeft == 0) {
        return moves;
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
                addScoredMove({MoveType::HorizontalWall, row, col}, true);
            }

            const int vertical[][2] = {
                {row - 1, col}, {row, col}, {row + 1, col}};
            empty = true;
            for (const auto& position : vertical) {
                empty = empty &&
                    state.board[index(position[0], position[1])] == EMPTY_GAP;
            }
            if (empty) {
                addScoredMove({MoveType::VerticalWall, row, col}, true);
            }
        }
    }

    return moves;
}

bool hasPathToGoal(const GameState& state, char player) {
    return shortestPathDistance(state, player) != NO_PATH;
}

int shortestPathDistance(const GameState& state, char player) {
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

    const auto index = [](int row, int col) {
        return row * BOARD_SIZE + col;
    };

    vector<int> distances(state.board.size(), -1);
    queue<pair<int, int>> pending;
    distances[index(start->row, start->col)] = 0;
    pending.emplace(start->row, start->col);

    // Pawns travel toward the opposite player's starting edge.
    const int goalRow = player == PLAYER_A ? B.row : A.row;
    while (!pending.empty()) {
        const auto current = pending.front();
        pending.pop();
        const int row = current.first;
        const int col = current.second;
        const int distance = distances[index(row, col)];
        if (row == goalRow) {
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
            const int nextPosition = index(nextRow, nextCol);
            if (state.board[index(edgeRow, edgeCol)] == WALL ||
                distances[nextPosition] != -1) {
                continue;
            }

            distances[nextPosition] = distance + 1;
            pending.emplace(nextRow, nextCol);
        }
    }

    return NO_PATH;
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
