// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "playqueue.h"

#include <QRandomGenerator>

#include <algorithm>

PlayQueue::PlayQueue(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PlayQueue::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_items.size());
}

QVariant PlayQueue::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    const QueueItem &it = m_items.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole: return it.title;
    case PathRole: return it.path;
    case ArtistRole: return it.artist;
    case AlbumRole: return it.album;
    case DurationRole: return it.durationMs;
    case KindRole: return it.kind;
    case UidRole: return it.uid;
    case CurrentRole: return index.row() == m_current;
    }
    return {};
}

QHash<int, QByteArray> PlayQueue::roleNames() const
{
    return {
        {PathRole, "path"}, {TitleRole, "title"}, {ArtistRole, "artist"}, {AlbumRole, "album"},
        {DurationRole, "durationMs"}, {KindRole, "kind"}, {UidRole, "uid"}, {CurrentRole, "isCurrent"},
    };
}

qint64 PlayQueue::totalDurationMs() const
{
    qint64 total = 0;
    for (const QueueItem &it : m_items)
        total += qMax<qint64>(0, it.durationMs);
    return total;
}

const QueueItem *PlayQueue::at(int row) const
{
    return (row >= 0 && row < m_items.size()) ? &m_items.at(row) : nullptr;
}

int PlayQueue::indexOfUid(quint64 uid) const
{
    for (int i = 0; i < m_items.size(); ++i)
        if (m_items.at(i).uid == uid)
            return i;
    return -1;
}

quint32 PlayQueue::random(quint32 bound)
{
    if (bound == 0)
        return 0;
    if (m_seeded) {
        // Gerador simples e determinístico (testes)
        m_seed = m_seed * 1664525u + 1013904223u;
        return (m_seed >> 8) % bound;
    }
    return QRandomGenerator::global()->bounded(bound);
}

void PlayQueue::emitCurrentRoleChange(int oldRow, int newRow)
{
    if (oldRow >= 0 && oldRow < m_items.size())
        emit dataChanged(index(oldRow), index(oldRow), {CurrentRole});
    if (newRow >= 0 && newRow < m_items.size() && newRow != oldRow)
        emit dataChanged(index(newRow), index(newRow), {CurrentRole});
}

// ---------- Ordem aleatória ----------

int PlayQueue::orderPosOfCurrent() const
{
    if (m_current < 0)
        return -1;
    return int(m_order.indexOf(m_items.at(m_current).uid));
}

// keepPlayed: mantém o trecho já percorrido (até o atual) e embaralha só o restante
void PlayQueue::rebuildOrder(bool keepPlayed)
{
    if (!m_shuffle) {
        m_order.clear();
        return;
    }
    QList<quint64> head;
    if (keepPlayed) {
        const int pos = orderPosOfCurrent();
        if (pos >= 0)
            head = m_order.mid(0, pos + 1);
    } else if (m_current >= 0) {
        head << m_items.at(m_current).uid;
    }
    QList<quint64> rest;
    for (const QueueItem &it : std::as_const(m_items))
        if (!head.contains(it.uid))
            rest << it.uid;
    // Fisher–Yates
    for (int i = int(rest.size()) - 1; i > 0; --i)
        std::swap(rest[i], rest[int(random(quint32(i + 1)))]);
    m_order = head + rest;
}

void PlayQueue::insertIntoOrder(const QList<quint64> &uids)
{
    if (!m_shuffle)
        return;
    const int pos = orderPosOfCurrent();
    for (quint64 uid : uids) {
        const int start = pos + 1;
        const int span = int(m_order.size()) - start + 1;
        const int at = start + int(random(quint32(qMax(1, span))));
        m_order.insert(qBound(0, at, int(m_order.size())), uid);
    }
}

void PlayQueue::setShuffle(bool on)
{
    if (m_shuffle == on)
        return;
    m_shuffle = on;
    rebuildOrder(false);
    emit shuffleChanged();
}

void PlayQueue::setRepeatMode(int mode)
{
    mode = qBound(0, mode, 2);
    if (m_repeat == mode)
        return;
    m_repeat = mode;
    emit repeatModeChanged();
}

// ---------- Edição ----------

int PlayQueue::insertAt(int row, const QList<QueueItem> &items)
{
    if (items.isEmpty())
        return -1;
    row = qBound(0, row, int(m_items.size()));
    QList<QueueItem> prepared = items;
    QList<quint64> uids;
    for (QueueItem &it : prepared) {
        it.uid = nextUid();
        uids << it.uid;
    }
    beginInsertRows({}, row, row + int(prepared.size()) - 1);
    for (int i = 0; i < prepared.size(); ++i)
        m_items.insert(row + i, prepared.at(i));
    endInsertRows();
    if (m_current >= row)
        m_current += int(prepared.size());
    insertIntoOrder(uids);
    emit countChanged();
    if (m_current >= row)
        emit currentIndexChanged();
    return row;
}

int PlayQueue::append(const QList<QueueItem> &items)
{
    return insertAt(int(m_items.size()), items);
}

int PlayQueue::insertNext(const QList<QueueItem> &items)
{
    const int row = m_current >= 0 ? m_current + 1 : int(m_items.size());
    const int first = insertAt(row, items);
    if (first >= 0 && m_shuffle) {
        // "Tocar a seguir" vale também no modo aleatório: esses itens vão logo depois do atual
        const int pos = orderPosOfCurrent();
        for (int i = int(items.size()) - 1; i >= 0; --i) {
            const quint64 uid = m_items.at(first + i).uid;
            m_order.removeAll(uid);
            m_order.insert(pos + 1, uid);
        }
    }
    return first;
}

void PlayQueue::remove(int row)
{
    removeRows({row});
}

void PlayQueue::removeRows(const QList<int> &rows)
{
    QList<int> sorted = rows;
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    bool removedCurrent = false;
    bool currentMoved = false;
    for (int row : std::as_const(sorted)) {
        if (row < 0 || row >= m_items.size())
            continue;
        const quint64 uid = m_items.at(row).uid;
        beginRemoveRows({}, row, row);
        m_items.removeAt(row);
        endRemoveRows();
        m_order.removeAll(uid);
        if (row == m_current) {
            removedCurrent = true;
            m_current = -1;
        } else if (row < m_current) {
            --m_current;
            currentMoved = true;
        }
    }
    emit countChanged();
    if (removedCurrent || currentMoved)
        emit currentIndexChanged();
    if (removedCurrent)
        emit currentRemoved();
}

void PlayQueue::move(int from, int to)
{
    if (from < 0 || from >= m_items.size() || to < 0 || to >= m_items.size() || from == to)
        return;
    // Convenção do Qt: destino é a posição ANTES da qual o item entra
    if (!beginMoveRows({}, from, from, {}, to > from ? to + 1 : to))
        return;
    m_items.move(from, to);
    endMoveRows();
    if (m_current == from)
        m_current = to;
    else if (from < m_current && to >= m_current)
        --m_current;
    else if (from > m_current && to <= m_current)
        ++m_current;
    emit currentIndexChanged();
}

void PlayQueue::clear()
{
    if (m_items.isEmpty())
        return;
    beginResetModel();
    m_items.clear();
    m_order.clear();
    const bool hadCurrent = m_current >= 0;
    m_current = -1;
    endResetModel();
    emit countChanged();
    emit currentIndexChanged();
    if (hadCurrent)
        emit currentRemoved();
}

void PlayQueue::replace(const QList<QueueItem> &items, int current)
{
    beginResetModel();
    m_items = items;
    for (QueueItem &it : m_items)
        it.uid = nextUid();
    m_current = (current >= 0 && current < m_items.size()) ? current : -1;
    endResetModel();
    rebuildOrder(false);
    emit countChanged();
    emit currentIndexChanged();
}

void PlayQueue::setCurrentIndex(int row)
{
    if (row < -1 || row >= m_items.size())
        row = -1;
    if (row == m_current)
        return;
    const int old = m_current;
    m_current = row;
    if (m_shuffle && row >= 0) {
        // Escolher um item na mão: ele passa a ser o ponto atual da ordem aleatória. Se ainda não
        // tinha tocado, vai para logo depois do trecho percorrido.
        const quint64 uid = m_items.at(row).uid;
        const int oldPos = old >= 0 ? int(m_order.indexOf(m_items.value(old).uid)) : -1;
        const int pos = int(m_order.indexOf(uid));
        if (pos > oldPos + 1 || pos < 0) {
            m_order.removeAll(uid);
            m_order.insert(qMax(0, oldPos + 1), uid);
        }
    }
    emitCurrentRoleChange(old, row);
    emit currentIndexChanged();
}

// ---------- Navegação ----------

int PlayQueue::nextIndex(bool automatic) const
{
    if (m_items.isEmpty())
        return -1;
    if (automatic && m_repeat == RepeatOne && m_current >= 0)
        return m_current;
    if (m_shuffle) {
        const int pos = orderPosOfCurrent();
        if (pos + 1 < m_order.size())
            return indexOfUid(m_order.at(pos + 1));
        if (m_repeat != RepeatOff && !m_order.isEmpty())
            return indexOfUid(m_order.first());   // recomeça (o controlador pode reembaralhar)
        return -1;
    }
    if (m_current + 1 < m_items.size())
        return m_current + 1;
    if (m_repeat != RepeatOff)
        return 0;
    return -1;
}

int PlayQueue::previousIndex() const
{
    if (m_items.isEmpty())
        return -1;
    if (m_shuffle) {
        const int pos = orderPosOfCurrent();
        if (pos > 0)
            return indexOfUid(m_order.at(pos - 1));
        return m_repeat != RepeatOff && !m_order.isEmpty() ? indexOfUid(m_order.last()) : -1;
    }
    if (m_current > 0)
        return m_current - 1;
    if (m_repeat != RepeatOff)
        return int(m_items.size()) - 1;
    return -1;
}

void PlayQueue::updateItem(quint64 uid, const QString &title, const QString &artist, const QString &album,
                           qint64 durationMs, int kind)
{
    const int row = indexOfUid(uid);
    if (row < 0)
        return;
    QueueItem &it = m_items[row];
    if (!title.isEmpty())
        it.title = title;
    it.artist = artist;
    it.album = album;
    if (durationMs > 0)
        it.durationMs = durationMs;
    if (kind > 0)
        it.kind = kind;
    emit dataChanged(index(row), index(row));
    emit countChanged();        // duração total
}

QVariantMap PlayQueue::get(int row) const
{
    const QueueItem *it = at(row);
    if (!it)
        return {};
    return {
        {QStringLiteral("path"), it->path}, {QStringLiteral("title"), it->title},
        {QStringLiteral("artist"), it->artist}, {QStringLiteral("album"), it->album},
        {QStringLiteral("durationMs"), it->durationMs}, {QStringLiteral("kind"), it->kind},
        {QStringLiteral("uid"), it->uid},
    };
}
