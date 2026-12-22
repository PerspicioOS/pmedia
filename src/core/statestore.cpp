// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "statestore.h"

#include "database.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariantMap>

StateStore::StateStore(const QString &file)
    : m_file(file.isEmpty() ? Database::defaultStateFile() : file)
    , m_connection(QStringLiteral("pmedia-state-%1").arg(quintptr(this)))
{
    Database::open(m_connection, m_file, QStringLiteral("state"));
}

StateStore::~StateStore()
{
    Database::close(m_connection);
}

StateStore::Resume StateStore::resume(const QString &path, qint64 fileSize) const
{
    Resume r;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT size, position_ms, duration_ms, aid, sid FROM resume WHERE path = ?"));
    q.addBindValue(path);
    if (q.exec() && q.next() && q.value(0).toLongLong() == fileSize) {
        r.valid = true;
        r.positionMs = q.value(1).toLongLong();
        r.durationMs = q.value(2).toLongLong();
        r.aid = q.value(3).toInt();
        r.sid = q.value(4).toInt();
    }
    return r;
}

void StateStore::saveResume(const QString &path, qint64 fileSize, qint64 positionMs, qint64 durationMs, int aid, int sid)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO resume (path, size, position_ms, duration_ms, aid, sid, updated_at)"
                             " VALUES (?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(path);
    q.addBindValue(fileSize);
    q.addBindValue(positionMs);
    q.addBindValue(durationMs);
    q.addBindValue(aid);
    q.addBindValue(sid);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    q.exec();
}

void StateStore::forgetResume(const QString &path)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM resume WHERE path = ?"));
    q.addBindValue(path);
    q.exec();
}

int StateStore::clearResume()
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("DELETE FROM resume"));
    return q.numRowsAffected();
}

void StateStore::addRecent(const QString &path, const QString &title, int kind, int limit)
{
    if (limit <= 0)
        return;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO recent (path, title, kind, opened_at) VALUES (?, ?, ?, ?)"));
    q.addBindValue(path);
    q.addBindValue(Database::text(title));
    q.addBindValue(kind);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    q.exec();
    q.prepare(QStringLiteral("DELETE FROM recent WHERE path NOT IN (SELECT path FROM recent ORDER BY opened_at DESC LIMIT ?)"));
    q.addBindValue(limit);
    q.exec();
}

QVariantList StateStore::recent(int limit) const
{
    QVariantList list;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT path, title, kind, opened_at FROM recent ORDER BY opened_at DESC LIMIT ?"));
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            list << QVariantMap{
                {QStringLiteral("path"), q.value(0)}, {QStringLiteral("title"), q.value(1)},
                {QStringLiteral("kind"), q.value(2)}, {QStringLiteral("openedAt"), q.value(3)},
            };
        }
    }
    return list;
}

void StateStore::removeRecent(const QString &path)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM recent WHERE path = ?"));
    q.addBindValue(path);
    q.exec();
}

int StateStore::clearRecent()
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("DELETE FROM recent"));
    return q.numRowsAffected();
}

void StateStore::saveQueue(const QList<QueueItem> &items, int current, qint64 positionMs)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.exec(QStringLiteral("DELETE FROM saved_queue"));
    q.prepare(QStringLiteral("INSERT INTO saved_queue (position, path, title, artist, album, duration_ms, kind)"
                             " VALUES (?, ?, ?, ?, ?, ?, ?)"));
    for (int i = 0; i < items.size(); ++i) {
        const QueueItem &it = items.at(i);
        q.addBindValue(i);
        q.addBindValue(it.path);
        q.addBindValue(Database::text(it.title));
        q.addBindValue(Database::text(it.artist));
        q.addBindValue(Database::text(it.album));
        q.addBindValue(it.durationMs);
        q.addBindValue(it.kind);
        q.exec();
    }
    db.commit();
    setValue(QStringLiteral("queue/current"), QString::number(current));
    setValue(QStringLiteral("queue/position"), QString::number(positionMs));
}

QList<QueueItem> StateStore::loadQueue(int *current, qint64 *positionMs) const
{
    QList<QueueItem> items;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT path, title, artist, album, duration_ms, kind FROM saved_queue ORDER BY position"))) {
        while (q.next()) {
            QueueItem it;
            it.path = q.value(0).toString();
            it.title = q.value(1).toString();
            it.artist = q.value(2).toString();
            it.album = q.value(3).toString();
            it.durationMs = q.value(4).toLongLong();
            it.kind = q.value(5).toInt();
            items << it;
        }
    }
    if (current)
        *current = value(QStringLiteral("queue/current")).toInt();
    if (positionMs)
        *positionMs = value(QStringLiteral("queue/position")).toLongLong();
    return items;
}

void StateStore::clearQueue()
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("DELETE FROM saved_queue"));
}

QString StateStore::value(const QString &key) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT value FROM kv WHERE key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return {};
}

void StateStore::setValue(const QString &key, const QString &value)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO kv (key, value) VALUES (?, ?)"));
    q.addBindValue(key);
    q.addBindValue(Database::text(value));
    q.exec();
}
