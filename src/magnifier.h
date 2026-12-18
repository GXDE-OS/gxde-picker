/*
 * Copyright (C) 2026 CharOfString <root@charofstring.cc>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef MAGNIFIER_H
#define MAGNIFIER_H

#include <QImage>
#include <QPoint>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

#include "picker.h"

// The round lens that shows the pixels around the picked one, enlarged, with
// a square around the picked pixel.
class Magnifier : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(Picker *picker READ picker WRITE setPicker NOTIFY pickerChanged)
    // The captured pixel in the middle of the lens.
    Q_PROPERTY(QPoint pixel READ pixel WRITE setPixel NOTIFY pixelChanged)
    // The diameter of the lens, inside the drop shadow.
    Q_PROPERTY(int lensSize READ lensSize CONSTANT)

public:
    explicit Magnifier(QQuickItem *parent = nullptr);

    Picker *picker() const { return m_picker; }
    void setPicker(Picker *picker);

    QPoint pixel() const { return m_pixel; }
    void setPixel(const QPoint &pixel);

    int lensSize() const { return LensSize; }

    void paint(QPainter *painter) override;

    // Sizes from the original widget, in logical pixels.
    static constexpr int WindowSize = 236;
    static constexpr int LensSize = 220;
    static constexpr int BlockSize = 20;
    static constexpr int PixelCount = LensSize / BlockSize;

signals:
    void pickerChanged();
    void pixelChanged();

private:
    QPointer<Picker> m_picker;
    QPoint m_pixel;
    QImage m_shadow;
};

#endif
