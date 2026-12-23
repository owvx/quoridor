#pragma once

#include "BoardWidget.h"
#include "quoridor/Bot.h"

#include <QMainWindow>
#include <QString>

#include <memory>
#include <vector>

class QLabel;
class QComboBox;
class QPushButton;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    enum class GameMode { HumanVsHuman, HumanVsBot };

    void startNewGame(GameMode mode);
    std::unique_ptr<Bot> makeSelectedBot() const;
    void updateModeControls();
    void setInteractionMode(MoveType mode);
    void handleMoveSelected(const Move& move);
    void playBotMove();
    bool isBotTurn() const;
    void refresh(const QString& message = QString());

    GameState state_;
    GameMode gameMode_ = GameMode::HumanVsHuman;
    std::unique_ptr<Bot> bot_;
    bool botMoveScheduled_ = false;
    vector<pair<Move, int>> legalMoves_;
    BoardWidget* boardWidget_ = nullptr;
    QComboBox* modeCombo_ = nullptr;
    QComboBox* botTypeCombo_ = nullptr;
    QComboBox* firstPlayerCombo_ = nullptr;
    QLabel* turnLabel_ = nullptr;
    QLabel* wallsLabelA_ = nullptr;
    QLabel* wallsLabelB_ = nullptr;
    QLabel* messageLabel_ = nullptr;
    QPushButton* horizontalWallButton_ = nullptr;
    QPushButton* verticalWallButton_ = nullptr;
    char botPlayer_ = PLAYER_B;
};
