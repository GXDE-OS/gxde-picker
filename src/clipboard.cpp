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

#include "clipboard.h"
#include "dbusnotify.h"
#include "settings.h"
#include "utils.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>
#include <QtDBus>
#include <QDebug>

// How long the clipboard manager has to read the color.
static constexpr int ManagerTimeout = 3000;
// How long to wait after a read for the manager to read other formats.
static constexpr int ReadQuietTime = 200;

QVariant ColorMimeData::retrieveData(const QString &mimeType, QMetaType type) const
{
    emit retrieved();
    return QMimeData::retrieveData(mimeType, type);
}

Clipboard::Clipboard(QObject *parent) : QObject(parent)
{

}

Clipboard::~Clipboard()
{

}

void Clipboard::copyToClipboard(QColor color, QString colorType)
{
    // Save color type to config file.

    QString colorString;
    if (colorType == "HEX") {
        colorString = Utils::colorToHex(color);
    } else if (colorType == "RGB") {
        colorString = Utils::colorToRGB(color);
    } else if (colorType == "RGBA") {
        colorString = Utils::colorToRGBA(color);
    } else if (colorType == "Float_RGB") {
        colorString = Utils::colorToFloatRGB(color);
    } else if (colorType == "Float_RGBA") {
        colorString = Utils::colorToFloatRGBA(color);
    } else if (colorType == "CMYK") {
        colorString = Utils::colorToCMYK(color);
    } else if (colorType == "HSV") {
        colorString = Utils::colorToHSV(color);
    }

    Settings settings;
    settings.setOption("color_type", colorType);

    // Popup notify.
    DBusNotify *notifyDBus = new DBusNotify(this);
    notifyDBus->CloseNotification(0); // we need hide last time system notify first

    QStringList actions;
    QVariantMap hints;

    notifyDBus->Notify(
        QCoreApplication::applicationName(),
        0,
        "deepin-picker",
        "",
        QString(tr("Copy color %1 to clipboard")).arg(colorString), // body
        actions,
        hints,
        0);

    // Copy to clipbard.
    ColorMimeData *mimeData = new ColorMimeData();
    mimeData->setText(colorString);
    connect(mimeData, &ColorMimeData::retrieved, this, [this] {
        if (m_quitTimer) {
            m_quitTimer->start(ReadQuietTime);
        }
    });
    QGuiApplication::clipboard()->setMimeData(mimeData);

    // On X11, Qt hands the clipboard over to the clipboard manager on exit.
    if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland"))) {
        QGuiApplication::quit();
        return;
    }
    quitWhenTaken();
}

void Clipboard::quitWhenTaken()
{
    // On Wayland, the clipboard manager reads the color from us when the
    // selection changes, so we cannot quit at once: the color would go with us.
    // Get out of the way meanwhile, and quit once it has been read.
    const auto windows = QGuiApplication::topLevelWindows();
    for (QWindow *window : windows) {
        window->hide();
    }

    if (!m_quitTimer) {
        m_quitTimer = new QTimer(this);
        m_quitTimer->setSingleShot(true);
        connect(m_quitTimer, &QTimer::timeout, qApp, &QGuiApplication::quit);
    }
    m_quitTimer->start(ManagerTimeout);
}
