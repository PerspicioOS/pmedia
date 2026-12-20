// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Estado inicial: limpo, sem anúncios, sem "descubra", sem contas. Só o que leva a tocar algo
// imediatamente: abrir arquivo ou pasta, biblioteca, listas e o que foi aberto recentemente.
Item {
    id: home

    signal openFilesRequested()
    signal openFolderRequested()
    signal libraryRequested(string category)

    component Shortcut_: Rectangle {
        id: card
        property string icon
        property string label
        property string detail
        signal clicked()
        implicitWidth: 264
        implicitHeight: 64
        Layout.preferredWidth: 264
        radius: Theme.itemRadius + 4
        color: tap.pressed ? Theme.selected : (hover.hovered ? Theme.hover : Theme.fieldBg)
        border.color: Theme.border
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: label
        Keys.onSpacePressed: card.clicked()
        Keys.onReturnPressed: card.clicked()
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 14
            spacing: 12
            MediaIcon {
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                name: card.icon
                color: Theme.accent
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    text: card.label
                    color: Theme.text
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: card.detail
                    color: Theme.subtext
                    font.pixelSize: Theme.fontCaption
                    elide: Text.ElideRight
                }
            }
        }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler { id: tap; onTapped: card.clicked() }
        FocusRing { shown: card.activeFocus; radius: card.radius + 3 }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 60
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: Math.min(parent.width - 48, 640)
            x: (parent.width - width) / 2
            y: Math.max(24, (home.height - implicitHeight) / 2 - 30)
            spacing: 0

            Image {
                Layout.alignment: Qt.AlignHCenter
                source: "qrc:/audire/icons/audire.svg"
                sourceSize: Qt.size(96, 96)
                Accessible.ignored: true
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 14
                text: "Audire"
                color: Theme.text
                font.pixelSize: 26
                font.weight: Font.DemiBold
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 2
                text: "Listen. Watch. Experience."
                color: Theme.subtext
                font.pixelSize: Theme.fontBody
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 26
                spacing: 10
                PillButton {
                    text: qsTr("Abrir arquivo")
                    primary: true
                    onClicked: home.openFilesRequested()
                }
                PillButton {
                    text: qsTr("Abrir pasta")
                    onClicked: home.openFolderRequested()
                }
            }

            GridLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 22
                columns: column.width > 430 ? 2 : 1
                columnSpacing: 10
                rowSpacing: 10
                Shortcut_ {
                    icon: "library"
                    label: qsTr("Biblioteca musical")
                    detail: Library.folders.length === 0 ? qsTr("Escolha suas pastas de música")
                                                         : qsTr("%n música(s)", "", Library.trackCount)
                    onClicked: home.libraryRequested("songs")
                }
                Shortcut_ {
                    icon: "playlist"
                    label: qsTr("Listas de reprodução")
                    detail: {
                        Library.playlistRevision
                        const n = Library.playlists().length
                        return n === 0 ? qsTr("Crie ou importe M3U e PLS") : qsTr("%n lista(s)", "", n)
                    }
                    onClicked: home.libraryRequested("playlists")
                }
            }

            // Recentes
            Text {
                Layout.topMargin: 30
                Layout.bottomMargin: 6
                visible: recentList.count > 0
                text: qsTr("RECENTES")
                color: Theme.subtext
                font.pixelSize: Theme.fontCaption
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }
            Repeater {
                id: recentList
                model: Player.recent.slice(0, 6)
                delegate: TrackRow {
                    id: recentRow
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 48
                    title: recentRow.modelData.title !== "" ? recentRow.modelData.title : recentRow.modelData.path.split("/").pop()
                    subtitle: AudireApp.displayPath(recentRow.modelData.path.substring(0, recentRow.modelData.path.lastIndexOf("/")))
                    path: recentRow.modelData.kind === 2 ? "" : recentRow.modelData.path
                    missing: !AudireApp.fileExists(recentRow.modelData.path)
                    onClicked: activated()
                    onActivated: {
                        if (missing) Player.removeRecent(recentRow.modelData.path)
                        else Player.open([recentRow.modelData.path], true)
                    }
                    MediaIcon {
                        visible: recentRow.modelData.kind === 2
                        width: 16
                        height: 16
                        name: "film"
                        color: Theme.subtext
                    }
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 28
                text: qsTr("Arraste músicas, vídeos ou pastas para esta janela")
                color: Theme.subtext
                font.pixelSize: Theme.fontSmall
                opacity: 0.8
            }
        }
    }
}
