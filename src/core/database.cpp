// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "database.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

namespace Database {

namespace {

QString xdgDir(const char *env, const QString &fallback)
{
    QString base = qEnvironmentVariable(env);
    if (base.isEmpty() || !QDir::isAbsolutePath(base))
        base = QDir::homePath() + fallback;
    return base + QStringLiteral("/audire");
}

bool exec(QSqlDatabase &db, const char *sql)
{
    QSqlQuery q(db);
    if (!q.exec(QString::fromLatin1(sql))) {
        qWarning("Audire: erro no banco de dados: %s (%s)", sql, qPrintable(q.lastError().text()));
        return false;
    }
    return true;
}

int userVersion(QSqlDatabase &db)
{
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("PRAGMA user_version")) && q.next())
        return q.value(0).toInt();
    return 0;
}

void createLibrary(QSqlDatabase &db)
{
    if (userVersion(db) >= kLibrarySchemaVersion)
        return;
    db.transaction();
    exec(db, "CREATE TABLE IF NOT EXISTS folders ("
             " id INTEGER PRIMARY KEY, path TEXT UNIQUE NOT NULL, added_at INTEGER NOT NULL)");
    exec(db, "CREATE TABLE IF NOT EXISTS tracks ("
             " id INTEGER PRIMARY KEY,"
             " path TEXT UNIQUE NOT NULL,"
             " folder_id INTEGER NOT NULL REFERENCES folders(id) ON DELETE CASCADE,"
             " dir TEXT NOT NULL,"
             " mtime INTEGER NOT NULL, size INTEGER NOT NULL,"
             " title TEXT NOT NULL, artist TEXT NOT NULL, album_artist TEXT NOT NULL, album TEXT NOT NULL,"
             " genre TEXT NOT NULL, composer TEXT NOT NULL,"
             " year INTEGER NOT NULL DEFAULT 0, track_no INTEGER NOT NULL DEFAULT 0, disc_no INTEGER NOT NULL DEFAULT 0,"
             " duration_ms INTEGER NOT NULL DEFAULT 0, bitrate INTEGER NOT NULL DEFAULT 0,"
             " sample_rate INTEGER NOT NULL DEFAULT 0, channels INTEGER NOT NULL DEFAULT 0,"
             " bits INTEGER NOT NULL DEFAULT 0, codec TEXT NOT NULL DEFAULT '', has_cover INTEGER NOT NULL DEFAULT 0,"
             " added_at INTEGER NOT NULL, favorite INTEGER NOT NULL DEFAULT 0,"
             " search TEXT NOT NULL, title_key TEXT NOT NULL, artist_key TEXT NOT NULL,"
             " album_key TEXT NOT NULL, group_artist_key TEXT NOT NULL)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_album ON tracks(album_key, group_artist_key)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_artist ON tracks(artist_key)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_title ON tracks(title_key)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_folder ON tracks(folder_id)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_dir ON tracks(dir)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_added ON tracks(added_at)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_tracks_genre ON tracks(genre)");
    exec(db, "CREATE TABLE IF NOT EXISTS playlists ("
             " id INTEGER PRIMARY KEY, name TEXT NOT NULL, created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL)");
    exec(db, "CREATE TABLE IF NOT EXISTS playlist_items ("
             " playlist_id INTEGER NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,"
             " position INTEGER NOT NULL, path TEXT NOT NULL, title TEXT NOT NULL DEFAULT '',"
             " duration_ms INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (playlist_id, position))");
    exec(db, "PRAGMA user_version = 1");
    db.commit();
}

void createState(QSqlDatabase &db)
{
    if (userVersion(db) >= kStateSchemaVersion)
        return;
    db.transaction();
    exec(db, "CREATE TABLE IF NOT EXISTS resume ("
             " path TEXT PRIMARY KEY, size INTEGER NOT NULL, position_ms INTEGER NOT NULL,"
             " duration_ms INTEGER NOT NULL, aid INTEGER NOT NULL DEFAULT -1, sid INTEGER NOT NULL DEFAULT -1,"
             " updated_at INTEGER NOT NULL)");
    exec(db, "CREATE TABLE IF NOT EXISTS recent ("
             " path TEXT PRIMARY KEY, title TEXT NOT NULL DEFAULT '', kind INTEGER NOT NULL DEFAULT 0,"
             " opened_at INTEGER NOT NULL)");
    exec(db, "CREATE INDEX IF NOT EXISTS idx_recent_time ON recent(opened_at)");
    exec(db, "CREATE TABLE IF NOT EXISTS saved_queue ("
             " position INTEGER PRIMARY KEY, path TEXT NOT NULL, title TEXT NOT NULL DEFAULT '',"
             " artist TEXT NOT NULL DEFAULT '', album TEXT NOT NULL DEFAULT '',"
             " duration_ms INTEGER NOT NULL DEFAULT 0, kind INTEGER NOT NULL DEFAULT 0)");
    exec(db, "CREATE TABLE IF NOT EXISTS kv (key TEXT PRIMARY KEY, value TEXT)");
    exec(db, "PRAGMA user_version = 1");
    db.commit();
}

}   // namespace

QString defaultLibraryFile()
{
    return xdgDir("XDG_DATA_HOME", QStringLiteral("/.local/share")) + QStringLiteral("/library.db");
}

QString defaultStateFile()
{
    return xdgDir("XDG_STATE_HOME", QStringLiteral("/.local/state")) + QStringLiteral("/state.db");
}

QSqlDatabase open(const QString &connectionName, const QString &file, const QString &kind)
{
    if (QSqlDatabase::contains(connectionName)) {
        QSqlDatabase db = QSqlDatabase::database(connectionName);
        if (db.isOpen())
            return db;
    }
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    db.setDatabaseName(file);
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!db.open()) {
        qWarning("Audire: não foi possível abrir %s: %s", qPrintable(file), qPrintable(db.lastError().text()));
        return db;
    }
    exec(db, "PRAGMA journal_mode = WAL");
    exec(db, "PRAGMA synchronous = NORMAL");
    exec(db, "PRAGMA foreign_keys = ON");
    exec(db, "PRAGMA temp_store = MEMORY");
    if (kind == QLatin1String("library"))
        createLibrary(db);
    else
        createState(db);
    // O arquivo guarda nomes de arquivos pessoais: só o próprio usuário lê
    QFile::setPermissions(file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return db;
}

void close(const QString &connectionName)
{
    {
        QSqlDatabase db = QSqlDatabase::database(connectionName, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(connectionName);
}

QString searchKey(const QString &text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_KD);
    QString out;
    out.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        const auto cat = c.category();
        if (cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining || cat == QChar::Mark_Enclosing)
            continue;
        out += c.toLower();
    }
    return out;
}

QString sortKey(const QString &text)
{
    QString k = searchKey(text).trimmed();
    static const char *const articles[] = {"the ", "a ", "an ", "o ", "os ", "as ", "le ", "la ", "les ", "el ", "los "};
    for (const char *a : articles) {
        const QLatin1String art(a);
        if (k.startsWith(art) && k.size() > art.size()) {
            k = k.mid(art.size());
            break;
        }
    }
    return k;
}

}   // namespace Database
