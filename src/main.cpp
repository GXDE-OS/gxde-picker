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

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDebug>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QTranslator>

#include "clipboard.h"
#include "picker.h"
#include "utils.h"

int main(int argc, char *argv[])
{
    const bool waylandSession =
        qEnvironmentVariable("XDG_SESSION_TYPE").compare(QStringLiteral("wayland"),
                                                          Qt::CaseInsensitive) == 0 &&
        !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY");
    if (waylandSession && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("wayland"));
    }

    QGuiApplication app(argc, argv);
    // The picker quits by itself, and on Wayland hides before it does.
    app.setQuitOnLastWindowClosed(false);

    app.setOrganizationName("GXDE");
    app.setApplicationName("gxde-picker");
    app.setApplicationDisplayName(QStringLiteral("GXDE Picker"));
    app.setDesktopFileName("gxde-picker");
    app.setWindowIcon(QIcon(Utils::getQrcPath("logo.svg")));

    QTranslator translator;
    if (translator.load(QLocale(), QStringLiteral("gxde-picker"), QStringLiteral("_"),
                        QStringLiteral(DSR_LANG_PATH))) {
        app.installTranslator(&translator);
    }

    QCommandLineParser parser;
    const QCommandLineOption appidOption("i", "Id for app caller, suggestion add current time in app id");
    parser.addOption(appidOption);
    parser.process(app);

    const bool isLaunchByDBus = parser.isSet(appidOption);

    // Custom styles are named by their full module URI.
    QQuickStyle::setStyle(QStringLiteral("QtQuick.Controls.Gxde"));
    QQuickStyle::setFallbackStyle(QStringLiteral("Basic"));

    // Init modules.
    Clipboard clipboard;
    Picker picker(isLaunchByDBus);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("screen"), new ScreenImageProvider(&picker));
    engine.setInitialProperties({{QStringLiteral("picker"), QVariant::fromValue(&picker)}});
    engine.loadFromModule("GxdePicker", "Main");

    QQuickWindow *window = engine.rootObjects().isEmpty()
        ? nullptr
        : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        qWarning() << "Unable to load the picker's interface";
        return -1;
    }
    picker.setWindow(window);

    // Copy the color to the system clipboard, which quits the application.
    QObject::connect(&picker, &Picker::copyColor, &clipboard, &Clipboard::copyToClipboard, Qt::QueuedConnection);
    QObject::connect(&picker, &Picker::exit, &app, &QGuiApplication::quit, Qt::QueuedConnection);

    if (isLaunchByDBus) {
        QDBusConnection dbus = QDBusConnection::sessionBus();
        if (dbus.registerService("com.deepin.Picker")) {
            dbus.registerObject("/com/deepin/Picker", &picker, QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
        }
    } else {
        QTimer::singleShot(0, &picker, [&picker] { picker.StartPick(QString()); });
    }

    return app.exec();
}
