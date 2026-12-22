// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Escolher a lista que vai receber as músicas (ou criar uma nova)
GlassDialog {
    id: dialog

    property var paths: []
    signal newPlaylistRequested(var paths)
    signal notify(string message)

    width: 380

    contentItem: ColumnLayout {
        spacing: 10
        Text {
            text: qsTr("Adicionar à lista")
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }
        Text {
            text: qsTr("%n item(ns)", "", dialog.paths.length)
            color: Theme.subtext
            font.pixelSize: Theme.fontSmall
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(260, Math.max(1, count) * 44)
            clip: true
            model: {
                Library.playlistRevision
                return dialog.opened ? Library.playlists() : []
            }
            delegate: TrackRow {
                id: row
                required property var modelData
                width: list.width
                implicitHeight: 42
                title: row.modelData.name
                subtitle: qsTr("%n item(ns)", "", row.modelData.count)
                showCover: false
                onClicked: activated()
                onActivated: {
                    Library.addToPlaylist(row.modelData.id, dialog.paths)
                    dialog.notify(qsTr("Adicionado a «%1».").arg(row.modelData.name))
                    dialog.close()
                }
            }
            Text {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("Nenhuma lista ainda")
                color: Theme.subtext
                font.pixelSize: Theme.fontSmall
            }
        }
        RowLayout {
            Layout.fillWidth: true
            PillButton {
                text: qsTr("Nova lista…")
                onClicked: { const p = dialog.paths; dialog.close(); dialog.newPlaylistRequested(p) }
            }
            Item { Layout.fillWidth: true }
            PillButton { text: qsTr("Cancelar"); onClicked: dialog.close() }
        }
    }
}
