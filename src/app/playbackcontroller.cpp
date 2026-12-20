// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "playbackcontroller.h"

#include "app/library.h"
#include "app/settings.h"
#include "core/coverart.h"
#include "core/equalizer.h"
#include "core/mediaformats.h"
#include "core/metadatareader.h"
#include "core/naturalsort.h"
#include "core/playlistio.h"
#include "core/statestore.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QPointer>
#include <QRunnable>
#include <QThreadPool>
#include <QUrl>

#include <algorithm>

namespace {

PlaybackController *g_controller = nullptr;

constexpr int kMaxFolderItems = 20000;
constexpr qint64 kResumeMarginMs = 15000;     // perto do começo ou do fim não oferece retomada

QString localPath(const QString &pathOrUrl)
{
    if (pathOrUrl.startsWith(QLatin1String("file:")))
        return QUrl(pathOrUrl).toLocalFile();
    if (pathOrUrl.startsWith(QLatin1String("~/")))
        return QDir::homePath() + pathOrUrl.mid(1);
    return pathOrUrl;
}

QThreadPool *workers()
{
    static QThreadPool *pool = [] {
        auto *p = new QThreadPool;
        p->setMaxThreadCount(2);
        p->setThreadPriority(QThread::LowPriority);
        return p;
    }();
    return pool;
}

QString coverUrl(const QString &path)
{
    return QStringLiteral("image://cover/") + QString::fromLatin1(QUrl::toPercentEncoding(path));
}

}   // namespace

PlaybackController::PlaybackController(MpvPlayer *engine, StateStore *state, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_state(state)
    , m_queue(new PlayQueue(this))
{
    if (!g_controller)
        g_controller = this;

    connect(m_engine, &MpvPlayer::fileStarted, this, &PlaybackController::onFileStarted);
    connect(m_engine, &MpvPlayer::fileLoaded, this, &PlaybackController::onFileLoaded);
    connect(m_engine, &MpvPlayer::fileEnded, this, &PlaybackController::onFileEnded);
    connect(m_engine, &MpvPlayer::idleChanged, this, &PlaybackController::onEngineIdleChanged);
    connect(m_engine, &MpvPlayer::pausedChanged, this, &PlaybackController::playingChanged);
    connect(m_engine, &MpvPlayer::hasVideoChanged, this, &PlaybackController::updateModeFromEngine);

    // Mudanças na fila: o "próximo" engatilhado no motor é refeito
    m_preloadTimer.setSingleShot(true);
    m_preloadTimer.setInterval(0);
    connect(&m_preloadTimer, &QTimer::timeout, this, &PlaybackController::preloadNext);
    connect(m_queue, &PlayQueue::countChanged, this, &PlaybackController::schedulePreload);
    connect(m_queue, &PlayQueue::shuffleChanged, this, &PlaybackController::schedulePreload);
    connect(m_queue, &PlayQueue::repeatModeChanged, this, &PlaybackController::schedulePreload);
    connect(m_queue, &PlayQueue::currentRemoved, this, [this] {
        // O que estava tocando saiu da fila: continua tocando até o fim, mas o próximo é refeito
        m_currentUid = 0;
        schedulePreload();
    });
    connect(m_queue, &QAbstractItemModel::rowsMoved, this, &PlaybackController::schedulePreload);

    // Posição de retomada gravada a cada 5 s (só conteúdos longos)
    m_resumeTimer.setInterval(5000);
    connect(&m_resumeTimer, &QTimer::timeout, this, &PlaybackController::saveResumePosition);
    m_resumeTimer.start();

    if (Settings *s = Settings::instance()) {
        connect(s, &Settings::changed, this, &PlaybackController::applySettings);
        m_engine->setVolume(s->volumeMode() == QLatin1String("fixed") ? s->initialVolume() : s->lastVolume());
    }
    applySettings();
}

PlaybackController::~PlaybackController()
{
    if (g_controller == this)
        g_controller = nullptr;
}

PlaybackController *PlaybackController::instance() { return g_controller; }

PlaybackController *PlaybackController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_controller, QJSEngine::CppOwnership);
    return g_controller;
}

// ---------- Estado ----------

QVariantMap PlaybackController::current() const
{
    const int row = m_queue->indexOfUid(m_currentUid);
    if (row < 0)
        return {};
    QVariantMap m = m_queue->get(row);
    const QString path = m.value(QStringLiteral("path")).toString();
    m.insert(QStringLiteral("fileName"), QFileInfo(path).fileName());
    m.insert(QStringLiteral("folder"), QFileInfo(path).absolutePath());
    m.insert(QStringLiteral("favorite"), Library::instance() ? Library::instance()->isFavorite(path) : false);
    m.insert(QStringLiteral("inLibrary"), Library::instance() ? Library::instance()->contains(path) : false);
    return m;
}

QVariantList PlaybackController::recent() const
{
    Settings *s = Settings::instance();
    if (!s || !s->history())
        return {};
    return m_state->recent(qMax(1, s->recentLimit()));
}

void PlaybackController::setMode(const QString &m)
{
    if (m == m_mode)
        return;
    m_mode = m;
    emit modeChanged();
}

void PlaybackController::updateModeFromEngine()
{
    // Confirmação pelo motor depois que o arquivo abriu: o conteúdo manda, não a extensão
    if (m_engine->idle())
        return;
    const int row = m_queue->indexOfUid(m_currentUid);
    const QString m = m_engine->hasVideo() ? QStringLiteral("video") : QStringLiteral("audio");
    if (row >= 0) {
        const QueueItem *it = m_queue->at(row);
        const int kind = m_engine->hasVideo() ? int(MediaFormats::Kind::Video) : int(MediaFormats::Kind::Audio);
        if (it->kind != kind)
            m_queue->updateItem(it->uid, QString(), it->artist, it->album, 0, kind);
    }
    setMode(m);
}

void PlaybackController::onEngineIdleChanged()
{
    emit activeChanged();
    emit playingChanged();
    if (m_engine->idle()) {
        // Nada carregado: volta ao estado inicial (a fila continua guardada)
        setMode(QStringLiteral("none"));
    }
}

// ---------- Montagem da fila ----------

QList<QueueItem> PlaybackController::makeItems(const QStringList &pathsOrUrls) const
{
    QStringList files;

    for (const QString &raw : pathsOrUrls) {
        const QString path = QDir::cleanPath(localPath(raw));
        const QFileInfo fi(path);
        if (fi.isDir()) {
            // Pasta: arquivos de áudio e vídeo de dentro dela (e subpastas), em ordem natural
            QStringList found;
            QDirIterator it(path, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
            while (it.hasNext() && found.size() < kMaxFolderItems) {
                const QString f = it.next();
                if (f.mid(path.size()).contains(QLatin1String("/.")))
                    continue;
                if (MediaFormats::looksLikeMedia(f))
                    found << f;
            }
            std::sort(found.begin(), found.end(), NaturalSort::less);
            files += found;
        } else if (fi.isFile() && MediaFormats::isPlaylistFile(path)) {
            const PlaylistReadResult r = PlaylistIO::read(path);
            for (const PlaylistEntry &e : r.entries)
                files << e.path;
        } else if (fi.isFile()) {
            files << path;
        }
    }

    QList<QueueItem> items;
    items.reserve(files.size());
    Library *lib = Library::instance();
    for (const QString &f : std::as_const(files)) {
        QueueItem it;
        it.path = f;
        const Library::Brief b = lib ? lib->brief(f) : Library::Brief{};
        if (b.found) {
            it.title = b.title;
            it.artist = b.artist;
            it.album = b.album;
            it.durationMs = b.durationMs;
            it.kind = int(MediaFormats::Kind::Audio);
        } else {
            it.title = QFileInfo(f).completeBaseName();
            const MediaFormats::Kind k = MediaFormats::kindFromExtension(f);
            it.kind = (k == MediaFormats::Kind::Audio || k == MediaFormats::Kind::Video) ? int(k) : 0;
        }
        items << it;
    }
    return items;
}

// Lê os metadados dos itens que não estão na biblioteca, em segundo plano
void PlaybackController::fillMetadataAsync(const QList<QueueItem> &items)
{
    QList<QPair<quint64, QString>> todo;
    for (const QueueItem &it : items) {
        if (Library::instance() && Library::instance()->contains(it.path))
            continue;
        const int row = m_queue->indexOfUid(it.uid);
        if (row >= 0)
            todo << qMakePair(it.uid, it.path);
    }
    if (todo.isEmpty())
        return;
    QPointer<PlaybackController> self(this);
    workers()->start([self, todo] {
        for (const auto &p : todo) {
            if (!self)
                return;
            const TrackInfo info = MetadataReader::read(p.second);
            if (!info.valid)
                continue;
            QMetaObject::invokeMethod(self, [self, uid = p.first, info] {
                if (!self)
                    return;
                self->m_queue->updateItem(uid, info.title, info.artist, info.album, info.durationMs, int(info.kind));
                if (uid == self->m_currentUid)
                    emit self->currentChanged();
            }, Qt::QueuedConnection);
        }
    });
}

int PlaybackController::open(const QStringList &pathsOrUrls, bool play)
{
    const QList<QueueItem> items = makeItems(pathsOrUrls);
    if (items.isEmpty()) {
        emit notify(tr("Nenhum arquivo de áudio ou vídeo encontrado."));
        return 0;
    }
    // Entram no fim da fila e o primeiro começa a tocar (a fila anterior continua lá)
    const int first = m_queue->append(items);
    QList<QueueItem> inserted;
    for (int i = 0; i < items.size(); ++i)
        inserted << *m_queue->at(first + i);
    fillMetadataAsync(inserted);
    if (play)
        loadItem(first, !(Settings::instance() ? Settings::instance()->autoplay() : true));
    return int(items.size());
}

int PlaybackController::enqueue(const QStringList &pathsOrUrls, bool next)
{
    const QList<QueueItem> items = makeItems(pathsOrUrls);
    if (items.isEmpty())
        return 0;
    const int first = next ? m_queue->insertNext(items) : m_queue->append(items);
    QList<QueueItem> inserted;
    for (int i = 0; i < items.size(); ++i)
        inserted << *m_queue->at(first + i);
    fillMetadataAsync(inserted);
    if (m_engine->idle() && m_queue->currentIndex() < 0)
        m_queue->setCurrentIndex(first);
    emit notify(next ? tr("%n item(ns) tocam a seguir.", nullptr, int(items.size()))
                     : tr("%n item(ns) adicionado(s) à fila.", nullptr, int(items.size())));
    return int(items.size());
}

void PlaybackController::playList(const QStringList &paths, int startIndex, bool shuffle)
{
    const QList<QueueItem> items = makeItems(paths);
    if (items.isEmpty())
        return;
    saveResumePosition();
    m_queue->replace(items, qBound(0, startIndex, int(items.size()) - 1));
    if (shuffle != m_queue->shuffle())
        m_queue->setShuffle(shuffle);
    if (shuffle && startIndex <= 0) {
        // "Aleatório" sem faixa escolhida: começa por qualquer uma
        m_queue->setCurrentIndex(-1);
        const int first = m_queue->nextIndex(false);
        loadItem(first >= 0 ? first : 0, false);
        return;
    }
    loadItem(m_queue->currentIndex(), false);
}

void PlaybackController::playIndex(int row)
{
    if (row < 0 || row >= m_queue->count())
        return;
    loadItem(row, false);
}

// ---------- Carregar ----------

bool PlaybackController::isResumable(const QueueItem &item, qint64 durationMs) const
{
    Settings *s = Settings::instance();
    if (s && (s->resumeMode() == QLatin1String("never") || !s->history()))
        return false;
    if (item.kind == int(MediaFormats::Kind::Video))
        return durationMs <= 0 || durationMs >= 5 * 60 * 1000;
    // Áudio: audiolivros e gravações longas; músicas comuns só com a preferência ligada
    const QString ext = QFileInfo(item.path).suffix().toLower();
    if (ext == QLatin1String("m4b"))
        return true;
    if (s && s->resumeSongs())
        return true;
    const qint64 minMs = qint64(s ? s->resumeMinMinutes() : 20) * 60 * 1000;
    return durationMs >= minMs;
}

QVariantMap PlaybackController::optionsFor(const QueueItem &item, bool forNext, bool *offerResume, qint64 *resumeMs)
{
    QVariantMap opts;
    *offerResume = false;
    *resumeMs = 0;
    const qint64 size = QFileInfo(item.path).size();
    const StateStore::Resume r = m_state->resume(item.path, size);
    Settings *s = Settings::instance();
    if (r.valid && isResumable(item, r.durationMs)) {
        if (r.positionMs > kResumeMarginMs && (r.durationMs <= 0 || r.positionMs < r.durationMs - kResumeMarginMs)) {
            opts.insert(QStringLiteral("start"), double(r.positionMs) / 1000.0);
            *resumeMs = r.positionMs;
            // "Perguntar": abre parado na posição salva, com as duas opções na tela
            if (!s || s->resumeMode() == QLatin1String("ask")) {
                opts.insert(QStringLiteral("pause"), true);
                *offerResume = true;
            }
        }
        if (r.aid > 0)
            opts.insert(QStringLiteral("aid"), QString::number(r.aid));
        if (r.sid == 0)
            opts.insert(QStringLiteral("sid"), QStringLiteral("no"));
        else if (r.sid > 0)
            opts.insert(QStringLiteral("sid"), QString::number(r.sid));
    }
    Q_UNUSED(forNext)
    return opts;
}

void PlaybackController::loadItem(int row, bool startPaused)
{
    const QueueItem *item = m_queue->at(row);
    if (!item)
        return;
    saveResumePosition();
    m_userStopped = false;
    QueueItem copy = *item;

    // Tipo pelo conteúdo antes de carregar: a interface já muda para áudio ou vídeo no
    // primeiro quadro (o motor confirma depois)
    if (copy.kind == 0) {
        const TrackInfo info = MetadataReader::read(copy.path);
        if (info.valid) {
            m_queue->updateItem(copy.uid, info.title, info.artist, info.album, info.durationMs, int(info.kind));
            copy.kind = int(info.kind);
        }
    }

    m_queue->setCurrentIndex(row);
    m_currentUid = copy.uid;
    m_nextUid = 0;
    m_nextEntry = -1;

    bool offer = false;
    qint64 resumeMs = 0;
    QVariantMap opts = optionsFor(copy, false, &offer, &resumeMs);
    if (startPaused)
        opts.insert(QStringLiteral("pause"), true);
    else if (!opts.contains(QStringLiteral("pause")))
        m_engine->play();          // tira da pausa anterior

    if (copy.kind == int(MediaFormats::Kind::Video))
        setMode(QStringLiteral("video"));
    else if (copy.kind == int(MediaFormats::Kind::Audio))
        setMode(QStringLiteral("audio"));

    m_resumeOffer = offer ? QVariantMap{{QStringLiteral("path"), copy.path},
                                        {QStringLiteral("positionMs"), resumeMs}}
                          : QVariantMap{};
    emit resumeOfferChanged();

    m_subDelay = 0.0;
    m_engine->setMpv(QStringLiteral("sub-delay"), 0.0);
    emit videoAdjustChanged();

    m_fileReady = false;
    m_loading = true;
    m_pendingSeek = -1;
    m_currentEntry = m_engine->load(copy.path, opts);
    if (m_currentEntry < 0)
        emit notify(tr("Não foi possível abrir «%1».").arg(QFileInfo(copy.path).fileName()));
    emit currentChanged();
    updateCover();

    Settings *s = Settings::instance();
    if (s && s->history()) {
        m_state->addRecent(copy.path, copy.title, copy.kind, s->recentLimit());
        emit recentChanged();
    }
}

void PlaybackController::schedulePreload()
{
    if (!m_engine->idle())
        m_preloadTimer.start();
}

// Engatilha o próximo item no motor: com isso a libmpv emenda as faixas sem silêncio
// (gapless-audio) e já abre o arquivo seguinte antes do fim do atual (prefetch-playlist)
void PlaybackController::preloadNext()
{
    if (m_engine->idle())
        return;
    if (m_nextEntry >= 0) {
        m_engine->clearNext();
        m_nextEntry = -1;
        m_nextUid = 0;
    }
    if (m_queue->indexOfUid(m_currentUid) < 0)
        return;
    const int next = m_queue->nextIndex(true);
    if (next < 0)
        return;
    const QueueItem *item = m_queue->at(next);
    if (!item)
        return;
    bool offer = false;
    qint64 resumeMs = 0;
    const QVariantMap opts = optionsFor(*item, true, &offer, &resumeMs);
    m_nextUid = item->uid;
    m_nextEntry = m_engine->appendNext(item->path, opts);
}

void PlaybackController::onFileStarted(qint64 entry)
{
    if (entry >= 0 && entry == m_nextEntry) {
        // O motor passou sozinho para o próximo engatilhado
        saveResumePosition();
        const int row = m_queue->indexOfUid(m_nextUid);
        m_currentEntry = entry;
        m_fileReady = false;
        m_loading = true;
        m_pendingSeek = -1;
        m_currentUid = m_nextUid;
        m_nextEntry = -1;
        m_nextUid = 0;
        if (row >= 0) {
            m_queue->setCurrentIndex(row);
            const QueueItem *it = m_queue->at(row);
            if (it->kind == int(MediaFormats::Kind::Video))
                setMode(QStringLiteral("video"));
            else if (it->kind == int(MediaFormats::Kind::Audio))
                setMode(QStringLiteral("audio"));
            bool offer = false;
            qint64 resumeMs = 0;
            optionsFor(*it, false, &offer, &resumeMs);
            m_resumeOffer = offer ? QVariantMap{{QStringLiteral("path"), it->path},
                                                {QStringLiteral("positionMs"), resumeMs}}
                                  : QVariantMap{};
            emit resumeOfferChanged();
            Settings *s = Settings::instance();
            if (s && s->history()) {
                m_state->addRecent(it->path, it->title, it->kind, s->recentLimit());
                emit recentChanged();
            }
        }
        m_subDelay = 0.0;
        emit videoAdjustChanged();
        emit currentChanged();
        updateCover();
    }
}

void PlaybackController::onFileLoaded(qint64 entry)
{
    if (qEnvironmentVariableIsSet("AUDIRE_DEBUG"))
        qDebug("Audire: arquivo carregado (entrada %lld, atual %lld, modo %s)", entry, m_currentEntry, qPrintable(m_mode));
    if (entry != m_currentEntry)
        return;
    m_errorStreak = 0;
    m_fileReady = true;
    m_loading = false;
    if (m_pendingSeek >= 0) {
        m_engine->seek(m_pendingSeek);
        m_pendingSeek = -1;
    }
    updateModeFromEngine();
    // Duração real (a do índice pode faltar para arquivos fora da biblioteca)
    const int row = m_queue->indexOfUid(m_currentUid);
    if (row >= 0 && m_engine->duration() > 0) {
        const QueueItem *it = m_queue->at(row);
        if (it->durationMs <= 0)
            m_queue->updateItem(it->uid, QString(), it->artist, it->album, qint64(m_engine->duration() * 1000), it->kind);
    }
    if (m_mode == QLatin1String("video") && row >= 0)
        loadSideSubtitles(m_queue->at(row)->path);
    // Saída de som indisponível: avisa uma vez (o motor continua sem som em vez de falhar)
    const QString ao = m_engine->getMpv(QStringLiteral("current-ao")).toString();
    if (ao == QLatin1String("null") && !m_warnedNoAudio && m_engine->audioTrack() > 0
        && !m_engine->getMpv(QStringLiteral("ao")).toString().startsWith(QLatin1String("null"))) {
        m_warnedNoAudio = true;
        emit notify(tr("Nenhuma saída de som disponível. Verifique os alto-falantes ou fones nas configurações do sistema."));
    } else if (ao != QLatin1String("null") && !ao.isEmpty()) {
        m_warnedNoAudio = false;
    }
    // Velocidade padrão só para vídeos (músicas sempre em 1×)
    Settings *s = Settings::instance();
    if (s && m_mode == QLatin1String("video") && qAbs(m_engine->speed() - s->defaultSpeed()) > 0.001)
        m_engine->setSpeed(s->defaultSpeed());
    else if (m_mode == QLatin1String("audio") && qAbs(m_engine->speed() - 1.0) > 0.001)
        m_engine->setSpeed(1.0);
    preloadNext();
}

void PlaybackController::onFileEnded(qint64 entry, const QString &reason, const QString &error)
{
    if (entry != m_currentEntry)
        return;
    m_fileReady = false;
    m_loading = false;

    if (reason == QLatin1String("error")) {
        const int row = m_queue->indexOfUid(m_currentUid);
        const QString name = row >= 0 ? QFileInfo(m_queue->at(row)->path).fileName() : QString();
        emit notify(tr("Não foi possível reproduzir «%1» (%2).").arg(name, error));
        ++m_errorStreak;
    }

    if (reason == QLatin1String("eof")) {
        // Terminou de ver/ouvir: a posição de retomada não serve mais
        const int row = m_queue->indexOfUid(m_currentUid);
        if (row >= 0)
            m_state->forgetResume(m_queue->at(row)->path);
    }

    if (reason == QLatin1String("eof") || reason == QLatin1String("error")) {
        if (m_nextEntry >= 0)
            return;     // o motor já segue para o próximo engatilhado
        if (m_errorStreak > m_queue->count())
            return;     // tudo falhou: não fica tentando para sempre
        const int next = m_queue->nextIndex(true);
        if (next >= 0) {
            loadItem(next, false);
        } else {
            emit reachedEnd();
        }
    }
}

// Legendas locais com o nome do vídeo ("Filme.srt", "Filme.pt-BR.srt", "Filme.eng.ass").
// O motor não abre arquivos vizinhos sozinho (access-references=no): o Audire procura só na pasta
// do vídeo e só arquivos de legenda. Nada é baixado da internet.
void PlaybackController::loadSideSubtitles(const QString &videoPath)
{
    const QFileInfo vi(videoPath);
    const QString base = vi.completeBaseName();
    const QStringList entries = QDir(vi.absolutePath()).entryList(QDir::Files | QDir::Readable, QDir::Name);
    QStringList found;
    for (const QString &f : entries) {
        if (!MediaFormats::isSubtitleFile(f))
            continue;
        if (!f.startsWith(base, Qt::CaseInsensitive))
            continue;
        const QChar after = f.size() > base.size() ? f.at(base.size()) : QChar();
        if (after != QLatin1Char('.') && after != QLatin1Char('_') && after != QLatin1Char('-') && after != QLatin1Char(' '))
            continue;
        found << vi.absoluteDir().filePath(f);
    }
    if (qEnvironmentVariableIsSet("AUDIRE_DEBUG"))
        qDebug("Audire: legendas locais para %s: %d", qPrintable(base), int(found.size()));
    if (found.isEmpty())
        return;
    const bool userTurnedOff = m_engine->getMpv(QStringLiteral("sid")).toString() == QLatin1String("no")
                               && !m_engine->subtitleTracks().isEmpty();
    const int before = int(m_engine->subtitleTracks().size());
    for (const QString &f : std::as_const(found))
        m_engine->command({QStringLiteral("sub-add"), f, QStringLiteral("auto")});
    if (userTurnedOff || m_engine->subtitleTrack() > 0)
        return;     // já há legenda escolhida (embutida ou da retomada)
    // Escolhe a do idioma preferido; senão, a primeira
    const QStringList langs = Settings::instance() ? Settings::instance()->subtitleLanguages().split(QLatin1Char(','), Qt::SkipEmptyParts)
                                                   : QStringList();
    const QVariantList tracks = m_engine->getMpv(QStringLiteral("track-list")).toList();
    int firstId = 0, preferredId = 0;
    int seen = 0;
    for (const QVariant &t : tracks) {
        const QVariantMap m = t.toMap();
        if (m.value(QStringLiteral("type")).toString() != QLatin1String("sub"))
            continue;
        if (++seen <= before || !m.value(QStringLiteral("external")).toBool())
            continue;
        const int id = m.value(QStringLiteral("id")).toInt();
        if (!firstId)
            firstId = id;
        const QString name = QFileInfo(m.value(QStringLiteral("external-filename")).toString()).fileName().toLower();
        for (const QString &l : langs) {
            if (!preferredId && name.contains(QLatin1Char('.') + l.trimmed().toLower() + QLatin1Char('.')))
                preferredId = id;
        }
    }
    if (preferredId || firstId)
        m_engine->setSubtitleTrack(preferredId ? preferredId : firstId);
}

void PlaybackController::saveResumePosition()
{
    if (m_engine->idle())
        return;
    const int row = m_queue->indexOfUid(m_currentUid);
    if (row < 0)
        return;
    const QueueItem *it = m_queue->at(row);
    const qint64 dur = qint64(m_engine->duration() * 1000);
    const qint64 pos = qint64(m_engine->position() * 1000);
    if (!isResumable(*it, dur))
        return;
    if (!m_resumeOffer.isEmpty() && m_engine->paused())
        return;     // ainda decidindo entre continuar e recomeçar: não grava por cima
    if (pos < kResumeMarginMs || (dur > 0 && pos > dur - kResumeMarginMs)) {
        m_state->forgetResume(it->path);
        return;
    }
    m_state->saveResume(it->path, QFileInfo(it->path).size(), pos, dur, m_engine->audioTrack(), m_engine->subtitleTrack());
}

void PlaybackController::acceptResume(bool continueFromSaved)
{
    if (m_resumeOffer.isEmpty())
        return;
    m_resumeOffer.clear();
    emit resumeOfferChanged();
    if (!continueFromSaved)
        m_engine->seek(0);
    m_engine->play();
}

// ---------- Capa ----------

void PlaybackController::updateCover()
{
    const int row = m_queue->indexOfUid(m_currentUid);
    const QString path = row >= 0 ? m_queue->at(row)->path : QString();
    const int request = ++m_coverRequest;
    const bool isVideo = row >= 0 && m_queue->at(row)->kind == int(MediaFormats::Kind::Video);
    if (path.isEmpty() || isVideo) {
        m_coverSource.clear();
        m_artPath.clear();
        m_tint = QColor();
        emit coverChanged();
        return;
    }
    QPointer<PlaybackController> self(this);
    workers()->start([self, path, request] {
        static CoverArt::Cache cache;
        const QString thumb = cache.thumbnail(path, 512);
        QColor tint;
        if (!thumb.isEmpty())
            tint = CoverArt::tint(CoverArt::decodeFile(thumb, 64));
        QMetaObject::invokeMethod(self, [self, path, request, thumb, tint] {
            if (!self || request != self->m_coverRequest)
                return;     // já trocou de faixa
            self->m_coverSource = thumb.isEmpty() ? QString() : coverUrl(path);
            self->m_artPath = thumb;
            self->m_tint = tint;
            emit self->coverChanged();
        }, Qt::QueuedConnection);
    });
}

// ---------- Controles ----------

void PlaybackController::togglePlay()
{
    if (!m_engine->idle()) {
        if (!m_resumeOffer.isEmpty()) {
            acceptResume(true);
            return;
        }
        m_engine->togglePause();
        return;
    }
    if (m_queue->count() == 0)
        return;
    const int row = m_queue->currentIndex() >= 0 ? m_queue->currentIndex() : 0;
    loadItem(row, false);
}

void PlaybackController::play()
{
    if (m_engine->idle())
        togglePlay();
    else
        m_engine->play();
}

void PlaybackController::pause()
{
    m_engine->pause();
}

void PlaybackController::stop()
{
    saveResumePosition();
    m_userStopped = true;
    m_nextEntry = -1;
    m_nextUid = 0;
    m_resumeOffer.clear();
    emit resumeOfferChanged();
    m_engine->stop();
}

void PlaybackController::next()
{
    const int n = m_queue->nextIndex(false);
    if (n >= 0)
        loadItem(n, false);
    else if (!m_engine->idle())
        stop();
}

void PlaybackController::previous()
{
    if (!m_engine->idle() && m_engine->position() > 3.0) {
        m_engine->seek(0);
        return;
    }
    const int p = m_queue->previousIndex();
    if (p >= 0)
        loadItem(p, false);
    else if (!m_engine->idle())
        m_engine->seek(0);
}

void PlaybackController::seek(double seconds)
{
    if (!m_resumeOffer.isEmpty()) {
        m_resumeOffer.clear();
        emit resumeOfferChanged();
    }
    if (!m_fileReady) {
        // O motor ignora buscas antes de o arquivo abrir: guarda para aplicar quando abrir
        if (m_loading)
            m_pendingSeek = seconds;
        return;
    }
    m_engine->seek(seconds);
}

void PlaybackController::seekRelative(double seconds)
{
    m_engine->seekRelative(seconds);
}

void PlaybackController::setVolume(double v)
{
    m_engine->setVolume(v);
    if (m_engine->muted() && v > 0)
        m_engine->setMuted(false);
}

void PlaybackController::changeVolume(double delta)
{
    setVolume(qBound(0.0, m_engine->volume() + delta, 100.0));
}

void PlaybackController::toggleMute()
{
    m_engine->setMuted(!m_engine->muted());
}

void PlaybackController::cycleRepeat()
{
    m_queue->setRepeatMode((m_queue->repeatMode() + 1) % 3);
}

void PlaybackController::toggleShuffle()
{
    m_queue->setShuffle(!m_queue->shuffle());
}

void PlaybackController::setSpeed(double s)
{
    m_engine->setSpeed(s);
}

// ---------- Vídeo ----------

void PlaybackController::setAspect(const QString &a)
{
    static const QStringList allowed = {QStringLiteral("auto"), QStringLiteral("16:9"), QStringLiteral("4:3"),
                                        QStringLiteral("2.35:1"), QStringLiteral("1.85:1"), QStringLiteral("1:1")};
    const QString v = allowed.contains(a) ? a : QStringLiteral("auto");
    m_aspect = v;
    m_engine->setMpv(QStringLiteral("video-aspect-override"), v == QLatin1String("auto") ? QStringLiteral("no") : v);
    emit videoAdjustChanged();
}

void PlaybackController::setRotation(int r)
{
    r = ((r % 360) + 360) % 360;
    r = (r / 90) * 90;
    m_rotation = r;
    m_engine->setMpv(QStringLiteral("video-rotate"), qint64(r));
    emit videoAdjustChanged();
}

void PlaybackController::setZoom(double z)
{
    m_zoom = qBound(-2.0, z, 2.0);      // escala log2: -2 = ¼, 0 = normal, 1 = 2×
    m_engine->setMpv(QStringLiteral("video-zoom"), m_zoom);
    emit videoAdjustChanged();
}

void PlaybackController::setBrightness(int v)
{
    m_brightness = qBound(-100, v, 100);
    m_engine->setMpv(QStringLiteral("brightness"), qint64(m_brightness));
    emit videoAdjustChanged();
}

void PlaybackController::setContrast(int v)
{
    m_contrast = qBound(-100, v, 100);
    m_engine->setMpv(QStringLiteral("contrast"), qint64(m_contrast));
    emit videoAdjustChanged();
}

void PlaybackController::setSaturation(int v)
{
    m_saturation = qBound(-100, v, 100);
    m_engine->setMpv(QStringLiteral("saturation"), qint64(m_saturation));
    emit videoAdjustChanged();
}

void PlaybackController::setGamma(int v)
{
    m_gamma = qBound(-100, v, 100);
    m_engine->setMpv(QStringLiteral("gamma"), qint64(m_gamma));
    emit videoAdjustChanged();
}

void PlaybackController::setSubtitleDelay(double d)
{
    m_subDelay = qBound(-600.0, d, 600.0);
    m_engine->setMpv(QStringLiteral("sub-delay"), m_subDelay);
    emit videoAdjustChanged();
}

void PlaybackController::resetVideoAdjustments()
{
    setAspect(Settings::instance() ? Settings::instance()->defaultAspect() : QStringLiteral("auto"));
    setRotation(0);
    setZoom(0);
    setBrightness(0);
    setContrast(0);
    setSaturation(0);
    setGamma(0);
}

QString PlaybackController::takeScreenshot()
{
    if (m_mode != QLatin1String("video") || m_engine->idle())
        return tr("A captura de quadro funciona durante um vídeo.");
    Settings *s = Settings::instance();
    const QString folder = s ? s->screenshotFolder() : QDir::homePath();
    if (!QDir().mkpath(folder))
        return tr("Não foi possível criar a pasta %1.").arg(folder);
    const int row = m_queue->indexOfUid(m_currentUid);
    QString base = row >= 0 ? QFileInfo(m_queue->at(row)->path).completeBaseName() : QStringLiteral("Audire");
    // Nome de arquivo seguro: sem barras nem caracteres de controle
    for (QChar &c : base)
        if (c == QLatin1Char('/') || c.category() == QChar::Other_Control)
            c = QLatin1Char('_');
    const double pos = m_engine->position();
    const QString stamp = QStringLiteral("%1-%2-%3")
                              .arg(int(pos) / 3600, 2, 10, QLatin1Char('0'))
                              .arg((int(pos) / 60) % 60, 2, 10, QLatin1Char('0'))
                              .arg(int(pos) % 60, 2, 10, QLatin1Char('0'));
    QString file = QDir(folder).filePath(QStringLiteral("%1 %2.png").arg(base.left(120), stamp));
    for (int i = 2; QFileInfo::exists(file) && i < 1000; ++i)
        file = QDir(folder).filePath(QStringLiteral("%1 %2 (%3).png").arg(base.left(120), stamp).arg(i));
    if (!m_engine->screenshot(file))
        return tr("Não foi possível capturar o quadro.");
    return tr("Quadro salvo em %1").arg(QFileInfo(file).fileName());
}

QString PlaybackController::loadSubtitle(const QString &pathOrUrl)
{
    const QString path = localPath(pathOrUrl);
    if (!QFileInfo(path).isFile())
        return tr("Arquivo de legenda não encontrado.");
    if (!m_engine->addSubtitle(path))
        return tr("O motor não conseguiu ler esta legenda.");
    return tr("Legenda «%1» carregada.").arg(QFileInfo(path).fileName());
}

int PlaybackController::saveQueueAsPlaylist(const QString &name)
{
    QStringList paths;
    for (const QueueItem &it : m_queue->items())
        paths << it.path;
    if (paths.isEmpty() || !Library::instance())
        return -1;
    return Library::instance()->createPlaylist(name, paths);
}

void PlaybackController::clearQueue()
{
    m_nextEntry = -1;
    m_nextUid = 0;
    if (!m_engine->idle())
        m_engine->clearNext();
    m_queue->clear();
}

// ---------- Histórico ----------

int PlaybackController::clearResumePositions()
{
    return m_state->clearResume();
}

int PlaybackController::clearRecent()
{
    const int n = m_state->clearRecent();
    emit recentChanged();
    return n;
}

void PlaybackController::removeRecent(const QString &path)
{
    m_state->removeRecent(path);
    emit recentChanged();
}

QVariantMap PlaybackController::technicalInfo() const
{
    QVariantMap info;
    const int row = m_queue->indexOfUid(m_currentUid);
    if (row < 0)
        return info;
    const QString path = m_queue->at(row)->path;
    const TrackInfo t = MetadataReader::read(path);
    info.insert(QStringLiteral("path"), path);
    info.insert(QStringLiteral("container"), t.container);
    info.insert(QStringLiteral("audioCodec"), t.codec);
    info.insert(QStringLiteral("sampleRate"), t.sampleRate);
    info.insert(QStringLiteral("channels"), t.channels);
    info.insert(QStringLiteral("bits"), t.bitsPerSample);
    info.insert(QStringLiteral("bitrate"), t.bitrate);
    info.insert(QStringLiteral("videoCodec"), t.videoCodec);
    info.insert(QStringLiteral("width"), t.videoWidth);
    info.insert(QStringLiteral("height"), t.videoHeight);
    info.insert(QStringLiteral("size"), QFileInfo(path).size());
    // Decodificação efetivamente em uso (não a configurada): "vaapi", "no"…
    info.insert(QStringLiteral("hwdec"), m_engine->hwdecCurrent());
    const QVariantMap ap = m_engine->audioInfo();
    info.insert(QStringLiteral("outputRate"), ap.value(QStringLiteral("samplerate")));
    info.insert(QStringLiteral("outputFormat"), ap.value(QStringLiteral("format")));
    info.insert(QStringLiteral("audioDevice"), m_engine->audioDevice());
    info.insert(QStringLiteral("droppedFrames"), m_engine->droppedFrames());
    const QVariantMap vp = m_engine->videoInfo();
    info.insert(QStringLiteral("pixelFormat"), vp.value(QStringLiteral("hw-pixelformat"), vp.value(QStringLiteral("pixelformat"))));
    return info;
}

// ---------- Sessão ----------

void PlaybackController::restoreSession()
{
    Settings *s = Settings::instance();
    if (!s || !s->restoreQueue())
        return;
    int current = -1;
    qint64 pos = 0;
    QList<QueueItem> items = m_state->loadQueue(&current, &pos);
    // Arquivos que sumiram desde a última vez ficam de fora
    items.erase(std::remove_if(items.begin(), items.end(), [](const QueueItem &it) {
                    return !QFileInfo::exists(it.path);
                }), items.end());
    if (items.isEmpty())
        return;
    m_queue->replace(items, qBound(0, current, int(items.size()) - 1));
}

void PlaybackController::saveSession()
{
    saveResumePosition();
    Settings *s = Settings::instance();
    if (s) {
        if (s->volumeMode() == QLatin1String("remember"))
            s->setLastVolume(int(m_engine->volume() + 0.5));
        if (s->restoreQueue())
            m_state->saveQueue(m_queue->items(), m_queue->currentIndex(), qint64(m_engine->position() * 1000));
        else
            m_state->clearQueue();
    }
}

// ---------- Preferências aplicadas ao motor ----------

void PlaybackController::applyAudioFilters()
{
    Settings *s = Settings::instance();
    if (!s)
        return;
    Equalizer::Settings eq;
    eq.enabled = s->eqEnabled();
    eq.preamp = s->eqPreamp();
    eq.gains = Equalizer::gainsFromString(s->eqGains());
    eq.normalize = s->normalize();
    const QString af = Equalizer::filterChain(eq);
    if (af != m_appliedAf) {
        m_appliedAf = af;
        m_engine->setMpv(QStringLiteral("af"), af);
    }
}

void PlaybackController::applySettings()
{
    Settings *s = Settings::instance();
    if (!s)
        return;
    applyAudioFilters();
    m_engine->setMpv(QStringLiteral("replaygain"), s->replayGain());
    m_engine->setMpv(QStringLiteral("replaygain-clip"), false);   // nunca deixa o ganho saturar
    m_engine->setMpv(QStringLiteral("gapless-audio"), s->gapless() ? QStringLiteral("weak") : QStringLiteral("no"));
    if (s->audioDevice() != m_engine->audioDevice() && !(s->audioDevice().isEmpty() && m_engine->audioDevice() == QLatin1String("auto")))
        m_engine->setAudioDevice(s->audioDevice());

    // Decodificação de vídeo: automática (métodos seguros por hardware, com volta ao software),
    // por hardware (qualquer método disponível) ou só por software
    const QString hw = s->hwdec() == QLatin1String("software") ? QStringLiteral("no")
                     : s->hwdec() == QLatin1String("hardware") ? QStringLiteral("auto")
                                                               : QStringLiteral("auto-safe");
    if (hw != m_appliedHwdec) {
        m_appliedHwdec = hw;
        m_engine->setMpv(QStringLiteral("hwdec"), hw);
    }
    if (s->renderQuality() != m_appliedQuality) {
        // Perfis embutidos da libmpv: "fast" (menos GPU) e "high-quality" (mais nitidez).
        // "Padrão" desfaz o perfil anterior ("restore") e volta aos valores da libmpv.
        auto profileOf = [](const QString &q) {
            return q == QLatin1String("fast") ? QStringLiteral("fast")
                 : q == QLatin1String("high") ? QStringLiteral("high-quality") : QString();
        };
        const QString previous = profileOf(m_appliedQuality);
        m_appliedQuality = s->renderQuality();
        if (!previous.isEmpty())
            m_engine->command({QStringLiteral("apply-profile"), previous, QStringLiteral("restore")});
        const QString next = profileOf(m_appliedQuality);
        if (!next.isEmpty())
            m_engine->command({QStringLiteral("apply-profile"), next});
    }
    if (m_aspect == QLatin1String("auto") || m_aspect.isEmpty())
        m_engine->setMpv(QStringLiteral("video-aspect-override"),
                         s->defaultAspect() == QLatin1String("auto") ? QStringLiteral("no") : s->defaultAspect());

    // Legendas
    m_engine->setMpv(QStringLiteral("slang"), s->subtitleLanguages());
    m_engine->setMpv(QStringLiteral("alang"), s->audioLanguages());
    if (!s->subtitleFont().isEmpty())
        m_engine->setMpv(QStringLiteral("sub-font"), s->subtitleFont());
    m_engine->setMpv(QStringLiteral("sub-font-size"), qint64(s->subtitleSize()));
    m_engine->setMpv(QStringLiteral("sub-color"), s->subtitleColor());
    m_engine->setMpv(QStringLiteral("sub-pos"), qint64(s->subtitlePosition()));
    // O nome mudou na libmpv 0.38 (border -> outline); as duas formas são tentadas
    if (!m_engine->setMpv(QStringLiteral("sub-outline-size"), s->subtitleBorder()))
        m_engine->setMpv(QStringLiteral("sub-border-size"), s->subtitleBorder());
    if (!m_engine->setMpv(QStringLiteral("sub-outline-color"), s->subtitleBorderColor()))
        m_engine->setMpv(QStringLiteral("sub-border-color"), s->subtitleBorderColor());
    // ASS/SSA: "scale" respeita o estilo original do arquivo; "force" aplica o estilo acima
    m_engine->setMpv(QStringLiteral("sub-ass-override"),
                     s->subtitleKeepAssStyle() ? QStringLiteral("scale") : QStringLiteral("force"));
}
