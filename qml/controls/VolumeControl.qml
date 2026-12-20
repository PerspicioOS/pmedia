// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Volume: botão de silenciar e trilho. A roda do mouse sobre o controle também ajusta.
RowLayout {
    id: root

    property bool onDark: false
    property real sliderWidth: 90
    readonly property real volume: Player.engine.volume
    readonly property bool muted: Player.engine.muted

    spacing: 2

    IconButton {
        icon: root.muted || root.volume <= 0 ? "mute" : (root.volume < 45 ? "volume-low" : "volume")
        accessibleName: root.muted ? qsTr("Ativar som") : qsTr("Silenciar")
        onDark: root.onDark
        onClicked: Player.toggleMute()
    }

    GlassSlider {
        id: slider
        Layout.preferredWidth: root.sliderWidth
        visible: root.sliderWidth > 0
        from: 0
        to: 100
        stepSize: 1
        value: root.muted ? 0 : root.volume
        Accessible.name: qsTr("Volume")
        onMoved: Player.setVolume(value)
    }

    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => Player.changeVolume(event.angleDelta.y > 0 ? 5 : -5)
    }
}
