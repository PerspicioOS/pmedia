// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Uma linha de faixa (biblioteca, listas e fila): capa pequena ou número, título, artista e
// álbum, duração. Selecionada fica no tom de seleção do tema; a que está tocando, na cor de
// destaque.
Rectangle {
    id: row

    property string title
    property string subtitle
    property string path
    property real durationMs: 0
    property int number: 0             // número da faixa (álbuns) em vez da capa
    property bool showCover: true
    property bool selected: false
    property bool playing: false
    property bool favorite: false
    property bool missing: false       // arquivo não existe mais
    default property alias trailing: trailingArea.data

    signal activated()
    signal clicked(var mouse)
    signal contextMenuRequested(real x, real y)

    implicitHeight: 52
    radius: Theme.itemRadius
    color: selected ? Theme.selected : (mouse.containsMouse ? Theme.hover : "transparent")
    opacity: missing ? Theme.opacityDisabled : 1

    Accessible.role: Accessible.ListItem
    Accessible.name: title + (subtitle !== "" ? ", " + subtitle : "")
    Accessible.selected: selected

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: m => {
            if (m.button === Qt.RightButton)
                row.contextMenuRequested(m.x, m.y)
            else
                row.clicked(m)
        }
        onDoubleClicked: m => { if (m.button === Qt.LeftButton) row.activated() }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 12
        spacing: 12

        Item {
            Layout.preferredWidth: row.showCover ? 38 : 26
            Layout.preferredHeight: 38
            CoverArt {
                visible: row.showCover
                anchors.fill: parent
                radius: 6
                requestSize: 64
                source: row.showCover && row.path !== "" ? PMediaApp.coverUrl(row.path) : ""
            }
            Text {
                visible: !row.showCover && !row.playing
                anchors.centerIn: parent
                text: row.number > 0 ? row.number : ""
                color: Theme.subtext
                font.pixelSize: Theme.fontSmall
                font.features: { "tnum": 1 }
            }
            MediaIcon {
                visible: row.playing
                anchors.centerIn: parent
                width: 18
                height: 18
                name: "volume"
                color: Theme.accent
                z: 2
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: row.title
                color: row.playing ? Theme.accent : Theme.text
                font.pixelSize: Theme.fontBody
                font.weight: row.playing ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: row.missing ? qsTr("Arquivo não encontrado") : row.subtitle
                color: Theme.subtext
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }

        MediaIcon {
            visible: row.favorite
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            name: "heart-full"
            color: Theme.subtext
        }

        Text {
            text: row.durationMs > 0 ? PMediaApp.formatTime(row.durationMs / 1000) : ""
            color: Theme.subtext
            font.pixelSize: Theme.fontSmall
            font.features: { "tnum": 1 }
        }

        Row {
            id: trailingArea
            spacing: 2
        }
    }
}
