// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Janela do Audire. Uma só janela, que se adapta ao que está tocando:
//  - inicial (nada tocando): abrir arquivo ou pasta, biblioteca, listas e recentes;
//  - áudio: a capa em destaque ("Tocando agora"), com biblioteca e fila a um clique;
//  - vídeo: a imagem ocupa a janela e os controles somem sozinhos.
// A transição é automática, inclusive numa fila que mistura músicas e vídeos.
GlassWindow {
    id: win

    property string page: "home"                 // home, library, nowplaying
    property bool mini: false
    property bool queueOpen: Settings.queueVisible
    property bool forceClose: false
    property size normalSize: Qt.size(1040, 680)

    readonly property bool videoMode: Player.mode === "video" && !mini
    readonly property bool typing: activeFocusItem !== null && activeFocusItem.hasOwnProperty("cursorPosition")
                                   && activeFocusItem.hasOwnProperty("readOnly")
    readonly property real glassAlpha: Theme.blur && Settings.blur
                                       ? Settings.opacity / 100 : Math.max(0.95, Settings.opacity / 100)
    readonly property bool modalOpen: aboutDialog.opened || infoDialog.opened || playlistPicker.opened
                                      || nameDialog.opened || confirmDialog.opened

    visible: true
    width: 1040
    height: 680
    minimumWidth: mini ? 340 : 560
    minimumHeight: mini ? 84 : 420
    title: Player.active && Player.current.title ? Player.current.title + " — Audire" : "Audire"
    frameColor: videoMode ? Theme.immersiveBg
                          : Qt.rgba(Theme.windowBg.r, Theme.windowBg.g, Theme.windowBg.b, glassAlpha)

    Binding { target: Theme; property: "scheme"; value: Settings.theme }
    Binding { target: Theme; property: "reduceTransparency"; value: !Settings.blur }

    // ---------- Navegação automática ----------
    Connections {
        target: Player
        function onModeChanged() {
            if (Player.mode === "audio" && win.page === "home")
                win.page = "nowplaying"
            else if (Player.mode === "none" && win.page === "nowplaying")
                win.page = "home"
            if (Player.mode === "video" && Settings.fullscreenOnVideo && !win.fullScreen && !win.mini)
                win.showFullScreen()
            if (Player.mode !== "video" && win.fullScreen && Settings.exitFullscreenOnEnd)
                win.showNormal()
        }
        function onNotify(message) { toast.show(message) }
    }
    Connections {
        target: Library
        function onNotify(message) { toast.show(message) }
    }
    Connections {
        target: AudireApp
        function onNotify(message) { toast.show(message) }
    }

    function openFiles() { openDialog.open() }
    function openFolder() { folderDialog.open() }
    function addLibraryFolder() { libraryFolderDialog.open() }
    function showLibrary(category) {
        if (category) library.category = category
        win.page = "library"
        if (win.mini) win.setMini(false)
    }
    function showNowPlaying() {
        if (Player.mode === "audio" || (Player.mode === "none" && Player.queue.count > 0))
            win.page = "nowplaying"
    }
    function toggleQueue() {
        win.queueOpen = !win.queueOpen
        Settings.queueVisible = win.queueOpen
    }
    function toggleFullScreen() {
        if (win.fullScreen) win.showNormal(); else win.showFullScreen()
    }
    function setMini(on) {
        if (on === win.mini) return
        if (on) {
            if (win.fullScreen || win.maximized) win.showNormal()
            win.normalSize = Qt.size(win.width, win.height)
            win.mini = true
            win.width = 420
            win.height = 92
            if (Settings.miniKeepAbove) win.flags = win.flags | Qt.WindowStaysOnTopHint
        } else {
            win.flags = win.flags & ~Qt.WindowStaysOnTopHint
            win.mini = false
            win.width = win.normalSize.width
            win.height = win.normalSize.height
        }
    }
    function openPaths(urls) {
        const list = []
        for (const u of urls) list.push(u.toString())
        if (list.length > 0) Player.open(list, true)
    }
    function saveQueueAsPlaylist() {
        if (Player.queue.count === 0) return
        nameDialog.mode = "saveQueue"
        nameDialog.openWith(qsTr("Salvar a fila como lista"), qsTr("Minha lista"), qsTr("Salvar"), true)
    }

    // ---------- Fechar ----------
    onClosing: close => {
        if (forceClose) return
        if (Settings.closeBehavior === "mini" && Player.active && !win.mini) {
            close.accepted = false
            win.setMini(true)
        }
    }
    function quit() { win.forceClose = true; Qt.quit() }

    // ---------- Superfície de vídeo (sempre presente; transparente sem vídeo) ----------
    MpvVideoItem {
        id: video
        anchors.fill: parent
        anchors.margins: 1
        player: Player.engine
        active: win.videoMode
        visible: !win.mini
    }

    // Tom discreto da capa no modo áudio (calculado localmente a partir da imagem)
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: win.innerCornerRadius
        visible: opacity > 0
        opacity: !win.videoMode && !win.mini && Settings.coverTint && Player.mode === "audio"
                 && win.page === "nowplaying" && Player.tint.a > 0 ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.durationNav * 2 } }
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(Player.tint.r, Player.tint.g, Player.tint.b, Theme.dark ? 0.30 : 0.20) }
            GradientStop { position: 1.0; color: Qt.rgba(Player.tint.r, Player.tint.g, Player.tint.b, 0.0) }
        }
    }

    // ---------- Estrutura (inicial, biblioteca, tocando agora) ----------
    RowLayout {
        anchors.fill: parent
        spacing: 0
        visible: !win.videoMode && !win.mini

        LibrarySidebar {
            id: librarySidebar
            visible: win.page === "library"
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true
            cornerRadius: win.innerCornerRadius
            category: library.category
            playlistId: library.playlistId
            onCategoryPicked: c => { library.category = c; library.detail = null }
            onPlaylistPicked: id => { library.category = "playlist"; library.playlistId = id; library.detail = null }
            onNewPlaylist: { nameDialog.mode = "newPlaylist"; nameDialog.openWith(qsTr("Nova lista de reprodução"), "", qsTr("Criar"), true) }
            onImportPlaylist: importDialog.open()
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            TitleBar {
                id: titleBar
                leftMargin: win.page === "library" ? 10 : 18

                IconButton {
                    visible: win.page === "library" && library.detail !== null
                    icon: "back"
                    accessibleName: qsTr("Voltar")
                    onClicked: library.detail = null
                }
                IconButton {
                    visible: win.page === "nowplaying"
                    icon: "back"
                    accessibleName: qsTr("Início")
                    onClicked: win.page = Library.folders.length > 0 ? "library" : "home"
                }
                Text {
                    Layout.fillWidth: true
                    text: win.page === "library" ? library.title
                        : win.page === "nowplaying" ? qsTr("Tocando agora") : "Audire"
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                }
                SearchField {
                    id: searchField
                    visible: win.page === "library" && library.searchable
                    placeholderText: qsTr("Pesquisar")
                    Layout.preferredWidth: Math.min(Theme.searchWidth + 40, titleBar.width * 0.3)
                    onTextChanged: library.search = text
                    Keys.onEscapePressed: { text = ""; library.forceActiveFocus() }
                    Accessible.name: qsTr("Pesquisar na biblioteca")
                }
                IconButton {
                    visible: win.page !== "library"
                    icon: "library"
                    accessibleName: qsTr("Biblioteca")
                    onClicked: win.showLibrary()
                }
                IconButton {
                    visible: win.page !== "nowplaying" && Player.mode === "audio"
                    icon: "note"
                    accessibleName: qsTr("Tocando agora")
                    onClicked: win.page = "nowplaying"
                }
                IconButton {
                    icon: "queue"
                    accessibleName: qsTr("Fila de reprodução")
                    checked: win.queueOpen
                    onClicked: win.toggleQueue()
                }
                IconButton {
                    id: menuButton
                    icon: "more"
                    accessibleName: qsTr("Menu")
                    onClicked: mainMenu.popup(menuButton, menuButton.width - Theme.menuWidth, menuButton.height + 4)
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: win.page === "library" ? 1 : win.page === "nowplaying" ? 2 : 0

                HomePage {
                    onOpenFilesRequested: win.openFiles()
                    onOpenFolderRequested: win.openFolder()
                    onLibraryRequested: category => win.showLibrary(category)
                }
                LibraryPage {
                    id: library
                    onAddFolderRequested: win.addLibraryFolder()
                    onPlaylistMenuRequested: (paths, item, x, y) => win.showAddToPlaylist(paths)
                    onNotify: message => toast.show(message)
                    onRenamePlaylistRequested: id => {
                        nameDialog.mode = "renamePlaylist"
                        nameDialog.playlistId = id
                        nameDialog.openWith(qsTr("Renomear lista"), Library.playlistName(id), qsTr("Renomear"), true)
                    }
                    onDeletePlaylistRequested: id => {
                        confirmDialog.playlistId = id
                        confirmDialog.openWith(qsTr("Excluir a lista «%1»?").arg(Library.playlistName(id)),
                                               qsTr("Só a lista será excluída. As músicas e vídeos continuam no computador."),
                                               qsTr("Excluir lista"))
                    }
                    onExportPlaylistRequested: id => { exportDialog.playlistId = id; exportDialog.selectedFile = AudireApp.pathToUrl(AudireApp.urlToPath(AudireApp.musicFolder) + "/" + Library.playlistName(id) + ".m3u8"); exportDialog.open() }
                    onInfoRequested: path => infoDialog.showFor(path)
                }
                NowPlayingPage {
                    onEqualizerRequested: AudireApp.openEqualizer()
                    onMiniRequested: win.setMini(true)
                    onInfoRequested: infoDialog.showFor(Player.current.path)
                    onAddToPlaylistRequested: win.showAddToPlaylist([Player.current.path])
                }
            }

            Separator {
                Layout.fillWidth: true
                visible: transport.visible
                opacity: 0.6
            }
            TransportBar {
                id: transport
                Layout.fillWidth: true
                visible: win.page !== "nowplaying" && Player.queue.count > 0
                onExpandRequested: win.showNowPlaying()
                onQueueRequested: win.toggleQueue()
                queueOpen: win.queueOpen
            }
        }
    }

    // ---------- Vídeo ----------
    VideoPage {
        id: videoPage
        anchors.fill: parent
        anchors.margins: 1
        visible: win.videoMode
        active: win.videoMode
        fullScreen: win.fullScreen
        menuOpen: mainMenu.opened
        onToggleFullScreen: win.toggleFullScreen()
        onQueueRequested: win.toggleQueue()
        onMenuRequested: (item) => mainMenu.popup(item, item.width - Theme.menuWidth, item.height + 4)
        onSubtitleFileRequested: subtitleDialog.open()
        onNotify: message => toast.show(message)
        onLibraryRequested: { Player.stop(); win.showLibrary() }
    }

    // ---------- Minirreprodutor ----------
    MiniPlayer {
        anchors.fill: parent
        anchors.margins: 1
        visible: win.mini
        onExpandRequested: win.setMini(false)
    }

    // ---------- Fila (painel lateral discreto) ----------
    QueuePanel {
        id: queuePanel
        width: Math.min(360, win.width * 0.42)
        anchors.top: parent.top
        anchors.topMargin: win.videoMode ? 64 : Theme.toolbarHeight + 2
        anchors.bottom: parent.bottom
        anchors.bottomMargin: win.videoMode ? 96 : (transport.visible ? transport.height + 10 : 10)
        x: shown ? win.width - width - 10 : win.width + 10
        shown: win.queueOpen && !win.mini
        visible: x < win.width
        onCloseRequested: win.toggleQueue()
        onSaveRequested: win.saveQueueAsPlaylist()
        onInfoRequested: path => infoDialog.showFor(path)
        onAddToPlaylistRequested: paths => win.showAddToPlaylist(paths)
        Behavior on x { NumberAnimation { duration: Theme.durationPanel; easing.type: Easing.OutCubic } }
    }

    ResumeBanner {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: win.videoMode ? 110 : (transport.visible ? transport.height + 24 : 36)
        visible: !win.mini
    }

    // ---------- Menus ----------
    component Entry: GlassMenuItem {}

    function showAddToPlaylist(paths) {
        playlistPicker.paths = paths
        playlistPicker.open()
    }

    GlassMenu {
        id: mainMenu
        Entry { text: qsTr("Abrir arquivo…"); onTriggered: win.openFiles() }
        Entry { text: qsTr("Abrir pasta…"); onTriggered: win.openFolder() }
        GlassMenu {
            id: recentMenu
            title: qsTr("Abrir recente")
            enabled: Player.recent.length > 0
            Instantiator {
                model: Player.recent.slice(0, 15)
                delegate: GlassMenuItem {
                    id: recentItem
                    required property var modelData
                    text: recentItem.modelData.title !== "" ? recentItem.modelData.title : recentItem.modelData.path.split("/").pop()
                    onTriggered: {
                        if (AudireApp.fileExists(recentItem.modelData.path)) Player.open([recentItem.modelData.path], true)
                        else { toast.show(qsTr("O arquivo não existe mais.")); Player.removeRecent(recentItem.modelData.path) }
                    }
                }
                onObjectAdded: (index, object) => recentMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => recentMenu.removeItem(object)
            }
        }
        GlassMenuSeparator {}
        Entry { text: qsTr("Biblioteca"); onTriggered: win.showLibrary() }
        Entry { text: qsTr("Adicionar pasta à biblioteca…"); onTriggered: win.addLibraryFolder() }
        Entry { text: win.queueOpen ? qsTr("Ocultar a fila") : qsTr("Mostrar a fila"); onTriggered: win.toggleQueue() }
        Entry { text: qsTr("Salvar a fila como lista…"); enabled: Player.queue.count > 0; onTriggered: win.saveQueueAsPlaylist() }
        GlassMenuSeparator {}
        Entry { text: qsTr("Equalizador…"); onTriggered: AudireApp.openEqualizer() }
        Entry { text: qsTr("Minirreprodutor"); enabled: Player.mode !== "video"; onTriggered: win.setMini(true) }
        Entry { text: win.fullScreen ? qsTr("Sair da tela cheia") : qsTr("Tela cheia"); onTriggered: win.toggleFullScreen() }
        Entry { text: qsTr("Informações técnicas…"); enabled: Player.active; onTriggered: infoDialog.showFor(Player.current.path) }
        GlassMenuSeparator {}
        Entry { text: qsTr("Configurações…"); onTriggered: AudireApp.openSettings() }
        Entry { text: qsTr("Sobre o Audire"); onTriggered: aboutDialog.open() }
        GlassMenuSeparator {}
        Entry { text: qsTr("Sair"); onTriggered: win.quit() }
    }

    // ---------- Atalhos ----------
    // Teclas simples (Espaço, setas, letras) não valem enquanto se digita num campo
    component Key: Shortcut {
        enabled: !win.modalOpen && !win.typing
        context: Qt.WindowShortcut
    }
    component Cmd: Shortcut {
        enabled: !win.modalOpen
        context: Qt.WindowShortcut
    }
    Cmd { sequence: "Ctrl+O"; onActivated: win.openFiles() }
    Cmd { sequence: "Ctrl+Shift+O"; onActivated: win.openFolder() }
    Cmd { sequence: "Ctrl+L"; onActivated: win.toggleQueue() }
    Cmd { sequence: "Ctrl+F"; onActivated: { win.showLibrary(); searchField.forceActiveFocus(); searchField.selectAll() } }
    Cmd { sequence: "Ctrl+Q"; onActivated: win.quit() }
    Cmd { sequence: "Ctrl+M"; onActivated: win.setMini(!win.mini) }
    Cmd { sequence: "Ctrl+E"; onActivated: AudireApp.openEqualizer() }
    Cmd { sequence: "Ctrl+I"; enabled: Player.active && !win.modalOpen; onActivated: infoDialog.showFor(Player.current.path) }
    Cmd { sequence: "Ctrl+,"; onActivated: AudireApp.openSettings() }
    Cmd { sequence: "F11"; onActivated: win.toggleFullScreen() }
    Key { sequence: "Space"; onActivated: Player.togglePlay() }
    Key { sequence: "Right"; onActivated: Player.seekRelative(win.videoMode ? 10 : 5) }
    Key { sequence: "Left"; onActivated: Player.seekRelative(win.videoMode ? -10 : -5) }
    Key { sequence: "Shift+Right"; onActivated: Player.seekRelative(60) }
    Key { sequence: "Shift+Left"; onActivated: Player.seekRelative(-60) }
    Key { sequence: "Up"; onActivated: Player.changeVolume(5) }
    Key { sequence: "Down"; onActivated: Player.changeVolume(-5) }
    Key { sequence: "M"; onActivated: Player.toggleMute() }
    Key { sequence: "F"; onActivated: win.toggleFullScreen() }
    Key { sequence: "N"; onActivated: Player.next() }
    Key { sequence: "P"; onActivated: Player.previous() }
    Key { sequence: "S"; onActivated: Player.stop() }
    Key { sequence: "["; onActivated: Player.setSpeed(Math.max(0.25, Player.engine.speed - 0.25)) }
    Key { sequence: "]"; onActivated: Player.setSpeed(Math.min(4, Player.engine.speed + 0.25)) }
    Key { sequence: "Backspace"; onActivated: Player.setSpeed(1.0) }
    Key { sequence: "V"; enabled: win.videoMode && !win.modalOpen && !win.typing; onActivated: videoPage.cycleSubtitles() }
    Key { sequence: "Ctrl+S"; enabled: win.videoMode && !win.modalOpen; onActivated: toast.show(Player.takeScreenshot()) }
    Shortcut {
        sequence: "Escape"
        enabled: !win.modalOpen && (win.fullScreen || win.mini)
        onActivated: win.fullScreen ? win.showNormal() : win.setMini(false)
    }
    Shortcut { sequences: [StandardKey.MediaTogglePlayPause]; onActivated: Player.togglePlay() }

    // ---------- Janelinhas ----------
    AboutDialog {
        id: aboutDialog
        appName: "Audire"
        version: AudireApp.version
        iconSource: "qrc:/audire/icons/audire.svg"
        description: qsTr("Listen. Watch. Experience.\nReprodutor de mídia do Perspicio OS")
        details: qsTr("Software livre · Licença MIT\nSem anúncios, sem rastreamento, funciona sem internet.")
    }

    InfoDialog { id: infoDialog }

    PlaylistPickerDialog {
        id: playlistPicker
        onNewPlaylistRequested: paths => {
            nameDialog.mode = "newPlaylistWith"
            nameDialog.paths = paths
            nameDialog.openWith(qsTr("Nova lista de reprodução"), "", qsTr("Criar"), true)
        }
        onNotify: message => toast.show(message)
    }

    TextInputDialog {
        id: nameDialog
        property string mode
        property int playlistId: -1
        property var paths: []
        placeholderText: qsTr("Nome da lista")
        onSubmitted: value => {
            if (mode === "saveQueue") {
                if (Player.saveQueueAsPlaylist(value) > 0) toast.show(qsTr("Fila salva como «%1».").arg(value))
            } else if (mode === "newPlaylist") {
                const id = Library.createPlaylist(value, [])
                if (id > 0) { library.category = "playlist"; library.playlistId = id; win.showLibrary() }
            } else if (mode === "newPlaylistWith") {
                if (Library.createPlaylist(value, paths) > 0) toast.show(qsTr("Lista «%1» criada.").arg(value))
            } else if (mode === "renamePlaylist") {
                Library.renamePlaylist(playlistId, value)
            }
        }
    }

    ConfirmDialog {
        id: confirmDialog
        property int playlistId: -1
        onConfirmed: {
            Library.deletePlaylist(playlistId)
            if (library.playlistId === playlistId) library.category = "songs"
        }
    }

    FileDialog {
        id: openDialog
        title: qsTr("Abrir")
        fileMode: FileDialog.OpenFiles
        currentFolder: AudireApp.musicFolder
        nameFilters: [
            qsTr("Áudio e vídeo (%1 %2 *.m3u *.m3u8 *.pls)").arg(AudireApp.audioNameFilter).arg(AudireApp.videoNameFilter),
            qsTr("Áudio (%1)").arg(AudireApp.audioNameFilter),
            qsTr("Vídeo (%1)").arg(AudireApp.videoNameFilter),
            qsTr("Listas de reprodução (*.m3u *.m3u8 *.pls)"),
            qsTr("Todos os arquivos (*)")
        ]
        onAccepted: win.openPaths(selectedFiles)
    }
    FolderDialog {
        id: folderDialog
        title: qsTr("Abrir pasta")
        currentFolder: AudireApp.musicFolder
        onAccepted: win.openPaths([selectedFolder])
    }
    FolderDialog {
        id: libraryFolderDialog
        title: qsTr("Adicionar pasta à biblioteca")
        currentFolder: AudireApp.musicFolder
        onAccepted: {
            const msg = Library.addFolder(selectedFolder.toString())
            toast.show(msg !== "" ? msg : qsTr("Pasta adicionada. A biblioteca está sendo atualizada…"))
            if (msg === "") win.showLibrary()
        }
    }
    FileDialog {
        id: subtitleDialog
        title: qsTr("Carregar legenda")
        fileMode: FileDialog.OpenFile
        currentFolder: AudireApp.folderUrl(Player.current.path || "")
        nameFilters: [qsTr("Legendas (*.srt *.ass *.ssa *.vtt *.sub *.sup)"), qsTr("Todos os arquivos (*)")]
        onAccepted: toast.show(Player.loadSubtitle(selectedFile.toString()))
    }
    FileDialog {
        id: importDialog
        title: qsTr("Importar lista de reprodução")
        fileMode: FileDialog.OpenFile
        currentFolder: AudireApp.musicFolder
        nameFilters: [qsTr("Listas de reprodução (*.m3u *.m3u8 *.pls)")]
        onAccepted: toast.show(Library.importPlaylist(selectedFile.toString()))
    }
    FileDialog {
        id: exportDialog
        property int playlistId: -1
        title: qsTr("Exportar lista de reprodução")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "m3u8"
        nameFilters: [qsTr("M3U8 (*.m3u8)"), qsTr("M3U (*.m3u)"), qsTr("PLS (*.pls)")]
        onAccepted: toast.show(Library.exportPlaylist(playlistId, selectedFile.toString()))
    }

    // Arrastar arquivos e pastas (do Fine ou de qualquer lugar) toca na hora
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: drop => {
            if (!drop.hasUrls) return
            const list = []
            for (const u of drop.urls) {
                const s = u.toString()
                if (s.startsWith("file:")) list.push(s)
            }
            if (list.length > 0) {
                if (drop.modifiers & Qt.ControlModifier) Player.enqueue(list, false)
                else Player.open(list, true)
                drop.accept(Qt.CopyAction)
            }
        }
    }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: win.videoMode ? 120 : (transport.visible ? transport.height + 30 : 40)
        z: 100
    }
}
