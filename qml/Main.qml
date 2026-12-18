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

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Window
// The style is GXTK7 (QtQuick.Controls.Gxde), set in main.cpp.
import QtQuick.Controls
import GxdePicker

// Covers the screen with its capture and follows the pointer with the
// magnifier. A left click copies the color in the last used format, a right
// click asks for the format.
Window {
  id: root

  required property Picker picker

  readonly property bool wayland: Qt.platform.pluginName.startsWith("wayland")
  readonly property int blockSize: 20

  // The pointer, in window coordinates, and the captured pixel under it.
  property point cursor
  property point pixel

  // After a right click: the format menu is up for the picked pixel.
  property bool choosing: false
  property point pickedPosition
  property point pickedPixel
  property color pickedColor
  property bool chosen: false

  title: "GXDE Picker"
  color: "black"
  visible: false
  flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
         | (wayland ? 0 : Qt.X11BypassWindowManagerHint)

  // Whole device pixels, or the magnifier jitters with fractional scales.
  function snap(value) {
    const ratio = Screen.devicePixelRatio
    return Math.round(value * ratio) / ratio
  }

  function moveTo(x, y) {
    cursor = Qt.point(x, y)
    pixel = picker.pixelAt(x, y)
    if (!cursorTimer.running)
      cursorTimer.start()
  }

  function chooseFormat(x, y) {
    moveTo(x, y)
    pickedPosition = Qt.point(snap(x), snap(y))
    pickedPixel = pixel
    pickedColor = picker.colorAt(pickedPixel)
    choosing = true
    picker.restoreCursor()
    collapse.start()
  }

  function copyAs(colorType) {
    chosen = true
    picker.pickAs(pickedPixel, colorType)
  }

  Connections {
    target: root.picker

    function onStarted() {
      collapse.stop()
      root.choosing = false
      root.chosen = false
      magnifier.scale = 1
      magnifier.opacity = 1
      swatch.opacity = 0
      const position = root.picker.initialCursorPosition()
      root.moveTo(position.x, position.y)
      keys.forceActiveFocus()
    }
  }

  // Keeps asking for a hidden pointer while it moves, at most once a frame:
  // some compositors bring the arrow back behind our back.
  Timer {
    id: cursorTimer

    interval: 16
    onTriggered: {
      if (!root.choosing)
        root.picker.hideCursor()
    }
  }

  Image {
    anchors.fill: parent
    source: root.picker.screenSource
    cache: false
    smooth: false
    mipmap: false
    fillMode: Image.Stretch
  }

  Item {
    id: keys

    anchors.fill: parent
    focus: true
    Keys.onEscapePressed: root.picker.cancel()
  }

  MouseArea {
    anchors.fill: parent
    enabled: !root.choosing
    hoverEnabled: true
    acceptedButtons: Qt.LeftButton | Qt.RightButton

    onEntered: root.moveTo(mouseX, mouseY)
    onPositionChanged: mouse => root.moveTo(mouse.x, mouse.y)
    onPressed: mouse => {
      if (mouse.button === Qt.LeftButton) {
        root.moveTo(mouse.x, mouse.y)
        root.picker.pick(root.pixel)
      }
    }
    onReleased: mouse => {
      if (mouse.button === Qt.RightButton)
        root.chooseFormat(mouse.x, mouse.y)
    }
  }

  Magnifier {
    id: magnifier

    picker: root.picker
    pixel: root.choosing ? root.pickedPixel : root.pixel
    x: root.snap((root.choosing ? root.pickedPosition.x : root.cursor.x) - width / 2)
    y: root.snap((root.choosing ? root.pickedPosition.y : root.cursor.y) - height / 2)
    visible: opacity > 0
  }

  // The picked color, where the magnifier shrinks into.
  Item {
    id: swatch

    x: root.pickedPosition.x - width / 2
    y: root.pickedPosition.y - height / 2
    width: root.blockSize
    height: root.blockSize
    visible: root.choosing
    opacity: 0

    Item {
      anchors.fill: parent

      // MultiEffect rather than RectangularShadow, which needs Qt 6.9.
      layer.enabled: true
      layer.effect: MultiEffect {
        shadowEnabled: true
        shadowColor: Qt.rgba(0, 0, 0, 0.2)
        shadowVerticalOffset: 5
        blurMax: 16
        shadowBlur: 0.6
      }

      Rectangle {
        anchors.fill: parent
        color: root.pickedColor
        border.width: 1
        border.color: Qt.rgba(0, 0, 0, 0.2)
      }

      Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        color: "transparent"
        border.width: 2
        border.color: Qt.rgba(1, 1, 1, 0.5)
      }
    }
  }

  ParallelAnimation {
    id: collapse

    NumberAnimation {
      target: magnifier
      property: "scale"
      to: root.blockSize / magnifier.lensSize
      duration: 300
      easing.type: Easing.InOutSine
    }
    NumberAnimation {
      target: magnifier
      property: "opacity"
      to: 0
      duration: 300
      easing.type: Easing.InOutSine
    }
    NumberAnimation {
      target: swatch
      property: "opacity"
      to: 1
      duration: 300
      easing.type: Easing.InOutSine
    }

    onFinished: colorMenu.popup(0, menuAnchor.height)
  }

  // The menu opens at the bottom left of this, under the swatch. On Wayland,
  // Qt anchors a popup window to its parent item and ignores the position
  // asked for, so the parent has to be here rather than the whole window.
  Item {
    id: menuAnchor

    x: root.pickedPosition.x - root.blockSize / 2
    y: root.pickedPosition.y + root.blockSize / 2
    width: root.blockSize
    height: root.blockSize / 2
  }

  component FormatItem: MenuItem {
    property string colorType

    checkable: true
    checked: root.picker.colorType === colorType
    onTriggered: root.copyAs(colorType)
  }

  Menu {
    id: colorMenu

    parent: menuAnchor

    // Closing the menu without a choice cancels. An item closes the menu as
    // it triggers, so wait for both before deciding.
    onClosed: Qt.callLater(() => {
      if (!root.chosen)
        root.picker.cancel()
    })

    FormatItem { text: "RGB"; colorType: "RGB" }
    FormatItem { text: "RGB (1.0)"; colorType: "Float_RGB" }
    FormatItem { text: "RGBA"; colorType: "RGBA" }
    FormatItem { text: "RGBA (1.0)"; colorType: "Float_RGBA" }
    FormatItem { text: "HEX"; colorType: "HEX" }
    FormatItem { text: "CMYK"; colorType: "CMYK" }
    FormatItem { text: "HSV"; colorType: "HSV" }
  }
}
