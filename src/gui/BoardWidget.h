#pragma once

#include "quoridor/QuoridorHelpers.h"

#include <QRectF>
#include <QWidget>

#include <functional>
#include <utility>
#include <vector>

class QMouseEvent;
class QPaintEvent;

class BoardWidget final : public QWidget {
public:
    explicit BoardWidget(QWidget* parent = nullptr);

    void setGameState(const GameState& state,
                      const vector<pair<Move, int>>& legalMoves);
    void setInteractionMode(MoveType mode);
    void setMoveSelectedCallback(std::function<void(const Move&)> callback);
    void setInvalidSelectionCallback(std::function<void()> callback);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    QRectF boardRect() const;
    bool cellAt(const QPoint& point, int& row, int& col) const;

    GameState state_;
    vector<pair<Move, int>> legalMoves_;
    MoveType interactionMode_ = MoveType::Pawn;
    std::function<void(const Move&)> moveSelectedCallback_;
    std::function<void()> invalidSelectionCallback_;
};
