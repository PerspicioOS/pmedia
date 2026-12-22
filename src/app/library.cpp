// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "library.h"

#include "core/database.h"
#include "core/libraryscanner.h"
#include "core/playlistio.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUrl>

namespace {

Library *g_library = nullptr;

QString localPath(const QString &pathOrUrl)
{
    if (pathOrUrl.startsWith(QLatin1String("file:")))
        return QUrl(pathOrUrl).toLocalFile();
    return pathOrUrl;
}

QSqlDatabase libDb()
{
    return QSqlDatabase::database(Library::instance()->connectionName());
}

// Termo de busca para LIKE, com os curingas do usuário escapados
QString likeTerm(const QString &t)
{
    QString s = Database::searchKey(t);
    s.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    s.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    s.replace(QLatin1Char('_'), QStringLiteral("\\_"));
    return QLatin1Char('%') + s + QLatin1Char('%');
}

}   // namespace

// =====================================================================================
// Library
// =====================================================================================

Library::Library(QObject *parent)
    : QObject(parent)
    , m_dbFile(Database::defaultLibraryFile())
{
    init();
}

Library::Library(const QString &databaseFile, QObject *parent)
    : QObject(parent)
    , m_dbFile(databaseFile)
{
    init();
}

void Library::init()
{
    if (!g_library)
        g_library = this;
    m_connection = QStringLiteral("pmedia-library-main-%1").arg(quintptr(this));
    Database::open(m_connection, m_dbFile, QStringLiteral("library"));
    loadFolders();

    // Atualizações do índice chegam em rajadas durante a indexação: a interface recarrega no
    // máximo a cada 1,5 s
    m_bumpTimer.setSingleShot(true);
    m_bumpTimer.setInterval(1500);
    connect(&m_bumpTimer, &QTimer::timeout, this, [this] {
        ++m_revision;
        emit contentChanged();
    });

    m_scanner = new LibraryScanner(m_dbFile);
    m_scanner->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_scanner, &QObject::deleteLater);
    connect(this, &Library::startScan, m_scanner, &LibraryScanner::scan, Qt::QueuedConnection);
    connect(m_scanner, &LibraryScanner::progress, this, [this](int done, int total) {
        m_scanDone = done;
        m_scanTotal = total;
        emit scanProgressChanged();
    });
    connect(m_scanner, &LibraryScanner::batchCommitted, this, &Library::bump);
    connect(m_scanner, &LibraryScanner::finished, this, [this](int added, int updated, int removed, bool canceled) {
        m_scanning = false;
        emit scanningChanged();
        m_bumpTimer.stop();
        ++m_revision;
        emit contentChanged();
        if (!canceled && (added || removed))
            emit notify(tr("Biblioteca atualizada: %1 nova(s), %2 alterada(s), %3 removida(s).")
                            .arg(added).arg(updated).arg(removed));
        if (m_rescanPending) {
            m_rescanPending = false;
            rescan(m_rescanFull);
        }
    });
    m_thread.start(QThread::LowPriority);
}

Library::~Library()
{
    if (m_scanner)
        m_scanner->cancel();
    m_thread.quit();
    m_thread.wait();
    Database::close(m_connection);
    if (g_library == this)
        g_library = nullptr;
}

Library *Library::instance() { return g_library; }

Library *Library::create(QQmlEngine *, QJSEngine *)
{
    if (!g_library)
        g_library = new Library(nullptr);
    QJSEngine::setObjectOwnership(g_library, QJSEngine::CppOwnership);
    return g_library;
}

void Library::bump()
{
    if (!m_bumpTimer.isActive())
        m_bumpTimer.start();
}

void Library::loadFolders()
{
    m_folders.clear();
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT path FROM folders ORDER BY path")))
        while (q.next())
            m_folders << q.value(0).toString();
    emit foldersChanged();
}

int Library::trackCount() const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM tracks")) && q.next())
        return q.value(0).toInt();
    return 0;
}

QString Library::addFolder(const QString &pathOrUrl)
{
    QString path = QDir::cleanPath(localPath(pathOrUrl));
    const QFileInfo fi(path);
    if (!fi.isDir())
        return tr("A pasta não existe.");
    if (!fi.isReadable())
        return tr("Sem permissão para ler esta pasta.");
    if (path == QLatin1String("/"))
        return tr("Escolha uma pasta de músicas, não o computador inteiro.");
    const QString canonical = fi.canonicalFilePath();
    if (!canonical.isEmpty())
        path = canonical;

    for (const QString &f : std::as_const(m_folders)) {
        if (path == f)
            return tr("Esta pasta já está na biblioteca.");
        if (path.startsWith(f + QLatin1Char('/')))
            return tr("Esta pasta já faz parte da biblioteca (está dentro de «%1»).").arg(QFileInfo(f).fileName());
    }

    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO folders (path, added_at) VALUES (?, ?)"));
    q.addBindValue(path);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) {
        db.rollback();
        return tr("Não foi possível adicionar a pasta.");
    }
    const qint64 newId = q.lastInsertId().toLongLong();
    // Pastas que já estavam na biblioteca e ficam DENTRO da nova: as faixas passam para a nova
    // pasta (favoritos preservados) e o cadastro antigo sai, sem duplicar nada
    for (const QString &f : std::as_const(m_folders)) {
        if (!f.startsWith(path + QLatin1Char('/')))
            continue;
        QSqlQuery m(db);
        m.prepare(QStringLiteral("UPDATE tracks SET folder_id = ? WHERE folder_id = (SELECT id FROM folders WHERE path = ?)"));
        m.addBindValue(newId);
        m.addBindValue(f);
        m.exec();
        m.prepare(QStringLiteral("DELETE FROM folders WHERE path = ?"));
        m.addBindValue(f);
        m.exec();
    }
    db.commit();
    loadFolders();
    rescan(false);
    return {};
}

void Library::removeFolder(const QString &path)
{
    if (m_scanning) {
        m_scanner->cancel();
    }
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM folders WHERE path = ?"));    // faixas saem junto (CASCADE)
    q.addBindValue(path);
    q.exec();
    loadFolders();
    ++m_revision;
    emit contentChanged();
}

void Library::rescan(bool full)
{
    if (m_folders.isEmpty())
        return;
    if (m_scanning) {
        m_rescanPending = true;
        m_rescanFull = m_rescanFull || full;
        return;
    }
    m_rescanFull = false;
    m_scanning = true;
    m_scanDone = 0;
    m_scanTotal = 0;
    emit scanningChanged();
    emit scanProgressChanged();
    emit startScan(m_folders, full);
}

void Library::cancelScan()
{
    m_rescanPending = false;
    if (m_scanner)
        m_scanner->cancel();
}

int Library::clearIndex()
{
    cancelScan();
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.exec(QStringLiteral("DELETE FROM tracks"));
    const int n = q.numRowsAffected();
    ++m_revision;
    emit contentChanged();
    return n;
}

bool Library::isFavorite(const QString &path) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT favorite FROM tracks WHERE path = ?"));
    q.addBindValue(path);
    return q.exec() && q.next() && q.value(0).toBool();
}

bool Library::contains(const QString &path) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT 1 FROM tracks WHERE path = ?"));
    q.addBindValue(path);
    return q.exec() && q.next();
}

bool Library::toggleFavorite(const QString &path)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE tracks SET favorite = 1 - favorite WHERE path = ?"));
    q.addBindValue(path);
    if (!q.exec() || q.numRowsAffected() == 0) {
        emit notify(tr("Só músicas da biblioteca podem ser favoritas. Adicione a pasta dela em Biblioteca."));
        return false;
    }
    ++m_revision;
    emit contentChanged();
    return isFavorite(path);
}

QVariantMap Library::trackDetails(const QString &path) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT title, artist, album_artist, album, genre, composer, year, track_no, disc_no,"
                             " duration_ms, bitrate, sample_rate, channels, bits, codec, size FROM tracks WHERE path = ?"));
    q.addBindValue(path);
    if (!q.exec() || !q.next())
        return {};
    return {
        {QStringLiteral("title"), q.value(0)}, {QStringLiteral("artist"), q.value(1)},
        {QStringLiteral("albumArtist"), q.value(2)}, {QStringLiteral("album"), q.value(3)},
        {QStringLiteral("genre"), q.value(4)}, {QStringLiteral("composer"), q.value(5)},
        {QStringLiteral("year"), q.value(6)}, {QStringLiteral("track"), q.value(7)},
        {QStringLiteral("disc"), q.value(8)}, {QStringLiteral("durationMs"), q.value(9)},
        {QStringLiteral("bitrate"), q.value(10)}, {QStringLiteral("sampleRate"), q.value(11)},
        {QStringLiteral("channels"), q.value(12)}, {QStringLiteral("bits"), q.value(13)},
        {QStringLiteral("codec"), q.value(14)}, {QStringLiteral("size"), q.value(15)},
    };
}

Library::Brief Library::brief(const QString &path) const
{
    Brief b;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT title, artist, album, duration_ms FROM tracks WHERE path = ?"));
    q.addBindValue(path);
    if (q.exec() && q.next()) {
        b.found = true;
        b.title = q.value(0).toString();
        b.artist = q.value(1).toString();
        b.album = q.value(2).toString();
        b.durationMs = q.value(3).toLongLong();
    }
    return b;
}

// ---------- Listas de reprodução ----------

QVariantList Library::playlists() const
{
    QVariantList list;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT p.id, p.name, (SELECT COUNT(*) FROM playlist_items i WHERE i.playlist_id = p.id)"
                              " FROM playlists p ORDER BY p.name COLLATE NOCASE"))) {
        while (q.next())
            list << QVariantMap{{QStringLiteral("id"), q.value(0)}, {QStringLiteral("name"), q.value(1)},
                                {QStringLiteral("count"), q.value(2)}};
    }
    return list;
}

int Library::createPlaylist(const QString &name, const QStringList &paths)
{
    const QString n = name.trimmed().left(200);
    if (n.isEmpty())
        return -1;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO playlists (name, created_at, updated_at) VALUES (?, ?, ?)"));
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    q.addBindValue(n);
    q.addBindValue(now);
    q.addBindValue(now);
    if (!q.exec())
        return -1;
    const int id = q.lastInsertId().toInt();
    if (!paths.isEmpty())
        addToPlaylist(id, paths);
    ++m_playlistRevision;
    emit playlistsChanged();
    return id;
}

bool Library::renamePlaylist(int id, const QString &name)
{
    const QString n = name.trimmed().left(200);
    if (n.isEmpty())
        return false;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE playlists SET name = ?, updated_at = ? WHERE id = ?"));
    q.addBindValue(n);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    q.addBindValue(id);
    const bool ok = q.exec();
    ++m_playlistRevision;
    emit playlistsChanged();
    return ok;
}

bool Library::deletePlaylist(int id)
{
    // Só a lista some; os arquivos continuam onde estão
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM playlists WHERE id = ?"));
    q.addBindValue(id);
    const bool ok = q.exec();
    ++m_playlistRevision;
    emit playlistsChanged();
    return ok;
}

QString Library::playlistName(int id) const
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT name FROM playlists WHERE id = ?"));
    q.addBindValue(id);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

QVariantList Library::playlistItems(int id) const
{
    QVariantList list;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT i.path, i.title, i.duration_ms, t.title, t.artist, t.album, t.duration_ms"
                             " FROM playlist_items i LEFT JOIN tracks t ON t.path = i.path"
                             " WHERE i.playlist_id = ? ORDER BY i.position"));
    q.addBindValue(id);
    if (q.exec()) {
        while (q.next()) {
            const QString path = q.value(0).toString();
            QString title = q.value(3).toString();
            if (title.isEmpty())
                title = q.value(1).toString();
            if (title.isEmpty())
                title = QFileInfo(path).completeBaseName();
            const qint64 dur = q.value(6).isNull() ? q.value(2).toLongLong() : q.value(6).toLongLong();
            list << QVariantMap{{QStringLiteral("path"), path}, {QStringLiteral("title"), title},
                                {QStringLiteral("artist"), q.value(4).toString()},
                                {QStringLiteral("album"), q.value(5).toString()},
                                {QStringLiteral("durationMs"), dur},
                                {QStringLiteral("exists"), QFileInfo::exists(path)}};
        }
    }
    return list;
}

void Library::setPlaylistItems(int id, const QStringList &paths, const QStringList &titles, const QList<qint64> &durations)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM playlist_items WHERE playlist_id = ?"));
    q.addBindValue(id);
    q.exec();
    q.prepare(QStringLiteral("INSERT INTO playlist_items (playlist_id, position, path, title, duration_ms) VALUES (?, ?, ?, ?, ?)"));
    for (int i = 0; i < paths.size(); ++i) {
        q.addBindValue(id);
        q.addBindValue(i);
        q.addBindValue(paths.at(i));
        q.addBindValue(Database::text(titles.value(i)));
        q.addBindValue(durations.value(i));
        q.exec();
    }
    q.prepare(QStringLiteral("UPDATE playlists SET updated_at = ? WHERE id = ?"));
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    q.addBindValue(id);
    q.exec();
    db.commit();
    ++m_playlistRevision;
    emit playlistsChanged();
}

bool Library::addToPlaylist(int id, const QStringList &paths)
{
    const QVariantList current = playlistItems(id);
    QStringList p, t;
    QList<qint64> d;
    for (const QVariant &v : current) {
        const QVariantMap m = v.toMap();
        p << m.value(QStringLiteral("path")).toString();
        t << m.value(QStringLiteral("title")).toString();
        d << m.value(QStringLiteral("durationMs")).toLongLong();
    }
    for (const QString &raw : paths) {
        const QString path = localPath(raw);
        const Brief b = brief(path);
        p << path;
        t << (b.found ? b.title : QFileInfo(path).completeBaseName());
        d << b.durationMs;
    }
    setPlaylistItems(id, p, t, d);
    return true;
}

bool Library::removeFromPlaylist(int id, const QList<int> &positions)
{
    QVariantList current = playlistItems(id);
    QList<int> sorted = positions;
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());
    for (int pos : std::as_const(sorted))
        if (pos >= 0 && pos < current.size())
            current.removeAt(pos);
    QStringList p, t;
    QList<qint64> d;
    for (const QVariant &v : std::as_const(current)) {
        const QVariantMap m = v.toMap();
        p << m.value(QStringLiteral("path")).toString();
        t << m.value(QStringLiteral("title")).toString();
        d << m.value(QStringLiteral("durationMs")).toLongLong();
    }
    setPlaylistItems(id, p, t, d);
    return true;
}

bool Library::movePlaylistItem(int id, int from, int to)
{
    QVariantList current = playlistItems(id);
    if (from < 0 || from >= current.size() || to < 0 || to >= current.size() || from == to)
        return false;
    current.move(from, to);
    QStringList p, t;
    QList<qint64> d;
    for (const QVariant &v : std::as_const(current)) {
        const QVariantMap m = v.toMap();
        p << m.value(QStringLiteral("path")).toString();
        t << m.value(QStringLiteral("title")).toString();
        d << m.value(QStringLiteral("durationMs")).toLongLong();
    }
    setPlaylistItems(id, p, t, d);
    return true;
}

QString Library::importPlaylist(const QString &fileOrUrl)
{
    const QString file = localPath(fileOrUrl);
    const PlaylistReadResult r = PlaylistIO::read(file);
    if (!r.error.isEmpty())
        return r.error;
    if (r.entries.isEmpty())
        return r.skipped > 0 ? tr("A lista só tinha endereços da internet, que o PMedia não abre.")
                             : tr("A lista está vazia.");
    const int id = createPlaylist(QFileInfo(file).completeBaseName());
    if (id < 0)
        return tr("Não foi possível importar a lista.");
    QStringList p, t;
    QList<qint64> d;
    for (const PlaylistEntry &e : r.entries) {
        p << e.path;
        t << (e.title.isEmpty() ? QFileInfo(e.path).completeBaseName() : e.title);
        d << qMax<qint64>(0, e.durationMs);
    }
    setPlaylistItems(id, p, t, d);
    QString msg = tr("Lista «%1» importada com %2 item(ns).").arg(QFileInfo(file).completeBaseName()).arg(p.size());
    if (r.skipped > 0)
        msg += QLatin1Char(' ') + tr("%1 endereço(s) da internet ignorado(s).").arg(r.skipped);
    return msg;
}

QString Library::exportPlaylist(int id, const QString &fileOrUrl)
{
    QString file = localPath(fileOrUrl);
    const QString suffix = QFileInfo(file).suffix().toLower();
    if (suffix != QLatin1String("m3u") && suffix != QLatin1String("m3u8") && suffix != QLatin1String("pls"))
        file += QStringLiteral(".m3u8");
    QList<PlaylistEntry> entries;
    for (const QVariant &v : playlistItems(id)) {
        const QVariantMap m = v.toMap();
        entries << PlaylistEntry{m.value(QStringLiteral("path")).toString(), m.value(QStringLiteral("title")).toString(),
                                 m.value(QStringLiteral("durationMs")).toLongLong()};
    }
    QString error;
    if (!PlaylistIO::write(file, entries, PlaylistIO::formatForFile(file), true, &error))
        return tr("Não foi possível salvar: %1").arg(error);
    return tr("Lista salva em %1").arg(QFileInfo(file).fileName());
}

// =====================================================================================
// TracksModel
// =====================================================================================

TracksModel::TracksModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(0);
    connect(&m_reloadTimer, &QTimer::timeout, this, &TracksModel::reload);
    if (Library *lib = Library::instance())
        connect(lib, &Library::contentChanged, this, &TracksModel::scheduleReload);
    scheduleReload();
}

void TracksModel::scheduleReload()
{
    m_reloadTimer.start();
}

int TracksModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant TracksModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole: return r.title;
    case PathRole: return r.path;
    case ArtistRole: return r.artist;
    case AlbumRole: return r.album;
    case AlbumArtistRole: return r.albumArtist;
    case DurationRole: return r.duration;
    case TrackRole: return r.track;
    case DiscRole: return r.disc;
    case YearRole: return r.year;
    case GenreRole: return r.genre;
    case FavoriteRole: return r.favorite;
    case CodecRole: return r.codec;
    }
    return {};
}

QHash<int, QByteArray> TracksModel::roleNames() const
{
    return {{PathRole, "path"}, {TitleRole, "title"}, {ArtistRole, "artist"}, {AlbumRole, "album"},
            {AlbumArtistRole, "albumArtist"}, {DurationRole, "durationMs"}, {TrackRole, "track"},
            {DiscRole, "disc"}, {YearRole, "year"}, {GenreRole, "genre"}, {FavoriteRole, "favorite"},
            {CodecRole, "codec"}};
}

void TracksModel::setCategory(const QString &c)
{
    if (c == m_category) return;
    m_category = c;
    emit queryChanged();
    scheduleReload();
}

void TracksModel::setFilterValue(const QVariantMap &v)
{
    if (v == m_filterValue) return;
    m_filterValue = v;
    emit queryChanged();
    scheduleReload();
}

void TracksModel::setSearch(const QString &s)
{
    if (s == m_search) return;
    m_search = s;
    emit queryChanged();
    scheduleReload();
}

void TracksModel::setSort(const QString &s)
{
    if (s == m_sort) return;
    m_sort = s;
    emit queryChanged();
    scheduleReload();
}

void TracksModel::setDescending(bool d)
{
    if (d == m_desc) return;
    m_desc = d;
    emit queryChanged();
    scheduleReload();
}

QString TracksModel::whereClause(QVariantList *binds) const
{
    QStringList conds;
    const auto fv = [this](const char *k) { return m_filterValue.value(QString::fromLatin1(k)); };
    if (m_category == QLatin1String("favorites")) {
        conds << QStringLiteral("favorite = 1");
    } else if (m_category == QLatin1String("album")) {
        conds << QStringLiteral("album_key = ? AND group_artist_key = ?");
        *binds << fv("albumKey") << fv("artistKey");
    } else if (m_category == QLatin1String("artist")) {
        conds << QStringLiteral("(artist_key = ? OR group_artist_key = ?)");
        *binds << fv("artistKey") << fv("artistKey");
    } else if (m_category == QLatin1String("genre")) {
        conds << QStringLiteral("genre = ?");
        *binds << fv("genre");
    } else if (m_category == QLatin1String("folder")) {
        conds << QStringLiteral("dir = ?");
        *binds << fv("dir");
    }
    const QStringList terms = m_search.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &t : terms.mid(0, 8)) {
        conds << QStringLiteral("search LIKE ? ESCAPE '\\'");
        *binds << likeTerm(t);
    }
    return conds.isEmpty() ? QString() : QStringLiteral(" WHERE ") + conds.join(QStringLiteral(" AND "));
}

QString TracksModel::orderClause() const
{
    const QString dir = m_desc ? QStringLiteral(" DESC") : QString();
    if (m_category == QLatin1String("recent") && m_sort == QLatin1String("title"))
        return QStringLiteral(" ORDER BY added_at DESC, id DESC");
    if (m_category == QLatin1String("album") && m_sort == QLatin1String("title"))
        return QStringLiteral(" ORDER BY disc_no, track_no, title_key, id");
    if (m_sort == QLatin1String("artist"))
        return QStringLiteral(" ORDER BY artist_key%1, album_key, disc_no, track_no, id").arg(dir);
    if (m_sort == QLatin1String("album"))
        return QStringLiteral(" ORDER BY album_key%1, disc_no, track_no, id").arg(dir);
    if (m_sort == QLatin1String("duration"))
        return QStringLiteral(" ORDER BY duration_ms%1, title_key, id").arg(dir);
    if (m_sort == QLatin1String("added"))
        return QStringLiteral(" ORDER BY added_at%1, id%1").arg(m_desc ? QString() : QStringLiteral(" DESC"));
    return QStringLiteral(" ORDER BY title_key%1, id").arg(dir);
}

void TracksModel::reload()
{
    beginResetModel();
    m_rows.clear();
    m_total = 0;
    m_totalDuration = 0;
    if (Library::instance()) {
        QVariantList binds;
        const QString where = whereClause(&binds);
        QSqlQuery q(libDb());
        q.prepare(QStringLiteral("SELECT COUNT(*), COALESCE(SUM(duration_ms), 0) FROM tracks") + where);
        for (const QVariant &b : std::as_const(binds))
            q.addBindValue(b);
        if (q.exec() && q.next()) {
            m_total = q.value(0).toInt();
            m_totalDuration = q.value(1).toLongLong();
        }
        if (m_category == QLatin1String("recent"))
            m_total = qMin(m_total, 500);    // "Adicionados recentemente": as 500 mais novas
    }
    endResetModel();
    emit countChanged();
    if (m_total > 0)
        fetchMore({});
}

bool TracksModel::canFetchMore(const QModelIndex &parent) const
{
    return !parent.isValid() && m_rows.size() < m_total;
}

void TracksModel::fetchMore(const QModelIndex &parent)
{
    if (parent.isValid() || !Library::instance())
        return;
    const int batch = qMin(200, m_total - int(m_rows.size()));
    if (batch <= 0)
        return;
    QVariantList binds;
    const QString where = whereClause(&binds);
    QSqlQuery q(libDb());
    q.setForwardOnly(true);
    q.prepare(QStringLiteral("SELECT path, title, artist, album, album_artist, duration_ms, track_no, disc_no,"
                             " year, genre, favorite, codec FROM tracks") + where + orderClause()
              + QStringLiteral(" LIMIT ? OFFSET ?"));
    for (const QVariant &b : std::as_const(binds))
        q.addBindValue(b);
    q.addBindValue(batch);
    q.addBindValue(int(m_rows.size()));
    if (!q.exec())
        return;
    QList<Row> rows;
    rows.reserve(batch);
    while (q.next()) {
        Row r;
        r.path = q.value(0).toString();
        r.title = q.value(1).toString();
        r.artist = q.value(2).toString();
        r.album = q.value(3).toString();
        r.albumArtist = q.value(4).toString();
        r.duration = q.value(5).toLongLong();
        r.track = q.value(6).toInt();
        r.disc = q.value(7).toInt();
        r.year = q.value(8).toInt();
        r.genre = q.value(9).toString();
        r.favorite = q.value(10).toBool();
        r.codec = q.value(11).toString();
        rows << r;
    }
    if (rows.isEmpty()) {
        m_total = int(m_rows.size());   // a tabela mudou no meio: evita pedir para sempre
        emit countChanged();
        return;
    }
    beginInsertRows({}, int(m_rows.size()), int(m_rows.size() + rows.size()) - 1);
    m_rows += rows;
    endInsertRows();
}

QVariantMap TracksModel::get(int row)
{
    while (row >= m_rows.size() && canFetchMore({}))
        fetchMore({});
    if (row < 0 || row >= m_rows.size())
        return {};
    const Row &r = m_rows.at(row);
    return {{QStringLiteral("path"), r.path}, {QStringLiteral("title"), r.title},
            {QStringLiteral("artist"), r.artist}, {QStringLiteral("album"), r.album},
            {QStringLiteral("albumArtist"), r.albumArtist}, {QStringLiteral("durationMs"), r.duration},
            {QStringLiteral("favorite"), r.favorite}, {QStringLiteral("year"), r.year}};
}

QStringList TracksModel::allPaths() const
{
    QStringList paths;
    if (!Library::instance())
        return paths;
    QVariantList binds;
    const QString where = whereClause(&binds);
    QSqlQuery q(libDb());
    q.setForwardOnly(true);
    q.prepare(QStringLiteral("SELECT path FROM tracks") + where + orderClause() + QStringLiteral(" LIMIT ?"));
    for (const QVariant &b : std::as_const(binds))
        q.addBindValue(b);
    q.addBindValue(m_total);
    if (q.exec())
        while (q.next())
            paths << q.value(0).toString();
    return paths;
}

// =====================================================================================
// CategoryModel
// =====================================================================================

CategoryModel::CategoryModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(0);
    connect(&m_reloadTimer, &QTimer::timeout, this, &CategoryModel::reload);
    if (Library *lib = Library::instance())
        connect(lib, &Library::contentChanged, &m_reloadTimer, qOverload<>(&QTimer::start));
    m_reloadTimer.start();
}

int CategoryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant CategoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole: return r.name;
    case SubtitleRole: return r.subtitle;
    case CountRole: return r.count;
    case CoverPathRole: return r.coverPath;
    case FilterRole: return r.filter;
    case YearRole: return r.year;
    }
    return {};
}

QHash<int, QByteArray> CategoryModel::roleNames() const
{
    return {{NameRole, "name"}, {SubtitleRole, "subtitle"}, {CountRole, "count"},
            {CoverPathRole, "coverPath"}, {FilterRole, "filter"}, {YearRole, "year"}};
}

void CategoryModel::setKind(const QString &k)
{
    if (k == m_kind) return;
    m_kind = k;
    emit queryChanged();
    m_reloadTimer.start();
}

void CategoryModel::setSearch(const QString &s)
{
    if (s == m_search) return;
    m_search = s;
    emit queryChanged();
    m_reloadTimer.start();
}

void CategoryModel::reload()
{
    beginResetModel();
    m_rows.clear();
    if (Library::instance()) {
        QString where;
        QVariantList binds;
        const QStringList terms = m_search.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        QStringList conds;
        for (const QString &t : terms.mid(0, 8)) {
            conds << QStringLiteral("search LIKE ? ESCAPE '\\'");
            binds << likeTerm(t);
        }
        QString sql;
        if (m_kind == QLatin1String("album")) {
            conds.prepend(QStringLiteral("album <> ''"));
            sql = QStringLiteral(
                "SELECT album, CASE WHEN album_artist <> '' THEN album_artist ELSE artist END, album_key,"
                " group_artist_key, COUNT(*), MAX(year), MIN(path) FROM tracks WHERE %1"
                " GROUP BY album_key, group_artist_key ORDER BY album_key, group_artist_key");
        } else if (m_kind == QLatin1String("artist")) {
            sql = QStringLiteral(
                "SELECT artist, COUNT(DISTINCT album_key), artist_key, '', COUNT(*), 0, MIN(path) FROM tracks %1"
                " GROUP BY artist_key ORDER BY artist_key = '', artist_key");
        } else if (m_kind == QLatin1String("genre")) {
            sql = QStringLiteral(
                "SELECT genre, '', genre, '', COUNT(*), 0, MIN(path) FROM tracks %1"
                " GROUP BY genre ORDER BY genre = '', genre COLLATE NOCASE");
        } else {
            sql = QStringLiteral(
                "SELECT dir, '', dir, '', COUNT(*), 0, MIN(path) FROM tracks %1 GROUP BY dir ORDER BY dir");
        }
        if (m_kind == QLatin1String("album"))
            sql = sql.arg(conds.join(QStringLiteral(" AND ")));
        else
            sql = sql.arg(conds.isEmpty() ? QString() : QStringLiteral("WHERE ") + conds.join(QStringLiteral(" AND ")));
        QSqlQuery q(libDb());
        q.setForwardOnly(true);
        q.prepare(sql);
        for (const QVariant &b : std::as_const(binds))
            q.addBindValue(b);
        if (q.exec()) {
            while (q.next()) {
                Row r;
                r.count = q.value(4).toInt();
                r.year = q.value(5).toInt();
                r.coverPath = q.value(6).toString();
                if (m_kind == QLatin1String("album")) {
                    r.name = q.value(0).toString();
                    r.subtitle = q.value(1).toString();
                    r.filter = {{QStringLiteral("albumKey"), q.value(2)}, {QStringLiteral("artistKey"), q.value(3)},
                                {QStringLiteral("album"), r.name}, {QStringLiteral("artist"), r.subtitle}};
                } else if (m_kind == QLatin1String("artist")) {
                    r.name = q.value(0).toString();
                    r.subtitle = QString::number(q.value(1).toInt());       // nº de álbuns
                    r.filter = {{QStringLiteral("artistKey"), q.value(2)}, {QStringLiteral("artist"), r.name}};
                } else if (m_kind == QLatin1String("genre")) {
                    r.name = q.value(0).toString();
                    r.filter = {{QStringLiteral("genre"), r.name}};
                } else {
                    const QString dir = q.value(0).toString();
                    r.name = QFileInfo(dir).fileName();
                    r.subtitle = dir;
                    r.filter = {{QStringLiteral("dir"), dir}};
                }
                m_rows << r;
            }
        } else {
            qWarning("PMedia: consulta da biblioteca falhou: %s", qPrintable(q.lastError().text()));
        }
    }
    endResetModel();
    emit countChanged();
}

QVariantMap CategoryModel::get(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return {};
    const Row &r = m_rows.at(row);
    return {{QStringLiteral("name"), r.name}, {QStringLiteral("subtitle"), r.subtitle},
            {QStringLiteral("count"), r.count}, {QStringLiteral("coverPath"), r.coverPath},
            {QStringLiteral("filter"), r.filter}, {QStringLiteral("year"), r.year}};
}
