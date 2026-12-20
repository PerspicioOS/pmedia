// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QColor>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "core/playqueue.h"
#include "engine/mpvplayer.h"

class StateStore;

// Controlador da reprodução: liga a fila ao motor, decide o modo da interface (inicial, áudio
// ou vídeo), cuida da reprodução sem intervalos, da retomada, do histórico e das preferências de
// som, vídeo e legendas. Exposto ao QML como o singleton "Player".
class PlaybackController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Player)
    QML_SINGLETON

    Q_PROPERTY(MpvPlayer *engine READ engine CONSTANT)
    Q_PROPERTY(PlayQueue *queue READ queue CONSTANT)
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)                   // none, audio, video
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)                // há um arquivo carregado
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(QVariantMap current READ current NOTIFY currentChanged)
    Q_PROPERTY(QString coverSource READ coverSource NOTIFY coverChanged)    // "image://cover/…" ou vazio
    Q_PROPERTY(bool hasCover READ hasCover NOTIFY coverChanged)
    Q_PROPERTY(QColor tint READ tint NOTIFY coverChanged)
    Q_PROPERTY(QString artPath READ artPath NOTIFY coverChanged)            // arquivo da capa (MPRIS)
    Q_PROPERTY(QVariantMap resumeOffer READ resumeOffer NOTIFY resumeOfferChanged)
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)

    // Ajustes de vídeo da sessão (não são gravados)
    Q_PROPERTY(QString aspect READ aspect WRITE setAspect NOTIFY videoAdjustChanged)
    Q_PROPERTY(int rotation READ rotation WRITE setRotation NOTIFY videoAdjustChanged)
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY videoAdjustChanged)
    Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY videoAdjustChanged)
    Q_PROPERTY(int contrast READ contrast WRITE setContrast NOTIFY videoAdjustChanged)
    Q_PROPERTY(int saturation READ saturation WRITE setSaturation NOTIFY videoAdjustChanged)
    Q_PROPERTY(int gamma READ gamma WRITE setGamma NOTIFY videoAdjustChanged)
    Q_PROPERTY(double subtitleDelay READ subtitleDelay WRITE setSubtitleDelay NOTIFY videoAdjustChanged)

public:
    PlaybackController(MpvPlayer *engine, StateStore *state, QObject *parent = nullptr);
    ~PlaybackController() override;

    static PlaybackController *instance();
    static PlaybackController *create(QQmlEngine *, QJSEngine *);

    MpvPlayer *engine() const { return m_engine; }
    PlayQueue *queue() const { return m_queue; }
    QString mode() const { return m_mode; }
    bool active() const { return !m_engine->idle(); }
    bool playing() const { return active() && !m_engine->paused(); }
    QVariantMap current() const;
    QString coverSource() const { return m_coverSource; }
    bool hasCover() const { return !m_coverSource.isEmpty(); }
    QColor tint() const { return m_tint; }
    QString artPath() const { return m_artPath; }
    QVariantMap resumeOffer() const { return m_resumeOffer; }
    QVariantList recent() const;

    QString aspect() const { return m_aspect; }
    void setAspect(const QString &a);
    int rotation() const { return m_rotation; }
    void setRotation(int r);
    double zoom() const { return m_zoom; }
    void setZoom(double z);
    int brightness() const { return m_brightness; }
    void setBrightness(int v);
    int contrast() const { return m_contrast; }
    void setContrast(int v);
    int saturation() const { return m_saturation; }
    void setSaturation(int v);
    int gamma() const { return m_gamma; }
    void setGamma(int v);
    double subtitleDelay() const { return m_subDelay; }
    void setSubtitleDelay(double d);
    Q_INVOKABLE void resetVideoAdjustments();

    // ---- Abrir ----
    // Arquivos, pastas e listas (M3U/PLS). play = começar a tocar o primeiro.
    // Devolve quantos itens entraram na fila.
    Q_INVOKABLE int open(const QStringList &pathsOrUrls, bool play = true);
    Q_INVOKABLE int enqueue(const QStringList &pathsOrUrls, bool next = false);
    // Substitui a fila (biblioteca: "tocar este álbum a partir da faixa X")
    Q_INVOKABLE void playList(const QStringList &paths, int startIndex = 0, bool shuffle = false);
    Q_INVOKABLE void playIndex(int row);

    // ---- Controles ----
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void setVolume(double v);
    Q_INVOKABLE void changeVolume(double delta);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void cycleRepeat();
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void setSpeed(double s);
    Q_INVOKABLE void acceptResume(bool continueFromSaved);

    Q_INVOKABLE QString takeScreenshot();            // mensagem para o usuário
    Q_INVOKABLE QString loadSubtitle(const QString &pathOrUrl);
    Q_INVOKABLE int saveQueueAsPlaylist(const QString &name);
    Q_INVOKABLE void clearQueue();

    // ---- Histórico ----
    Q_INVOKABLE int clearResumePositions();
    Q_INVOKABLE int clearRecent();
    Q_INVOKABLE void removeRecent(const QString &path);

    // Informações técnicas do que está tocando (codec, taxa, decodificação…)
    Q_INVOKABLE QVariantMap technicalInfo() const;

    void restoreSession();          // fila anterior (se a preferência pedir)
    void saveSession();             // ao sair

signals:
    void modeChanged();
    void activeChanged();
    void playingChanged();
    void currentChanged();
    void coverChanged();
    void resumeOfferChanged();
    void recentChanged();
    void videoAdjustChanged();
    void notify(const QString &message);
    void reachedEnd();              // a fila terminou

private:
    void onFileStarted(qint64 entry);
    void onFileLoaded(qint64 entry);
    void onFileEnded(qint64 entry, const QString &reason, const QString &error);
    void onEngineIdleChanged();
    void schedulePreload();
    void preloadNext();
    void loadItem(int row, bool startPaused);
    QVariantMap optionsFor(const QueueItem &item, bool forNext, bool *offerResume, qint64 *resumeMs);
    bool isResumable(const QueueItem &item, qint64 durationMs) const;
    void saveResumePosition();
    void loadSideSubtitles(const QString &videoPath);
    void setMode(const QString &m);
    void updateModeFromEngine();
    void updateCover();
    void fillMetadataAsync(const QList<QueueItem> &items);
    QList<QueueItem> makeItems(const QStringList &pathsOrUrls) const;
    void applySettings();
    void applyAudioFilters();

    MpvPlayer *m_engine;
    StateStore *m_state;
    PlayQueue *m_queue;
    QString m_mode = QStringLiteral("none");

    quint64 m_currentUid = 0;
    qint64 m_currentEntry = -1;
    quint64 m_nextUid = 0;
    qint64 m_nextEntry = -1;
    QTimer m_preloadTimer;
    QTimer m_resumeTimer;
    int m_errorStreak = 0;
    double m_pendingSeek = -1;
    bool m_fileReady = false;
    bool m_loading = false;
    bool m_warnedNoAudio = false;      // busca pedida antes de o arquivo terminar de abrir
    bool m_userStopped = false;

    QString m_coverSource;
    QString m_artPath;
    QColor m_tint;
    int m_coverRequest = 0;

    QVariantMap m_resumeOffer;      // {path, positionMs, durationMs}

    QString m_aspect = QStringLiteral("auto");
    int m_rotation = 0;
    double m_zoom = 0.0;
    int m_brightness = 0, m_contrast = 0, m_saturation = 0, m_gamma = 0;
    double m_subDelay = 0.0;

    // Últimos valores aplicados ao motor (evita reaplicar o filtro de áudio, que causa um
    // pequeno corte no som)
    QString m_appliedAf;
    QString m_appliedHwdec;
    QString m_appliedQuality;
};
