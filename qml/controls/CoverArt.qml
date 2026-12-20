// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Effects
import Perspicio.UI

// Capa de álbum. Sem capa (ou enquanto carrega), mostra a representação minimalista do Audire:
// um quadrado no tom de destaque do sistema com o ícone do tipo de mídia. Nunca busca imagens na
// internet. Capas grandes ganham cantos arredondados (máscara na GPU); nas listas, onde há
// centenas de capas pequenas, a imagem é desenhada direto, sem camadas extras.
Item {
    id: root

    property string source          // "image://cover/…" (vazio = sem capa)
    property int requestSize: 256   // tamanho decodificado (as listas pedem pouco)
    property real radius: Theme.itemRadius
    property string placeholderIcon: "note"
    readonly property bool loaded: img.status === Image.Ready && img.implicitWidth > 1
    readonly property bool rounded: width >= 96

    implicitWidth: 64
    implicitHeight: 64

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        visible: !root.loaded
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, Theme.dark ? 0.32 : 0.24) }
            GradientStop { position: 1; color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, Theme.dark ? 0.14 : 0.10) }
        }
        border.color: Theme.border
        MediaIcon {
            anchors.centerIn: parent
            width: Math.max(14, root.width * 0.38)
            height: width
            name: root.placeholderIcon
            color: Theme.subtext
            strokeWidth: root.width > 100 ? 1.3 : 1.8
        }
    }

    Image {
        id: img
        anchors.fill: parent
        source: root.source
        sourceSize: Qt.size(root.requestSize, root.requestSize)
        asynchronous: true
        cache: true
        fillMode: Image.PreserveAspectCrop
        smooth: true
        mipmap: root.width < root.requestSize / 1.5
        visible: root.loaded && !root.rounded
    }

    Rectangle {
        id: mask
        anchors.fill: parent
        radius: root.radius
        visible: false
        layer.enabled: root.rounded
        layer.smooth: true
    }

    MultiEffect {
        anchors.fill: parent
        visible: root.loaded && root.rounded
        source: root.rounded ? img : null
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
    }

    Rectangle {
        anchors.fill: parent
        visible: root.loaded && root.rounded
        radius: root.radius
        color: "transparent"
        border.color: Theme.border
    }
}
