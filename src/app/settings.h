// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QSettings>
#include <QString>

// Preferências do Audire, em ~/.config/Perspicio/Audire.conf ($XDG_CONFIG_HOME respeitado).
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

#define AUDIRE_SETTING(Type, name, Setter) Type name() const; void Setter(const Type &v);
    AUDIRE_SETTING(QString, theme, setTheme)
    AUDIRE_SETTING(int, opacity, setOpacity)
    AUDIRE_SETTING(bool, blur, setBlur)
    AUDIRE_SETTING(bool, coverTint, setCoverTint)
    AUDIRE_SETTING(bool, coverBackdrop, setCoverBackdrop)
    AUDIRE_SETTING(int, controlsHideDelay, setControlsHideDelay)
    AUDIRE_SETTING(QString, audioDevice, setAudioDevice)
    AUDIRE_SETTING(QString, volumeMode, setVolumeMode)
    AUDIRE_SETTING(int, initialVolume, setInitialVolume)
    AUDIRE_SETTING(int, lastVolume, setLastVolume)
    AUDIRE_SETTING(QString, replayGain, setReplayGain)
    AUDIRE_SETTING(bool, normalize, setNormalize)
    AUDIRE_SETTING(bool, gapless, setGapless)
    AUDIRE_SETTING(bool, eqEnabled, setEqEnabled)
    AUDIRE_SETTING(QString, eqPreset, setEqPreset)
    AUDIRE_SETTING(double, eqPreamp, setEqPreamp)
    AUDIRE_SETTING(QString, eqGains, setEqGains)
    AUDIRE_SETTING(QString, eqCustomGains, setEqCustomGains)
    AUDIRE_SETTING(QString, hwdec, setHwdec)
    AUDIRE_SETTING(QString, defaultAspect, setDefaultAspect)
    AUDIRE_SETTING(QString, renderQuality, setRenderQuality)
    AUDIRE_SETTING(double, defaultSpeed, setDefaultSpeed)
    AUDIRE_SETTING(bool, fullscreenOnVideo, setFullscreenOnVideo)
    AUDIRE_SETTING(bool, exitFullscreenOnEnd, setExitFullscreenOnEnd)
    AUDIRE_SETTING(QString, screenshotFolder, setScreenshotFolder)
    AUDIRE_SETTING(QString, subtitleLanguages, setSubtitleLanguages)
    AUDIRE_SETTING(QString, audioLanguages, setAudioLanguages)
    AUDIRE_SETTING(QString, subtitleFont, setSubtitleFont)
    AUDIRE_SETTING(int, subtitleSize, setSubtitleSize)
    AUDIRE_SETTING(QString, subtitleColor, setSubtitleColor)
    AUDIRE_SETTING(int, subtitlePosition, setSubtitlePosition)
    AUDIRE_SETTING(double, subtitleBorder, setSubtitleBorder)
    AUDIRE_SETTING(QString, subtitleBorderColor, setSubtitleBorderColor)
    AUDIRE_SETTING(bool, subtitleKeepAssStyle, setSubtitleKeepAssStyle)
    AUDIRE_SETTING(bool, scanOnStartup, setScanOnStartup)
    AUDIRE_SETTING(QString, resumeMode, setResumeMode)
    AUDIRE_SETTING(bool, resumeSongs, setResumeSongs)
    AUDIRE_SETTING(int, resumeMinMinutes, setResumeMinMinutes)
    AUDIRE_SETTING(bool, restoreQueue, setRestoreQueue)
    AUDIRE_SETTING(bool, history, setHistory)
    AUDIRE_SETTING(int, recentLimit, setRecentLimit)
    AUDIRE_SETTING(bool, autoplay, setAutoplay)
    AUDIRE_SETTING(QString, closeBehavior, setCloseBehavior)
    AUDIRE_SETTING(bool, miniKeepAbove, setMiniKeepAbove)
    AUDIRE_SETTING(bool, queueVisible, setQueueVisible)
#undef AUDIRE_SETTING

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
