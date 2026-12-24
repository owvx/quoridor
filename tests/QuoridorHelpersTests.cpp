#include "quoridor/Evaluation.h"
#include "quoridor/AlphaBetaBot.h"
#include "quoridor/MinimaxBot.h"

#include <iostream>

namespace {
bool sameMove(const Move& left, const Move& right) {
    return left.type == right.type && left.row == right.row &&
           left.col == right.col && left.toRow == right.toRow &&
           left.toCol == right.toCol;
}

bool scoredAndUnscoredMovesMatch(const GameState& state) {
    const auto scoredMoves = generateLegalMoves(state);
    const auto unscoredMoves = generateLegalMovesUnscored(state);
    if (scoredMoves.size() != unscoredMoves.size()) {
        return false;
    }
    for (std::size_t i = 0; i < scoredMoves.size(); ++i) {
        if (!sameMove(scoredMoves[i].first, unscoredMoves[i])) {
            return false;
        }
    }
    return true;
}
}

int main() {
    if (scorePosition(3, 5, 8, 2) != 260 ||
        scorePosition(3, 5, 2, 8) != 140) {
        std::cerr << "Wall counts were not included in the position score\n";
        return 1;
    }

    GameState initialState = makeInitialState();
    if (!scoredAndUnscoredMovesMatch(initialState)) {
        std::cerr << "Scored and unscored legal move lists differ\n";
        return 2;
    }

    GameState state = makeInitialState();
    state.board[8] = EMPTY_CELL;
    state.playerAPosition = {14, 8};
    state.board[14 * BOARD_SIZE + 8] = PLAYER_A;
    state.board[16 * BOARD_SIZE + 8] = EMPTY_CELL;
    state.playerBPosition = {2, 8};
    state.board[2 * BOARD_SIZE + 8] = PLAYER_B;
    state.wallsLeftA = 0;
    state.wallsLeftB = 0;

    if (!isValidState(state)) {
        std::cerr << "Minimax smoke-test position is invalid\n";
        return 3;
    }

    MinimaxBot bot(3);
    const Move move = bot.chooseMove(state);
    if (move.type != MoveType::Pawn || move.toRow != B.row) {
        std::cerr << "Minimax did not choose the immediate winning move\n";
        return 4;
    }
    if (bot.nodesSearched() == 0) {
        std::cerr << "Minimax did not count its search nodes\n";
        return 7;
    }

    GameState result = state;
    applyMove(result, move);
    char winner = '\0';
    if (!isGameOver(result, winner) || winner != PLAYER_A ||
        !isValidState(state)) {
        std::cerr << "Minimax returned an invalid move or changed its input\n";
        return 5;
    }

    AlphaBetaBot hardBot(1000);
    const Move hardMove = hardBot.chooseMove(state);
    GameState hardResult = state;
    applyMove(hardResult, hardMove);
    winner = '\0';
    if (!isGameOver(hardResult, winner) || winner != PLAYER_A ||
        !isValidState(state)) {
        std::cerr << "Alpha-Beta returned an invalid move or changed its input\n";
        return 6;
    }
    if (hardBot.nodesSearched() == 0) {
        std::cerr << "Alpha-Beta did not count its search nodes\n";
        return 8;
    }
    return 0;
}
