// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Biblioteca musical: só indexa as pastas que o usuário escolheu, sem copiar nem mover nada.
Item {
    id: lib

    // all/songs, artists, albums, genres, folders, favorites, recent, playlists, playlist
    property string category: "songs"
    property var detail: null           // álbum, artista, gênero ou pasta aberta: {kind, name, subtitle, filter, coverPath, year}
    property int playlistId: -1
    property string search: ""
    property var selection: ({})        // caminho -> true
    property int anchorRow: -1

    signal addFolderRequested()
    signal playlistMenuRequested(var paths, var item, real x, real y)
    signal notify(string message)
    signal renamePlaylistRequested(int id)
    signal deletePlaylistRequested(int id)
    signal exportPlaylistRequested(int id)
    signal infoRequested(string path)

    readonly property bool empty: Library.folders.length === 0
    readonly property bool trackView: detail !== null || ["songs", "favorites", "recent"].indexOf(category) >= 0
    readonly property bool searchable: category !== "playlist" && category !== "playlists"
    readonly property string title: {
        if (detail !== null) return detail.name !== "" ? detail.name : qsTr("Desconhecido")
        switch (category) {
        case "artists": return qsTr("Artistas")
        case "albums": return qsTr("Álbuns")
        case "genres": return qsTr("Gêneros")
        case "folders": return qsTr("Pastas")
        case "favorites": return qsTr("Favoritos")
        case "recent": return qsTr("Adicionados recentemente")
        case "playlists": return qsTr("Listas de reprodução")
        case "playlist": { Library.playlistRevision; return Library.playlistName(playlistId) }
        default: return qsTr("Todas as músicas")
        }
    }

    onCategoryChanged: { detail = null; clearSelection() }
    onDetailChanged: clearSelection()

    function clearSelection() { selection = ({}); anchorRow = -1 }
    function selectedPaths() { return Object.keys(selection) }
    function isSelected(path) { return selection[path] === true }

    // Seleção: clique simples, Ctrl (alternar) e Shift (intervalo)
    function handleClick(model, row, path, mouse) {
        const s = Object.assign({}, selection)
        if (mouse.modifiers & Qt.ControlModifier) {
            if (s[path]) delete s[path]; else s[path] = true
            anchorRow = row
        } else if ((mouse.modifiers & Qt.ShiftModifier) && anchorRow >= 0) {
            const a = Math.min(anchorRow, row), b = Math.max(anchorRow, row)
            for (let i = a; i <= b; ++i) {
                const p = model.get(i).path
                if (p) s[p] = true
            }
        } else {
            for (const k in s) delete s[k]
            s[path] = true
            anchorRow = row
        }
        selection = s
    }

    function pathsFor(path) {
        // Ações valem para a seleção quando o item clicado faz parte dela
        if (isSelected(path) && selectedPaths().length > 1) return selectedPaths()
        return [path]
    }

    TracksModel {
        id: tracks
        category: lib.detail !== null ? lib.detail.kind
                : lib.category === "songs" ? "all" : lib.category
        filterValue: lib.detail !== null ? lib.detail.filter : ({})
        search: lib.trackView ? lib.search : ""
    }
    CategoryModel {
        id: groups
        kind: lib.category === "artists" ? "artist" : lib.category === "genres" ? "genre"
            : lib.category === "folders" ? "folder" : "album"
        search: lib.trackView ? "" : lib.search
    }

    // ---------- Menu de contexto das faixas ----------
    GlassMenu {
        id: trackMenu
        property var paths: []
        property string path
        property int row: -1
        property bool inPlaylist: false
        GlassMenuItem { text: qsTr("Tocar"); onTriggered: Player.playList(trackMenu.paths, 0) }
        GlassMenuItem { text: qsTr("Tocar a seguir"); onTriggered: Player.enqueue(trackMenu.paths, true) }
        GlassMenuItem { text: qsTr("Adicionar à fila"); onTriggered: Player.enqueue(trackMenu.paths, false) }
        GlassMenuItem { text: qsTr("Adicionar à lista…"); onTriggered: lib.playlistMenuRequested(trackMenu.paths, null, 0, 0) }
        GlassMenuSeparator {}
        GlassMenuItem {
            visible: trackMenu.paths.length === 1 && !trackMenu.inPlaylist
            text: Library.isFavorite(trackMenu.path) ? qsTr("Remover dos favoritos") : qsTr("Adicionar aos favoritos")
            onTriggered: Library.toggleFavorite(trackMenu.path)
        }
        GlassMenuItem {
            visible: trackMenu.inPlaylist
            text: trackMenu.paths.length > 1 ? qsTr("Remover %1 itens da lista").arg(trackMenu.paths.length) : qsTr("Remover da lista")
            onTriggered: lib.removeFromPlaylist()
        }
        GlassMenuItem {
            visible: trackMenu.inPlaylist && trackMenu.paths.length === 1
            text: qsTr("Mover para cima")
            enabled: trackMenu.row > 0
            onTriggered: Library.movePlaylistItem(lib.playlistId, trackMenu.row, trackMenu.row - 1)
        }
        GlassMenuItem {
            visible: trackMenu.inPlaylist && trackMenu.paths.length === 1
            text: qsTr("Mover para baixo")
            enabled: trackMenu.row < playlistView.count - 1
            onTriggered: Library.movePlaylistItem(lib.playlistId, trackMenu.row, trackMenu.row + 1)
        }
        GlassMenuItem { visible: trackMenu.paths.length === 1; text: qsTr("Mostrar na pasta"); onTriggered: AudireApp.showInFolder(trackMenu.path) }
        GlassMenuItem { visible: trackMenu.paths.length === 1; text: qsTr("Informações…"); onTriggered: lib.infoRequested(trackMenu.path) }
    }

    function openTrackMenu(item, x, y, path, row, inPlaylist) {
        if (!isSelected(path)) { selection = ({}); const s = {}; s[path] = true; selection = s; anchorRow = row }
        trackMenu.paths = pathsFor(path)
        trackMenu.path = path
        trackMenu.row = row
        trackMenu.inPlaylist = inPlaylist
        trackMenu.popup(item, x, y)
    }

    function removeFromPlaylist() {
        const items = Library.playlistItems(playlistId)
        const positions = []
        for (let i = 0; i < items.length; ++i)
            if (isSelected(items[i].path)) positions.push(i)
        if (positions.length === 0 && trackMenu.row >= 0) positions.push(trackMenu.row)
        Library.removeFromPlaylist(playlistId, positions)
        clearSelection()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Indexação em andamento
        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            Layout.bottomMargin: 8
            visible: Library.scanning
            spacing: 4
            Text {
                text: Library.scanTotal > 0 ? qsTr("Atualizando a biblioteca… %1 de %2").arg(Library.scanDone).arg(Library.scanTotal)
                                            : qsTr("Procurando músicas nas pastas…")
                color: Theme.subtext
                font.pixelSize: Theme.fontCaption
            }
            GlassProgressBar {
                Layout.fillWidth: true
                value: Library.scanTotal > 0 ? Library.scanDone / Library.scanTotal : -1
                running: Library.scanning
            }
        }

        // Biblioteca vazia
        EmptyState {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: lib.empty && lib.category !== "playlists" && lib.category !== "playlist"
            iconSource: "image://icon/folder-music"
            title: qsTr("Sua biblioteca está vazia")
            message: qsTr("Escolha as pastas onde ficam suas músicas. O Audire só lê os arquivos: nada é copiado, movido ou alterado, e nenhuma outra pasta é examinada.")
            actionText: qsTr("Adicionar pasta de músicas")
            onActionTriggered: lib.addFolderRequested()
        }

        // ---------- Faixas ----------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: lib.trackView && !lib.empty
            spacing: 0

            // Cabeçalho (com capa quando é um álbum)
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 22
                Layout.rightMargin: 22
                Layout.bottomMargin: 10
                spacing: 16

                CoverArt {
                    visible: lib.detail !== null && lib.detail.kind === "album"
                    Layout.preferredWidth: 120
                    Layout.preferredHeight: 120
                    radius: Theme.itemRadius + 2
                    source: lib.detail !== null && lib.detail.coverPath ? AudireApp.coverUrl(lib.detail.coverPath) : ""
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        visible: lib.detail !== null && lib.detail.subtitle !== ""
                        Layout.fillWidth: true
                        text: lib.detail !== null ? lib.detail.subtitle : ""
                        color: Theme.text
                        font.pixelSize: Theme.fontLarge
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: {
                            let parts = [qsTr("%n música(s)", "", tracks.count)]
                            if (tracks.totalDurationMs > 0) parts.push(AudireApp.formatDuration(tracks.totalDurationMs))
                            if (lib.detail !== null && lib.detail.year > 0) parts.push(lib.detail.year)
                            return parts.join("  ·  ")
                        }
                        color: Theme.subtext
                        font.pixelSize: Theme.fontSmall
                    }
                    RowLayout {
                        Layout.topMargin: 6
                        spacing: 8
                        PillButton {
                            text: qsTr("Tocar")
                            primary: true
                            enabled: tracks.count > 0
                            onClicked: Player.playList(tracks.allPaths(), 0, false)
                        }
                        PillButton {
                            text: qsTr("Aleatório")
                            enabled: tracks.count > 1
                            onClicked: Player.playList(tracks.allPaths(), -1, true)
                        }
                        Item { Layout.fillWidth: true }
                        OptionSelector {
                            visible: lib.detail === null || lib.detail.kind !== "album"
                            options: [
                                { value: "title", text: qsTr("Título") },
                                { value: "artist", text: qsTr("Artista") },
                                { value: "album", text: qsTr("Álbum") },
                                { value: "duration", text: qsTr("Duração") },
                                { value: "added", text: qsTr("Data de adição") }
                            ]
                            value: tracks.sort
                            onActivated: v => tracks.sort = v
                        }
                    }
                }
            }

            ListView {
                id: trackView
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                clip: true
                model: tracks
                spacing: 1
                reuseItems: true
                cacheBuffer: 400
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                activeFocusOnTab: true
                keyNavigationEnabled: true
                highlightFollowsCurrentItem: false
                Keys.onReturnPressed: if (currentIndex >= 0) Player.playList(tracks.allPaths(), currentIndex)

                delegate: TrackRow {
                    id: trow
                    required property int index
                    required property var model
                    width: trackView.width
                    title: trow.model.title
                    subtitle: [trow.model.artist, trow.model.album].filter(s => s !== "").join("  ·  ")
                    path: trow.model.path
                    durationMs: trow.model.durationMs
                    showCover: lib.detail === null || lib.detail.kind !== "album"
                    number: trow.model.track
                    favorite: trow.model.favorite
                    selected: lib.isSelected(trow.path) || trackView.currentIndex === trow.index && trackView.activeFocus
                    playing: Player.active && Player.current.path === trow.path
                    onClicked: mouse => { trackView.currentIndex = trow.index; lib.handleClick(tracks, trow.index, trow.path, mouse) }
                    onActivated: Player.playList(tracks.allPaths(), trow.index)
                    onContextMenuRequested: (x, y) => lib.openTrackMenu(trow, x, y, trow.path, trow.index, false)
                }

                EmptyState {
                    anchors.fill: parent
                    visible: trackView.count === 0 && !Library.scanning
                    message: lib.search !== "" ? qsTr("Nada encontrado para «%1»").arg(lib.search)
                           : lib.category === "favorites" ? qsTr("Clique com o botão direito numa música para marcá-la como favorita")
                           : qsTr("Nenhuma música aqui")
                }
            }
        }

        // ---------- Álbuns (grade) ----------
        GridView {
            id: albumGrid
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            visible: !lib.trackView && lib.category === "albums" && !lib.empty
            clip: true
            model: lib.category === "albums" ? groups : null
            readonly property int columns: Math.max(2, Math.floor(width / 180))
            cellWidth: Math.floor((width - 4) / columns)
            cellHeight: cellWidth + 52
            reuseItems: true
            cacheBuffer: 600
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Item {
                id: cell
                required property string name
                required property string subtitle
                required property string coverPath
                required property var filter
                required property int year
                width: albumGrid.cellWidth
                height: albumGrid.cellHeight
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 4
                    radius: Theme.itemRadius + 2
                    color: cellHover.hovered ? Theme.hover : "transparent"
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6
                    CoverArt {
                        Layout.fillWidth: true
                        Layout.preferredHeight: width
                        radius: Theme.itemRadius
                        requestSize: 256
                        source: AudireApp.coverUrl(cell.coverPath)
                    }
                    Text {
                        Layout.fillWidth: true
                        text: cell.name
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: cell.subtitle !== "" ? cell.subtitle : qsTr("Artista desconhecido")
                        color: Theme.subtext
                        font.pixelSize: Theme.fontCaption
                        elide: Text.ElideRight
                    }
                }
                HoverHandler { id: cellHover; cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    onTapped: lib.detail = { kind: "album", name: cell.name, subtitle: cell.subtitle,
                                             filter: cell.filter, coverPath: cell.coverPath, year: cell.year }
                }
                Accessible.role: Accessible.Button
                Accessible.name: cell.name + ", " + cell.subtitle
            }

            EmptyState {
                anchors.fill: parent
                visible: albumGrid.count === 0 && !Library.scanning
                message: lib.search !== "" ? qsTr("Nada encontrado para «%1»").arg(lib.search) : qsTr("Nenhum álbum com etiquetas")
            }
        }

        // ---------- Artistas, gêneros e pastas (lista) ----------
        ListView {
            id: groupList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            visible: !lib.trackView && ["artists", "genres", "folders"].indexOf(lib.category) >= 0 && !lib.empty
            clip: true
            model: ["artists", "genres", "folders"].indexOf(lib.category) >= 0 ? groups : null
            spacing: 1
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: TrackRow {
                id: grow
                required property var model
                width: groupList.width
                readonly property string kind: lib.category === "artists" ? "artist" : lib.category === "genres" ? "genre" : "folder"
                title: grow.model.name !== "" ? grow.model.name
                     : grow.kind === "artist" ? qsTr("Artista desconhecido") : qsTr("Sem gênero")
                subtitle: grow.kind === "artist" ? qsTr("%n álbum(ns)", "", parseInt(grow.model.subtitle)) + "  ·  " + qsTr("%n música(s)", "", grow.model.count)
                        : grow.kind === "folder" ? AudireApp.displayPath(grow.model.subtitle) + "  ·  " + qsTr("%n música(s)", "", grow.model.count)
                        : qsTr("%n música(s)", "", grow.model.count)
                path: grow.model.coverPath
                onClicked: activated()
                onActivated: lib.detail = { kind: grow.kind, name: grow.title, subtitle: "", filter: grow.model.filter,
                                            coverPath: grow.model.coverPath, year: 0 }
                MediaIcon { width: 14; height: 14; name: "back"; rotation: 180; color: Theme.subtext }
            }

            EmptyState {
                anchors.fill: parent
                visible: groupList.count === 0 && !Library.scanning
                message: lib.search !== "" ? qsTr("Nada encontrado para «%1»").arg(lib.search) : qsTr("Nada aqui ainda")
            }
        }

        // ---------- Listas de reprodução ----------
        ListView {
            id: playlistsView
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            visible: lib.category === "playlists"
            clip: true
            spacing: 1
            boundsBehavior: Flickable.StopAtBounds
            model: {
                Library.playlistRevision
                return lib.category === "playlists" ? Library.playlists() : []
            }
            delegate: TrackRow {
                id: prow
                required property var modelData
                width: playlistsView.width
                title: prow.modelData.name
                subtitle: qsTr("%n item(ns)", "", prow.modelData.count)
                showCover: false
                onClicked: activated()
                onActivated: { lib.playlistId = prow.modelData.id; lib.category = "playlist" }
                onContextMenuRequested: (x, y) => { playlistMenu.id = prow.modelData.id; playlistMenu.popup(prow, x, y) }
                MediaIcon { width: 18; height: 18; name: "playlist"; color: Theme.subtext }
            }
            EmptyState {
                anchors.fill: parent
                visible: playlistsView.count === 0
                title: qsTr("Nenhuma lista ainda")
                message: qsTr("Crie uma lista pela barra lateral, salve a fila atual ou importe arquivos M3U, M3U8 e PLS.")
            }
        }

        GlassMenu {
            id: playlistMenu
            property int id: -1
            GlassMenuItem { text: qsTr("Tocar"); onTriggered: lib.playPlaylist(playlistMenu.id, false) }
            GlassMenuItem { text: qsTr("Adicionar à fila"); onTriggered: lib.enqueuePlaylist(playlistMenu.id) }
            GlassMenuSeparator {}
            GlassMenuItem { text: qsTr("Renomear…"); onTriggered: lib.renamePlaylistRequested(playlistMenu.id) }
            GlassMenuItem { text: qsTr("Exportar…"); onTriggered: lib.exportPlaylistRequested(playlistMenu.id) }
            GlassMenuItem { text: qsTr("Excluir lista…"); onTriggered: lib.deletePlaylistRequested(playlistMenu.id) }
        }

        // ---------- Uma lista ----------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: lib.category === "playlist"
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 22
                Layout.rightMargin: 22
                Layout.bottomMargin: 10
                spacing: 8
                Text {
                    text: qsTr("%n item(ns)", "", playlistView.count)
                    color: Theme.subtext
                    font.pixelSize: Theme.fontSmall
                }
                Item { Layout.fillWidth: true }
                PillButton {
                    text: qsTr("Tocar")
                    primary: true
                    enabled: playlistView.count > 0
                    onClicked: lib.playPlaylist(lib.playlistId, false)
                }
                PillButton {
                    text: qsTr("Aleatório")
                    enabled: playlistView.count > 1
                    onClicked: lib.playPlaylist(lib.playlistId, true)
                }
                IconButton {
                    id: plMore
                    icon: "more"
                    accessibleName: qsTr("Mais opções da lista")
                    onClicked: { playlistMenu.id = lib.playlistId; playlistMenu.popup(plMore, plMore.width - Theme.menuWidth, plMore.height + 4) }
                }
            }

            ListView {
                id: playlistView
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                clip: true
                spacing: 1
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                activeFocusOnTab: true
                model: {
                    Library.playlistRevision
                    return lib.category === "playlist" ? Library.playlistItems(lib.playlistId) : []
                }
                Keys.onDeletePressed: lib.removeFromPlaylist()
                delegate: TrackRow {
                    id: irow
                    required property var modelData
                    required property int index
                    width: playlistView.width
                    title: irow.modelData.title
                    subtitle: [irow.modelData.artist, irow.modelData.album].filter(s => s && s !== "").join("  ·  ")
                    path: irow.modelData.path
                    durationMs: irow.modelData.durationMs
                    missing: !irow.modelData.exists
                    selected: lib.isSelected(irow.modelData.path)
                    playing: Player.active && Player.current.path === irow.modelData.path
                    onClicked: mouse => { playlistView.forceActiveFocus(); lib.handleClick({ get: i => playlistView.model[i] }, irow.index, irow.modelData.path, mouse) }
                    onActivated: lib.playPlaylist(lib.playlistId, false, irow.index)
                    onContextMenuRequested: (x, y) => lib.openTrackMenu(irow, x, y, irow.modelData.path, irow.index, true)
                }
                EmptyState {
                    anchors.fill: parent
                    visible: playlistView.count === 0
                    message: qsTr("Lista vazia. Use «Adicionar à lista…» numa música ou arraste faixas para a lista na barra lateral.")
                }
            }
        }
    }

    function playPlaylist(id, shuffle, start) {
        const items = Library.playlistItems(id)
        const paths = []
        let startIndex = shuffle ? -1 : 0
        for (let i = 0; i < items.length; ++i) {
            if (!items[i].exists) continue
            if (start !== undefined && i === start) startIndex = paths.length
            paths.push(items[i].path)
        }
        if (paths.length === 0) { lib.notify(qsTr("Nenhum arquivo desta lista foi encontrado.")); return }
        Player.playList(paths, startIndex, shuffle)
    }
    function enqueuePlaylist(id) {
        const paths = []
        for (const it of Library.playlistItems(id)) if (it.exists) paths.push(it.path)
        if (paths.length > 0) Player.enqueue(paths, false)
    }
}
