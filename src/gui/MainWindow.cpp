#include "MainWindow.h"

#include "quoridor/AlphaBetaBot.h"
#include "quoridor/GreedyBot.h"
#include "quoridor/RandomBot.h"

#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <stdexcept>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), state_(makeInitialState()) {
    setWindowTitle("Quoridor");
    resize(980, 740);

    auto* centralWidget = new QWidget(this);
    auto* layout = new QHBoxLayout(centralWidget);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(20);

    boardWidget_ = new BoardWidget(centralWidget);
    layout->addWidget(boardWidget_, 1);

    auto* controls = new QVBoxLayout();
    controls->setSpacing(12);
    controls->addWidget(new QLabel("<h2>Quoridor</h2>", centralWidget));

    controls->addWidget(new QLabel("<b>Game mode</b>", centralWidget));
    modeCombo_ = new QComboBox(centralWidget);
    modeCombo_->addItem("Human vs Human");
    modeCombo_->addItem("Human vs Bot");
    modeCombo_->addItem("Four players (not implemented)");
    if (auto* modeModel =
            qobject_cast<QStandardItemModel*>(modeCombo_->model())) {
        if (QStandardItem* fourPlayerItem = modeModel->item(2)) {
            fourPlayerItem->setFlags(
                fourPlayerItem->flags() & ~Qt::ItemIsEnabled);
            fourPlayerItem->setToolTip(
                "Four-player rules are not implemented yet.");
        }
    }
    controls->addWidget(modeCombo_);

    controls->addWidget(new QLabel("<b>Bot type</b>", centralWidget));
    botTypeCombo_ = new QComboBox(centralWidget);
    botTypeCombo_->addItem("Easy - Random");
    botTypeCombo_->addItem("Easy 2 - Greedy");
    botTypeCombo_->addItem("Medium - Minimax (not implemented)");
    botTypeCombo_->addItem("Hard - Alpha-beta + move ordering");
    botTypeCombo_->setCurrentIndex(1);
    if (auto* botModel =
            qobject_cast<QStandardItemModel*>(botTypeCombo_->model())) {
        if (QStandardItem* item = botModel->item(2)) {
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
            item->setToolTip("This bot is not implemented yet.");
        }
    }
    controls->addWidget(botTypeCombo_);

    controls->addWidget(new QLabel("<b>Who goes first?</b>", centralWidget));
    firstPlayerCombo_ = new QComboBox(centralWidget);
    firstPlayerCombo_->addItem("Human goes first");
    firstPlayerCombo_->addItem("Bot goes first");
    controls->addWidget(firstPlayerCombo_);

    turnLabel_ = new QLabel(centralWidget);
    QFont turnFont = turnLabel_->font();
    turnFont.setBold(true);
    turnFont.setPointSize(turnFont.pointSize() + 2);
    turnLabel_->setFont(turnFont);
    controls->addWidget(turnLabel_);

    controls->addWidget(new QLabel("<b>Walls remaining</b>", centralWidget));
    wallsLabelA_ = new QLabel(centralWidget);
    wallsLabelB_ = new QLabel(centralWidget);
    controls->addWidget(wallsLabelA_);
    controls->addWidget(wallsLabelB_);

    controls->addSpacing(12);
    controls->addWidget(new QLabel("<b>Action</b>", centralWidget));
    horizontalWallButton_ =
        new QPushButton("Place horizontal wall", centralWidget);
    verticalWallButton_ =
        new QPushButton("Place vertical wall", centralWidget);
    horizontalWallButton_->setCheckable(true);
    horizontalWallButton_->setToolTip(
        "Click again to cancel wall placement and move your pawn.");
    verticalWallButton_->setCheckable(true);
    verticalWallButton_->setToolTip(
        "Click again to cancel wall placement and move your pawn.");
    controls->addWidget(horizontalWallButton_);
    controls->addWidget(verticalWallButton_);

    auto* resetButton = new QPushButton("New game", centralWidget);
    controls->addSpacing(12);
    controls->addWidget(resetButton);

    messageLabel_ = new QLabel(centralWidget);
    messageLabel_->setWordWrap(true);
    controls->addSpacing(12);
    controls->addWidget(messageLabel_);
    controls->addStretch();
    layout->addLayout(controls);
    setCentralWidget(centralWidget);

    boardWidget_->setMoveSelectedCallback(
        [this](const Move& move) { handleMoveSelected(move); });
    boardWidget_->setInvalidSelectionCallback([this] {
        messageLabel_->setText(
            "That action is not legal. Choose a highlighted move or wall.");
    });

    connect(horizontalWallButton_, &QPushButton::clicked, this,
            [this](bool checked) {
                setInteractionMode(checked ? MoveType::HorizontalWall
                                           : MoveType::Pawn);
            });
    connect(verticalWallButton_, &QPushButton::clicked, this,
            [this](bool checked) {
                setInteractionMode(checked ? MoveType::VerticalWall
                                           : MoveType::Pawn);
            });
    connect(resetButton, &QPushButton::clicked, this,
            [this] { startNewGame(gameMode_); });
    connect(modeCombo_, &QComboBox::currentTextChanged, this,
            [this](const QString& mode) {
                if (mode == "Human vs Human") {
                    startNewGame(GameMode::HumanVsHuman);
                } else if (mode == "Human vs Bot") {
                    startNewGame(GameMode::HumanVsBot);
                }
            });
    connect(botTypeCombo_, &QComboBox::currentTextChanged, this,
            [this](const QString&) {
                if (gameMode_ == GameMode::HumanVsBot) {
                    startNewGame(gameMode_);
                }
            });
    connect(firstPlayerCombo_, &QComboBox::currentTextChanged, this,
            [this](const QString&) {
                if (gameMode_ == GameMode::HumanVsBot) {
                    startNewGame(gameMode_);
                }
            });

    botMoveWatcher_ = new QFutureWatcher<BotMoveResult>(this);
    connect(botMoveWatcher_, &QFutureWatcher<BotMoveResult>::finished, this,
            [this] {
                botMoveScheduled_ = false;
                if (botMoveGeneration_ != gameGeneration_ || !isBotTurn()) {
                    refresh();
                    return;
                }

                const BotMoveResult result = botMoveWatcher_->result();
                if (!result.succeeded) {
                    messageLabel_->setText(
                        QString("Bot could not choose a move: %1")
                            .arg(QString::fromStdString(result.error)));
                    return;
                }
                handleBotMove(result.move);
            });

    updateModeControls();
    refresh();
}

void MainWindow::startNewGame(GameMode mode) {
    ++gameGeneration_;
    gameMode_ = mode;
    bot_.reset();
    if (gameMode_ == GameMode::HumanVsBot) {
        bot_ = makeSelectedBot();
        botPlayer_ =
            firstPlayerCombo_->currentIndex() == 0 ? PLAYER_B : PLAYER_A;
    } else {
        botPlayer_ = '\0';
    }

    state_ = makeInitialState();
    boardWidget_->setInteractionMode(MoveType::Pawn);
    const int selectedMode =
        gameMode_ == GameMode::HumanVsHuman ? 0 : 1;
    if (modeCombo_->currentIndex() != selectedMode) {
        modeCombo_->setCurrentIndex(selectedMode);
    }
    updateModeControls();
    refresh("New game started.");
}

std::shared_ptr<Bot> MainWindow::makeSelectedBot() const {
    switch (botTypeCombo_->currentIndex()) {
    case 0:
        return std::make_unique<RandomBot>();
    case 1:
        return std::make_unique<GreedyBot>();
    case 3:
        return std::make_unique<AlphaBetaBot>();
    default:
        return nullptr;
    }
}

void MainWindow::updateModeControls() {
    const bool versusBot = gameMode_ == GameMode::HumanVsBot;
    botTypeCombo_->setEnabled(versusBot);
    firstPlayerCombo_->setEnabled(versusBot);
}

void MainWindow::setInteractionMode(MoveType mode) {
    boardWidget_->setInteractionMode(mode);
    horizontalWallButton_->setChecked(mode == MoveType::HorizontalWall);
    verticalWallButton_->setChecked(mode == MoveType::VerticalWall);
    if (mode == MoveType::Pawn) {
        messageLabel_->setText("Select a highlighted destination to move.");
    } else {
        messageLabel_->setText("Select a highlighted wall position.");
    }
}

void MainWindow::handleMoveSelected(const Move& move) {
    const bool isLegal = std::any_of(
        legalMoves_.begin(), legalMoves_.end(),
        [&move](const pair<Move, int>& scoredMove) {
            const Move& candidate = scoredMove.first;
            return candidate.type == move.type &&
                   candidate.row == move.row && candidate.col == move.col &&
                   candidate.toRow == move.toRow &&
                   candidate.toCol == move.toCol;
        });
    if (!isLegal) {
        messageLabel_->setText(
            "That action is no longer legal. Choose a highlighted action.");
        return;
    }

    applyMove(state_, move);
    boardWidget_->setInteractionMode(MoveType::Pawn);
    refresh();
}

bool MainWindow::isBotTurn() const {
    return bot_ != nullptr && state_.currentPlayer == botPlayer_;
}

void MainWindow::playBotMove() {
    if (!isBotTurn()) {
        botMoveScheduled_ = false;
        return;
    }

    const std::shared_ptr<Bot> bot = bot_;
    const GameState state = state_;
    botMoveGeneration_ = gameGeneration_;
    botMoveWatcher_->setFuture(QtConcurrent::run([bot, state] {
        BotMoveResult result;
        try {
            result.move = bot->chooseMove(state);
            result.succeeded = true;
        } catch (const std::logic_error& error) {
            result.error = error.what();
        }
        return result;
    }));
}

void MainWindow::handleBotMove(const Move& move) {
    const bool isLegal = std::any_of(
        legalMoves_.begin(), legalMoves_.end(),
        [&move](const pair<Move, int>& scoredMove) {
            const Move& candidate = scoredMove.first;
            return candidate.type == move.type &&
                   candidate.row == move.row && candidate.col == move.col &&
                   candidate.toRow == move.toRow &&
                   candidate.toCol == move.toCol;
        });
    if (!isLegal) {
        messageLabel_->setText("The bot did not return a legal move.");
        return;
    }

    applyMove(state_, move);
    boardWidget_->setInteractionMode(MoveType::Pawn);
    refresh();
}

void MainWindow::refresh(const QString& message) {
    char winner = '\0';
    const bool gameOver = isGameOver(state_, winner);
    const bool botTurn = isBotTurn();
    legalMoves_ = gameOver ? vector<pair<Move, int>>()
                           : generateLegalMoves(state_);
    boardWidget_->setEnabled(!gameOver && !botTurn);
    boardWidget_->setGameState(state_, legalMoves_);

    const QChar currentPlayer = QChar::fromLatin1(state_.currentPlayer);
    const QString turnOwner =
        gameMode_ == GameMode::HumanVsBot
            ? (botTurn ? QString("Bot (Player %1)").arg(currentPlayer)
                       : QString("You (Player %1)").arg(currentPlayer))
            : QString("Player %1").arg(currentPlayer);
    turnLabel_->setText(
        gameOver
            ? QString("Player %1 wins!").arg(QChar::fromLatin1(winner))
            : QString("%1's turn").arg(turnOwner));

    const QString roleA =
        gameMode_ == GameMode::HumanVsBot
            ? (botPlayer_ == PLAYER_A ? "Bot" : "You")
            : "Player";
    const QString roleB =
        gameMode_ == GameMode::HumanVsBot
            ? (botPlayer_ == PLAYER_B ? "Bot" : "You")
            : "Player";
    wallsLabelA_->setText(
        QString("%1 A: %2").arg(roleA).arg(state_.wallsLeftA));
    wallsLabelB_->setText(
        QString("%1 B: %2").arg(roleB).arg(state_.wallsLeftB));

    if (gameOver) {
        messageLabel_->setText(QString("Player %1 wins the game!")
                                   .arg(QChar::fromLatin1(winner)));
    } else if (botTurn) {
        messageLabel_->setText("The bot is choosing a move...");
    } else if (!message.isEmpty()) {
        messageLabel_->setText(message);
    } else {
        messageLabel_->setText("Choose an action, then click a highlighted "
                               "destination or wall position.");
    }

    const int wallsLeft =
        state_.currentPlayer == PLAYER_A ? state_.wallsLeftA : state_.wallsLeftB;
    horizontalWallButton_->setEnabled(!gameOver && !botTurn && wallsLeft > 0);
    verticalWallButton_->setEnabled(!gameOver && !botTurn && wallsLeft > 0);

    if (!gameOver && botTurn && !botMoveScheduled_) {
        botMoveScheduled_ = true;
        QTimer::singleShot(0, this, [this] {
            playBotMove();
        });
    }
}
