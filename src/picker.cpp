/* -*- Mode: C++; indent-tabs-mode: nil; tab-width: 4 -*-
 * -*- coding: utf-8 -*-
 *
 * Copyright (C) 2011 ~ 2018 Deepin, Inc.
 *               2011 ~ 2018 Wang Yong
 *
 * Author:     Wang Yong <wangyong@deepin.com>
 * Maintainer: Wang Yong <wangyong@deepin.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "picker.h"
#include "animation.h"
#include "settings.h"
#include "utils.h"
#include "colormenu.h"
#include <QPainter>
#include <QBitmap>
#include <QPixmap>
#include <QMenu>
#include <QAction>
#include <QClipboard>
#include <QStyleFactory>
#include <QScreen>
#include <QApplication>
// #include <QDesktopWidget>
#include <QDebug>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QGuiApplication>
#include <QWindow>
#include <QtMath>

Picker::Picker(bool launchByDBus)
{
    // Init app id.
    isLaunchByDBus = launchByDBus;
    isWayland = QGuiApplication::platformName().startsWith(QStringLiteral("wayland"));
    
    // Init window flags.
    Qt::WindowFlags flags = Qt::WindowStaysOnTopHint | Qt::FramelessWindowHint | Qt::Tool;
    if (!isWayland) {
        flags |= Qt::X11BypassWindowManagerHint;
    }
    setWindowFlags(flags);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    // Init attributes.
    blockHeight = 20;
    blockWidth = 20;
    displayCursorDot = false;
    height = 220;
    screenshotSize = 11;
    width = 220;
    windowHeight = 236;
    windowWidth = 236;

    shadowPixmap = QPixmap(Utils::getQrcPath("shadow.png"));

    // Init update screenshot timer.
    updateScreenshotTimer = new QTimer(this);
    updateScreenshotTimer->setSingleShot(true);
    updateScreenshotTimer->setTimerType(Qt::PreciseTimer);
    connect(updateScreenshotTimer, SIGNAL(timeout()), this, SLOT(updateScreenshot()));

    if (isWayland) {
        QScreen *screen = QApplication::primaryScreen();
        if (screen) {
            resize(screen->geometry().size());
            move(screen->geometry().topLeft());
            cursorX = screen->geometry().center().x();
            cursorY = screen->geometry().center().y();
        }
    }else{
        screenPixmap = QApplication::primaryScreen()->grabWindow(0);
        resize(screenPixmap.size());
        move(0, 0);
    }

}

Picker::~Picker()
{
    if (isWayland) {
        restoreSystemCursor();
        delete animation;
        delete menu;
    }else{
        animation->deleteLater();
        menu->deleteLater();
        updateScreenshotTimer->deleteLater();
    }
}

void Picker::paintEvent(QPaintEvent *)
{
    if (!isWayland || screenPixmap.isNull()) {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);

    // Colors are picked from the capture taken at startup, so show that capture
    // instead of the live screen: anything that scrolls or animates afterwards
    // would otherwise no longer match the magnifier.
    const QSize backgroundSize = (QSizeF(size()) * devicePixelRatioF()).toSize();
    if (backgroundPixmap.size() != backgroundSize) {
        backgroundPixmap = screenPixmap.scaled(backgroundSize);
    }
    backgroundPixmap.setDevicePixelRatio(devicePixelRatioF());
    painter.drawPixmap(0, 0, backgroundPixmap);

    if (magnifierPixmap.isNull()) {
        return;
    }

    // Snap to device pixels, otherwise the magnifier jitters by a pixel with
    // fractional scales.
    const qreal scale = devicePixelRatioF();
    const QPointF topLeft = magnifierRect().topLeft();
    painter.drawPixmap(QPointF(qRound(topLeft.x() * scale) / scale,
                               qRound(topLeft.y() * scale) / scale),
                       magnifierPixmap);
}

QRect Picker::magnifierRect() const
{
    const QPoint center = mapFromGlobal(magnifierPosition);
    return QRect(center.x() - windowWidth / 2, center.y() - windowHeight / 2,
                 windowWidth, windowHeight);
}

QPoint Picker::screenPixelAt(int x, int y) const
{
    const QRect geometry = QApplication::primaryScreen()->geometry();
    const qreal scaleX = qreal(screenPixmap.width()) / geometry.width();
    const qreal scaleY = qreal(screenPixmap.height()) / geometry.height();
    return QPoint(qBound(0, qFloor((x - geometry.left()) * scaleX), screenPixmap.width() - 1),
                  qBound(0, qFloor((y - geometry.top()) * scaleY), screenPixmap.height() - 1));
}

QPoint Picker::globalPixel(const QPointF &position) const
{
    // Positions are fractional: round down to get the pixel under the pointer,
    // rounding to nearest would hit the next one half of the time.
    const QPointF global = mapToGlobal(position);
    return QPoint(qFloor(global.x()), qFloor(global.y()));
}

void Picker::handleMouseMove(int x, int y)
{
    if (isWayland) {
        cursorX = x;
        cursorY = y;

        // Throttle to the refresh rate rather than restarting the timer: a high
        // polling rate mouse would otherwise postpone the update until it stops.
        if (!updateScreenshotTimer->isActive()) {
            const QScreen *screen = QApplication::primaryScreen();
            const qreal refreshRate = screen ? screen->refreshRate() : 0;
            const qint64 interval = qFloor(1000 / (refreshRate > 0 ? refreshRate : 60));
            const qint64 elapsed = lastUpdateTime.isValid() ? lastUpdateTime.elapsed() : interval;
            updateScreenshotTimer->start(int(qMax<qint64>(0, interval - elapsed)));
        }
        return;
    }

    if (updateScreenshotTimer->isActive()) {
        updateScreenshotTimer->stop();
    }
    updateScreenshotTimer->start(5);
}

void Picker::updateScreenshot()
{
    if (!displayCursorDot && isVisible()) {
        QScreen *screen = QApplication::primaryScreen();
        if (isWayland) {
            if (!screen || screenPixmap.isNull()) {
                return;
            }
        }else{
            cursorX = QCursor::pos().x();
            cursorY = QCursor::pos().y();
        }

        // Need add offset to make drop shadow's position correctly.
        int offsetX = (windowWidth - width) / 2;
        int offsetY = (windowHeight - height) / 2;

        QPixmap cursorPixmap; 

        if (isWayland) {
            // Get image under cursor.
            const qreal devicePixelRatio = screen->devicePixelRatio();
            const QPoint pixel = screenPixelAt(cursorX, cursorY);
            const int sourceWidth = screenshotSize;
            const int sourceHeight = screenshotSize;
            const QRect source(pixel.x() - sourceWidth / 2, pixel.y() - sourceHeight / 2,
                           sourceWidth, sourceHeight);
            screenshotPixmap = QPixmap::fromImage(screenPixmap.toImage().copy(source));
            screenshotPixmap = screenshotPixmap.scaled(qRound(width * devicePixelRatio),
                                                   qRound(height * devicePixelRatio),
                                                   Qt::KeepAspectRatio,
                                                   Qt::FastTransformation);
            screenshotPixmap.setDevicePixelRatio(devicePixelRatio);

            // Smooth scaling is expensive, only redo it when the scale changes.
            if (scaledShadowPixmap.isNull() ||
                scaledShadowPixmap.devicePixelRatio() != devicePixelRatio) {
                scaledShadowPixmap = shadowPixmap.scaled(
                    qRound(windowWidth * devicePixelRatio),
                    qRound(windowHeight * devicePixelRatio),
                    Qt::IgnoreAspectRatio,
                    Qt::SmoothTransformation);
                scaledShadowPixmap.setDevicePixelRatio(devicePixelRatio);
            }
            cursorPixmap = scaledShadowPixmap;
        }else{
            qreal devicePixelRatio = qApp->devicePixelRatio();
            int size = screenshotSize / devicePixelRatio;
            screenshotPixmap = QApplication::primaryScreen()->grabWindow(
                0,
                cursorX - size / 2,
                cursorY - size / 2,
                size,
                size).scaled(width * devicePixelRatio, height * devicePixelRatio);

            // Clip screenshot pixmap to circle.
            // NOTE: need copy pixmap here, otherwise we will got bad circle.
            cursorPixmap = shadowPixmap;
        }

        QPainter painter(&cursorPixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);

        painter.save();
        QPainterPath circlePath;
        circlePath.addEllipse(2 + offsetX, 2 + offsetY, width - 4, height - 4);
        painter.setClipPath(circlePath);

        if (isWayland) {
            painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        }

        painter.drawPixmap(1 + offsetX, 1 + offsetY, screenshotPixmap);
        painter.restore();

        // Draw circle bound.
        int outsidePenWidth = 1;
        QPen outsidePen("#000000");
        outsidePen.setWidth(outsidePenWidth);
        painter.setOpacity(0.05);
        painter.setPen(outsidePen);
        painter.drawEllipse(1 + offsetX, 1 + offsetY, width - 2, height - 2);

        int insidePenWidth = 4;
        QPen insidePen("#ffffff");
        insidePen.setWidth(insidePenWidth);
        painter.setOpacity(0.5);
        painter.setPen(insidePen);
        painter.drawEllipse(3 + offsetX, 3 + offsetY, width - 6, height - 6);

        // Draw focus block.
        painter.setOpacity(1);
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.setOpacity(0.2);
        painter.setPen("#000000");
        painter.drawRect(QRect(width / 2 - blockWidth / 2 + offsetX, height / 2 - blockHeight / 2 + offsetY, blockWidth, blockHeight));
        painter.setOpacity(1);
        painter.setPen("#ffffff");
        painter.drawRect(QRect(width / 2 - blockWidth / 2 + 1 + offsetX, height / 2 - blockHeight / 2 + 1 + offsetY, blockWidth - 2, blockHeight - 2));

        if (isWayland) {
            // Only repaint what the magnifier leaves and enters. Repainting this
            // fullscreen surface entirely on every motion is far too slow. The
            // margin covers rounding with fractional scales.
            QRegion dirty(magnifierRect().adjusted(-2, -2, 2, 2));
            magnifierPixmap = cursorPixmap;
            magnifierPosition = QPoint(cursorX, cursorY);
            dirty += magnifierRect().adjusted(-2, -2, 2, 2);
            hideSystemCursor();
            update(dirty);
            lastUpdateTime.start();
        } else {
            // A widget-local cursor avoids leaking one application override
            // cursor per motion event.
            QApplication::setOverrideCursor(QCursor(cursorPixmap));
        }
    }
}

void Picker::handleLeftButtonPress(int x, int y)
{
    if (!displayCursorDot && isVisible()) {
        // Rest cursor and hide window.
        // NOTE: Don't call hide() at here, let process die,
        // Otherwise mouse event will pass to application window under picker.

        if (!isWayland) {
            QApplication::setOverrideCursor(Qt::ArrowCursor);
        }else{
            restoreSystemCursor();
            unsetCursor();
        }

        // Rest color type to hex if config file not exist.
        Settings settings;

        // Emit copyColor signal to copy color to system clipboard.
        cursorColor = getColorAtCursor(x, y);
        copyColor(cursorColor, settings.getOption("color_type", "HEX").toString());
        
        // Send colorPicked signal when call by DBus and no empty appid.
        if (isLaunchByDBus && appid != "") {
            colorPicked(appid, Utils::colorToHex(cursorColor));
        }
    }
}

void Picker::handleRightButtonRelease(int x, int y)
{
    if (!displayCursorDot && isVisible()) {
        // Set displayCursorDot flag when click right button.
        displayCursorDot = true;

        cursorColor = getColorAtCursor(x, y);

        // Popup color menu window.
        qreal devicePixelRatio = qApp->devicePixelRatio();
        
        if (isWayland) {
            menu = new ColorMenu(
                x - blockWidth / 2,
                y - blockHeight / 2,
                blockWidth,
                cursorColor,
                this);
        }else{
            menu = new ColorMenu(
                x / devicePixelRatio - blockWidth / 2,
                y / devicePixelRatio - blockHeight / 2,
                blockWidth,
                cursorColor);
        }

        connect(menu, &ColorMenu::copyColor, this, &Picker::copyColor, Qt::QueuedConnection);
        connect(menu, &ColorMenu::exit, this, &Picker::exit, Qt::QueuedConnection);
        menu->show();
        menu->setFocus();       // set focus to monitor 'aboutToHide' signal of color menu

        if (QGuiApplication::platformName().startsWith(QStringLiteral("wayland"))) {
            // Wayland does not allow arbitrary positioning of normal toplevel
            // windows. ColorMenu is a transient popup here, and the X11-only
            // free-floating animation is skipped.
            restoreSystemCursor();
            unsetCursor();
            menu->showMenu();
            return;
        }

        // Display animation before poup color menu.
        if (isWayland) {
            animation = new Animation(x, y, screenshotPixmap, cursorColor);
        }else{
            animation = new Animation(x / devicePixelRatio, y / devicePixelRatio, screenshotPixmap, cursorColor);
        }

        connect(animation, &Animation::finish, this, &Picker::popupColorMenu, Qt::QueuedConnection);

        // Rest cursor to default cursor.
        if (isWayland) {
            restoreSystemCursor();
            unsetCursor();
        }else{
            QApplication::setOverrideCursor(Qt::ArrowCursor);
        }

        // Show animation after rest cursor to avoid flash screen.
        animation->show();
    }
}

QColor Picker::getColorAtCursor(int x, int y)
{
    if (isWayland) {
        QScreen *screen = QApplication::primaryScreen();
        if (!screen || screenPixmap.isNull()) {
            return QColor();
        }

        return QColor(screenPixmap.toImage().pixel(screenPixelAt(x, y)));
    }else{
        screenPixmap = QApplication::primaryScreen()->grabWindow(0);
        return QColor(screenPixmap.copy(x, y, 1, 1).toImage().pixel(0, 0));
    }
}

void Picker::popupColorMenu()
{
    // Hide picker main window and popup color menu.
    // NOTE: Don't call hide() at here, let process die,
    // Otherwise mouse event will pass to application window under picker.
    menu->showMenu();
}

void Picker::StartPick(QString id)
{
    // Update app id.
    appid = id;
    displayCursorDot = false;
    
    QScreen *screen = QApplication::primaryScreen();
    if (!screen) {
        emit exit();
        return;
    }

    // Pin the future Wayland surface to the same output that is captured.
    winId();
    if (windowHandle()) {
        windowHandle()->setScreen(screen);
    }

    // Capture before showing the picker so the picker surface is excluded.
    QImage image;
    if (isWayland && waylandCapture.captureOutput(screen, &image)) {
        screenPixmap = QPixmap::fromImage(image);
        screenPixmap.setDevicePixelRatio(screen->devicePixelRatio());
    } else {
        screenPixmap = screen->grabWindow(0);
    }
    backgroundPixmap = QPixmap();
    if (screenPixmap.isNull()) {
        qWarning() << "Unable to capture the screen";
        emit exit();
        return;
    }

    resize(screen->geometry().size());
    move(screen->geometry().topLeft());
    if (isWayland) {
        showFullScreen();
    } else {
        show();
    }
    activateWindow();
    setFocus(Qt::ActiveWindowFocusReason);
    if (isWayland) {
        hideSystemCursor();
        qDebug() << "Picker surface geometry" << geometry() << frameGeometry()
                 << "origin" << mapToGlobal(QPoint(0, 0))
                 << "screen" << screen->geometry()
                 << "available" << screen->availableGeometry();
    }

    // Update screenshot when start.
    updateScreenshot();
}

void Picker::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint point = globalPixel(event->position());
    handleMouseMove(point.x(), point.y());
    event->accept();
}

void Picker::mousePressEvent(QMouseEvent *event)
{
    const QPoint point = globalPixel(event->position());
    if (event->button() == Qt::LeftButton) {
        handleLeftButtonPress(point.x(), point.y());
    }
    event->accept();
}

void Picker::mouseReleaseEvent(QMouseEvent *event)
{
    const QPoint point = globalPixel(event->position());
    if (event->button() == Qt::RightButton) {
        handleRightButtonRelease(point.x(), point.y());
    }
    event->accept();
}

void Picker::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        emit exit();
    }
    event->accept();
}

void Picker::enterEvent(QEnterEvent *event)
{
    if (isWayland) {
        hideSystemCursor();
        const QPoint point = globalPixel(event->position());
        handleMouseMove(point.x(), point.y());
    }
    QWidget::enterEvent(event);
}

void Picker::hideSystemCursor()
{
    if (!isWayland) {
        return;
    }

    if (hasCursorOverride) {
        // flakewm resets the cursor to the default arrow whenever any window is
        // mapped or restacked, without a new enter event to tell us about it, so
        // keep requesting a hidden cursor. Qt drops requests that do not change
        // the cursor: alternate between two invisible ones to get them through.
        if (transparentCursor.shape() != Qt::BitmapCursor) {
            QPixmap pixmap(1, 1);
            pixmap.fill(Qt::transparent);
            transparentCursor = QCursor(pixmap, 0, 0);
        }
        const bool isBlank = QApplication::overrideCursor()->shape() == Qt::BlankCursor;
        QApplication::changeOverrideCursor(isBlank ? transparentCursor : QCursor(Qt::BlankCursor));
    } else {
        QApplication::setOverrideCursor(Qt::BlankCursor);
        hasCursorOverride = true;
    }
}

void Picker::restoreSystemCursor()
{
    if (hasCursorOverride) {
        QApplication::restoreOverrideCursor();
        hasCursorOverride = false;
    }
}
