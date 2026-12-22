// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "mpris.h"

#include "app/playbackcontroller.h"
#include "core/mediaformats.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFileInfo>
#include <QUrl>

namespace {
const QString kPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kPlayerIface = QStringLiteral("org.mpris.MediaPlayer2.Player");
}

Mpris::Mpris(PlaybackController *controller, QObject *parent)
    : QObject(parent)
    , m_controller(controller)
{
    new MprisRoot(this);
    new MprisPlayer(this);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    // Uma segunda janela (--new-instance) ganha um nome próprio, como pede a especificação
    m_service = QStringLiteral("org.mpris.MediaPlayer2.pmedia");
    if (!bus.registerService(m_service)) {
        m_service += QStringLiteral(".instance%1").arg(QCoreApplication::applicationPid());
        if (!bus.registerService(m_service))
            return;
    }
    m_registered = bus.registerObject(kPath, this);
}

Mpris::~Mpris()
{
    if (m_registered) {
        QDBusConnection::sessionBus().unregisterObject(kPath);
        QDBusConnection::sessionBus().unregisterService(m_service);
    }
}

void Mpris::emitPropertyChanged(const QString &interface, const QVariantMap &changed)
{
    if (!m_registered || changed.isEmpty())
        return;
    QDBusMessage msg = QDBusMessage::createSignal(kPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                  QStringLiteral("PropertiesChanged"));
    msg << interface << changed << QStringList();
    QDBusConnection::sessionBus().send(msg);
}

// ---------- org.mpris.MediaPlayer2 ----------

MprisRoot::MprisRoot(Mpris *parent)
    : QDBusAbstractAdaptor(parent)
    , m_mpris(parent)
{
}

QStringList MprisRoot::supportedMimeTypes() const
{
    return MediaFormats::mimeTypes();
}

void MprisRoot::Raise() { emit m_mpris->raiseRequested(); }
void MprisRoot::Quit() { emit m_mpris->quitRequested(); }

// ---------- org.mpris.MediaPlayer2.Player ----------

MprisPlayer::MprisPlayer(Mpris *parent)
    : QDBusAbstractAdaptor(parent)
    , m_mpris(parent)
    , m_c(parent->controller())
{
    MpvPlayer *e = m_c->engine();
    auto notify = [this] { notifyAll(); };
    connect(m_c, &PlaybackController::currentChanged, this, notify);
    connect(m_c, &PlaybackController::coverChanged, this, notify);
    connect(m_c, &PlaybackController::playingChanged, this, notify);
    connect(m_c, &PlaybackController::activeChanged, this, notify);
    connect(m_c->queue(), &PlayQueue::repeatModeChanged, this, notify);
    connect(m_c->queue(), &PlayQueue::shuffleChanged, this, notify);
    connect(m_c->queue(), &PlayQueue::countChanged, this, notify);
    connect(m_c->queue(), &PlayQueue::currentIndexChanged, this, notify);
    connect(e, &MpvPlayer::volumeChanged, this, [this] {
        m_mpris->emitPropertyChanged(kPlayerIface, {{QStringLiteral("Volume"), volume()}});
    });
    connect(e, &MpvPlayer::speedChanged, this, [this] {
        m_mpris->emitPropertyChanged(kPlayerIface, {{QStringLiteral("Rate"), rate()}});
    });
    connect(e, &MpvPlayer::durationChanged, this, notify);
    connect(e, &MpvPlayer::seeked, this, [this] { emit Seeked(position()); });
}

void MprisPlayer::notifyAll()
{
    QVariantMap changed;
    const QString status = playbackStatus();
    if (status != m_lastStatus) {
        m_lastStatus = status;
        changed.insert(QStringLiteral("PlaybackStatus"), status);
    }
    const QVariantMap md = metadata();
    if (md != m_lastMetadata) {
        m_lastMetadata = md;
        changed.insert(QStringLiteral("Metadata"), md);
    }
    changed.insert(QStringLiteral("LoopStatus"), loopStatus());
    changed.insert(QStringLiteral("Shuffle"), shuffle());
    changed.insert(QStringLiteral("CanGoNext"), canGoNext());
    changed.insert(QStringLiteral("CanGoPrevious"), canGoPrevious());
    changed.insert(QStringLiteral("CanPlay"), canPlay());
    changed.insert(QStringLiteral("CanPause"), canPause());
    changed.insert(QStringLiteral("CanSeek"), canSeek());
    m_mpris->emitPropertyChanged(kPlayerIface, changed);
}

QString MprisPlayer::playbackStatus() const
{
    if (!m_c->active())
        return QStringLiteral("Stopped");
    return m_c->playing() ? QStringLiteral("Playing") : QStringLiteral("Paused");
}

QString MprisPlayer::loopStatus() const
{
    switch (m_c->queue()->repeatMode()) {
    case PlayQueue::RepeatOne: return QStringLiteral("Track");
    case PlayQueue::RepeatAll: return QStringLiteral("Playlist");
    default: return QStringLiteral("None");
    }
}

void MprisPlayer::setLoopStatus(const QString &s)
{
    m_c->queue()->setRepeatMode(s == QLatin1String("Track") ? PlayQueue::RepeatOne
                                : s == QLatin1String("Playlist") ? PlayQueue::RepeatAll : PlayQueue::RepeatOff);
}

double MprisPlayer::rate() const { return m_c->engine()->speed(); }
void MprisPlayer::setRate(double r)
{
    if (r <= 0)
        m_c->pause();
    else
        m_c->setSpeed(r);
}

bool MprisPlayer::shuffle() const { return m_c->queue()->shuffle(); }
void MprisPlayer::setShuffle(bool s) { m_c->queue()->setShuffle(s); }

QDBusObjectPath MprisPlayer::trackId() const
{
    const QVariantMap cur = m_c->current();
    if (cur.isEmpty())
        return QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
    return QDBusObjectPath(QStringLiteral("/org/perspicio/pmedia/track/%1").arg(cur.value(QStringLiteral("uid")).toULongLong()));
}

QVariantMap MprisPlayer::metadata() const
{
    const QVariantMap cur = m_c->current();
    if (cur.isEmpty())
        return {{QStringLiteral("mpris:trackid"), QVariant::fromValue(trackId())}};
    QVariantMap md;
    md.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(trackId()));
    const double dur = m_c->engine()->duration();
    const qint64 lengthUs = dur > 0 ? qint64(dur * 1e6) : cur.value(QStringLiteral("durationMs")).toLongLong() * 1000;
    if (lengthUs > 0)
        md.insert(QStringLiteral("mpris:length"), qlonglong(lengthUs));
    md.insert(QStringLiteral("xesam:title"), cur.value(QStringLiteral("title")).toString());
    const QString artist = cur.value(QStringLiteral("artist")).toString();
    if (!artist.isEmpty())
        md.insert(QStringLiteral("xesam:artist"), QStringList{artist});
    const QString album = cur.value(QStringLiteral("album")).toString();
    if (!album.isEmpty())
        md.insert(QStringLiteral("xesam:album"), album);
    md.insert(QStringLiteral("xesam:url"), QUrl::fromLocalFile(cur.value(QStringLiteral("path")).toString()).toString());
    if (!m_c->artPath().isEmpty())
        md.insert(QStringLiteral("mpris:artUrl"), QUrl::fromLocalFile(m_c->artPath()).toString());
    return md;
}

double MprisPlayer::volume() const { return m_c->engine()->volume() / 100.0; }
void MprisPlayer::setVolume(double v) { m_c->setVolume(qBound(0.0, v, 1.0) * 100.0); }

qlonglong MprisPlayer::position() const { return qlonglong(m_c->engine()->position() * 1e6); }

bool MprisPlayer::canGoNext() const { return m_c->queue()->nextIndex(false) >= 0; }
bool MprisPlayer::canGoPrevious() const { return m_c->queue()->count() > 0; }
bool MprisPlayer::canPlay() const { return m_c->queue()->count() > 0; }
bool MprisPlayer::canPause() const { return m_c->active(); }
bool MprisPlayer::canSeek() const { return m_c->active() && m_c->engine()->seekable(); }

void MprisPlayer::Next() { m_c->next(); }
void MprisPlayer::Previous() { m_c->previous(); }
void MprisPlayer::Pause() { m_c->pause(); }
void MprisPlayer::PlayPause() { m_c->togglePlay(); }
void MprisPlayer::Stop() { m_c->stop(); }
void MprisPlayer::Play() { m_c->play(); }

void MprisPlayer::Seek(qlonglong offsetUs)
{
    if (!canSeek())
        return;
    const double target = m_c->engine()->position() + double(offsetUs) / 1e6;
    if (m_c->engine()->duration() > 0 && target > m_c->engine()->duration())
        m_c->next();
    else
        m_c->seek(qMax(0.0, target));
}

void MprisPlayer::SetPosition(const QDBusObjectPath &id, qlonglong positionUs)
{
    if (id != trackId() || positionUs < 0)
        return;
    const double sec = double(positionUs) / 1e6;
    if (m_c->engine()->duration() > 0 && sec > m_c->engine()->duration())
        return;
    m_c->seek(sec);
}

void MprisPlayer::OpenUri(const QString &uri)
{
    const QUrl url(uri);
    if (!url.isLocalFile())
        return;      // nada de rede nesta versão
    const QString path = url.toLocalFile();
    if (QFileInfo(path).isFile())
        m_c->open({path}, true);
}
