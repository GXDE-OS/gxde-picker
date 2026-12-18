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
#include "settings.h"
#include "utils.h"

#include <QDebug>
#include <QGuiApplication>
#include <QPixmap>
#include <QQuickWindow>
#include <QScreen>
#include <QtMath>

Picker::Picker(bool launchByDBus, QObject *parent)
    : QObject(parent)
    , m_launchByDBus(launchByDBus)
    , m_wayland(QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
{
}

Picker::~Picker()
{
    restoreCursor();
}

void Picker::setWindow(QQuickWindow *window)
{
    m_window = window;
}

QString Picker::screenSource() const
{
    return m_screenImage.isNull() ? QString()
                                  : QStringLiteral("image://screen/%1").arg(m_generation);
}

QString Picker::colorType() const
{
    return Settings().getOption("color_type", "HEX").toString();
}

QPoint Picker::pixelAt(qreal x, qreal y) const
{
    if (m_screenImage.isNull() || !m_window) {
        return QPoint();
    }

    // The window covers the captured screen, so its size maps to the capture.
    // Positions are fractional: round down to get the pixel under the pointer,
    // rounding to nearest would hit the next one half of the time.
    const qreal scaleX = qreal(m_screenImage.width()) / qMax(1, m_window->width());
    const qreal scaleY = qreal(m_screenImage.height()) / qMax(1, m_window->height());
    return QPoint(qBound(0, qFloor(x * scaleX), m_screenImage.width() - 1),
                  qBound(0, qFloor(y * scaleY), m_screenImage.height() - 1));
}

QColor Picker::colorAt(const QPoint &pixel) const
{
    if (!m_screenImage.valid(pixel)) {
        return QColor();
    }
    return QColor(m_screenImage.pixel(pixel));
}

QPointF Picker::initialCursorPosition() const
{
    if (!m_window) {
        return QPointF();
    }

    // Wayland clients do not know where the pointer is until it enters them.
    if (!m_wayland) {
        const QPoint position = m_window->mapFromGlobal(QCursor::pos());
        if (QRect(QPoint(), m_window->size()).contains(position)) {
            return position;
        }
    }
    return QPointF(m_window->width() / 2.0, m_window->height() / 2.0);
}

void Picker::pick(const QPoint &pixel)
{
    pickAs(pixel, colorType());
}

void Picker::pickAs(const QPoint &pixel, const QString &colorType)
{
    restoreCursor();

    const QColor color = colorAt(pixel);
    emit copyColor(color, colorType);

    // Send colorPicked signal when called by DBus with an app id.
    if (m_launchByDBus && !m_appid.isEmpty()) {
        emit colorPicked(m_appid, Utils::colorToHex(color));
    }
}

void Picker::cancel()
{
    restoreCursor();
    emit exit();
}

void Picker::StartPick(QString appid)
{
    m_appid = appid;

    QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen || !m_window) {
        emit exit();
        return;
    }

    // Pin the window to the same output that is captured.
    m_window->setScreen(screen);

    // Capture before showing the picker, so that the picker is not in it.
    QImage image;
    if (m_wayland && m_waylandCapture.captureOutput(screen, &image)) {
        image.setDevicePixelRatio(screen->devicePixelRatio());
    } else {
        image = screen->grabWindow(0).toImage();
    }
    if (image.isNull()) {
        qWarning() << "Unable to capture the screen";
        emit exit();
        return;
    }

    m_screenImage = image;
    ++m_generation;
    emit screenChanged();

    // Colors are picked from the capture, and the window shows it. Unlike a
    // see-through window, this needs no compositor, and nothing that scrolls or
    // animates meanwhile can disagree with the magnifier.
    m_window->setGeometry(screen->geometry());
    emit started();
    if (m_wayland) {
        m_window->showFullScreen();
    } else {
        m_window->show();
    }
    m_window->raise();
    m_window->requestActivate();
    hideCursor();
}

void Picker::hideCursor()
{
    if (m_hasCursorOverride) {
        if (!m_wayland) {
            return;
        }
        // flakewm resets the cursor to the default arrow whenever any window is
        // mapped or restacked, without a new enter event to tell us about it, so
        // keep requesting a hidden cursor. Qt drops requests that do not change
        // the cursor: alternate between two invisible ones to get them through.
        if (m_transparentCursor.shape() != Qt::BitmapCursor) {
            QPixmap pixmap(1, 1);
            pixmap.fill(Qt::transparent);
            m_transparentCursor = QCursor(pixmap, 0, 0);
        }
        const bool isBlank = QGuiApplication::overrideCursor()->shape() == Qt::BlankCursor;
        QGuiApplication::changeOverrideCursor(isBlank ? m_transparentCursor
                                                      : QCursor(Qt::BlankCursor));
    } else {
        QGuiApplication::setOverrideCursor(Qt::BlankCursor);
        m_hasCursorOverride = true;
    }
}

void Picker::restoreCursor()
{
    if (m_hasCursorOverride) {
        QGuiApplication::restoreOverrideCursor();
        m_hasCursorOverride = false;
    }
}

ScreenImageProvider::ScreenImageProvider(Picker *picker)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_picker(picker)
{
}

QImage ScreenImageProvider::requestImage(const QString &, QSize *size, const QSize &)
{
    const QImage image = m_picker ? m_picker->screenImage() : QImage();
    if (size) {
        *size = image.size();
    }
    return image;
}
