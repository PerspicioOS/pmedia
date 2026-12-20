// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
// Mesmo desenho do ToolbarButton da Perspicio UI (34 × 34, raio 10, hover e pressão do tema),
// trocando o glyph de texto por um MediaIcon. Candidato à biblioteca junto com o MediaIcon.
import QtQuick
import Perspicio.UI

Rectangle {
    id: btn

    property string icon: "play"
    property string accessibleName: icon
    property bool checked: false              // estado ligado (aleatório, repetir, fila aberta…)
    property real iconSize: 20
    property color iconColor: checked ? Theme.accent : (onDark ? Theme.textOnDark : Theme.text)
    property bool onDark: false               // sobre o vídeo
    property string toolTip
    signal clicked()

    implicitWidth: Theme.toolbarButtonSize
    implicitHeight: Theme.toolbarButtonSize
    radius: Theme.itemRadius
    opacity: enabled ? 1.0 : Theme.opacityDisabledButton
    color: tap.pressed ? (onDark ? Qt.rgba(1, 1, 1, 0.22) : Theme.selected)
                       : (hover.hovered ? (onDark ? Qt.rgba(1, 1, 1, 0.12) : Theme.hover) : "transparent")

    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: accessibleName
    Accessible.checkable: checked
    Accessible.onPressAction: if (enabled) clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (btn.enabled) btn.clicked()
            event.accepted = true
        }
    }

    MediaIcon {
        anchors.centerIn: parent
        width: btn.iconSize
        height: btn.iconSize
        name: btn.icon
        color: btn.iconColor
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; onTapped: btn.clicked() }
    FocusRing { shown: btn.activeFocus; radius: btn.radius + 3 }
}
