// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PMedia
import Perspicio.UI

// Barra lateral da biblioteca (Sidebar da Perspicio UI, como a do Fine). Só aparece na
// biblioteca: no "Tocando agora" e nos vídeos a janela fica livre.
Sidebar {
    id: side

    property string category: "songs"
    property int playlistId: -1
    signal categoryPicked(string category)
    signal playlistPicked(int id)
    signal newPlaylist()
    signal importPlaylist()

    title: "PMedia"

    component Cat: SidebarItem {
        id: item
        property string key
        current: side.category === item.key
        onClicked: side.categoryPicked(item.key)
    }

    SidebarSection { text: qsTr("BIBLIOTECA") }
    Cat { key: "songs"; text: qsTr("Todas as músicas"); iconSource: "image://icon/view-media-track" + (Theme.dark ? "@dark" : "") }
    Cat { key: "artists"; text: qsTr("Artistas"); iconSource: "image://icon/view-media-artist" + (Theme.dark ? "@dark" : "") }
    Cat { key: "albums"; text: qsTr("Álbuns"); iconSource: "image://icon/view-media-album-cover" + (Theme.dark ? "@dark" : "") }
    Cat { key: "genres"; text: qsTr("Gêneros"); iconSource: "image://icon/view-media-genre" + (Theme.dark ? "@dark" : "") }
    Cat { key: "folders"; text: qsTr("Pastas"); iconSource: "image://icon/folder-music" + (Theme.dark ? "@dark" : "") }
    Cat { key: "favorites"; text: qsTr("Favoritos"); iconSource: "image://icon/emblem-favorite" + (Theme.dark ? "@dark" : "") }
    Cat { key: "recent"; text: qsTr("Adicionados recentemente"); iconSource: "image://icon/document-open-recent" + (Theme.dark ? "@dark" : "") }

    SidebarSection { text: qsTr("LISTAS") }
    Cat { key: "playlists"; text: qsTr("Todas as listas"); iconSource: "image://icon/view-media-playlist" + (Theme.dark ? "@dark" : "") }
    Repeater {
        model: {
            Library.playlistRevision
            return Library.playlists().slice(0, 8)
        }
        delegate: SidebarItem {
            id: pl
            required property var modelData
            text: pl.modelData.name
            iconSource: "image://icon/view-media-playlist" + (Theme.dark ? "@dark" : "")
            current: side.category === "playlist" && side.playlistId === pl.modelData.id
            onClicked: side.playlistPicked(pl.modelData.id)
            acceptDrops: true
            onDropped: drop => {
                const paths = []
                for (const u of drop.urls) paths.push(PMediaApp.urlToPath(u))
                if (paths.length > 0) Library.addToPlaylist(pl.modelData.id, paths)
            }
        }
    }
    SidebarItem {
        text: qsTr("Nova lista…")
        iconSource: "image://icon/list-add" + (Theme.dark ? "@dark" : "")
        onClicked: side.newPlaylist()
    }
    SidebarItem {
        text: qsTr("Importar lista…")
        iconSource: "image://icon/document-import" + (Theme.dark ? "@dark" : "")
        onClicked: side.importPlaylist()
    }
}
