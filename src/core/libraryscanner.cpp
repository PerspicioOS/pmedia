// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "libraryscanner.h"

#include "database.h"
#include "mediaformats.h"
#include "metadatareader.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>

namespace {

struct Known
{
    qint64 mtime = 0;
    qint64 size = 0;
};

constexpr int kBatch = 200;

}   // namespace

LibraryScanner::LibraryScanner(const QString &databaseFile, QObject *parent)
    : QObject(parent)
    , m_dbFile(databaseFile)
    , m_connection(QStringLiteral("audire-scanner-%1").arg(quintptr(this)))
{
}

LibraryScanner::~LibraryScanner()
{
    Database::close(m_connection);
}

void LibraryScanner::scan(const QStringList &folders, bool full)
{
    m_cancel = false;
    emit started();
    QSqlDatabase db = Database::open(m_connection, m_dbFile, QStringLiteral("library"));
    if (!db.isOpen()) {
        emit finished(0, 0, 0, false);
        return;
    }

    int added = 0, updated = 0, removed = 0;

    // 1) Lista os arquivos candidatos de todas as pastas (rápido: só nomes e extensões)
    struct Candidate { QString path; qint64 folderId; };
    QList<Candidate> candidates;
    QHash<QString, Known> known;           // índice atual
    QHash<qint64, QString> folderPaths;
    {
        QSqlQuery q(db);
        q.exec(QStringLiteral("SELECT id, path FROM folders"));
        while (q.next())
            folderPaths.insert(q.value(0).toLongLong(), q.value(1).toString());
        q.exec(QStringLiteral("SELECT path, mtime, size FROM tracks"));
        while (q.next())
            known.insert(q.value(0).toString(), Known{q.value(1).toLongLong(), q.value(2).toLongLong()});
    }
    for (const QString &folder : folders) {
        qint64 folderId = folderPaths.key(folder, -1);
        if (folderId < 0)
            continue;   // a pasta é cadastrada pela classe Library antes da indexação
        if (!QFileInfo(folder).isDir())
            continue;   // disco removido: não apaga o índice dessa pasta (pode voltar)
        QDirIterator it(folder, QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (m_cancel)
                break;
            const QString path = it.next();
            // Ignora qualquer coisa dentro de pastas ocultas (".cache", ".Trash-1000"…)
            if (path.mid(folder.size()).contains(QLatin1String("/.")))
                continue;
            if (MediaFormats::kindFromExtension(path) != MediaFormats::Kind::Audio)
                continue;
            candidates << Candidate{path, folderId};
        }
    }

    // 2) Arquivos que saíram (apagados, ou de pastas removidas da biblioteca)
    QSet<QString> present;
    present.reserve(candidates.size());
    for (const Candidate &c : std::as_const(candidates))
        present.insert(c.path);

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QSqlQuery upsert(db);
    upsert.prepare(QStringLiteral(
        "INSERT INTO tracks (path, folder_id, dir, mtime, size, title, artist, album_artist, album, genre,"
        " composer, year, track_no, disc_no, duration_ms, bitrate, sample_rate, channels, bits, codec,"
        " has_cover, added_at, search, title_key, artist_key, album_key, group_artist_key)"
        " VALUES (:path, :folder, :dir, :mtime, :size, :title, :artist, :aartist, :album, :genre,"
        " :composer, :year, :track, :disc, :dur, :bitrate, :rate, :ch, :bits, :codec,"
        " :cover, :added, :search, :tkey, :akey, :albkey, :gkey)"
        " ON CONFLICT(path) DO UPDATE SET folder_id=excluded.folder_id, dir=excluded.dir,"
        " mtime=excluded.mtime, size=excluded.size, title=excluded.title, artist=excluded.artist,"
        " album_artist=excluded.album_artist, album=excluded.album, genre=excluded.genre,"
        " composer=excluded.composer, year=excluded.year, track_no=excluded.track_no,"
        " disc_no=excluded.disc_no, duration_ms=excluded.duration_ms, bitrate=excluded.bitrate,"
        " sample_rate=excluded.sample_rate, channels=excluded.channels, bits=excluded.bits,"
        " codec=excluded.codec, has_cover=excluded.has_cover, search=excluded.search,"
        " title_key=excluded.title_key, artist_key=excluded.artist_key, album_key=excluded.album_key,"
        " group_artist_key=excluded.group_artist_key"));
    QSqlQuery del(db);
    del.prepare(QStringLiteral("DELETE FROM tracks WHERE path = ?"));

    db.transaction();
    int inBatch = 0;
    auto commitBatch = [&] {
        db.commit();
        emit batchCommitted();
        db.transaction();
        inBatch = 0;
    };

    // Só remove do índice o que está dentro das pastas varridas agora, e só se a listagem foi
    // até o fim (uma varredura cancelada não pode apagar nada)
    QStringList scannedRoots;
    for (const QString &f : folders)
        if (QFileInfo(f).isDir())       // pendrive ou HD externo desligado: mantém o índice
            scannedRoots << f + QLatin1Char('/');
    for (auto it = known.constBegin(); !m_cancel && it != known.constEnd(); ++it) {
        if (present.contains(it.key()))
            continue;
        bool inScanned = false;
        for (const QString &root : std::as_const(scannedRoots))
            if (it.key().startsWith(root)) { inScanned = true; break; }
        if (!inScanned)
            continue;
        del.addBindValue(it.key());
        if (del.exec())
            ++removed;
        if (++inBatch >= kBatch)
            commitBatch();
    }

    // 3) Novos e alterados
    const int total = int(candidates.size());
    QElapsedTimer progressTimer;
    progressTimer.start();
    for (int i = 0; i < total; ++i) {
        if (m_cancel)
            break;
        const Candidate &c = candidates.at(i);
        const QFileInfo fi(c.path);
        const qint64 mtime = fi.lastModified().toSecsSinceEpoch();
        const qint64 size = fi.size();
        const auto k = known.constFind(c.path);
        const bool isNew = k == known.constEnd();
        if (!full && !isNew && k->mtime == mtime && k->size == size) {
            if (progressTimer.elapsed() > 150) {
                emit progress(i + 1, total);
                progressTimer.restart();
            }
            continue;
        }

        const TrackInfo info = MetadataReader::read(c.path);
        if (!info.valid || info.kind != MediaFormats::Kind::Audio) {
            if (!isNew) {
                del.addBindValue(c.path);
                if (del.exec())
                    ++removed;
            }
            continue;
        }
        const QString title = info.title.isEmpty() ? fi.completeBaseName() : info.title;
        const QString groupArtist = info.albumArtist.isEmpty() ? info.artist : info.albumArtist;
        upsert.bindValue(QStringLiteral(":path"), c.path);
        upsert.bindValue(QStringLiteral(":folder"), c.folderId);
        upsert.bindValue(QStringLiteral(":dir"), fi.absolutePath());
        upsert.bindValue(QStringLiteral(":mtime"), mtime);
        upsert.bindValue(QStringLiteral(":size"), size);
        upsert.bindValue(QStringLiteral(":title"), Database::text(title));
        upsert.bindValue(QStringLiteral(":artist"), Database::text(info.artist));
        upsert.bindValue(QStringLiteral(":aartist"), Database::text(info.albumArtist));
        upsert.bindValue(QStringLiteral(":album"), Database::text(info.album));
        upsert.bindValue(QStringLiteral(":genre"), Database::text(info.genre));
        upsert.bindValue(QStringLiteral(":composer"), Database::text(info.composer));
        upsert.bindValue(QStringLiteral(":year"), info.year);
        upsert.bindValue(QStringLiteral(":track"), info.trackNumber);
        upsert.bindValue(QStringLiteral(":disc"), info.discNumber);
        upsert.bindValue(QStringLiteral(":dur"), info.durationMs);
        upsert.bindValue(QStringLiteral(":bitrate"), info.bitrate);
        upsert.bindValue(QStringLiteral(":rate"), info.sampleRate);
        upsert.bindValue(QStringLiteral(":ch"), info.channels);
        upsert.bindValue(QStringLiteral(":bits"), info.bitsPerSample);
        upsert.bindValue(QStringLiteral(":codec"), Database::text(info.codec));
        upsert.bindValue(QStringLiteral(":cover"), info.hasEmbeddedCover ? 1 : 0);
        upsert.bindValue(QStringLiteral(":added"), now);
        upsert.bindValue(QStringLiteral(":search"),
                         Database::searchKey(title + QLatin1Char(' ') + info.artist + QLatin1Char(' ')
                                             + info.albumArtist + QLatin1Char(' ') + info.album + QLatin1Char(' ')
                                             + info.genre + QLatin1Char(' ') + info.composer + QLatin1Char(' ')
                                             + fi.fileName()));
        upsert.bindValue(QStringLiteral(":tkey"), Database::sortKey(title));
        upsert.bindValue(QStringLiteral(":akey"), Database::sortKey(info.artist));
        upsert.bindValue(QStringLiteral(":albkey"), Database::sortKey(info.album));
        upsert.bindValue(QStringLiteral(":gkey"), Database::sortKey(groupArtist));
        if (upsert.exec()) {
            if (isNew)
                ++added;
            else
                ++updated;
        } else {
            qWarning("Audire: falha ao indexar %s: %s", qPrintable(c.path), qPrintable(upsert.lastError().text()));
        }
        if (++inBatch >= kBatch)
            commitBatch();
        if (progressTimer.elapsed() > 150) {
            emit progress(i + 1, total);
            progressTimer.restart();
        }
    }
    db.commit();
    emit progress(total, total);
    emit batchCommitted();
    emit finished(added, updated, removed, m_cancel);
}
