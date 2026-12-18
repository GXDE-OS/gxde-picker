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

#ifndef CLIPBOARD_H
#define CLIPBOARD_H

#include <QObject>
#include <QColor>
#include <QMimeData>

class QTimer;

// Tells when another client reads the copied color.
class ColorMimeData : public QMimeData
{
    Q_OBJECT

signals:
    void retrieved() const;

protected:
    QVariant retrieveData(const QString &mimeType, QMetaType type) const override;
};

class Clipboard : public QObject
{
    Q_OBJECT
    
public:
    Clipboard(QObject *parent=0);
	~Clipboard(); 
    
public slots:
    void copyToClipboard(QColor color, QString colorString);

private:
    void quitWhenTaken();

    QTimer *m_quitTimer = nullptr;
};	

#endif
