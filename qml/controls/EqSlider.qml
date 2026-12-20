// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
// Versão vertical do GlassSlider da Perspicio UI (mesmo trilho de 4 px, mesma alça de 16 px,
// mesmas cores). Componente novo do Audire, candidato à biblioteca (precisa de aprovação visual).
import QtQuick
import QtQuick.Controls.Basic
import Perspicio.UI

Slider {
    id: control

    orientation: Qt.Vertical
    implicitWidth: Theme.toolbarButtonSize
    implicitHeight: 160
    padding: 0

    background: Rectangle {
        x: control.leftPadding + control.availableWidth / 2 - width / 2
        y: control.topPadding
        width: 4
        height: control.availableHeight
        radius: 2
        color: Theme.fieldBg

        // Preenchimento a partir do zero (meio), para cima ou para baixo
        readonly property real zeroPos: (control.to - 0) / (control.to - control.from)
        Rectangle {
            width: parent.width
            radius: 2
            color: Theme.accent
            readonly property real handlePos: 1 - control.visualPosition
            y: parent.height * Math.min(parent.zeroPos, 1 - handlePos)
            height: parent.height * Math.abs((1 - handlePos) - parent.zeroPos)
        }
        // Marca do zero
        Rectangle {
            x: -4
            width: parent.width + 8
            height: 1
            y: parent.height * parent.zeroPos
            color: Theme.border
        }
    }

    handle: Rectangle {
        x: control.leftPadding + control.availableWidth / 2 - width / 2
        y: control.topPadding + control.visualPosition * (control.availableHeight - height)
        width: 16
        height: 16
        radius: 8
        color: "white"
        border.color: Theme.border
        border.width: 1
        scale: control.pressed ? 1.15 : 1.0
        Behavior on scale { NumberAnimation { duration: Theme.durationPress } }
        FocusRing { shown: control.visualFocus; radius: parent.radius + 3 }
    }
}
