// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import Audire
import Perspicio.UI

// "Tocando agora": a capa do álbum é o elemento principal. Em janelas largas, capa à esquerda e
// informações à direita; em janelas estreitas, uma coluna.
Item {
    id: page

    signal equalizerRequested()
    signal miniRequested()
    signal infoRequested()
    signal addToPlaylistRequested()

    readonly property var cur: Player.current
    readonly property bool wide: width > 760
    readonly property bool hasTrack: cur.path !== undefined && cur.path !== ""

    // Capa desfocada ao fundo (opcional, desligada por padrão)
    Item {
        anchors.fill: parent
        visible: Settings.coverBackdrop && Player.hasCover
        clip: true
        Image {
            id: backdropImage
            anchors.centerIn: parent
            width: Math.max(parent.width, parent.height) * 1.2
            height: width
            source: Player.coverSource
            sourceSize: Qt.size(128, 128)
            fillMode: Image.PreserveAspectCrop
            visible: false
        }
        MultiEffect {
            anchors.fill: backdropImage
            source: backdropImage
            blurEnabled: true
            blur: 1.0
            blurMax: 64
            opacity: Theme.dark ? 0.22 : 0.16
        }
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: page.wide ? 36 : 22
        anchors.topMargin: page.wide ? 12 : 4
        columns: page.wide ? 2 : 1
        columnSpacing: 40
        rowSpacing: 18

        // ---------- Capa ----------
        Item {
            Layout.fillWidth: !page.wide
            Layout.fillHeight: true
            Layout.preferredWidth: page.wide ? coverBox.side : -1
            Layout.minimumHeight: 120
            CoverArt {
                id: coverBox
                readonly property real side: Math.max(120, Math.min(page.wide ? page.height - 80 : parent.height,
                                                                     page.wide ? page.width * 0.44 : page.width - 44, 460))
                width: side
                height: side
                anchors.centerIn: parent
                radius: Theme.dialogRadius - 2
                requestSize: 512
                source: Player.coverSource
                placeholderIcon: "note"
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("Capa do álbum")
            }
        }

        // ---------- Informações e controles ----------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            Layout.maximumWidth: 560
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: page.hasTrack ? page.cur.title : qsTr("Nada tocando")
                    color: Theme.text
                    font.pixelSize: page.wide ? 26 : 22
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    Accessible.role: Accessible.Heading
                }
                IconButton {
                    visible: page.hasTrack && page.cur.inLibrary === true
                    icon: page.cur.favorite ? "heart-full" : "heart"
                    checked: page.cur.favorite === true
                    accessibleName: page.cur.favorite ? qsTr("Remover dos favoritos") : qsTr("Adicionar aos favoritos")
                    onClicked: { Library.toggleFavorite(page.cur.path); Player.currentChanged() }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: page.hasTrack
                text: page.cur.artist ? page.cur.artist : qsTr("Artista desconhecido")
                color: Theme.text
                opacity: 0.85
                font.pixelSize: Theme.fontLarge + 1
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            Text {
                Layout.fillWidth: true
                visible: page.hasTrack && page.cur.album !== undefined && page.cur.album !== ""
                text: page.cur.album || ""
                color: Theme.subtext
                font.pixelSize: Theme.fontBody
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }

            TimeSlider {
                Layout.fillWidth: true
                Layout.topMargin: 18
            }

            // Controles principais
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                spacing: 14
                IconButton {
                    icon: "shuffle"
                    checked: Player.queue.shuffle
                    accessibleName: qsTr("Reprodução aleatória")
                    onClicked: Player.toggleShuffle()
                }
                IconButton {
                    icon: "previous"
                    iconSize: 22
                    accessibleName: qsTr("Faixa anterior")
                    onClicked: Player.previous()
                }
                Rectangle {
                    id: playButton
                    implicitWidth: 58
                    implicitHeight: 58
                    radius: width / 2
                    color: playTap.pressed ? Qt.darker(Theme.accent, 1.15) : Theme.accent
                    scale: playTap.pressed ? 0.95 : 1
                    Behavior on scale { NumberAnimation { duration: Theme.durationPress } }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: Player.playing ? qsTr("Pausar") : qsTr("Reproduzir")
                    Keys.onSpacePressed: Player.togglePlay()
                    MediaIcon {
                        anchors.centerIn: parent
                        anchors.horizontalCenterOffset: Player.playing ? 0 : 2
                        width: 26
                        height: 26
                        name: Player.playing ? "pause" : "play"
                        color: Theme.accentText
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { id: playTap; onTapped: Player.togglePlay() }
                    FocusRing { shown: playButton.activeFocus; radius: playButton.radius + 3 }
                }
                IconButton {
                    icon: "next"
                    iconSize: 22
                    accessibleName: qsTr("Próxima faixa")
                    onClicked: Player.next()
                }
                IconButton {
                    icon: Player.queue.repeatMode === 2 ? "repeat-one" : "repeat"
                    checked: Player.queue.repeatMode !== 0
                    accessibleName: Player.queue.repeatMode === 2 ? qsTr("Repetir faixa")
                                  : Player.queue.repeatMode === 1 ? qsTr("Repetir lista") : qsTr("Repetição desligada")
                    onClicked: Player.cycleRepeat()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 10
                spacing: 4
                VolumeControl { sliderWidth: 110 }
                Item { Layout.fillWidth: true }
                IconButton {
                    icon: "equalizer"
                    checked: Settings.eqEnabled
                    accessibleName: qsTr("Equalizador")
                    onClicked: page.equalizerRequested()
                }
                IconButton {
                    icon: "plus"
                    enabled: page.hasTrack
                    accessibleName: qsTr("Adicionar à lista")
                    onClicked: page.addToPlaylistRequested()
                }
                IconButton {
                    icon: "mini"
                    accessibleName: qsTr("Minirreprodutor")
                    onClicked: page.miniRequested()
                }
                IconButton {
                    icon: "info"
                    enabled: Player.active
                    accessibleName: qsTr("Informações técnicas")
                    onClicked: page.infoRequested()
                }
            }
        }
    }
}
