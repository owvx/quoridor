#include "quoridor/QuoridorHelpers.h"

#include <iomanip>
#include <iostream>
#include <sstream>

namespace {
void printBoard(const GameState& state) {
    std::cout << "\n    ";
    for (int col = 0; col < BOARD_SIZE; ++col) {
        std::cout << std::setw(2) << col << ' ';
    }
    std::cout << '\n';

    for (int row = 0; row < BOARD_SIZE; ++row) {
        std::cout << std::setw(2) << row << "  ";
        for (int col = 0; col < BOARD_SIZE; ++col) {
            std::cout << state.board[row * BOARD_SIZE + col] << "  ";
        }
        std::cout << '\n';
    }

    std::cout << "A/B = pawns, # = wall, . = cell, * = gap\n";
}

bool sameMove(const Move& left, const Move& right) {
    return left.type == right.type &&
           left.row == right.row && left.col == right.col &&
           left.toRow == right.toRow && left.toCol == right.toCol;
}
}

int main() {
    GameState state = makeInitialState();

    std::cout << "Quoridor: two-player CLI\n"
              << "Wall anchors use row/column coordinates 0-7.\n"
              << "Commands: u | d | l | r | h row col | v row col | help | q\n";

    std::string line;
    while (true) {
        char winner = '\0';
        if (isGameOver(state, winner)) {
            printBoard(state);
            std::cout << "Player " << winner << " wins!\n";
            break;
        }

        printBoard(state);
        const int wallsLeft =
            state.currentPlayer == PLAYER_A ? state.wallsLeftA : state.wallsLeftB;
        std::cout << "Player " << state.currentPlayer << " to move; walls left: "
                  << wallsLeft << "\n> ";

        if (!std::getline(std::cin, line)) {
            break;
        }

        std::istringstream input(line);
        std::string command;
        input >> command;
        if (command == "q" || command == "quit") {
            break;
        }
        if (command == "help") {
            std::cout << "u/d/l/r: move or jump in that direction\n"
                         "h row col / v row col: place a horizontal/vertical "
                         "wall (anchor coordinates 0-7)\n"
                         "q: quit\n";
            continue;
        }

        char directionCommand = '\0';
        if (command == "u" || command == "U") directionCommand = 'u';
        if (command == "d" || command == "D") directionCommand = 'd';
        if (command == "l" || command == "L") directionCommand = 'l';
        if (command == "r" || command == "R") directionCommand = 'r';

        Move requested;
        bool parsed = false;
        std::string extra;
        if (directionCommand != '\0') {
            parsed = !(input >> extra);
        } else if (command == "h" || command == "v") {
            int row;
            int col;
            if (input >> row >> col && !(input >> extra) &&
                row >= 0 && row < CELL_COUNT - 1 &&
                col >= 0 && col < CELL_COUNT - 1) {
                requested = {
                    command == "h" ? MoveType::HorizontalWall
                                   : MoveType::VerticalWall,
                    row * 2 + 1, col * 2 + 1};
                parsed = true;
            }
        }

        if (!parsed) {
            std::cout << "Invalid command. Type 'help' for command formats.\n";
            continue;
        }

        const vector<pair<Move, int>> legalMoves = generateLegalMoves(state);
        if (directionCommand != '\0') {
            int direction = 0;
            if (directionCommand == 'r') direction = 1;
            if (directionCommand == 'd') direction = 2;
            if (directionCommand == 'l') direction = 3;

            const PlayerPosition& playerPosition =
                state.currentPlayer == PLAYER_A
                    ? state.playerAPosition
                    : state.playerBPosition;
            const int playerRow = playerPosition.row;
            const int playerCol = playerPosition.col;

            const auto findPawnMove = [&](int toRow, int toCol) -> const Move* {
                for (const auto& scoredMove : legalMoves) {
                    const Move& move = scoredMove.first;
                    if (move.type == MoveType::Pawn &&
                        move.toRow == toRow && move.toCol == toCol) {
                        return &move;
                    }
                }
                return nullptr;
            };

            const int adjacentRow = playerRow + dy[direction];
            const int adjacentCol = playerCol + dx[direction];
            const Move* selectedMove = findPawnMove(adjacentRow, adjacentCol);
            if (selectedMove == nullptr) {
                selectedMove = findPawnMove(
                    adjacentRow + dy[direction], adjacentCol + dx[direction]);
            }

            if (selectedMove == nullptr) {
                const int leftDirection = (direction + 3) % 4;
                const int rightDirection = (direction + 1) % 4;
                const Move* leftMove = findPawnMove(
                    adjacentRow + dy[leftDirection],
                    adjacentCol + dx[leftDirection]);
                const Move* rightMove = findPawnMove(
                    adjacentRow + dy[rightDirection],
                    adjacentCol + dx[rightDirection]);

                if (leftMove != nullptr && rightMove != nullptr) {
                    while (true) {
                        std::cout << "Blocked jump: choose left or right (l/r): ";
                        if (!std::getline(std::cin, line)) {
                            return 0;
                        }
                        if (line == "l" || line == "L") {
                            selectedMove = leftMove;
                            break;
                        }
                        if (line == "r" || line == "R") {
                            selectedMove = rightMove;
                            break;
                        }
                        std::cout << "Enter l or r.\n";
                    }
                } else {
                    selectedMove = leftMove != nullptr ? leftMove : rightMove;
                }
            }

            if (selectedMove == nullptr) {
                std::cout << "No legal move in that direction.\n";
            } else {
                applyMove(state, *selectedMove);
            }
            continue;
        }

        bool foundMove = false;
        for (const auto& scoredMove : legalMoves) {
            if (sameMove(scoredMove.first, requested)) {
                applyMove(state, scoredMove.first);
                foundMove = true;
                break;
            }
        }
        if (!foundMove) {
            std::cout << "That move is not legal.\n";
        }
    }

    return 0;
}
