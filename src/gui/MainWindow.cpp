#include "MainWindow.h"

#include "quoridor/AlphaBetaBot.h"
#include "quoridor/GreedyBot.h"
#include "quoridor/MinimaxBot.h"
#include "quoridor/RandomBot.h"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <stdexcept>

namespace {
constexpr qulonglong MAX_SAVED_MOVES = 100000;

bool sameMove(const Move& left, const Move& right) {
    return left.type == right.type && left.row == right.row &&
           left.col == right.col && left.toRow == right.toRow &&
           left.toCol == right.toCol;
}

bool isLegalMove(const GameState& state, const Move& move) {
    const auto legalMoves = generateLegalMovesUnscored(state);
    return std::any_of(legalMoves.begin(), legalMoves.end(),
                       [&move](const Move& candidate) {
                           return sameMove(candidate, move);
                       });
}
}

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
    botTypeCombo_->addItem("Medium - Minimax");
    botTypeCombo_->addItem("Hard - Alpha-beta + move ordering");
    botTypeCombo_->setCurrentIndex(1);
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

    botTimeLabel_ = new QLabel("Bot response time: --", centralWidget);
    controls->addWidget(botTimeLabel_);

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

    auto* historyLayout = new QHBoxLayout();
    undoButton_ = new QPushButton("Undo", centralWidget);
    redoButton_ = new QPushButton("Redo", centralWidget);
    historyLayout->addWidget(undoButton_);
    historyLayout->addWidget(redoButton_);
    controls->addLayout(historyLayout);

    auto* saveLoadLayout = new QHBoxLayout();
    saveButton_ = new QPushButton("Save", centralWidget);
    loadButton_ = new QPushButton("Load", centralWidget);
    saveLoadLayout->addWidget(saveButton_);
    saveLoadLayout->addWidget(loadButton_);
    controls->addLayout(saveLoadLayout);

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

    botTimer_ = new QTimer(this);
    botTimer_->setInterval(100);
    connect(botTimer_, &QTimer::timeout, this, [this] {
        if (botElapsedTimer_.isValid()) {
            botTimeLabel_->setText(
                QString("Bot thinking: %1 s")
                    .arg(botElapsedTimer_.elapsed() / 1000.0, 0, 'f', 1));
        }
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
    connect(undoButton_, &QPushButton::clicked, this,
            [this] { undoLastMove(); });
    connect(redoButton_, &QPushButton::clicked, this,
            [this] { redoMove(); });
    connect(saveButton_, &QPushButton::clicked, this,
            [this] { saveGame(); });
    connect(loadButton_, &QPushButton::clicked, this,
            [this] { loadGame(); });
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
                    botTimer_->stop();
                    botElapsedTimer_.invalidate();
                    refresh();
                    return;
                }

                botTimer_->stop();
                const qint64 elapsedMs = botElapsedTimer_.elapsed();
                botElapsedTimer_.invalidate();
                botTimeLabel_->setText(
                    QString("Bot responded in %1 s")
                        .arg(elapsedMs / 1000.0, 0, 'f', 2));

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
    botTimer_->stop();
    botElapsedTimer_.invalidate();
    botTimeLabel_->setText("Bot response time: --");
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
    moveHistory_.clear();
    historyCursor_ = 0;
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
    case 2:
        return std::make_unique<MinimaxBot>();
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

void MainWindow::recordMove(const Move& move) {
    // A move after undo starts a new branch and discards the old redo moves.
    moveHistory_.erase(moveHistory_.begin() +
                           static_cast<std::ptrdiff_t>(historyCursor_),
                       moveHistory_.end());
    moveHistory_.push_back(move);
    historyCursor_ = moveHistory_.size();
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
    recordMove(move);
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
    botElapsedTimer_.start();
    botTimeLabel_->setText("Bot thinking: 0.0 s");
    botTimer_->start();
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
    recordMove(move);
    boardWidget_->setInteractionMode(MoveType::Pawn);
    refresh();
}

void MainWindow::undoLastMove() {
    if (historyCursor_ == 0 || isBotTurn() ||
        (gameMode_ == GameMode::HumanVsBot && botPlayer_ == PLAYER_A &&
         historyCursor_ == 1)) {
        return;
    }

    // In bot mode, return to the human's turn by undoing the bot's reply too.
    do {
        const Move move = moveHistory_[--historyCursor_];
        ::undoMove(state_, move);
    } while (gameMode_ == GameMode::HumanVsBot && historyCursor_ > 0 &&
             state_.currentPlayer == botPlayer_);

    setInteractionMode(MoveType::Pawn);
    refresh("Move undone.");
}

void MainWindow::redoMove() {
    if (historyCursor_ >= moveHistory_.size() || isBotTurn()) {
        return;
    }

    // Replay the saved bot reply as part of the same human turn when available.
    do {
        const Move move = moveHistory_[historyCursor_++];
        applyMove(state_, move);
    } while (gameMode_ == GameMode::HumanVsBot &&
             historyCursor_ < moveHistory_.size() &&
             state_.currentPlayer == botPlayer_);

    setInteractionMode(MoveType::Pawn);
    refresh("Move redone.");
}

void MainWindow::saveGame() {
    const QString fileName = QFileDialog::getSaveFileName(
        this, "Save Quoridor game", QString(),
        "Quoridor saves (*.qsave);;All files (*)");
    if (fileName.isEmpty()) {
        return;
    }
    if (moveHistory_.size() > MAX_SAVED_MOVES) {
        messageLabel_->setText("This game has too many moves to save.");
        return;
    }

    QSaveFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        messageLabel_->setText(
            QString("Could not save game: %1").arg(file.errorString()));
        return;
    }

    // Store the full move timeline and cursor so redo remains available.
    QTextStream output(&file);
    output << "QUORIDOR_SAVE 1\n"
           << (gameMode_ == GameMode::HumanVsHuman ? 0 : 1) << ' '
           << botTypeCombo_->currentIndex() << ' '
           << firstPlayerCombo_->currentIndex() << '\n'
           << static_cast<qulonglong>(historyCursor_) << ' '
           << static_cast<qulonglong>(moveHistory_.size()) << '\n';
    for (const Move& move : moveHistory_) {
        output << static_cast<int>(move.type) << ' ' << move.row << ' '
               << move.col << ' ' << move.toRow << ' ' << move.toCol << '\n';
    }
    output.flush();
    if (output.status() != QTextStream::Ok || !file.commit()) {
        messageLabel_->setText(
            QString("Could not save game: %1").arg(file.errorString()));
        return;
    }
    messageLabel_->setText("Game saved.");
}

void MainWindow::loadGame() {
    const QString fileName = QFileDialog::getOpenFileName(
        this, "Load Quoridor game", QString(),
        "Quoridor saves (*.qsave);;All files (*)");
    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        messageLabel_->setText(
            QString("Could not load game: %1").arg(file.errorString()));
        return;
    }

    QTextStream input(&file);
    QString magic;
    int version = 0;
    int modeIndex = 0;
    int botTypeIndex = 0;
    int firstPlayerIndex = 0;
    qulonglong cursor = 0;
    qulonglong moveCount = 0;
    input >> magic >> version >> modeIndex >> botTypeIndex >>
        firstPlayerIndex >> cursor >> moveCount;
    if (input.status() != QTextStream::Ok || magic != "QUORIDOR_SAVE" ||
        version != 1 || (modeIndex != 0 && modeIndex != 1) ||
        botTypeIndex < 0 || botTypeIndex > 3 ||
        firstPlayerIndex < 0 || firstPlayerIndex > 1 ||
        cursor > moveCount || moveCount > MAX_SAVED_MOVES) {
        messageLabel_->setText("The selected file is not a valid Quoridor save.");
        return;
    }

    std::vector<Move> loadedHistory;
    loadedHistory.reserve(static_cast<std::size_t>(moveCount));
    for (qulonglong i = 0; i < moveCount; ++i) {
        int type = -1;
        Move move;
        input >> type >> move.row >> move.col >> move.toRow >> move.toCol;
        if (input.status() != QTextStream::Ok || type < 0 || type > 2) {
            messageLabel_->setText("The save file contains invalid move data.");
            return;
        }
        move.type = static_cast<MoveType>(type);
        loadedHistory.push_back(move);
    }
    if (!input.readAll().trimmed().isEmpty()) {
        messageLabel_->setText("The save file contains unexpected extra data.");
        return;
    }

    // Rebuild from legal moves instead of trusting a serialized board snapshot.
    GameState replayState = makeInitialState();
    GameState loadedState = replayState;
    for (std::size_t i = 0; i < loadedHistory.size(); ++i) {
        char winner = '\0';
        const Move& move = loadedHistory[i];
        if (isGameOver(replayState, winner) ||
            !isLegalMove(replayState, move)) {
            messageLabel_->setText("The save file contains an illegal move history.");
            return;
        }
        applyMove(replayState, move);
        if (i + 1 == static_cast<std::size_t>(cursor)) {
            loadedState = replayState;
        }
    }

    ++gameGeneration_;
    botTimer_->stop();
    botElapsedTimer_.invalidate();
    botTimeLabel_->setText("Bot response time: --");
    {
        const QSignalBlocker modeBlocker(modeCombo_);
        const QSignalBlocker botBlocker(botTypeCombo_);
        const QSignalBlocker firstPlayerBlocker(firstPlayerCombo_);
        modeCombo_->setCurrentIndex(modeIndex);
        botTypeCombo_->setCurrentIndex(botTypeIndex);
        firstPlayerCombo_->setCurrentIndex(firstPlayerIndex);
    }
    gameMode_ = modeIndex == 0 ? GameMode::HumanVsHuman
                               : GameMode::HumanVsBot;
    botPlayer_ = gameMode_ == GameMode::HumanVsBot
        ? (firstPlayerIndex == 0 ? PLAYER_B : PLAYER_A)
        : '\0';
    bot_ = gameMode_ == GameMode::HumanVsBot ? makeSelectedBot() : nullptr;
    state_ = std::move(loadedState);
    moveHistory_ = std::move(loadedHistory);
    historyCursor_ = static_cast<std::size_t>(cursor);
    setInteractionMode(MoveType::Pawn);
    updateModeControls();
    refresh("Game loaded.");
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
    const bool canUndo = historyCursor_ > 0 &&
        (gameOver || !botTurn) &&
        !(gameMode_ == GameMode::HumanVsBot && botPlayer_ == PLAYER_A &&
          historyCursor_ == 1);
    undoButton_->setEnabled(canUndo);
    redoButton_->setEnabled(!gameOver && !botTurn &&
                            historyCursor_ < moveHistory_.size());

    if (!gameOver && botTurn && !botMoveScheduled_) {
        botMoveScheduled_ = true;
        QTimer::singleShot(0, this, [this] {
            playBotMove();
        });
    }
}
