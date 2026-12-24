#include "BoardWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QString>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
QColor cellColor(int row, int col) {
    return (row + col) % 2 == 0 ? QColor("#ead7b7") : QColor("#f4e8d4");
}
}

BoardWidget::BoardWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(520, 520);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
}

void BoardWidget::setGameState(const GameState& state,
                               const vector<pair<Move, int>>& legalMoves) {
    state_ = state;
    legalMoves_ = legalMoves;
    update();
}

void BoardWidget::setInteractionMode(MoveType mode) {
    interactionMode_ = mode;
    update();
}

void BoardWidget::setMoveSelectedCallback(
    std::function<void(const Move&)> callback) {
    moveSelectedCallback_ = std::move(callback);
}

void BoardWidget::setInvalidSelectionCallback(std::function<void()> callback) {
    invalidSelectionCallback_ = std::move(callback);
}

QRectF BoardWidget::boardRect() const {
    const qreal side = std::max<qreal>(
        0, std::min(width() - 64, height() - 64));
    return QRectF((width() - side) / 2, (height() - side) / 2, side, side);
}

bool BoardWidget::cellAt(const QPoint& point, int& row, int& col) const {
    const QRectF board = boardRect();
    if (board.width() <= 0 || !board.contains(point)) {
        return false;
    }

    const qreal cellSize = board.width() / CELL_COUNT;
    row = std::clamp(static_cast<int>((point.y() - board.top()) / cellSize),
                     0, CELL_COUNT - 1);
    col = std::clamp(static_cast<int>((point.x() - board.left()) / cellSize),
                     0, CELL_COUNT - 1);
    return true;
}

void BoardWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor("#f5f2eb"));

    const QRectF board = boardRect();
    if (board.width() <= 0 ||
        state_.board.size() != BOARD_SIZE * BOARD_SIZE) {
        return;
    }
    const qreal cellSize = board.width() / CELL_COUNT;

    painter.setPen(Qt::NoPen);
    for (int row = 0; row < CELL_COUNT; ++row) {
        for (int col = 0; col < CELL_COUNT; ++col) {
            painter.setBrush(cellColor(row, col));
            painter.drawRect(QRectF(board.left() + col * cellSize,
                                    board.top() + row * cellSize,
                                    cellSize, cellSize));
        }
    }

    painter.setPen(QPen(QColor("#795f43"), 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(board);
    for (int cell = 1; cell < CELL_COUNT; ++cell) {
        const qreal offset = cell * cellSize;
        painter.drawLine(QPointF(board.left() + offset, board.top()),
                         QPointF(board.left() + offset, board.bottom()));
        painter.drawLine(QPointF(board.left(), board.top() + offset),
                         QPointF(board.right(), board.top() + offset));
    }

    if (interactionMode_ == MoveType::Pawn) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(48, 150, 88, 125));
        for (const auto& scoredMove : legalMoves_) {
            const Move& move = scoredMove.first;
            if (move.type != MoveType::Pawn) {
                continue;
            }
            const QPointF center(
                board.left() + (move.toCol / 2 + 0.5) * cellSize,
                board.top() + (move.toRow / 2 + 0.5) * cellSize);
            painter.drawEllipse(center, cellSize * 0.22, cellSize * 0.22);
        }
    } else {
        painter.setPen(QPen(QColor(35, 155, 91, 150),
                            std::max<qreal>(5, cellSize * 0.14),
                            Qt::SolidLine, Qt::RoundCap));
        for (const auto& scoredMove : legalMoves_) {
            const Move& move = scoredMove.first;
            if (move.type != interactionMode_) {
                continue;
            }

            const int anchorRow = move.row / 2;
            const int anchorCol = move.col / 2;
            if (move.type == MoveType::HorizontalWall) {
                const qreal y = board.top() + (anchorRow + 1) * cellSize;
                const qreal x1 = board.left() + anchorCol * cellSize;
                painter.drawLine(QPointF(x1, y),
                                 QPointF(x1 + 2 * cellSize, y));
            } else {
                const qreal x = board.left() + (anchorCol + 1) * cellSize;
                const qreal y1 = board.top() + anchorRow * cellSize;
                painter.drawLine(QPointF(x, y1),
                                 QPointF(x, y1 + 2 * cellSize));
            }
        }
    }

    const auto boardAt = [this](int row, int col) {
        return state_.board[row * BOARD_SIZE + col];
    };
    painter.setPen(QPen(QColor("#5a3924"),
                        std::max<qreal>(9, cellSize * 0.2),
                        Qt::SolidLine, Qt::RoundCap));
    for (int row = 1; row < BOARD_SIZE - 1; row += 2) {
        for (int col = 1; col < BOARD_SIZE - 1; col += 2) {
            if (boardAt(row, col) != WALL) {
                continue;
            }
            const int anchorRow = row / 2;
            const int anchorCol = col / 2;
            if (boardAt(row, col - 1) == WALL &&
                boardAt(row, col + 1) == WALL) {
                const qreal y = board.top() + (anchorRow + 1) * cellSize;
                const qreal x1 = board.left() + anchorCol * cellSize;
                painter.drawLine(QPointF(x1, y),
                                 QPointF(x1 + 2 * cellSize, y));
            } else if (boardAt(row - 1, col) == WALL &&
                       boardAt(row + 1, col) == WALL) {
                const qreal x = board.left() + (anchorCol + 1) * cellSize;
                const qreal y1 = board.top() + anchorRow * cellSize;
                painter.drawLine(QPointF(x, y1),
                                 QPointF(x, y1 + 2 * cellSize));
            }
        }
    }

    const auto drawPawn = [&](const PlayerPosition& position, const QColor& color,
                              const QString& label) {
        const QPointF center(
            board.left() + (position.col / 2 + 0.5) * cellSize,
            board.top() + (position.row / 2 + 0.5) * cellSize);
        painter.setPen(QPen(Qt::white, 2));
        painter.setBrush(color);
        painter.drawEllipse(center, cellSize * 0.36, cellSize * 0.36);
        painter.setPen(Qt::white);
        painter.drawText(QRectF(center.x() - cellSize * 0.3,
                                center.y() - cellSize * 0.3,
                                cellSize * 0.6, cellSize * 0.6),
                         Qt::AlignCenter, label);
    };
    drawPawn(state_.playerAPosition, QColor("#3267a8"), QStringLiteral("A"));
    drawPawn(state_.playerBPosition, QColor("#b44b43"), QStringLiteral("B"));

    painter.setPen(QColor("#5c5145"));
    for (int cell = 0; cell < CELL_COUNT; ++cell) {
        const QString label = QString::number(cell);
        painter.drawText(QRectF(board.left() + cell * cellSize,
                                board.top() - 24, cellSize, 20),
                         Qt::AlignCenter, label);
        painter.drawText(QRectF(board.left() - 26,
                                board.top() + cell * cellSize,
                                20, cellSize),
                         Qt::AlignCenter, label);
    }
}

void BoardWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    int cellRow = 0;
    int cellCol = 0;
    Move selectedMove;
    bool foundMove = false;
    if (interactionMode_ == MoveType::Pawn) {
        if (!cellAt(event->position().toPoint(), cellRow, cellCol)) {
            return;
        }
    } else {
        const QRectF board = boardRect();
        if (!board.contains(event->position())) {
            return;
        }
        const qreal cellSize = board.width() / CELL_COUNT;
        const QPointF point = event->position();

        const auto distanceToSegment = [](const QPointF& point,
                                          const QPointF& start,
                                          const QPointF& end) {
            const QPointF segment = end - start;
            const qreal lengthSquared =
                segment.x() * segment.x() + segment.y() * segment.y();
            if (lengthSquared <= 0) {
                return std::hypot(point.x() - start.x(),
                                  point.y() - start.y());
            }
            const qreal projected =
                ((point.x() - start.x()) * segment.x() +
                 (point.y() - start.y()) * segment.y()) /
                lengthSquared;
            const qreal t = std::clamp(projected, 0.0, 1.0);
            const QPointF closest(start.x() + t * segment.x(),
                                  start.y() + t * segment.y());
            return std::hypot(point.x() - closest.x(),
                              point.y() - closest.y());
        };

        qreal closestDistance = std::numeric_limits<qreal>::max();
        Move closestMove;
        bool foundWall = false;
        const qreal wallHitRadius = std::max<qreal>(12, cellSize * 0.28);
        for (const auto& scoredMove : legalMoves_) {
            const Move& move = scoredMove.first;
            if (move.type != interactionMode_) {
                continue;
            }

            const int anchorRow = move.row / 2;
            const int anchorCol = move.col / 2;
            QPointF start;
            QPointF end;
            if (move.type == MoveType::HorizontalWall) {
                const qreal y = board.top() + (anchorRow + 1) * cellSize;
                const qreal x1 = board.left() + anchorCol * cellSize;
                start = QPointF(x1, y);
                end = QPointF(x1 + 2 * cellSize, y);
            } else if (move.type == MoveType::VerticalWall) {
                const qreal x = board.left() + (anchorCol + 1) * cellSize;
                const qreal y1 = board.top() + anchorRow * cellSize;
                start = QPointF(x, y1);
                end = QPointF(x, y1 + 2 * cellSize);
            } else {
                continue;
            }

            const qreal distance = distanceToSegment(point, start, end);
            if (distance < closestDistance) {
                closestDistance = distance;
                closestMove = move;
                foundWall = true;
            }
        }
        if (foundWall && closestDistance <= wallHitRadius) {
            selectedMove = closestMove;
            foundMove = true;
        }
    }

    if (interactionMode_ == MoveType::Pawn) {
        const int toRow = cellRow * 2;
        const int toCol = cellCol * 2;
        for (const auto& scoredMove : legalMoves_) {
            const Move& move = scoredMove.first;
            if (move.type == MoveType::Pawn &&
                move.toRow == toRow && move.toCol == toCol) {
                selectedMove = move;
                foundMove = true;
                break;
            }
        }
    }

    if (foundMove && moveSelectedCallback_) {
        moveSelectedCallback_(selectedMove);
    } else if (invalidSelectionCallback_) {
        invalidSelectionCallback_();
    }
}
