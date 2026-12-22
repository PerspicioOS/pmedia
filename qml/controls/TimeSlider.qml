// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Barra de progresso da mídia: tempo decorrido, trilho (o GlassSlider da Perspicio UI) e
// duração. Enquanto o usuário arrasta, a posição não "pula" com as atualizações do motor; a
// busca acontece ao soltar (e, em arquivos locais, também durante o arraste, com limite de
// frequência para não engasgar).
RowLayout {
    id: root

    property bool onDark: false
    property bool showTimes: true
    readonly property real duration: Player.engine.duration
    readonly property real position: Player.engine.position

    spacing: 10

    Text {
        visible: root.showTimes
        Layout.preferredWidth: Math.max(38, implicitWidth)
        horizontalAlignment: Text.AlignRight
        text: PMediaApp.formatTime(slider.pressed ? slider.value : root.position)
        color: root.onDark ? Theme.textOnDark : Theme.subtext
        font.pixelSize: Theme.fontCaption
        font.features: { "tnum": 1 }
    }

    GlassSlider {
        id: slider
        Layout.fillWidth: true
        from: 0
        to: Math.max(0.001, root.duration)
        enabled: Player.active && root.duration > 0 && Player.engine.seekable
        Accessible.name: qsTr("Posição")
        onMoved: seekTimer.restart()
        onPressedChanged: if (!pressed) { seekTimer.stop(); Player.seek(value) }

        // Segue o motor, exceto enquanto o usuário arrasta
        Binding on value {
            when: !slider.pressed
            value: root.position
            restoreMode: Binding.RestoreNone
        }

        Timer {
            id: seekTimer
            interval: 80
            onTriggered: Player.seek(slider.value)
        }

        // Dica com o tempo sob o cursor
        HoverHandler { id: hover }
        Rectangle {
            visible: hover.hovered && slider.enabled && !slider.pressed
            readonly property real frac: Math.max(0, Math.min(1, hover.point.position.x / slider.width))
            x: Math.max(0, Math.min(slider.width - width, frac * slider.width - width / 2))
            y: -height - 4
            width: hoverText.implicitWidth + 14
            height: 22
            radius: 11
            color: Theme.menuBg
            border.color: Theme.border
            Text {
                id: hoverText
                anchors.centerIn: parent
                text: PMediaApp.formatTime(parent.frac * root.duration)
                color: Theme.text
                font.pixelSize: Theme.fontCaption
            }
        }
    }

    Text {
        visible: root.showTimes
        Layout.preferredWidth: Math.max(38, implicitWidth)
        text: PMediaApp.formatTime(root.duration)
        color: root.onDark ? Theme.textOnDark : Theme.subtext
        font.pixelSize: Theme.fontCaption
        font.features: { "tnum": 1 }
    }
}
