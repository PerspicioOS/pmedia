// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Barra de reprodução na parte de baixo (tela inicial e biblioteca). Clicar na capa ou no nome
// abre o "Tocando agora".
Item {
    id: bar

    property bool queueOpen: false
    signal expandRequested()
    signal queueRequested()

    readonly property var cur: Player.current
    readonly property bool compact: width < 720

    implicitHeight: 68

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 12

        // Faixa atual
        Item {
            Layout.preferredWidth: bar.compact ? Math.min(220, bar.width * 0.4) : Math.min(300, bar.width * 0.28)
            Layout.fillHeight: true
            RowLayout {
                anchors.fill: parent
                spacing: 10
                CoverArt {
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    radius: 8
                    requestSize: 128
                    source: Player.mode === "video" ? "" : Player.coverSource
                    placeholderIcon: bar.cur.kind === 2 ? "film" : "note"
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        Layout.fillWidth: true
                        text: bar.cur.title || (Player.queue.count > 0 ? qsTr("Fila pronta") : "")
                        color: Theme.text
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                    Text {
                        Layout.fillWidth: true
                        text: bar.cur.artist || (Player.active ? "" : qsTr("%n item(ns) na fila", "", Player.queue.count))
                        color: Theme.subtext
                        font.pixelSize: Theme.fontCaption
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: bar.expandRequested() }
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Abrir Tocando agora")
        }

        // Controles e progresso
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 6
                IconButton {
                    visible: !bar.compact
                    icon: "shuffle"
                    iconSize: 18
                    checked: Player.queue.shuffle
                    accessibleName: qsTr("Reprodução aleatória")
                    onClicked: Player.toggleShuffle()
                }
                IconButton { icon: "previous"; accessibleName: qsTr("Faixa anterior"); onClicked: Player.previous() }
                IconButton {
                    icon: Player.playing ? "pause" : "play"
                    iconSize: 24
                    accessibleName: Player.playing ? qsTr("Pausar") : qsTr("Reproduzir")
                    onClicked: Player.togglePlay()
                }
                IconButton { icon: "next"; accessibleName: qsTr("Próxima faixa"); onClicked: Player.next() }
                IconButton {
                    visible: !bar.compact
                    icon: Player.queue.repeatMode === 2 ? "repeat-one" : "repeat"
                    iconSize: 18
                    checked: Player.queue.repeatMode !== 0
                    accessibleName: qsTr("Repetir")
                    onClicked: Player.cycleRepeat()
                }
            }
            TimeSlider {
                Layout.fillWidth: true
                Layout.maximumWidth: 620
                Layout.alignment: Qt.AlignHCenter
                showTimes: !bar.compact
            }
        }

        VolumeControl { sliderWidth: bar.compact ? 0 : 90 }
        IconButton {
            icon: "queue"
            checked: bar.queueOpen
            accessibleName: qsTr("Fila de reprodução")
            onClicked: bar.queueRequested()
        }
    }
}
