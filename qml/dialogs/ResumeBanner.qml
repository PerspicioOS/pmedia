// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import Audire
import Perspicio.UI

// "Continuar de onde parou?" — aparece quando um vídeo, filme ou audiolivro é reaberto. O
// arquivo fica parado na posição salva até a escolha (Espaço também continua).
GlassPanel {
    id: banner

    readonly property var offer: Player.resumeOffer
    readonly property bool shown: offer.positionMs !== undefined

    visible: shown && opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.durationFade } }
    radius: height / 2
    implicitWidth: row.implicitWidth + 28
    implicitHeight: 52

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 10
        MediaIcon {
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            name: "recent"
            color: Theme.accent
        }
        Text {
            text: banner.shown ? qsTr("Continuar de %1?").arg(AudireApp.formatTime(banner.offer.positionMs / 1000)) : ""
            color: Theme.text
            font.pixelSize: Theme.fontBody
        }
        PillButton {
            text: qsTr("Continuar")
            primary: true
            onClicked: Player.acceptResume(true)
        }
        PillButton {
            text: qsTr("Do início")
            onClicked: Player.acceptResume(false)
        }
    }
}
