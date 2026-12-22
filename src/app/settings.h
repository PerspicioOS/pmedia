// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QSettings>
#include <QString>

// Preferências do PMedia, em ~/.config/Perspicio/PMedia.conf ($XDG_CONFIG_HOME respeitado).
// Ficam fora da pasta do programa: sobrevivem a atualizações e à desinstalação.
// Biblioteca e histórico ficam em bancos separados (veja core/database.h).
//
// Nenhum efeito de áudio vem ligado de fábrica: equalizador, ReplayGain e normalização começam
// desligados, e o som sai exatamente como está no arquivo.
class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Aparência
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY changed)                 // system, light, dark
    Q_PROPERTY(int opacity READ opacity WRITE setOpacity NOTIFY changed)              // 74..100 (%)
    Q_PROPERTY(bool blur READ blur WRITE setBlur NOTIFY changed)
    Q_PROPERTY(bool coverTint READ coverTint WRITE setCoverTint NOTIFY changed)       // fundo com o tom da capa
    Q_PROPERTY(bool coverBackdrop READ coverBackdrop WRITE setCoverBackdrop NOTIFY changed) // capa desfocada ao fundo
    Q_PROPERTY(int controlsHideDelay READ controlsHideDelay WRITE setControlsHideDelay NOTIFY changed) // s; 0 = nunca

    // Áudio
    Q_PROPERTY(QString audioDevice READ audioDevice WRITE setAudioDevice NOTIFY changed)   // vazio = automático
    Q_PROPERTY(QString volumeMode READ volumeMode WRITE setVolumeMode NOTIFY changed)      // remember, fixed
    Q_PROPERTY(int initialVolume READ initialVolume WRITE setInitialVolume NOTIFY changed)
    Q_PROPERTY(int lastVolume READ lastVolume WRITE setLastVolume NOTIFY changed)
    Q_PROPERTY(QString replayGain READ replayGain WRITE setReplayGain NOTIFY changed)      // no, track, album
    Q_PROPERTY(bool normalize READ normalize WRITE setNormalize NOTIFY changed)
    Q_PROPERTY(bool gapless READ gapless WRITE setGapless NOTIFY changed)
    Q_PROPERTY(bool eqEnabled READ eqEnabled WRITE setEqEnabled NOTIFY changed)
    Q_PROPERTY(QString eqPreset READ eqPreset WRITE setEqPreset NOTIFY changed)            // id ou "custom"
    Q_PROPERTY(double eqPreamp READ eqPreamp WRITE setEqPreamp NOTIFY changed)
    Q_PROPERTY(QString eqGains READ eqGains WRITE setEqGains NOTIFY changed)               // "0,0,…"
    Q_PROPERTY(QString eqCustomGains READ eqCustomGains WRITE setEqCustomGains NOTIFY changed)

    // Vídeo
    Q_PROPERTY(QString hwdec READ hwdec WRITE setHwdec NOTIFY changed)                     // auto, hardware, software
    Q_PROPERTY(QString defaultAspect READ defaultAspect WRITE setDefaultAspect NOTIFY changed)  // auto, 16:9, 4:3, 2.35:1
    Q_PROPERTY(QString renderQuality READ renderQuality WRITE setRenderQuality NOTIFY changed)  // fast, default, high
    Q_PROPERTY(double defaultSpeed READ defaultSpeed WRITE setDefaultSpeed NOTIFY changed)
    Q_PROPERTY(bool fullscreenOnVideo READ fullscreenOnVideo WRITE setFullscreenOnVideo NOTIFY changed)
    Q_PROPERTY(bool exitFullscreenOnEnd READ exitFullscreenOnEnd WRITE setExitFullscreenOnEnd NOTIFY changed)
    Q_PROPERTY(QString screenshotFolder READ screenshotFolder WRITE setScreenshotFolder NOTIFY changed)

    // Legendas
    Q_PROPERTY(QString subtitleLanguages READ subtitleLanguages WRITE setSubtitleLanguages NOTIFY changed)
    Q_PROPERTY(QString audioLanguages READ audioLanguages WRITE setAudioLanguages NOTIFY changed)
    Q_PROPERTY(QString subtitleFont READ subtitleFont WRITE setSubtitleFont NOTIFY changed)    // vazio = padrão
    Q_PROPERTY(int subtitleSize READ subtitleSize WRITE setSubtitleSize NOTIFY changed)        // 20..100
    Q_PROPERTY(QString subtitleColor READ subtitleColor WRITE setSubtitleColor NOTIFY changed) // #RRGGBB
    Q_PROPERTY(int subtitlePosition READ subtitlePosition WRITE setSubtitlePosition NOTIFY changed) // 50..100
    Q_PROPERTY(double subtitleBorder READ subtitleBorder WRITE setSubtitleBorder NOTIFY changed)    // 0..6
    Q_PROPERTY(QString subtitleBorderColor READ subtitleBorderColor WRITE setSubtitleBorderColor NOTIFY changed)
    Q_PROPERTY(bool subtitleKeepAssStyle READ subtitleKeepAssStyle WRITE setSubtitleKeepAssStyle NOTIFY changed)

    // Biblioteca
    Q_PROPERTY(bool scanOnStartup READ scanOnStartup WRITE setScanOnStartup NOTIFY changed)

    // Comportamento
    Q_PROPERTY(QString resumeMode READ resumeMode WRITE setResumeMode NOTIFY changed)      // ask, always, never
    Q_PROPERTY(bool resumeSongs READ resumeSongs WRITE setResumeSongs NOTIFY changed)
    Q_PROPERTY(int resumeMinMinutes READ resumeMinMinutes WRITE setResumeMinMinutes NOTIFY changed)
    Q_PROPERTY(bool restoreQueue READ restoreQueue WRITE setRestoreQueue NOTIFY changed)
    Q_PROPERTY(bool history READ history WRITE setHistory NOTIFY changed)
    Q_PROPERTY(int recentLimit READ recentLimit WRITE setRecentLimit NOTIFY changed)
    Q_PROPERTY(bool autoplay READ autoplay WRITE setAutoplay NOTIFY changed)
    Q_PROPERTY(QString closeBehavior READ closeBehavior WRITE setCloseBehavior NOTIFY changed)  // quit, mini
    Q_PROPERTY(bool miniKeepAbove READ miniKeepAbove WRITE setMiniKeepAbove NOTIFY changed)
    Q_PROPERTY(bool queueVisible READ queueVisible WRITE setQueueVisible NOTIFY changed)

public:
    // Sem argumento padrão de propósito: com um construtor padrão o QML criaria a própria cópia
    // do singleton (no Qt 6 o construtor tem prioridade sobre create()) e as mudanças feitas na
    // interface não chegariam ao motor
    explicit Settings(QObject *parent);
    explicit Settings(const QString &file, QObject *parent = nullptr);   // testes
    ~Settings() override;

    static Settings *instance();
    static Settings *create(QQmlEngine *, QJSEngine *);

#define PMEDIA_SETTING(Type, name, Setter) Type name() const; void Setter(const Type &v);
    PMEDIA_SETTING(QString, theme, setTheme)
    PMEDIA_SETTING(int, opacity, setOpacity)
    PMEDIA_SETTING(bool, blur, setBlur)
    PMEDIA_SETTING(bool, coverTint, setCoverTint)
    PMEDIA_SETTING(bool, coverBackdrop, setCoverBackdrop)
    PMEDIA_SETTING(int, controlsHideDelay, setControlsHideDelay)
    PMEDIA_SETTING(QString, audioDevice, setAudioDevice)
    PMEDIA_SETTING(QString, volumeMode, setVolumeMode)
    PMEDIA_SETTING(int, initialVolume, setInitialVolume)
    PMEDIA_SETTING(int, lastVolume, setLastVolume)
    PMEDIA_SETTING(QString, replayGain, setReplayGain)
    PMEDIA_SETTING(bool, normalize, setNormalize)
    PMEDIA_SETTING(bool, gapless, setGapless)
    PMEDIA_SETTING(bool, eqEnabled, setEqEnabled)
    PMEDIA_SETTING(QString, eqPreset, setEqPreset)
    PMEDIA_SETTING(double, eqPreamp, setEqPreamp)
    PMEDIA_SETTING(QString, eqGains, setEqGains)
    PMEDIA_SETTING(QString, eqCustomGains, setEqCustomGains)
    PMEDIA_SETTING(QString, hwdec, setHwdec)
    PMEDIA_SETTING(QString, defaultAspect, setDefaultAspect)
    PMEDIA_SETTING(QString, renderQuality, setRenderQuality)
    PMEDIA_SETTING(double, defaultSpeed, setDefaultSpeed)
    PMEDIA_SETTING(bool, fullscreenOnVideo, setFullscreenOnVideo)
    PMEDIA_SETTING(bool, exitFullscreenOnEnd, setExitFullscreenOnEnd)
    PMEDIA_SETTING(QString, screenshotFolder, setScreenshotFolder)
    PMEDIA_SETTING(QString, subtitleLanguages, setSubtitleLanguages)
    PMEDIA_SETTING(QString, audioLanguages, setAudioLanguages)
    PMEDIA_SETTING(QString, subtitleFont, setSubtitleFont)
    PMEDIA_SETTING(int, subtitleSize, setSubtitleSize)
    PMEDIA_SETTING(QString, subtitleColor, setSubtitleColor)
    PMEDIA_SETTING(int, subtitlePosition, setSubtitlePosition)
    PMEDIA_SETTING(double, subtitleBorder, setSubtitleBorder)
    PMEDIA_SETTING(QString, subtitleBorderColor, setSubtitleBorderColor)
    PMEDIA_SETTING(bool, subtitleKeepAssStyle, setSubtitleKeepAssStyle)
    PMEDIA_SETTING(bool, scanOnStartup, setScanOnStartup)
    PMEDIA_SETTING(QString, resumeMode, setResumeMode)
    PMEDIA_SETTING(bool, resumeSongs, setResumeSongs)
    PMEDIA_SETTING(int, resumeMinMinutes, setResumeMinMinutes)
    PMEDIA_SETTING(bool, restoreQueue, setRestoreQueue)
    PMEDIA_SETTING(bool, history, setHistory)
    PMEDIA_SETTING(int, recentLimit, setRecentLimit)
    PMEDIA_SETTING(bool, autoplay, setAutoplay)
    PMEDIA_SETTING(QString, closeBehavior, setCloseBehavior)
    PMEDIA_SETTING(bool, miniKeepAbove, setMiniKeepAbove)
    PMEDIA_SETTING(bool, queueVisible, setQueueVisible)
#undef PMEDIA_SETTING

    // Volta tudo de uma categoria ao padrão ("appearance", "audio", "video", "subtitles", "behavior")
    Q_INVOKABLE void resetCategory(const QString &category);

    QString fileName() const { return m_s.fileName(); }
    static constexpr int kMinOpacity = 74;      // PHIG: o vidro nunca abaixo de 74%

signals:
    void changed();

private:
    void set(const char *key, const QVariant &value);
    QSettings m_s;
};
