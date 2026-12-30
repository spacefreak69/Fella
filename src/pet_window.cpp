#include "pet_window.h"

#include "config.h"

#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPainter>

#ifdef Q_OS_WIN
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <QDebug>

#include <cstdint>

namespace fella {

PetWindow::PetWindow(const Assets& assets, bool alwaysOnTop)
    : QWidget(nullptr),
      assets_(&assets),
      state_(BASE_STATES.first()),
      alwaysOnTop_(alwaysOnTop),
      pixmap_(assets.pixmap(state_)) {
    setWindowTitle(APP_NAME);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setFocusPolicy(Qt::NoFocus);
    setWindowFlags(flags());
    setFixedSize(pixmap_.size());
}

Qt::WindowFlags PetWindow::flags() const {
    Qt::WindowFlags result = Qt::FramelessWindowHint | Qt::Tool | Qt::WindowDoesNotAcceptFocus;
    if (alwaysOnTop_ || overlay_) {
        result |= Qt::WindowStaysOnTopHint;
    }
    if (overlay_) {
        result |= Qt::WindowTransparentForInput;
    }
    return result;
}

void PetWindow::setState(const QString& state) {
    const QPixmap next = assets_->pixmap(state);
    state_ = state;
    if (next.size() != size()) {
        setFixedSize(next.size());
    }
    pixmap_ = next;
    update();
}

void PetWindow::refreshAssets() {
    pixmap_ = assets_->pixmap(state_);
    setFixedSize(pixmap_.size());
    update();
}

void PetWindow::setAlwaysOnTop(bool onTop) {
    if (onTop == alwaysOnTop_) {
        return;
    }
    alwaysOnTop_ = onTop;
    if (overlay_) {
        applyWin32Flags();
        return;
    }
    setWindowFlags(flags());
    show();
    applyWin32Flags();
}

void PetWindow::setOverlayMode(bool enabled) {
    if (enabled == overlay_) {
        return;
    }
    overlay_ = enabled;
    setAttribute(Qt::WA_TransparentForMouseEvents, enabled);
    setWindowFlags(flags());
    show();
    applyWin32Flags();
    if (enabled) {
        ensureOnTop();
    }
}

void PetWindow::ensureOnTop() {
#ifdef Q_OS_WIN
    if (!overlay_) {
        return;
    }
    HWND hwnd = reinterpret_cast<HWND>(winId());
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
#endif
}

void PetWindow::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawPixmap(0, 0, pixmap_);
}

void PetWindow::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    applyWin32Flags();
}

void PetWindow::contextMenuEvent(QContextMenuEvent* event) {
    if (overlay_) {
        event->ignore();
        return;
    }
    QWidget::contextMenuEvent(event);
}

void PetWindow::mousePressEvent(QMouseEvent* event) {
    if (overlay_) {
        event->ignore();
        return;
    }
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    pressGlobal_ = event->globalPosition().toPoint();
    dragWindowOrigin_ = pos();
    dragAnchor_ = *pressGlobal_ - dragWindowOrigin_;
    dragging_ = false;
    event->accept();
}

void PetWindow::mouseMoveEvent(QMouseEvent* event) {
    if (overlay_) {
        event->ignore();
        return;
    }
    if (!pressGlobal_.has_value() || !dragAnchor_.has_value()) {
        return;
    }
    if (!(event->buttons() & Qt::LeftButton)) {
        return;
    }
    const QPoint current = event->globalPosition().toPoint();
    if (!dragging_) {
        if ((current - *pressGlobal_).manhattanLength() < DRAG_THRESHOLD_PX) {
            return;
        }
        dragging_ = true;
        emit dragStarted();
    }
    move(current - *dragAnchor_);
    event->accept();
}

void PetWindow::mouseReleaseEvent(QMouseEvent* event) {
    if (overlay_) {
        event->ignore();
        return;
    }
    if (event->button() != Qt::LeftButton || !pressGlobal_.has_value()) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    const bool wasDragging = dragging_;
    pressGlobal_ = std::nullopt;
    dragAnchor_ = std::nullopt;
    dragging_ = false;
    if (wasDragging) {
        emit dragFinished();
    } else {
        emit clicked();
    }
    event->accept();
}

void PetWindow::applyWin32Flags() {
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    LONG_PTR updated = style | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    if (overlay_) {
        updated |= WS_EX_TRANSPARENT;
    } else {
        updated &= ~WS_EX_TRANSPARENT;
    }
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, updated);
#else
    Q_UNUSED(overlay_);
#endif
}

}  // namespace fella
