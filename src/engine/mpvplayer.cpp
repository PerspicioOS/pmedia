// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "mpvplayer.h"

#include "mpvnode.h"

#include <QFile>
#include <QMetaObject>

#include <clocale>
#include <cmath>

#include <mpv/client.h>

namespace {

enum ObserveId : uint64_t {
    IdPause = 1, IdIdle, IdTimePos, IdDuration, IdVolume, IdMute, IdSpeed, IdSeekable,
    IdBuffering, IdTrackList, IdChapterList, IdChapter, IdHwdec, IdDevices, IdDevice,
    IdVideoParams, IdAudioParams, IdAid, IdSid, IdVid,
};

int trackIdFrom(const QVariant &v)
{
    // aid/sid/vid valem um número, "no" (desligado) ou "auto"
    bool ok = false;
    const int id = v.toInt(&ok);
    return ok ? id : 0;
}

}   // namespace

MpvPlayer::MpvPlayer(QObject *parent)
    : QObject(parent)
{
    init(Options{});
}

MpvPlayer::MpvPlayer(const Options &options, QObject *parent)
    : QObject(parent)
{
    init(options);
}

void MpvPlayer::init(const Options &options)
{
    // A libmpv exige o separador decimal "." (C). O Qt já ajusta LC_ALL; o número fica em C.
    std::setlocale(LC_NUMERIC, "C");

    m_mpv = mpv_create();
    if (!m_mpv) {
        qWarning("PMedia: não foi possível criar o motor de reprodução (libmpv)");
        return;
    }

    auto opt = [this](const char *name, const QString &value) {
        const int r = mpv_set_option_string(m_mpv, name, value.toUtf8().constData());
        if (r < 0 && qEnvironmentVariableIsSet("PMEDIA_DEBUG"))
            qDebug("PMedia: opção %s não aceita pelo motor (%s)", name, mpv_error_string(r));
    };

    // ---- Isolamento: nada de configuração externa, scripts ou rede ----
    opt("config", QStringLiteral("no"));
    opt("load-scripts", QStringLiteral("no"));
    opt("ytdl", QStringLiteral("no"));
    opt("osc", QStringLiteral("no"));
    opt("load-stats-overlay", QStringLiteral("no"));
    opt("load-console", QStringLiteral("no"));
    opt("load-osd-console", QStringLiteral("no"));
    opt("load-auto-profiles", QStringLiteral("no"));
    opt("load-select", QStringLiteral("no"));
    opt("load-commands", QStringLiteral("no"));
    opt("load-context-menu", QStringLiteral("no"));
    opt("load-positioning", QStringLiteral("no"));
    opt("input-default-bindings", QStringLiteral("no"));
    opt("input-vo-keyboard", QStringLiteral("no"));
    opt("input-builtin-bindings", QStringLiteral("no"));
    opt("input-media-keys", QStringLiteral("no"));     // as teclas multimídia chegam pelo MPRIS
    opt("terminal", QStringLiteral("no"));
    opt("load-unsafe-playlists", QStringLiteral("no"));
    opt("access-references", QStringLiteral("no"));
    opt("demuxer-lavf-o", QStringLiteral("protocol_whitelist=[file,crypto,data]"));
    opt("stream-lavf-o", QStringLiteral("protocol_whitelist=[file,crypto,data]"));
    opt("cover-art-auto", QStringLiteral("no"));       // as capas são do PMedia, não do motor
    opt("audio-file-auto", QStringLiteral("no"));
    opt("sub-auto", QStringLiteral("fuzzy"));          // legenda local com nome parecido
    opt("autoload-files", QStringLiteral("no"));

    // ---- Saídas ----
    opt("vo", options.vo);
    opt("ao", options.ao.isEmpty() ? QStringLiteral("pipewire,pulse,alsa,") : options.ao);
    opt("audio-client-name", QStringLiteral("PMedia"));
    // Sem nenhuma saída de som (dispositivo ausente ou servidor de áudio parado) o vídeo ainda
    // toca; o controlador avisa o usuário
    opt("audio-fallback-to-null", QStringLiteral("yes"));
    opt("hwdec", options.hwdec);
    opt("osd-level", QStringLiteral("0"));             // o PMedia mostra os próprios controles
    opt("osd-bar", QStringLiteral("no"));
    opt("idle", QStringLiteral("yes"));
    opt("keep-open", QStringLiteral("no"));
    opt("force-window", QStringLiteral("no"));
    opt("audio-display", QStringLiteral("no"));        // capa embutida não vira "vídeo"
    opt("gapless-audio", QStringLiteral("weak"));
    opt("prefetch-playlist", QStringLiteral("yes"));
    opt("screenshot-format", QStringLiteral("png"));
    opt("volume-max", QStringLiteral("100"));
    opt("replaygain", QStringLiteral("no"));
    opt("msg-level", QStringLiteral("all=warn"));

    mpv_request_log_messages(m_mpv, "warn");

    if (mpv_initialize(m_mpv) < 0) {
        qWarning("PMedia: falha ao iniciar a libmpv");
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
        return;
    }

    mpv_observe_property(m_mpv, IdPause, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, IdIdle, "idle-active", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, IdTimePos, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, IdDuration, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, IdVolume, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, IdMute, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, IdSpeed, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, IdSeekable, "seekable", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, IdBuffering, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, IdTrackList, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdChapterList, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdChapter, "chapter", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, IdHwdec, "hwdec-current", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, IdDevices, "audio-device-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdDevice, "audio-device", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, IdVideoParams, "video-params", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdAudioParams, "audio-params", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdAid, "aid", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdSid, "sid", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, IdVid, "vid", MPV_FORMAT_NODE);

    mpv_set_wakeup_callback(m_mpv, &MpvPlayer::wakeup, this);
}

MpvPlayer::~MpvPlayer()
{
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }
}

QString MpvPlayer::version() const
{
    const QVariant v = getMpv(QStringLiteral("mpv-version"));
    return v.toString();
}

void MpvPlayer::wakeup(void *ctx)
{
    // Chamado por uma thread da libmpv: só agenda o processamento na thread principal
    auto *self = static_cast<MpvPlayer *>(ctx);
    QMetaObject::invokeMethod(self, "processEvents", Qt::QueuedConnection);
}

void MpvPlayer::processEvents()
{
    if (!m_mpv)
        return;
    for (;;) {
        mpv_event *ev = mpv_wait_event(m_mpv, 0);
        if (ev->event_id == MPV_EVENT_NONE)
            break;
        handleEvent(ev);
    }
}

void MpvPlayer::handleEvent(const mpv_event *ev)
{
    switch (ev->event_id) {
    case MPV_EVENT_PROPERTY_CHANGE: {
        const auto *prop = static_cast<const mpv_event_property *>(ev->data);
        QVariant value;
        switch (prop->format) {
        case MPV_FORMAT_FLAG: value = bool(*static_cast<int *>(prop->data)); break;
        case MPV_FORMAT_DOUBLE: value = *static_cast<double *>(prop->data); break;
        case MPV_FORMAT_INT64: value = qint64(*static_cast<int64_t *>(prop->data)); break;
        case MPV_FORMAT_STRING: value = QString::fromUtf8(*static_cast<char **>(prop->data)); break;
        case MPV_FORMAT_NODE: value = MpvNode::toVariant(static_cast<mpv_node *>(prop->data)); break;
        default: break;     // MPV_FORMAT_NONE: propriedade indisponível (ex.: sem arquivo)
        }
        handleProperty(prop->name, value);
        break;
    }
    case MPV_EVENT_START_FILE: {
        const auto *d = static_cast<const mpv_event_start_file *>(ev->data);
        m_currentEntry = d ? d->playlist_entry_id : -1;
        emit fileStarted(m_currentEntry);
        break;
    }
    case MPV_EVENT_FILE_LOADED:
        // As faixas são lidas agora, de forma síncrona: o aviso de mudança da lista pode chegar
        // depois deste evento, e quem trata fileLoaded já precisa saber se há vídeo
        updateTracks(getMpv(QStringLiteral("track-list")).toList());
        emit fileLoaded(m_currentEntry);
        break;
    case MPV_EVENT_END_FILE: {
        const auto *d = static_cast<const mpv_event_end_file *>(ev->data);
        QString reason;
        QString error;
        switch (d->reason) {
        case MPV_END_FILE_REASON_EOF: reason = QStringLiteral("eof"); break;
        case MPV_END_FILE_REASON_STOP: reason = QStringLiteral("stop"); break;
        case MPV_END_FILE_REASON_QUIT: reason = QStringLiteral("quit"); break;
        case MPV_END_FILE_REASON_ERROR:
            reason = QStringLiteral("error");
            error = QString::fromUtf8(mpv_error_string(d->error));
            break;
        case MPV_END_FILE_REASON_REDIRECT: reason = QStringLiteral("redirect"); break;
        default: reason = QStringLiteral("stop"); break;
        }
        emit fileEnded(d->playlist_entry_id, reason, error);
        break;
    }
    case MPV_EVENT_SEEK:
        emit seeked();
        break;
    case MPV_EVENT_PLAYBACK_RESTART:
        // depois de um salto a posição aparece na hora
        m_positionEmitted = m_position;
        emit positionChanged();
        emit playbackRestarted();
        break;
    case MPV_EVENT_LOG_MESSAGE: {
        const auto *m = static_cast<const mpv_event_log_message *>(ev->data);
        const QString text = QString::fromUtf8(m->text).trimmed();
        emit logMessage(QString::fromUtf8(m->level), QString::fromUtf8(m->prefix), text);
        if (qEnvironmentVariableIsSet("PMEDIA_DEBUG"))
            qDebug("mpv [%s] %s: %s", m->level, m->prefix, qPrintable(text));
        break;
    }
    default:
        break;
    }
}

void MpvPlayer::handleProperty(const char *name, const QVariant &value)
{
    const QLatin1String n(name);
    if (n == QLatin1String("pause")) {
        const bool v = value.toBool();
        if (v != m_paused) { m_paused = v; emit pausedChanged(); }
    } else if (n == QLatin1String("idle-active")) {
        const bool v = value.isValid() ? value.toBool() : true;
        if (v != m_idle) { m_idle = v; emit idleChanged(); }
        if (m_idle && m_position != 0) { m_position = 0; m_positionEmitted = 0; emit positionChanged(); }
    } else if (n == QLatin1String("time-pos")) {
        // A libmpv publica a posição a cada bloco de áudio (dezenas de vezes por segundo). Cada aviso
        // redesenha a interface; para áudio 4 avisos por segundo bastam (a barra e o relógio mostram
        // segundos). Recuos, saltos e o fim sempre avisam na hora.
        const double v = value.isValid() ? value.toDouble() : 0.0;
        if (v != m_position) {
            m_position = v;
            if (v < m_positionEmitted || v - m_positionEmitted >= 0.25 || (m_duration > 0 && m_duration - v < 0.3)) {
                m_positionEmitted = v;
                emit positionChanged();
            }
        }
    } else if (n == QLatin1String("duration")) {
        const double v = value.isValid() ? value.toDouble() : 0.0;
        if (v != m_duration) { m_duration = v; emit durationChanged(); }
    } else if (n == QLatin1String("volume")) {
        if (value.isValid() && value.toDouble() != m_volume) { m_volume = value.toDouble(); emit volumeChanged(); }
    } else if (n == QLatin1String("mute")) {
        if (value.toBool() != m_muted) { m_muted = value.toBool(); emit mutedChanged(); }
    } else if (n == QLatin1String("speed")) {
        if (value.isValid() && value.toDouble() != m_speed) { m_speed = value.toDouble(); emit speedChanged(); }
    } else if (n == QLatin1String("seekable")) {
        if (value.toBool() != m_seekable) { m_seekable = value.toBool(); emit seekableChanged(); }
    } else if (n == QLatin1String("paused-for-cache")) {
        if (value.toBool() != m_buffering) { m_buffering = value.toBool(); emit bufferingChanged(); }
    } else if (n == QLatin1String("track-list")) {
        updateTracks(value.toList());
    } else if (n == QLatin1String("chapter-list")) {
        QVariantList list;
        for (const QVariant &c : value.toList()) {
            const QVariantMap m = c.toMap();
            list << QVariantMap{{QStringLiteral("title"), m.value(QStringLiteral("title")).toString()},
                                {QStringLiteral("time"), m.value(QStringLiteral("time")).toDouble()}};
        }
        m_chapters = list;
        emit chaptersChanged();
    } else if (n == QLatin1String("chapter")) {
        const int v = value.isValid() ? value.toInt() : -1;
        if (v != m_chapter) { m_chapter = v; emit chapterChanged(); }
    } else if (n == QLatin1String("hwdec-current")) {
        const QString v = value.toString();
        if (v != m_hwdecCurrent) { m_hwdecCurrent = v; emit hwdecCurrentChanged(); }
    } else if (n == QLatin1String("audio-device-list")) {
        m_audioDevices = value.toList();
        emit audioDevicesChanged();
    } else if (n == QLatin1String("audio-device")) {
        if (value.toString() != m_audioDevice) { m_audioDevice = value.toString(); emit audioDeviceChanged(); }
    } else if (n == QLatin1String("video-params")) {
        m_videoInfo = value.toMap();
        emit videoInfoChanged();
    } else if (n == QLatin1String("audio-params")) {
        m_audioInfo = value.toMap();
        emit audioInfoChanged();
    } else if (n == QLatin1String("aid")) {
        const int v = trackIdFrom(value);
        if (v != m_aid) { m_aid = v; emit tracksChanged(); }
    } else if (n == QLatin1String("sid")) {
        const int v = trackIdFrom(value);
        if (v != m_sid) { m_sid = v; emit tracksChanged(); }
    } else if (n == QLatin1String("vid")) {
        const int v = trackIdFrom(value);
        if (v != m_vid) { m_vid = v; emit tracksChanged(); }
        updateTracks(getMpv(QStringLiteral("track-list")).toList());
    }
}

void MpvPlayer::updateTracks(const QVariantList &list)
{
    QVariantList audio, subs, video;
    bool hasVideo = false;
    for (const QVariant &t : list) {
        const QVariantMap m = t.toMap();
        const QString type = m.value(QStringLiteral("type")).toString();
        const bool albumart = m.value(QStringLiteral("albumart")).toBool();
        const bool image = m.value(QStringLiteral("image")).toBool();
        QVariantMap track{
            {QStringLiteral("id"), m.value(QStringLiteral("id")).toInt()},
            {QStringLiteral("title"), m.value(QStringLiteral("title")).toString()},
            {QStringLiteral("lang"), m.value(QStringLiteral("lang")).toString()},
            {QStringLiteral("codec"), m.value(QStringLiteral("codec")).toString()},
            {QStringLiteral("external"), m.value(QStringLiteral("external")).toBool()},
            {QStringLiteral("default"), m.value(QStringLiteral("default")).toBool()},
            {QStringLiteral("selected"), m.value(QStringLiteral("selected")).toBool()},
            {QStringLiteral("channels"), m.value(QStringLiteral("demux-channel-count")).toInt()},
            {QStringLiteral("samplerate"), m.value(QStringLiteral("demux-samplerate")).toInt()},
            {QStringLiteral("width"), m.value(QStringLiteral("demux-w")).toInt()},
            {QStringLiteral("height"), m.value(QStringLiteral("demux-h")).toInt()},
        };
        if (type == QLatin1String("audio")) {
            audio << track;
        } else if (type == QLatin1String("sub")) {
            subs << track;
        } else if (type == QLatin1String("video") && !albumart) {
            video << track;
            if (!image && m.value(QStringLiteral("selected")).toBool())
                hasVideo = true;
        }
    }
    m_audioTracks = audio;
    m_subTracks = subs;
    m_videoTracks = video;
    emit tracksChanged();
    if (hasVideo != m_hasVideo) {
        m_hasVideo = hasVideo;
        emit hasVideoChanged();
    }
}

// ---------- Comandos ----------

static QString optionString(const QVariantMap &options)
{
    // As opções por arquivo são montadas só pelo PMedia, com nomes e valores fixos ou numéricos.
    // Mesmo assim, vírgulas e "=" não são aceitos nos valores.
    QStringList parts;
    for (auto it = options.constBegin(); it != options.constEnd(); ++it) {
        QString v;
        if (it.value().typeId() == QMetaType::Bool)
            v = it.value().toBool() ? QStringLiteral("yes") : QStringLiteral("no");
        else if (it.value().typeId() == QMetaType::Double)
            v = QString::number(it.value().toDouble(), 'f', 3);
        else
            v = it.value().toString();
        if (v.contains(QLatin1Char(',')) || v.contains(QLatin1Char('=')) || it.key().contains(QLatin1Char(',')))
            continue;
        parts << it.key() + QLatin1Char('=') + v;
    }
    return parts.join(QLatin1Char(','));
}

qint64 MpvPlayer::load(const QString &path, const QVariantMap &extraOptions)
{
    if (!m_mpv)
        return -1;
    QVariantMap args{{QStringLiteral("name"), QStringLiteral("loadfile")},
                     {QStringLiteral("url"), path},
                     {QStringLiteral("flags"), QStringLiteral("replace")}};
    if (!extraOptions.isEmpty())
        args.insert(QStringLiteral("options"), optionString(extraOptions));
    const QVariant r = commandNode(args);
    return r.toMap().value(QStringLiteral("playlist_entry_id"), -1).toLongLong();
}

qint64 MpvPlayer::appendNext(const QString &path, const QVariantMap &extraOptions)
{
    if (!m_mpv)
        return -1;
    QVariantMap args{{QStringLiteral("name"), QStringLiteral("loadfile")},
                     {QStringLiteral("url"), path},
                     {QStringLiteral("flags"), QStringLiteral("append")}};
    if (!extraOptions.isEmpty())
        args.insert(QStringLiteral("options"), optionString(extraOptions));
    const QVariant r = commandNode(args);
    return r.toMap().value(QStringLiteral("playlist_entry_id"), -1).toLongLong();
}

void MpvPlayer::clearNext()
{
    command({QStringLiteral("playlist-clear")});    // mantém só o arquivo atual
}

void MpvPlayer::play() { setMpv(QStringLiteral("pause"), false); }
void MpvPlayer::pause() { setMpv(QStringLiteral("pause"), true); }
void MpvPlayer::togglePause() { setMpv(QStringLiteral("pause"), !m_paused); }

void MpvPlayer::stop()
{
    command({QStringLiteral("stop")});
}

void MpvPlayer::seek(double seconds)
{
    if (std::isnan(seconds))
        return;
    command({QStringLiteral("seek"), qMax(0.0, seconds), QStringLiteral("absolute+keyframes")});
}

void MpvPlayer::seekRelative(double seconds)
{
    command({QStringLiteral("seek"), seconds, QStringLiteral("relative")});
}

void MpvPlayer::frameStep(bool backwards)
{
    command({backwards ? QStringLiteral("frame-back-step") : QStringLiteral("frame-step")});
}

bool MpvPlayer::addSubtitle(const QString &path)
{
    if (!QFile::exists(path))
        return false;
    const QVariant r = command({QStringLiteral("sub-add"), path, QStringLiteral("select")});
    return r.isValid();
}

bool MpvPlayer::screenshot(const QString &file)
{
    // "video": só a imagem do vídeo, na resolução original, sem legendas nem controles
    const QVariant r = command({QStringLiteral("screenshot-to-file"), file, QStringLiteral("video")});
    return r.isValid() && QFile::exists(file);
}

void MpvPlayer::setVolume(double v)
{
    setMpv(QStringLiteral("volume"), qBound(0.0, v, 100.0));
}

void MpvPlayer::setMuted(bool m)
{
    setMpv(QStringLiteral("mute"), m);
}

void MpvPlayer::setSpeed(double s)
{
    setMpv(QStringLiteral("speed"), qBound(0.25, s, 4.0));
}

void MpvPlayer::setAudioTrack(int id)
{
    setMpv(QStringLiteral("aid"), id > 0 ? QVariant(qint64(id)) : QVariant(QStringLiteral("no")));
}

void MpvPlayer::setSubtitleTrack(int id)
{
    setMpv(QStringLiteral("sid"), id > 0 ? QVariant(qint64(id)) : QVariant(QStringLiteral("no")));
}

void MpvPlayer::setVideoTrack(int id)
{
    setMpv(QStringLiteral("vid"), id > 0 ? QVariant(qint64(id)) : QVariant(QStringLiteral("no")));
}

void MpvPlayer::setChapter(int c)
{
    if (c >= 0 && c < m_chapters.size())
        setMpv(QStringLiteral("chapter"), qint64(c));
}

void MpvPlayer::setAudioDevice(const QString &name)
{
    setMpv(QStringLiteral("audio-device"), name.isEmpty() ? QStringLiteral("auto") : name);
}

int MpvPlayer::droppedFrames() const
{
    return getMpv(QStringLiteral("frame-drop-count")).toInt()
           + getMpv(QStringLiteral("decoder-frame-drop-count")).toInt();
}

bool MpvPlayer::setOption(const QString &name, const QVariant &value)
{
    return setMpv(name, value);
}

bool MpvPlayer::setMpv(const QString &name, const QVariant &value)
{
    if (!m_mpv)
        return false;
    MpvNode::Builder b(value);
    return mpv_set_property(m_mpv, name.toUtf8().constData(), MPV_FORMAT_NODE, b.node()) >= 0;
}

QVariant MpvPlayer::getMpv(const QString &name) const
{
    if (!m_mpv)
        return {};
    mpv_node node;
    if (mpv_get_property(m_mpv, name.toUtf8().constData(), MPV_FORMAT_NODE, &node) < 0)
        return {};
    QVariant v = MpvNode::toVariant(&node);
    mpv_free_node_contents(&node);
    return v;
}

QVariant MpvPlayer::command(const QVariantList &args)
{
    if (!m_mpv)
        return {};
    MpvNode::Builder b(args);
    mpv_node result;
    if (mpv_command_node(m_mpv, b.node(), &result) < 0)
        return {};
    QVariant v = MpvNode::toVariant(&result);
    mpv_free_node_contents(&result);
    return v.isValid() ? v : QVariant(true);
}

QVariant MpvPlayer::commandNode(const QVariantMap &namedArgs)
{
    if (!m_mpv)
        return {};
    MpvNode::Builder b(namedArgs);
    mpv_node result;
    const int r = mpv_command_node(m_mpv, b.node(), &result);
    if (r < 0) {
        if (qEnvironmentVariableIsSet("PMEDIA_DEBUG"))
            qDebug("PMedia: comando recusado pelo motor: %s", mpv_error_string(r));
        return {};
    }
    QVariant v = MpvNode::toVariant(&result);
    mpv_free_node_contents(&result);
    return v.isValid() ? v : QVariant(true);
}
