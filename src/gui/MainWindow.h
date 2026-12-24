#pragma once

#include "BoardWidget.h"
#include "quoridor/Bot.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QMainWindow>
#include <QString>

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class QLabel;
class QComboBox;
class QPushButton;
class QTimer;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    enum class GameMode { HumanVsHuman, HumanVsBot };

    struct BotMoveResult {
        Move move;
        std::string error;
        bool succeeded = false;
    };

    void startNewGame(GameMode mode);
    std::shared_ptr<Bot> makeSelectedBot() const;
    void updateModeControls();
    void setInteractionMode(MoveType mode);
    void recordMove(const Move& move);
    void handleMoveSelected(const Move& move);
    void playBotMove();
    void handleBotMove(const Move& move);
    void undoLastMove();
    void redoMove();
    void saveGame();
    void loadGame();
    bool isBotTurn() const;
    void refresh(const QString& message = QString());

    GameState state_;
    GameMode gameMode_ = GameMode::HumanVsHuman;
    std::shared_ptr<Bot> bot_;
    QFutureWatcher<BotMoveResult>* botMoveWatcher_ = nullptr;
    QTimer* botTimer_ = nullptr;
    QElapsedTimer botElapsedTimer_;
    bool botMoveScheduled_ = false;
    unsigned long long gameGeneration_ = 0;
    unsigned long long botMoveGeneration_ = 0;
    std::vector<Move> moveHistory_;
    std::size_t historyCursor_ = 0;
    vector<pair<Move, int>> legalMoves_;
    BoardWidget* boardWidget_ = nullptr;
    QComboBox* modeCombo_ = nullptr;
    QComboBox* botTypeCombo_ = nullptr;
    QComboBox* firstPlayerCombo_ = nullptr;
    QLabel* turnLabel_ = nullptr;
    QLabel* botTimeLabel_ = nullptr;
    QLabel* wallsLabelA_ = nullptr;
    QLabel* wallsLabelB_ = nullptr;
    QLabel* messageLabel_ = nullptr;
    QPushButton* horizontalWallButton_ = nullptr;
    QPushButton* verticalWallButton_ = nullptr;
    QPushButton* undoButton_ = nullptr;
    QPushButton* redoButton_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QPushButton* loadButton_ = nullptr;
    char botPlayer_ = PLAYER_B;
};
