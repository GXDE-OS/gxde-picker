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

#ifndef PICKER_H
#define PICKER_H

#include <QColor>
#include <QCursor>
#include <QImage>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickImageProvider>
#include <QtQml/qqmlregistration.h>

#include "waylandcapture.h"

class QQuickWindow;

// The picker's backend: captures the screen, reads colors from the capture and
// copies them. The interface is the QML scene in qml/Main.qml, which shows the
// capture full screen with the magnifier over it.
class Picker : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The picker is created by the application.")

    Q_CLASSINFO("D-Bus Interface", "com.deepin.Picker")

    // Changes with every capture, so that the background image reloads.
    Q_PROPERTY(QString screenSource READ screenSource NOTIFY screenChanged)
    Q_PROPERTY(QString colorType READ colorType NOTIFY screenChanged)

public:
    explicit Picker(bool launchByDBus, QObject *parent = nullptr);
    ~Picker() override;

    void setWindow(QQuickWindow *window);

    QImage screenImage() const { return m_screenImage; }
    QString screenSource() const;
    QString colorType() const;

    // Maps a position in the picker window to the captured pixel under it.
    Q_INVOKABLE QPoint pixelAt(qreal x, qreal y) const;
    Q_INVOKABLE QColor colorAt(const QPoint &pixel) const;
    // Where the pointer most likely is, in window coordinates, before the
    // first motion event.
    Q_INVOKABLE QPointF initialCursorPosition() const;

    // Copies the color of the pixel in the last used format.
    Q_INVOKABLE void pick(const QPoint &pixel);
    // Copies the color of the pixel in the given format, and remembers it.
    Q_INVOKABLE void pickAs(const QPoint &pixel, const QString &colorType);
    Q_INVOKABLE void cancel();

    Q_INVOKABLE void hideCursor();
    Q_INVOKABLE void restoreCursor();

signals:
    void copyColor(QColor color, QString colorType);
    void exit();
    // A new pick started: the scene goes back to the magnifier.
    void started();
    void screenChanged();

    Q_SCRIPTABLE void colorPicked(QString appid, QString color);

public slots:
    Q_SCRIPTABLE void StartPick(QString appid);

private:
    bool m_launchByDBus;
    bool m_wayland;
    QString m_appid;
    QImage m_screenImage;
    int m_generation = 0;
    QPointer<QQuickWindow> m_window;
    WaylandCapture m_waylandCapture;
    bool m_hasCursorOverride = false;
    QCursor m_transparentCursor;
};

// Serves the capture to the background Image as image://screen/<generation>.
class ScreenImageProvider : public QQuickImageProvider
{
public:
    explicit ScreenImageProvider(Picker *picker);

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QPointer<Picker> m_picker;
};

#endif
