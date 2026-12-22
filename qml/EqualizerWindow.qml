// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Equalizador gráfico de 10 bandas, numa janela discreta aberta pelo menu (não ocupa a janela
// principal). Começa desligado. Reforços em qualquer banda reduzem automaticamente o volume de
// entrada na mesma medida, para o som não distorcer.
GlassWindow {
    id: eqWindow

    readonly property var bands: ["31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"]
    readonly property var presets: [
        { id: "flat", name: qsTr("Plano"), g: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0] },
        { id: "rock", name: qsTr("Rock"), g: [4, 3, 2, 0, -1, -1, 1, 2, 3, 4] },
        { id: "pop", name: qsTr("Pop"), g: [-1, 1, 2, 3, 2, 0, -1, -1, 1, 1] },
        { id: "jazz", name: qsTr("Jazz"), g: [3, 2, 1, 2, -1, -1, 0, 1, 2, 3] },
        { id: "classical", name: qsTr("Clássica"), g: [3, 2, 1, 0, 0, 0, -1, -1, 0, 2] },
        { id: "electronic", name: qsTr("Eletrônica"), g: [5, 4, 1, 0, -2, 1, 0, 1, 4, 5] },
        { id: "hiphop", name: qsTr("Hip-hop"), g: [5, 4, 1, 2, -1, -1, 1, -1, 1, 2] },
        { id: "acoustic", name: qsTr("Acústico"), g: [3, 3, 2, 1, 1, 1, 2, 2, 2, 1] },
        { id: "vocal", name: qsTr("Voz"), g: [-2, -2, -1, 1, 3, 3, 3, 2, 0, -1] },
        { id: "bass", name: qsTr("Reforço de graves"), g: [6, 5, 4, 2, 1, 0, 0, 0, 0, 0] },
        { id: "treble", name: qsTr("Reforço de agudos"), g: [0, 0, 0, 0, 0, 1, 2, 4, 5, 6] },
        { id: "loudness", name: qsTr("Volume baixo"), g: [5, 4, 2, 0, -1, 0, 0, 1, 3, 4] }
    ]
    property var gains: Settings.eqGains.split(",").map(Number)

    function setGain(i, v) {
        const g = gains.slice()
        g[i] = Math.round(v * 2) / 2
        Settings.eqGains = g.join(",")
        Settings.eqCustomGains = Settings.eqGains
        Settings.eqPreset = "custom"
    }
    function applyPreset(id) {
        if (id === "custom") {
            Settings.eqGains = Settings.eqCustomGains
        } else {
            for (const p of presets)
                if (p.id === id) Settings.eqGains = p.g.join(",")
        }
        Settings.eqPreset = id
        if (!Settings.eqEnabled && id !== "flat") Settings.eqEnabled = true
    }
    readonly property real maxBoost: Math.max(0, Math.max.apply(null, gains))

    width: 660
    height: 420
    minimumWidth: 560
    minimumHeight: 380
    title: qsTr("Equalizador")
    frameColor: Qt.rgba(Theme.windowBg.r, Theme.windowBg.g, Theme.windowBg.b,
                        Theme.blur && Settings.blur ? Settings.opacity / 100 : Math.max(0.95, Settings.opacity / 100))

    Shortcut { sequence: "Escape"; onActivated: eqWindow.close() }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TitleBar {
            leftMargin: 18
            Text {
                text: qsTr("Equalizador")
                color: Theme.text
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }
            SettingSwitch {
                Layout.leftMargin: 10
                checked: Settings.eqEnabled
                text: Settings.eqEnabled ? qsTr("Ligado") : qsTr("Desligado")
                Accessible.name: qsTr("Equalizador ligado")
                onToggled: c => Settings.eqEnabled = c
            }
            Item { Layout.fillWidth: true }
            OptionSelector {
                options: {
                    const list = eqWindow.presets.map(p => ({ value: p.id, text: p.name }))
                    list.push({ value: "custom", text: qsTr("Personalizado") })
                    return list
                }
                value: Settings.eqPreset
                onActivated: v => eqWindow.applyPreset(v)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            spacing: 6
            opacity: Settings.eqEnabled ? 1 : Theme.opacityDisabled
            Behavior on opacity { NumberAnimation { duration: Theme.durationFade } }

            // Pré-amplificação
            ColumnLayout {
                spacing: 4
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: (Settings.eqPreamp > 0 ? "+" : "") + Settings.eqPreamp.toLocaleString(Qt.locale(), "f", 1)
                    color: Theme.text
                    font.pixelSize: Theme.fontCaption
                }
                EqSlider {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.fillHeight: true
                    from: -12; to: 12; stepSize: 0.5
                    value: Settings.eqPreamp
                    enabled: Settings.eqEnabled
                    onMoved: Settings.eqPreamp = value
                    Accessible.name: qsTr("Pré-amplificação")
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Pré")
                    color: Theme.subtext
                    font.pixelSize: Theme.fontCaption
                }
            }

            Separator { vertical: true; Layout.fillHeight: true; Layout.leftMargin: 8; Layout.rightMargin: 8 }

            Repeater {
                model: 10
                delegate: ColumnLayout {
                    id: band
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 10       // as dez bandas dividem a largura por igual
                    spacing: 4
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        readonly property real g: eqWindow.gains[band.index] || 0
                        text: (g > 0 ? "+" : "") + g.toLocaleString(Qt.locale(), "f", g % 1 === 0 ? 0 : 1)
                        color: Theme.text
                        font.pixelSize: Theme.fontCaption
                    }
                    EqSlider {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.fillHeight: true
                        from: -12; to: 12; stepSize: 0.5
                        value: eqWindow.gains[band.index] || 0
                        enabled: Settings.eqEnabled
                        onMoved: eqWindow.setGain(band.index, value)
                        Accessible.name: qsTr("%1 Hz").arg(eqWindow.bands[band.index])
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: eqWindow.bands[band.index]
                        color: Theme.subtext
                        font.pixelSize: Theme.fontCaption
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            spacing: 10
            Text {
                Layout.fillWidth: true
                text: Settings.eqEnabled && eqWindow.maxBoost > 0
                      ? qsTr("Volume de entrada reduzido em %1 dB para não distorcer.").arg(eqWindow.maxBoost.toLocaleString(Qt.locale(), "f", 1))
                      : Settings.eqEnabled && Settings.eqPreamp > 0 ? qsTr("Pré-amplificação positiva: um limitador evita distorção.")
                      : qsTr("Escala de −12 a +12 dB por banda.")
                color: Theme.subtext
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.Wrap
            }
            PillButton {
                text: qsTr("Restaurar padrão")
                onClicked: { Settings.eqPreamp = 0; eqWindow.applyPreset("flat") }
            }
        }
    }
}
