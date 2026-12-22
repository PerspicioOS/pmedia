// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Camada da interface sobre o vídeo (a imagem em si é o MpvVideoItem da janela, por baixo).
// Os controles aparecem ao mexer o mouse ou usar o teclado e somem sozinhos durante a
// reprodução. Clique: pausar/continuar; clique duplo: tela cheia.
Item {
    id: page

    property bool active: false
    property bool fullScreen: false
    property bool menuOpen: false
    readonly property bool controlsVisible: !hideTimer.hidden || !Player.playing || controls.menuOpen
                                            || page.menuOpen || controlsHover.hovered || topHover.hovered

    signal toggleFullScreen()
    signal queueRequested()
    signal menuRequested(var item)
    signal subtitleFileRequested()
    signal notify(string message)
    signal libraryRequested()

    function poke() {
        hideTimer.hidden = false
        hideTimer.restart()
    }
    function cycleSubtitles() {
        const tracks = Player.engine.subtitleTracks
        if (tracks.length === 0) return
        let idx = -1
        for (let i = 0; i < tracks.length; ++i)
            if (tracks[i].id === Player.engine.subtitleTrack) idx = i
        Player.engine.subtitleTrack = idx + 1 < tracks.length ? tracks[idx + 1].id : 0
        poke()
    }

    onActiveChanged: if (active) poke()

    Timer {
        id: hideTimer
        property bool hidden: false
        interval: Math.max(1, Settings.controlsHideDelay) * 1000
        onTriggered: if (Settings.controlsHideDelay > 0) hidden = true
    }
    Connections {
        target: Player
        function onPlayingChanged() { page.poke() }
    }

    // Área do vídeo: mouse, clique e clique duplo
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: page.controlsVisible ? Qt.ArrowCursor : Qt.BlankCursor
        onPositionChanged: page.poke()
        onClicked: m => {
            if (m.button === Qt.RightButton) { page.poke(); page.menuRequested(menuAnchor); return }
            clickTimer.restart()
        }
        onDoubleClicked: { clickTimer.stop(); page.toggleFullScreen() }
        onWheel: w => { Player.changeVolume(w.angleDelta.y > 0 ? 5 : -5); page.poke() }
        Timer {
            id: clickTimer
            interval: 260
            onTriggered: Player.togglePlay()
        }
        Item { id: menuAnchor; x: parent.mouseX; y: parent.mouseY; width: 1; height: 1 }
    }

    // ---------- Barra superior (some junto com os controles) ----------
    Item {
        id: top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Theme.toolbarHeight + 20
        opacity: page.controlsVisible ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.durationNav } }

        // Sombra suave para o texto ficar legível sobre qualquer imagem
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0.55) }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0) }
            }
        }
        HoverHandler { id: topHover }
        TitleBar {
            anchors.left: parent.left
            anchors.right: parent.right
            leftMargin: 10
            IconButton {
                icon: "back"
                onDark: true
                accessibleName: qsTr("Biblioteca")
                onClicked: page.libraryRequested()
            }
            Text {
                Layout.fillWidth: true
                text: Player.current.title || ""
                color: Theme.textOnDark
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
            }
            IconButton {
                id: moreButton
                icon: "more"
                onDark: true
                accessibleName: qsTr("Menu")
                onClicked: page.menuRequested(moreButton)
            }
        }
    }

    // ---------- Controles ----------
    VideoControls {
        id: controls
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 22
        width: Math.min(parent.width - 40, 860)
        opacity: page.controlsVisible ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.durationNav } }
        fullScreen: page.fullScreen
        onToggleFullScreen: page.toggleFullScreen()
        onQueueRequested: page.queueRequested()
        onSubtitleFileRequested: page.subtitleFileRequested()
        onNotify: message => page.notify(message)
        HoverHandler { id: controlsHover }
    }

    // Carregando / armazenando
    Rectangle {
        anchors.centerIn: parent
        visible: Player.engine.buffering
        width: 120
        height: 36
        radius: 18
        color: Qt.rgba(0, 0, 0, 0.55)
        Text {
            anchors.centerIn: parent
            text: qsTr("Carregando…")
            color: Theme.textOnDark
            font.pixelSize: Theme.fontSmall
        }
    }
}
