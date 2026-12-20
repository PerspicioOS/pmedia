// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Fila de reprodução (única para áudio e vídeo), num painel que entra pela direita e some
// quando não é necessário. Arrastar pela alça reordena; Ctrl e Shift selecionam vários; Delete
// remove da fila (o arquivo continua no computador).
GlassPanel {
    id: panel

    property bool shown: false
    property var selection: ({})       // uid -> true
    property int anchorRow: -1
    signal closeRequested()
    signal saveRequested()
    signal infoRequested(string path)
    signal addToPlaylistRequested(var paths)

    readonly property var queue: Player.queue

    function selectedRows() {
        const rows = []
        for (let i = 0; i < queue.count; ++i)
            if (selection[queue.get(i).uid]) rows.push(i)
        return rows
    }
    function selectedPaths() { return selectedRows().map(r => queue.get(r).path) }
    function removeSelected() {
        const rows = selectedRows()
        if (rows.length > 0) queue.removeRows(rows)
        selection = ({})
    }
    function click(row, uid, mouse) {
        const s = Object.assign({}, selection)
        if (mouse.modifiers & Qt.ControlModifier) {
            if (s[uid]) delete s[uid]; else s[uid] = true
            anchorRow = row
        } else if ((mouse.modifiers & Qt.ShiftModifier) && anchorRow >= 0) {
            for (let i = Math.min(anchorRow, row); i <= Math.max(anchorRow, row); ++i) s[queue.get(i).uid] = true
        } else {
            for (const k in s) delete s[k]
            s[uid] = true
            anchorRow = row
        }
        selection = s
    }

    radius: Theme.dialogRadius

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            spacing: 4
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    text: qsTr("Fila")
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.Heading
                }
                Text {
                    text: panel.queue.count === 0 ? qsTr("Vazia")
                        : qsTr("%n item(ns)", "", panel.queue.count) + "  ·  " + AudireApp.formatDuration(panel.queue.totalDurationMs)
                    color: Theme.subtext
                    font.pixelSize: Theme.fontCaption
                }
            }
            IconButton {
                id: queueMore
                icon: "more"
                accessibleName: qsTr("Opções da fila")
                onClicked: queueMenu.popup(queueMore, queueMore.width - Theme.menuWidth, queueMore.height + 4)
            }
            IconButton { icon: "close"; iconSize: 16; accessibleName: qsTr("Fechar a fila"); onClicked: panel.closeRequested() }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.queue
            spacing: 1
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            activeFocusOnTab: true
            currentIndex: panel.queue.currentIndex
            Keys.onDeletePressed: panel.removeSelected()
            Keys.onReturnPressed: { const r = panel.selectedRows(); if (r.length > 0) Player.playIndex(r[0]) }
            moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: Theme.durationFade } }

            delegate: TrackRow {
                id: qrow
                required property int index
                required property var model
                readonly property var uid: qrow.model.uid
                readonly property string filePath: qrow.model.path
                width: list.width
                implicitHeight: 48
                title: qrow.model.title
                subtitle: qrow.model.artist
                path: qrow.model.kind === 2 ? "" : qrow.model.path
                durationMs: qrow.model.durationMs
                playing: qrow.model.isCurrent
                selected: panel.selection[qrow.uid] === true
                onClicked: mouse => { list.forceActiveFocus(); panel.click(qrow.index, qrow.uid, mouse) }
                onActivated: Player.playIndex(qrow.index)
                onContextMenuRequested: (x, y) => {
                    if (!qrow.selected) { const s = {}; s[qrow.uid] = true; panel.selection = s; panel.anchorRow = qrow.index }
                    itemMenu.row = qrow.index
                    itemMenu.path = qrow.filePath
                    itemMenu.popup(qrow, x, y)
                }

                // Alça para arrastar e reordenar
                Item {
                    width: 20
                    height: 30
                    MediaIcon {
                        anchors.centerIn: parent
                        width: 16
                        height: 16
                        name: "drag"
                        color: Theme.subtext
                        opacity: handle.active ? 1 : 0.6
                    }
                    HoverHandler { cursorShape: Qt.SizeVerCursor }
                    DragHandler {
                        id: handle
                        target: null
                        yAxis.enabled: true
                        xAxis.enabled: false
                        property int startRow: -1
                        onActiveChanged: startRow = active ? qrow.index : -1
                        onTranslationChanged: {
                            if (startRow < 0) return
                            const step = qrow.height + list.spacing
                            const target = Math.max(0, Math.min(panel.queue.count - 1, startRow + Math.round(translation.y / step)))
                            if (target !== qrow.index) panel.queue.move(qrow.index, target)
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Arrastar para reordenar")
                }
            }

            EmptyState {
                anchors.fill: parent
                visible: list.count === 0
                message: qsTr("Nada na fila")
            }
        }
    }

    GlassMenu {
        id: itemMenu
        property int row: -1
        property string path
        readonly property int selectedCount: panel.selectedRows().length
        GlassMenuItem { text: qsTr("Tocar agora"); onTriggered: Player.playIndex(itemMenu.row) }
        GlassMenuItem {
            text: qsTr("Tocar a seguir")
            enabled: itemMenu.row !== panel.queue.currentIndex
            onTriggered: {
                const cur = panel.queue.currentIndex
                const target = itemMenu.row > cur ? cur + 1 : cur
                panel.queue.move(itemMenu.row, Math.max(0, target))
            }
        }
        GlassMenuItem { text: qsTr("Adicionar à lista…"); onTriggered: panel.addToPlaylistRequested(panel.selectedPaths()) }
        GlassMenuSeparator {}
        GlassMenuItem {
            text: itemMenu.selectedCount > 1 ? qsTr("Remover %1 itens da fila").arg(itemMenu.selectedCount) : qsTr("Remover da fila")
            onTriggered: panel.removeSelected()
        }
        GlassMenuItem { text: qsTr("Mostrar na pasta"); onTriggered: AudireApp.showInFolder(itemMenu.path) }
        GlassMenuItem { text: qsTr("Informações…"); onTriggered: panel.infoRequested(itemMenu.path) }
    }

    GlassMenu {
        id: queueMenu
        GlassMenuItem { text: qsTr("Salvar como lista…"); enabled: panel.queue.count > 0; onTriggered: panel.saveRequested() }
        GlassMenuItem {
            text: (panel.queue.shuffle ? "✓   " : "      ") + qsTr("Aleatório")
            onTriggered: Player.toggleShuffle()
        }
        GlassMenuItem {
            text: Player.queue.repeatMode === 2 ? qsTr("Repetição: faixa") : Player.queue.repeatMode === 1 ? qsTr("Repetição: lista") : qsTr("Repetição: desligada")
            onTriggered: Player.cycleRepeat()
        }
        GlassMenuSeparator {}
        GlassMenuItem { text: qsTr("Limpar a fila"); enabled: panel.queue.count > 0; onTriggered: { Player.clearQueue(); panel.selection = ({}) } }
    }
}
