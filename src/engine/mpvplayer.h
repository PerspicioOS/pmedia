// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

struct mpv_handle;
struct mpv_event;

// Motor de reprodução do PMedia: uma única instância da libmpv para áudio E vídeo.
//
// Esta classe é a única parte do PMedia que conversa com a libmpv. O resto do aplicativo usa
// as propriedades e funções abaixo, o que mantém o motor substituível (veja docs/MOTOR.md).
//
// Segurança (os arquivos de mídia são conteúdo não confiável):
//  - nenhum arquivo de configuração do mpv é lido (config=no), nenhum script Lua/JavaScript é
//    carregado, e o youtube-dl/yt-dlp está desligado;
//  - listas e referências dentro dos arquivos não são seguidas (access-references=no,
//    load-unsafe-playlists=no) e a libavformat só pode abrir o protocolo "file";
//  - os caminhos são passados como dados (lista de argumentos), nunca por um shell, e não há
//    nenhuma forma de um arquivo ou lista definir opções do motor.
class MpvPlayer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("O motor é criado pelo aplicativo")

    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(bool idle READ idle NOTIFY idleChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)        // segundos
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)   // 0..100
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(bool seekable READ seekable NOTIFY seekableChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY hasVideoChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList videoTracks READ videoTracks NOTIFY tracksChanged)
    Q_PROPERTY(int audioTrack READ audioTrack WRITE setAudioTrack NOTIFY tracksChanged)
    Q_PROPERTY(int subtitleTrack READ subtitleTrack WRITE setSubtitleTrack NOTIFY tracksChanged)   // 0 = sem legenda
    Q_PROPERTY(int videoTrack READ videoTrack WRITE setVideoTrack NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)  // [{title, time}]
    Q_PROPERTY(int chapter READ chapter WRITE setChapter NOTIFY chapterChanged)
    Q_PROPERTY(QString hwdecCurrent READ hwdecCurrent NOTIFY hwdecCurrentChanged)   // "vaapi", "no"…
    Q_PROPERTY(QVariantList audioDevices READ audioDevices NOTIFY audioDevicesChanged)
    Q_PROPERTY(QString audioDevice READ audioDevice WRITE setAudioDevice NOTIFY audioDeviceChanged)
    Q_PROPERTY(QVariantMap videoInfo READ videoInfo NOTIFY videoInfoChanged)
    Q_PROPERTY(QVariantMap audioInfo READ audioInfo NOTIFY audioInfoChanged)
    Q_PROPERTY(QString version READ version CONSTANT)

public:
    struct Options
    {
        QString vo = QStringLiteral("libmpv");     // "null" nos testes
        QString ao;                                // vazio = pipewire, pulse, alsa
        QString hwdec = QStringLiteral("auto-safe");
    };

    explicit MpvPlayer(QObject *parent = nullptr);
    MpvPlayer(const Options &options, QObject *parent = nullptr);
    ~MpvPlayer() override;

    mpv_handle *handle() const { return m_mpv; }
    bool isValid() const { return m_mpv != nullptr; }

    bool paused() const { return m_paused; }
    bool idle() const { return m_idle; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double volume() const { return m_volume; }
    void setVolume(double v);
    bool muted() const { return m_muted; }
    void setMuted(bool m);
    double speed() const { return m_speed; }
    void setSpeed(double s);
    bool seekable() const { return m_seekable; }
    bool buffering() const { return m_buffering; }
    bool hasVideo() const { return m_hasVideo; }
    QVariantList audioTracks() const { return m_audioTracks; }
    QVariantList subtitleTracks() const { return m_subTracks; }
    QVariantList videoTracks() const { return m_videoTracks; }
    int audioTrack() const { return m_aid; }
    void setAudioTrack(int id);
    int subtitleTrack() const { return m_sid; }
    void setSubtitleTrack(int id);
    int videoTrack() const { return m_vid; }
    void setVideoTrack(int id);
    QVariantList chapters() const { return m_chapters; }
    int chapter() const { return m_chapter; }
    void setChapter(int c);
    QString hwdecCurrent() const { return m_hwdecCurrent; }
    QVariantList audioDevices() const { return m_audioDevices; }
    QString audioDevice() const { return m_audioDevice; }
    void setAudioDevice(const QString &name);
    QVariantMap videoInfo() const { return m_videoInfo; }
    QVariantMap audioInfo() const { return m_audioInfo; }
    QString version() const;

    // Carrega e toca. extraOptions: opções só deste arquivo, montadas pelo próprio PMedia
    // (nunca vindas do arquivo), ex. {"start": 125.0, "pause": true, "aid": 2}.
    // Devolve o identificador da entrada na lista interna do motor (-1 em erro).
    qint64 load(const QString &path, const QVariantMap &extraOptions = {});
    // Deixa o próximo arquivo engatilhado (reprodução sem intervalos). Devolve o identificador.
    qint64 appendNext(const QString &path, const QVariantMap &extraOptions = {});
    // Remove o que estiver engatilhado depois do atual
    void clearNext();

    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void seek(double seconds);              // absoluto
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void frameStep(bool backwards);
    Q_INVOKABLE bool addSubtitle(const QString &path);
    Q_INVOKABLE bool screenshot(const QString &file);   // quadro do vídeo, sem legendas e sem interface

    // Acesso genérico (usado pelo controlador para opções de vídeo, legendas e áudio)
    bool setOption(const QString &name, const QVariant &value);   // antes ou depois de iniciar
    bool setMpv(const QString &name, const QVariant &value);
    QVariant getMpv(const QString &name) const;
    QVariant command(const QVariantList &args);
    QVariant commandNode(const QVariantMap &namedArgs);

    qint64 currentEntryId() const { return m_currentEntry; }
    int droppedFrames() const;

signals:
    void pausedChanged();
    void idleChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void seekableChanged();
    void bufferingChanged();
    void hasVideoChanged();
    void tracksChanged();
    void chaptersChanged();
    void chapterChanged();
    void hwdecCurrentChanged();
    void audioDevicesChanged();
    void audioDeviceChanged();
    void videoInfoChanged();
    void audioInfoChanged();

    void fileStarted(qint64 entryId);
    void fileLoaded(qint64 entryId);
    // reason: "eof", "stop", "quit", "error", "redirect"
    void fileEnded(qint64 entryId, const QString &reason, const QString &error);
    void seeked();
    void playbackRestarted();
    void logMessage(const QString &level, const QString &prefix, const QString &text);

private slots:
    void processEvents();

private:
    void init(const Options &options);
    void handleEvent(const mpv_event *event);
    void handleProperty(const char *name, const QVariant &value);
    void updateTracks(const QVariantList &list);
    static void wakeup(void *ctx);

    mpv_handle *m_mpv = nullptr;
    bool m_paused = false;
    bool m_idle = true;
    double m_position = 0;
    double m_positionEmitted = -1;
    double m_duration = 0;
    double m_volume = 100;
    bool m_muted = false;
    double m_speed = 1.0;
    bool m_seekable = false;
    bool m_buffering = false;
    bool m_hasVideo = false;
    QVariantList m_audioTracks, m_subTracks, m_videoTracks;
    int m_aid = 0, m_sid = 0, m_vid = 0;
    QVariantList m_chapters;
    int m_chapter = -1;
    QString m_hwdecCurrent;
    QVariantList m_audioDevices;
    QString m_audioDevice;
    QVariantMap m_videoInfo, m_audioInfo;
    qint64 m_currentEntry = -1;
    bool m_eventsPending = false;
};
