// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Minirreprodutor: capa pequena, música, artista, anterior/reproduzir/próxima e volume quando
// houver espaço. Arrastar move a janela; clique duplo volta à janela completa.
// "Manter acima das outras" depende do compositor: no KDE Plasma em Wayland, um aplicativo não
// pode se colocar acima dos outros sozinho (veja docs/LIMITACOES.md).
Item {
    id: mini

    signal expandRequested()

    readonly property var cur: Player.current

    DragHandler {
        target: null
        onActiveChanged: if (active) mini.Window.window.startSystemMove()
    }
    TapHandler { onDoubleTapped: mini.expandRequested() }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 12
        spacing: 10

        CoverArt {
            Layout.preferredWidth: 58
            Layout.preferredHeight: 58
            radius: 9
            requestSize: 128
            source: Player.coverSource
            placeholderIcon: mini.cur.kind === 2 ? "film" : "note"
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: mini.cur.title || qsTr("Nada tocando")
                color: Theme.text
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: mini.cur.artist || ""
                color: Theme.subtext
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }
        IconButton { icon: "previous"; iconSize: 18; accessibleName: qsTr("Faixa anterior"); onClicked: Player.previous() }
        IconButton {
            icon: Player.playing ? "pause" : "play"
            iconSize: 22
            accessibleName: Player.playing ? qsTr("Pausar") : qsTr("Reproduzir")
            onClicked: Player.togglePlay()
        }
        IconButton { icon: "next"; iconSize: 18; accessibleName: qsTr("Próxima faixa"); onClicked: Player.next() }
        VolumeControl {
            visible: mini.width > 500
            sliderWidth: 70
        }
        IconButton { icon: "expand"; iconSize: 16; accessibleName: qsTr("Janela completa"); onClicked: mini.expandRequested() }
        WindowControlButton {
            dotColor: Theme.windowClose
            accessibleName: qsTr("Fechar")
            onClicked: mini.Window.window.close()
        }
    }

    // Barra de progresso fina na base
    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 12
        anchors.bottomMargin: 4
        height: 3
        radius: 1.5
        width: (parent.width - 24) * (Player.engine.duration > 0 ? Player.engine.position / Player.engine.duration : 0)
        color: Theme.accent
        opacity: 0.85
    }
}
