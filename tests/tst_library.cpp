// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include "app/library.h"
#include "core/database.h"
#include "core/libraryscanner.h"
#include "fixtures.h"

// Biblioteca: indexação incremental, pastas aninhadas, busca, favoritos e listas.
class TestLibrary : public QObject
{
    Q_OBJECT

    QTemporaryDir m_media;
    QTemporaryDir m_data;
    Library *m_lib = nullptr;

    QString media(const QString &rel) const { return m_media.filePath(rel); }

    void waitScan()
    {
        if (m_lib->scanning()) {
            QSignalSpy spy(m_lib, &Library::scanningChanged);
            QVERIFY(spy.wait(60000));
        }
        QTRY_VERIFY_WITH_TIMEOUT(!m_lib->scanning(), 60000);
    }

    int count(const QString &sql)
    {
        QSqlQuery q(QSqlDatabase::database(m_lib->connectionName()));
        if (q.exec(sql) && q.next())
            return q.value(0).toInt();
        return -1;
    }

private slots:
    void initTestCase()
    {
        REQUIRE_FFMPEG();
        QDir().mkpath(media(QStringLiteral("Rock/Album A")));
        QDir().mkpath(media(QStringLiteral("Rock/Album B")));
        QDir().mkpath(media(QStringLiteral("Jazz")));
        QDir().mkpath(media(QStringLiteral(".oculta")));
        const QString cover = Fixtures::makeCoverPng(media(QStringLiteral("capa.png")));
        QVERIFY(Fixtures::mp3WithCover(media(QStringLiteral("Rock/Album A/01 canção.mp3")), cover, 1.0));
        QVERIFY(Fixtures::flac(media(QStringLiteral("Rock/Album A/02 outra.flac")), 1.0, 44100, "Outra", "Álbum Um", "2"));
        QVERIFY(Fixtures::flac(media(QStringLiteral("Rock/Album B/01.flac")), 1.0, 44100, "Beta", "Álbum B", "1"));
        QVERIFY(Fixtures::simpleAudio(media(QStringLiteral("Jazz/sem etiqueta.ogg")),
                                      {QStringLiteral("-c:a"), QStringLiteral("libvorbis")}, 1.0));
        QVERIFY(Fixtures::simpleAudio(media(QStringLiteral(".oculta/escondida.mp3")),
                                      {QStringLiteral("-c:a"), QStringLiteral("libmp3lame")}, 0.5));
        // Vídeo e lixo dentro da pasta de música não entram na biblioteca
        QVERIFY(Fixtures::video(media(QStringLiteral("Jazz/clipe.mp4")),
                                {QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-c:a"), QStringLiteral("aac")}, 1.0));
        Fixtures::writeGarbage(media(QStringLiteral("Jazz/quebrado.mp3")));
        QFile::copy(media(QStringLiteral("Jazz/clipe.mp4")), media(QStringLiteral("Jazz/video-disfarçado.m4a")));

        m_lib = new Library(m_data.filePath(QStringLiteral("library.db")), this);
    }

    void cleanupTestCase()
    {
        delete m_lib;
    }

    void addFolderAndIndex()
    {
        QCOMPARE(m_lib->trackCount(), 0);
        QCOMPARE(m_lib->addFolder(media(QStringLiteral("Rock"))), QString());
        waitScan();
        QCOMPARE(m_lib->trackCount(), 3);
        QCOMPARE(m_lib->addFolder(media(QStringLiteral("Jazz"))), QString());
        waitScan();
        QCOMPARE(m_lib->trackCount(), 4);    // só o .ogg; vídeo, lixo e disfarçado ficam de fora
        // Sem etiquetas: o nome do arquivo vira o título
        QVERIFY(m_lib->contains(media(QStringLiteral("Jazz/sem etiqueta.ogg"))));
        QCOMPARE(m_lib->brief(media(QStringLiteral("Jazz/sem etiqueta.ogg"))).title, QStringLiteral("sem etiqueta"));
        QVERIFY(!m_lib->contains(media(QStringLiteral(".oculta/escondida.mp3"))));
        // Nada foi alterado nas pastas: só leitura
        QVERIFY(QFileInfo::exists(media(QStringLiteral("Rock/Album A/01 canção.mp3"))));
    }

    void nestedAndDuplicateFolders()
    {
        QVERIFY(!m_lib->addFolder(media(QStringLiteral("Rock"))).isEmpty());              // repetida
        QVERIFY(!m_lib->addFolder(media(QStringLiteral("Rock/Album A"))).isEmpty());      // dentro de outra
        QVERIFY(!m_lib->addFolder(QStringLiteral("/")).isEmpty());                         // o computador inteiro
        QVERIFY(!m_lib->addFolder(media(QStringLiteral("nao-existe"))).isEmpty());
        QCOMPARE(m_lib->folders().size(), 2);

        // Favorito antes de juntar as pastas
        const QString song = media(QStringLiteral("Rock/Album A/01 canção.mp3"));
        QVERIFY(m_lib->toggleFavorite(song));
        // Adicionar a pasta-mãe absorve as duas, sem duplicar faixas e mantendo o favorito
        QCOMPARE(m_lib->addFolder(m_media.path()), QString());
        waitScan();
        QCOMPARE(m_lib->folders().size(), 1);
        QCOMPARE(m_lib->trackCount(), 4);
        QCOMPARE(count(QStringLiteral("SELECT COUNT(DISTINCT path) FROM tracks")), 4);
        QVERIFY(m_lib->isFavorite(song));
    }

    void incrementalChanges()
    {
        // Novo arquivo, arquivo apagado e arquivo alterado
        QVERIFY(Fixtures::flac(media(QStringLiteral("Jazz/nova.flac")), 1.0, 48000, "Nova", "Jazz Novo", "1"));
        QVERIFY(QFile::remove(media(QStringLiteral("Rock/Album B/01.flac"))));
        QTest::qWait(1100);     // a data de modificação tem resolução de 1 s
        QVERIFY(Fixtures::flac(media(QStringLiteral("Rock/Album A/02 outra.flac")), 1.0, 44100, "Outra Editada", "Álbum Um", "2"));
        m_lib->rescan(false);
        waitScan();
        QCOMPARE(m_lib->trackCount(), 4);
        QVERIFY(m_lib->contains(media(QStringLiteral("Jazz/nova.flac"))));
        QVERIFY(!m_lib->contains(media(QStringLiteral("Rock/Album B/01.flac"))));
        QCOMPARE(m_lib->brief(media(QStringLiteral("Rock/Album A/02 outra.flac"))).title, QStringLiteral("Outra Editada"));
    }

    void modelsAndSearch()
    {
        TracksModel tracks;
        QTRY_COMPARE(tracks.count(), 4);
        tracks.setSearch(QStringLiteral("CANCAO"));      // sem acento e sem diferenciar maiúsculas
        QTRY_COMPARE(tracks.count(), 1);
        QCOMPARE(tracks.get(0).value(QStringLiteral("title")).toString(), QStringLiteral("Canção de Teste"));
        tracks.setSearch(QStringLiteral("orquestra outra"));    // todos os termos
        QTRY_COMPARE(tracks.count(), 1);
        tracks.setSearch(QStringLiteral("100%_"));               // curingas do SQL são texto comum
        QTRY_COMPARE(tracks.count(), 0);
        tracks.setSearch(QString());
        tracks.setCategory(QStringLiteral("favorites"));
        QTRY_COMPARE(tracks.count(), 1);
        tracks.setCategory(QStringLiteral("all"));
        tracks.setSort(QStringLiteral("duration"));
        QTRY_COMPARE(tracks.count(), 4);
        QCOMPARE(tracks.allPaths().size(), 4);

        CategoryModel albums;
        albums.setKind(QStringLiteral("album"));
        QTRY_VERIFY(albums.count() >= 2);
        bool found = false;
        for (int i = 0; i < albums.count(); ++i) {
            const QVariantMap a = albums.get(i);
            if (a.value(QStringLiteral("name")).toString() == QStringLiteral("Álbum Um")) {
                found = true;
                TracksModel inAlbum;
                inAlbum.setCategory(QStringLiteral("album"));
                inAlbum.setFilterValue(a.value(QStringLiteral("filter")).toMap());
                QTRY_VERIFY(inAlbum.count() >= 1);
            }
        }
        QVERIFY(found);
        CategoryModel artists;
        artists.setKind(QStringLiteral("artist"));
        QTRY_VERIFY(artists.count() >= 2);
        CategoryModel folders;
        folders.setKind(QStringLiteral("folder"));
        QTRY_VERIFY(folders.count() >= 2);
    }

    void manyRowsLoadInBlocks()
    {
        // 1000 linhas sintéticas: o modelo só carrega o primeiro bloco
        QSqlDatabase db = QSqlDatabase::database(m_lib->connectionName());
        db.transaction();
        QSqlQuery q(db);
        q.prepare(QStringLiteral("INSERT INTO tracks (path, folder_id, dir, mtime, size, title, artist, album_artist, album,"
                                 " genre, composer, added_at, search, title_key, artist_key, album_key, group_artist_key)"
                                 " VALUES (?, (SELECT id FROM folders LIMIT 1), '/x', 0, 0, ?, 'A', '', 'B', '', '', 0, ?, ?, 'a', 'b', 'a')"));
        for (int i = 0; i < 1000; ++i) {
            q.addBindValue(QStringLiteral("/sintetico/%1.mp3").arg(i));
            q.addBindValue(QStringLiteral("Faixa %1").arg(i));
            q.addBindValue(QStringLiteral("faixa %1").arg(i));
            q.addBindValue(QStringLiteral("faixa %1").arg(i, 4, 10, QLatin1Char('0')));
            QVERIFY(q.exec());
        }
        db.commit();
        TracksModel tracks;
        QTRY_COMPARE(tracks.count(), 1004);
        QCOMPARE(tracks.rowCount(), 200);
        QVERIFY(tracks.canFetchMore({}));
        tracks.fetchMore({});
        QCOMPARE(tracks.rowCount(), 400);
        QCOMPARE(tracks.get(999).value(QStringLiteral("title")).toString().isEmpty(), false);
        q.exec(QStringLiteral("DELETE FROM tracks WHERE path LIKE '/sintetico/%'"));
    }

    void playlists()
    {
        const QString a = media(QStringLiteral("Rock/Album A/01 canção.mp3"));
        const QString b = media(QStringLiteral("Jazz/nova.flac"));
        const int id = m_lib->createPlaylist(QStringLiteral("Minha lista"), {a, b});
        QVERIFY(id > 0);
        QCOMPARE(m_lib->playlistItems(id).size(), 2);
        QVERIFY(m_lib->movePlaylistItem(id, 0, 1));
        QCOMPARE(m_lib->playlistItems(id).first().toMap().value(QStringLiteral("path")).toString(), b);
        QVERIFY(m_lib->renamePlaylist(id, QStringLiteral("Renomeada")));
        QCOMPARE(m_lib->playlistName(id), QStringLiteral("Renomeada"));

        const QString exported = m_data.filePath(QStringLiteral("exportada.m3u8"));
        QVERIFY(m_lib->exportPlaylist(id, exported).contains(QStringLiteral("salva")));
        const QString msg = m_lib->importPlaylist(exported);
        QVERIFY2(msg.contains(QStringLiteral("importada")), qPrintable(msg));
        QCOMPARE(m_lib->playlists().size(), 2);

        // Remover itens e apagar a lista não apaga arquivos
        QVERIFY(m_lib->removeFromPlaylist(id, {0}));
        QCOMPARE(m_lib->playlistItems(id).size(), 1);
        QVERIFY(m_lib->deletePlaylist(id));
        QVERIFY(QFileInfo::exists(a));
        QVERIFY(QFileInfo::exists(b));
    }

    void removeFolderKeepsFiles()
    {
        m_lib->removeFolder(m_lib->folders().first());
        QCOMPARE(m_lib->trackCount(), 0);
        QVERIFY(QFileInfo::exists(media(QStringLiteral("Jazz/nova.flac"))));
        QCOMPARE(m_lib->clearIndex(), 0);
    }

    void searchKeys()
    {
        QCOMPARE(Database::searchKey(QStringLiteral("Ação Çé ÑÜ")), QStringLiteral("acao ce nu"));
        QCOMPARE(Database::sortKey(QStringLiteral("The Beatles")), QStringLiteral("beatles"));
        QCOMPARE(Database::sortKey(QStringLiteral("Os Mutantes")), QStringLiteral("mutantes"));
    }
};

QTEST_GUILESS_MAIN(TestLibrary)
#include "tst_library.moc"
