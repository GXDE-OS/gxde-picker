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

#include "magnifier.h"
#include "utils.h"

#include <QPainter>
#include <QPainterPath>

Magnifier::Magnifier(QQuickItem *parent)
    : QQuickPaintedItem(parent)
    , m_shadow(Utils::getQrcPath("shadow.png"))
{
    setImplicitSize(WindowSize, WindowSize);
    setAntialiasing(true);
}

void Magnifier::setPicker(Picker *picker)
{
    if (m_picker == picker) {
        return;
    }
    if (m_picker) {
        disconnect(m_picker, nullptr, this, nullptr);
    }
    m_picker = picker;
    if (m_picker) {
        connect(m_picker, &Picker::screenChanged, this, [this] { update(); });
    }
    emit pickerChanged();
    update();
}

void Magnifier::setPixel(const QPoint &pixel)
{
    if (m_pixel == pixel) {
        return;
    }
    m_pixel = pixel;
    emit pixelChanged();
    update();
}

void Magnifier::paint(QPainter *painter)
{
    // Centers the lens in the drop shadow.
    const int offset = (WindowSize - LensSize) / 2;

    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter->drawImage(QRectF(0, 0, WindowSize, WindowSize), m_shadow);

    painter->setRenderHint(QPainter::Antialiasing, true);

    // The pixels around the picked one, as square blocks.
    if (m_picker) {
        const QImage screen = m_picker->screenImage();
        const QRect source(m_pixel.x() - PixelCount / 2, m_pixel.y() - PixelCount / 2,
                           PixelCount, PixelCount);
        // Out of the capture, copy() leaves transparent pixels.
        const QImage pixels = screen.copy(source);

        painter->save();
        QPainterPath circle;
        circle.addEllipse(offset + 2, offset + 2, LensSize - 4, LensSize - 4);
        painter->setClipPath(circle);
        painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter->drawImage(QRectF(offset, offset, PixelCount * BlockSize, PixelCount * BlockSize),
                           pixels);
        painter->restore();
    }

    // The lens's rim.
    painter->setBrush(Qt::NoBrush);
    painter->setOpacity(0.05);
    painter->setPen(QPen(QColor("#000000"), 1));
    painter->drawEllipse(offset + 1, offset + 1, LensSize - 2, LensSize - 2);

    painter->setOpacity(0.5);
    painter->setPen(QPen(QColor("#ffffff"), 4));
    painter->drawEllipse(offset + 3, offset + 3, LensSize - 6, LensSize - 6);

    // The square around the picked pixel, which is the middle block.
    const int block = offset + (PixelCount / 2) * BlockSize;
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setOpacity(0.2);
    painter->setPen(QPen(QColor("#000000"), 0));
    painter->drawRect(QRect(block, block, BlockSize, BlockSize));
    painter->setOpacity(1);
    painter->setPen(QPen(QColor("#ffffff"), 0));
    painter->drawRect(QRect(block + 1, block + 1, BlockSize - 2, BlockSize - 2));
}
