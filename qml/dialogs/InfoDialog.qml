// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Informações do arquivo: etiquetas e dados técnicos (formato, taxa de amostragem, bits, taxa
// de bits) e, para o que está tocando, a decodificação EFETIVAMENTE em uso (por hardware ou
// software), a saída de áudio e quadros perdidos.
GlassDialog {
    id: dialog

    property string path
    property var rows: []

    width: 460

    function showFor(p) {
        if (!p) return
        path = p
        const isCurrent = Player.active && Player.current.path === p
        const lib = Library.trackDetails(p)
        const t = isCurrent ? Player.technicalInfo() : ({})
        const r = []
        const add = (label, value) => { if (value !== undefined && value !== null && value !== "" && value !== 0) r.push({ label: label, value: String(value) }) }
        add(qsTr("Título"), lib.title)
        add(qsTr("Artista"), lib.artist)
        add(qsTr("Artista do álbum"), lib.albumArtist)
        add(qsTr("Álbum"), lib.album)
        add(qsTr("Ano"), lib.year)
        add(qsTr("Gênero"), lib.genre)
        add(qsTr("Faixa"), lib.track)
        add(qsTr("Disco"), lib.disc)
        add(qsTr("Compositor"), lib.composer)
        add(qsTr("Duração"), lib.durationMs > 0 ? PMediaApp.formatTime(lib.durationMs / 1000) : "")
        add(qsTr("Formato"), (t.audioCodec || lib.codec || "").toUpperCase())
        if (t.container) add(qsTr("Contêiner"), t.container.split(",")[0])
        add(qsTr("Taxa de amostragem"), (t.sampleRate || lib.sampleRate) ? ((t.sampleRate || lib.sampleRate) / 1000).toLocaleString(Qt.locale(), "f", 1) + " kHz" : "")
        add(qsTr("Bits"), t.bits || lib.bits)
        add(qsTr("Canais"), t.channels || lib.channels)
        add(qsTr("Taxa de bits"), (t.bitrate || lib.bitrate) ? Math.round((t.bitrate || lib.bitrate) / 1000) + " kbit/s" : "")
        if (t.videoCodec) {
            add(qsTr("Vídeo"), t.videoCodec.toUpperCase() + "  " + t.width + " × " + t.height)
            add(qsTr("Decodificação"), t.hwdec && t.hwdec !== "no" ? qsTr("por hardware (%1)").arg(t.hwdec) : qsTr("por software"))
            if (t.pixelFormat) add(qsTr("Formato de pixel"), t.pixelFormat)
            add(qsTr("Quadros perdidos"), String(t.droppedFrames))
        }
        if (isCurrent) {
            add(qsTr("Saída de áudio"), t.audioDevice === "auto" ? qsTr("Automática (sistema)") : t.audioDevice)
            if (t.outputRate) add(qsTr("Taxa na saída"), (t.outputRate / 1000).toLocaleString(Qt.locale(), "f", 1) + " kHz")
        }
        add(qsTr("Tamanho"), (t.size || lib.size) ? PMediaApp.formatSize(t.size || lib.size) : "")
        rows = r
        open()
    }

    contentItem: ColumnLayout {
        spacing: 12
        Text {
            Layout.fillWidth: true
            text: qsTr("Informações")
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }
        Text {
            Layout.fillWidth: true
            text: PMediaApp.displayPath(dialog.path)
            color: Theme.subtext
            font.pixelSize: Theme.fontCaption
            wrapMode: Text.WrapAnywhere
            textFormat: Text.PlainText
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 16
            rowSpacing: 6
            Repeater {
                // Rótulo e valor alternados (duas colunas)
                model: {
                    const cells = []
                    for (const r of dialog.rows) { cells.push(r.label); cells.push(r.value) }
                    return cells
                }
                delegate: Text {
                    id: cell
                    required property var modelData
                    required property int index
                    readonly property bool isValue: cell.index % 2 === 1
                    Layout.fillWidth: cell.isValue
                    text: cell.modelData
                    color: cell.isValue ? Theme.text : Theme.subtext
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            PillButton { text: qsTr("Mostrar na pasta"); onClicked: PMediaApp.showInFolder(dialog.path) }
            Item { Layout.fillWidth: true }
            PillButton { text: qsTr("Fechar"); primary: true; onClicked: dialog.close() }
        }
    }
}
