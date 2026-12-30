#pragma once

#include <QPoint>
#include <QWidget>

#include <optional>

#include "assets.h"

namespace fella {

inline constexpr int DRAG_THRESHOLD_PX = 4;

class PetWindow : public QWidget {
    Q_OBJECT

public:
    explicit PetWindow(const Assets& assets, bool alwaysOnTop = true);

    QString state() const { return state_; }
    bool overlayMode() const { return overlay_; }
    bool isDragging() const { return dragging_; }

public slots:
    void setState(const QString& state);
    void refreshAssets();
    void setAlwaysOnTop(bool onTop);
    void setOverlayMode(bool enabled);
    void ensureOnTop();

signals:
    void clicked();
    void dragStarted();
    void dragFinished();

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    Qt::WindowFlags flags() const;
    void applyWin32Flags();

    const Assets* assets_;
    QString state_;
    bool alwaysOnTop_;
    QPixmap pixmap_;
    bool overlay_ = false;

    std::optional<QPoint> dragAnchor_;
    QPoint dragWindowOrigin_;
    std::optional<QPoint> pressGlobal_;
    bool dragging_ = false;
};

}  // namespace fella
