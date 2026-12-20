// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Barra flutuante dos vídeos (GlassPanel em forma de pílula). O vidro fica só nos controles: a
// imagem do vídeo nunca recebe transparência.
GlassPanel {
    id: bar

    readonly property bool menuOpen: subMenu.opened || audioMenu.opened || speedMenu.opened
                                     || chapterMenu.opened || adjustMenu.opened || adjustPanel.opened
    property bool fullScreen: false
    signal toggleFullScreen()
    signal queueRequested()
    signal menuRequested(var item)
    signal subtitleFileRequested()
    signal notify(string message)

    radius: Theme.dialogRadius
    implicitHeight: column.implicitHeight + 20

    function trackLabel(t, index) {
        let parts = []
        if (t.title) parts.push(t.title)
        if (t.lang) parts.push(t.lang.toUpperCase())
        if (parts.length === 0) parts.push(qsTr("Faixa %1").arg(index + 1))
        let extra = []
        if (t.codec) extra.push(t.codec)
        if (t.channels > 0) extra.push(t.channels === 6 ? "5.1" : t.channels === 8 ? "7.1" : t.channels + " ch")
        if (t.external) extra.push(qsTr("externa"))
        return parts.join(" · ") + (extra.length > 0 ? "   (" + extra.join(", ") + ")" : "")
    }
    function check(on) { return on ? "✓   " : "      " }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 10
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 2

        TimeSlider { Layout.fillWidth: true }

        RowLayout {
            Layout.fillWidth: true
            spacing: 2

            IconButton {
                icon: Player.playing ? "pause" : "play"
                iconSize: 22
                accessibleName: Player.playing ? qsTr("Pausar") : qsTr("Reproduzir")
                onClicked: Player.togglePlay()
            }
            IconButton { icon: "rewind"; accessibleName: qsTr("Voltar 10 segundos"); onClicked: Player.seekRelative(-10) }
            IconButton { icon: "forward"; accessibleName: qsTr("Avançar 10 segundos"); onClicked: Player.seekRelative(10) }
            IconButton {
                visible: Player.queue.count > 1
                icon: "next"
                accessibleName: qsTr("Próximo")
                onClicked: Player.next()
            }
            VolumeControl { sliderWidth: bar.width > 640 ? 90 : 0 }

            Item { Layout.fillWidth: true }

            IconButton {
                id: subButton
                icon: "subtitles"
                checked: Player.engine.subtitleTrack > 0
                accessibleName: qsTr("Legendas")
                onClicked: subMenu.popup(subButton, subButton.width - Theme.menuWidth, -subMenu.implicitHeight - 6)
            }
            IconButton {
                id: audioButton
                icon: "audiotrack"
                visible: Player.engine.audioTracks.length > 1
                accessibleName: qsTr("Faixa de áudio")
                onClicked: audioMenu.popup(audioButton, audioButton.width - Theme.menuWidth, -audioMenu.implicitHeight - 6)
            }
            IconButton {
                id: chapterButton
                icon: "chapters"
                visible: Player.engine.chapters.length > 1
                accessibleName: qsTr("Capítulos")
                onClicked: chapterMenu.popup(chapterButton, chapterButton.width - Theme.menuWidth, -chapterMenu.implicitHeight - 6)
            }
            Rectangle {
                id: speedButton
                implicitWidth: speedText.implicitWidth + 16
                implicitHeight: Theme.toolbarButtonSize
                radius: Theme.itemRadius
                color: speedHover.hovered ? Theme.hover : "transparent"
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Velocidade %1×").arg(Player.engine.speed)
                Text {
                    id: speedText
                    anchors.centerIn: parent
                    text: Player.engine.speed.toLocaleString(Qt.locale(), "f", Player.engine.speed % 1 === 0 ? 0 : 2) + "×"
                    color: Math.abs(Player.engine.speed - 1) > 0.001 ? Theme.accent : Theme.text
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                }
                HoverHandler { id: speedHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: speedMenu.popup(speedButton, speedButton.width - Theme.menuWidth, -speedMenu.implicitHeight - 6) }
            }
            IconButton {
                id: adjustButton
                icon: "adjust"
                accessibleName: qsTr("Imagem")
                onClicked: adjustMenu.popup(adjustButton, adjustButton.width - Theme.menuWidth, -adjustMenu.implicitHeight - 6)
            }
            IconButton {
                icon: "camera"
                visible: bar.width > 560
                accessibleName: qsTr("Capturar quadro")
                onClicked: bar.notify(Player.takeScreenshot())
            }
            IconButton {
                icon: "queue"
                visible: Player.queue.count > 1
                accessibleName: qsTr("Fila")
                onClicked: bar.queueRequested()
            }
            IconButton {
                icon: bar.fullScreen ? "unfullscreen" : "fullscreen"
                accessibleName: bar.fullScreen ? qsTr("Sair da tela cheia") : qsTr("Tela cheia")
                onClicked: bar.toggleFullScreen()
            }
        }
    }

    // ---------- Legendas ----------
    GlassMenu {
        id: subMenu
        GlassMenuItem {
            text: bar.check(Player.engine.subtitleTrack <= 0) + qsTr("Desativadas")
            onTriggered: Player.engine.subtitleTrack = 0
        }
        Instantiator {
            model: Player.engine.subtitleTracks
            delegate: GlassMenuItem {
                id: subItem
                required property var modelData
                required property int index
                text: bar.check(Player.engine.subtitleTrack === subItem.modelData.id) + bar.trackLabel(subItem.modelData, subItem.index)
                onTriggered: Player.engine.subtitleTrack = subItem.modelData.id
            }
            onObjectAdded: (index, object) => subMenu.insertItem(index + 1, object)
            onObjectRemoved: (index, object) => subMenu.removeItem(object)
        }
        GlassMenuSeparator {}
        GlassMenuItem { text: qsTr("Carregar arquivo de legenda…"); onTriggered: bar.subtitleFileRequested() }
        GlassMenu {
            title: qsTr("Sincronização (%1 s)").arg(Player.subtitleDelay.toLocaleString(Qt.locale(), "f", 1))
            GlassMenuItem { text: qsTr("Adiantar 0,1 s"); onTriggered: Player.subtitleDelay -= 0.1 }
            GlassMenuItem { text: qsTr("Atrasar 0,1 s"); onTriggered: Player.subtitleDelay += 0.1 }
            GlassMenuItem { text: qsTr("Adiantar 1 s"); onTriggered: Player.subtitleDelay -= 1 }
            GlassMenuItem { text: qsTr("Atrasar 1 s"); onTriggered: Player.subtitleDelay += 1 }
            GlassMenuSeparator {}
            GlassMenuItem { text: qsTr("Sem ajuste"); enabled: Player.subtitleDelay !== 0; onTriggered: Player.subtitleDelay = 0 }
        }
        GlassMenu {
            title: qsTr("Tamanho do texto")
            GlassMenuItem { text: qsTr("Maior"); onTriggered: Settings.subtitleSize = Settings.subtitleSize + 4 }
            GlassMenuItem { text: qsTr("Menor"); onTriggered: Settings.subtitleSize = Settings.subtitleSize - 4 }
        }
        GlassMenuItem { text: qsTr("Aparência das legendas…"); onTriggered: AudireApp.openSettings("subtitles") }
    }

    // ---------- Áudio ----------
    GlassMenu {
        id: audioMenu
        Instantiator {
            model: Player.engine.audioTracks
            delegate: GlassMenuItem {
                id: audioItem
                required property var modelData
                required property int index
                text: bar.check(Player.engine.audioTrack === audioItem.modelData.id) + bar.trackLabel(audioItem.modelData, audioItem.index)
                onTriggered: Player.engine.audioTrack = audioItem.modelData.id
            }
            onObjectAdded: (index, object) => audioMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => audioMenu.removeItem(object)
        }
    }

    // ---------- Capítulos ----------
    GlassMenu {
        id: chapterMenu
        Instantiator {
            model: Player.engine.chapters
            delegate: GlassMenuItem {
                id: chapterItem
                required property var modelData
                required property int index
                text: bar.check(Player.engine.chapter === chapterItem.index)
                      + (chapterItem.modelData.title !== "" ? chapterItem.modelData.title : qsTr("Capítulo %1").arg(chapterItem.index + 1))
                      + "   " + AudireApp.formatTime(chapterItem.modelData.time)
                onTriggered: Player.engine.chapter = chapterItem.index
            }
            onObjectAdded: (index, object) => chapterMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => chapterMenu.removeItem(object)
        }
    }

    // ---------- Velocidade ----------
    GlassMenu {
        id: speedMenu
        Repeater {
            model: [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0]
            delegate: GlassMenuItem {
                id: speedItem
                required property real modelData
                text: bar.check(Math.abs(Player.engine.speed - speedItem.modelData) < 0.001)
                      + (speedItem.modelData === 1 ? qsTr("Normal") : speedItem.modelData.toLocaleString(Qt.locale(), "f", 2) + "×")
                onTriggered: Player.setSpeed(speedItem.modelData)
            }
        }
    }

    // ---------- Imagem ----------
    GlassMenu {
        id: adjustMenu
        GlassMenu {
            title: qsTr("Proporção")
            Repeater {
                model: [{ v: "auto", t: qsTr("Automática (do arquivo)") }, { v: "16:9", t: "16:9" }, { v: "4:3", t: "4:3" },
                        { v: "2.35:1", t: "2,35:1" }, { v: "1.85:1", t: "1,85:1" }, { v: "1:1", t: "1:1" }]
                delegate: GlassMenuItem {
                    id: aspectItem
                    required property var modelData
                    text: bar.check(Player.aspect === aspectItem.modelData.v) + aspectItem.modelData.t
                    onTriggered: Player.aspect = aspectItem.modelData.v
                }
            }
        }
        GlassMenu {
            id: videoTrackMenu
            title: qsTr("Faixa de vídeo")
            enabled: Player.engine.videoTracks.length > 1
            Instantiator {
                model: Player.engine.videoTracks
                delegate: GlassMenuItem {
                    id: vItem
                    required property var modelData
                    required property int index
                    text: bar.check(Player.engine.videoTrack === vItem.modelData.id)
                          + (vItem.modelData.title || qsTr("Faixa %1").arg(vItem.index + 1))
                          + (vItem.modelData.width > 0 ? "   (" + vItem.modelData.codec + ", " + vItem.modelData.width + "×" + vItem.modelData.height + ")" : "")
                    onTriggered: Player.engine.videoTrack = vItem.modelData.id
                }
                onObjectAdded: (index, object) => videoTrackMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => videoTrackMenu.removeItem(object)
            }
        }
        GlassMenuItem { text: qsTr("Girar 90° à direita"); onTriggered: Player.rotation = Player.rotation + 90 }
        GlassMenuItem { text: qsTr("Girar 90° à esquerda"); onTriggered: Player.rotation = Player.rotation - 90 }
        GlassMenuSeparator {}
        GlassMenuItem { text: qsTr("Aproximar"); onTriggered: Player.zoom = Player.zoom + 0.1 }
        GlassMenuItem { text: qsTr("Afastar"); onTriggered: Player.zoom = Player.zoom - 0.1 }
        GlassMenuSeparator {}
        GlassMenuItem { text: qsTr("Brilho, contraste e cor…"); onTriggered: adjustPanel.open() }
        GlassMenuItem { text: qsTr("Restaurar imagem original"); onTriggered: Player.resetVideoAdjustments() }
        GlassMenuSeparator {}
        GlassMenuItem {
            text: qsTr("Decodificação: %1").arg(Player.engine.hwdecCurrent !== "" && Player.engine.hwdecCurrent !== "no"
                                                ? qsTr("por hardware (%1)").arg(Player.engine.hwdecCurrent) : qsTr("por software"))
            enabled: false
        }
    }

    Popup {
        id: adjustPanel
        parent: bar
        x: bar.width - width
        y: -height - 8
        width: 300
        padding: 16
        background: Rectangle { radius: Theme.dialogRadius; color: Theme.menuBg; border.color: Theme.border }
        component AdjustRow: RowLayout {
            id: ar
            property string label
            property int value
            signal changed(int v)
            Layout.fillWidth: true
            spacing: 8
            Text { Layout.preferredWidth: 80; text: ar.label; color: Theme.text; font.pixelSize: Theme.fontSmall }
            GlassSlider {
                Layout.fillWidth: true
                from: -100; to: 100; stepSize: 1
                value: ar.value
                onMoved: ar.changed(Math.round(value))
                Accessible.name: ar.label
            }
            Text { Layout.preferredWidth: 30; text: ar.value; color: Theme.subtext; font.pixelSize: Theme.fontCaption; horizontalAlignment: Text.AlignRight }
        }
        contentItem: ColumnLayout {
            spacing: 6
            AdjustRow { label: qsTr("Brilho"); value: Player.brightness; onChanged: v => Player.brightness = v }
            AdjustRow { label: qsTr("Contraste"); value: Player.contrast; onChanged: v => Player.contrast = v }
            AdjustRow { label: qsTr("Saturação"); value: Player.saturation; onChanged: v => Player.saturation = v }
            AdjustRow { label: qsTr("Gama"); value: Player.gamma; onChanged: v => Player.gamma = v }
            PillButton {
                Layout.alignment: Qt.AlignRight
                Layout.topMargin: 6
                text: qsTr("Restaurar")
                onClicked: { Player.brightness = 0; Player.contrast = 0; Player.saturation = 0; Player.gamma = 0 }
            }
        }
    }
}
