// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "settings.h"

#include <QColor>
#include <QDir>
#include <QStandardPaths>

namespace {

Settings *g_instance = nullptr;

QString pick(const QString &v, std::initializer_list<const char *> allowed, const char *fallback)
{
    for (const char *a : allowed)
        if (v == QLatin1String(a))
            return v;
    return QString::fromLatin1(fallback);
}

QString color(const QString &v, const char *fallback)
{
    const QColor c = QColor::fromString(v);
    return c.isValid() ? c.name(QColor::HexRgb).toUpper() : QString::fromLatin1(fallback);
}

QString defaultScreenshotFolder()
{
    QString pics = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (pics.isEmpty())
        pics = QDir::homePath();
    return pics + QStringLiteral("/Audire");
}

}   // namespace

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_s(QStringLiteral("Perspicio"), QStringLiteral("Audire"))
{
    if (!g_instance)
        g_instance = this;
}

Settings::Settings(const QString &file, QObject *parent)
    : QObject(parent)
    , m_s(file, QSettings::IniFormat)
{
    if (!g_instance)
        g_instance = this;
}

Settings::~Settings()
{
    if (g_instance == this)
        g_instance = nullptr;
}

Settings *Settings::instance() { return g_instance; }

Settings *Settings::create(QQmlEngine *, QJSEngine *)
{
    if (!g_instance)
        g_instance = new Settings(nullptr);
    QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
    return g_instance;
}

void Settings::set(const char *key, const QVariant &value)
{
    const QString k = QString::fromLatin1(key);
    if (m_s.contains(k) && m_s.value(k) == value)
        return;
    m_s.setValue(k, value);
    emit changed();
}

#define S_STRING(name, Setter, key, def, ...) \
    QString Settings::name() const { return pick(m_s.value(QStringLiteral(key)).toString(), {__VA_ARGS__}, def); } \
    void Settings::Setter(const QString &v) { set(key, pick(v, {__VA_ARGS__}, def)); }
#define S_BOOL(name, Setter, key, def) \
    bool Settings::name() const { return m_s.value(QStringLiteral(key), def).toBool(); } \
    void Settings::Setter(const bool &v) { set(key, v); }
#define S_INT(name, Setter, key, def, lo, hi) \
    int Settings::name() const { return qBound(lo, m_s.value(QStringLiteral(key), def).toInt(), hi); } \
    void Settings::Setter(const int &v) { set(key, qBound(lo, v, hi)); }
#define S_DOUBLE(name, Setter, key, def, lo, hi) \
    double Settings::name() const { return qBound(double(lo), m_s.value(QStringLiteral(key), def).toDouble(), double(hi)); } \
    void Settings::Setter(const double &v) { set(key, qBound(double(lo), v, double(hi))); }
#define S_FREE(name, Setter, key, def) \
    QString Settings::name() const { return m_s.value(QStringLiteral(key), QStringLiteral(def)).toString(); } \
    void Settings::Setter(const QString &v) { set(key, v.trimmed().left(512)); }

// Aparência
S_STRING(theme, setTheme, "appearance/theme", "system", "system", "light", "dark")
S_INT(opacity, setOpacity, "appearance/opacity", 86, kMinOpacity, 100)
S_BOOL(blur, setBlur, "appearance/blur", true)
S_BOOL(coverTint, setCoverTint, "appearance/coverTint", true)
S_BOOL(coverBackdrop, setCoverBackdrop, "appearance/coverBackdrop", false)
S_INT(controlsHideDelay, setControlsHideDelay, "appearance/controlsHideDelay", 3, 0, 15)

// Áudio
S_FREE(audioDevice, setAudioDevice, "audio/device", "")
S_STRING(volumeMode, setVolumeMode, "audio/volumeMode", "remember", "remember", "fixed")
S_INT(initialVolume, setInitialVolume, "audio/initialVolume", 80, 0, 100)
S_INT(lastVolume, setLastVolume, "audio/lastVolume", 80, 0, 100)
S_STRING(replayGain, setReplayGain, "audio/replayGain", "no", "no", "track", "album")
S_BOOL(normalize, setNormalize, "audio/normalize", false)
S_BOOL(gapless, setGapless, "audio/gapless", true)
S_BOOL(eqEnabled, setEqEnabled, "equalizer/enabled", false)
S_FREE(eqPreset, setEqPreset, "equalizer/preset", "flat")
S_DOUBLE(eqPreamp, setEqPreamp, "equalizer/preamp", 0.0, -12, 12)
S_FREE(eqGains, setEqGains, "equalizer/gains", "0,0,0,0,0,0,0,0,0,0")
S_FREE(eqCustomGains, setEqCustomGains, "equalizer/customGains", "0,0,0,0,0,0,0,0,0,0")

// Vídeo
S_STRING(hwdec, setHwdec, "video/hwdec", "auto", "auto", "hardware", "software")
S_STRING(defaultAspect, setDefaultAspect, "video/aspect", "auto", "auto", "16:9", "4:3", "2.35:1", "1:1")
S_STRING(renderQuality, setRenderQuality, "video/quality", "default", "fast", "default", "high")
S_DOUBLE(defaultSpeed, setDefaultSpeed, "video/speed", 1.0, 0.25, 4.0)
S_BOOL(fullscreenOnVideo, setFullscreenOnVideo, "video/fullscreenOnVideo", false)
S_BOOL(exitFullscreenOnEnd, setExitFullscreenOnEnd, "video/exitFullscreenOnEnd", true)

QString Settings::screenshotFolder() const
{
    const QString v = m_s.value(QStringLiteral("video/screenshotFolder")).toString();
    return v.isEmpty() || !QDir::isAbsolutePath(v) ? defaultScreenshotFolder() : v;
}
void Settings::setScreenshotFolder(const QString &v)
{
    set("video/screenshotFolder", QDir::isAbsolutePath(v) ? QDir::cleanPath(v) : QString());
}

// Legendas
S_FREE(subtitleLanguages, setSubtitleLanguages, "subtitles/languages", "pt-BR,pt,por")
S_FREE(audioLanguages, setAudioLanguages, "subtitles/audioLanguages", "")
S_FREE(subtitleFont, setSubtitleFont, "subtitles/font", "")
S_INT(subtitleSize, setSubtitleSize, "subtitles/size", 46, 20, 100)
QString Settings::subtitleColor() const { return color(m_s.value(QStringLiteral("subtitles/color")).toString(), "#FFFFFF"); }
void Settings::setSubtitleColor(const QString &v) { set("subtitles/color", color(v, "#FFFFFF")); }
S_INT(subtitlePosition, setSubtitlePosition, "subtitles/position", 100, 50, 100)
S_DOUBLE(subtitleBorder, setSubtitleBorder, "subtitles/border", 2.5, 0, 6)
QString Settings::subtitleBorderColor() const { return color(m_s.value(QStringLiteral("subtitles/borderColor")).toString(), "#000000"); }
void Settings::setSubtitleBorderColor(const QString &v) { set("subtitles/borderColor", color(v, "#000000")); }
S_BOOL(subtitleKeepAssStyle, setSubtitleKeepAssStyle, "subtitles/keepAssStyle", true)

// Biblioteca
S_BOOL(scanOnStartup, setScanOnStartup, "library/scanOnStartup", true)

// Comportamento
S_STRING(resumeMode, setResumeMode, "behavior/resume", "ask", "ask", "always", "never")
S_BOOL(resumeSongs, setResumeSongs, "behavior/resumeSongs", false)
S_INT(resumeMinMinutes, setResumeMinMinutes, "behavior/resumeMinMinutes", 20, 1, 240)
S_BOOL(restoreQueue, setRestoreQueue, "behavior/restoreQueue", true)
S_BOOL(history, setHistory, "behavior/history", true)
S_INT(recentLimit, setRecentLimit, "behavior/recentLimit", 30, 0, 200)
S_BOOL(autoplay, setAutoplay, "behavior/autoplay", true)
S_STRING(closeBehavior, setCloseBehavior, "behavior/close", "quit", "quit", "mini")
S_BOOL(miniKeepAbove, setMiniKeepAbove, "behavior/miniKeepAbove", false)
S_BOOL(queueVisible, setQueueVisible, "window/queueVisible", false)

void Settings::resetCategory(const QString &category)
{
    static const QHash<QString, QString> groups = {
        {QStringLiteral("appearance"), QStringLiteral("appearance")},
        {QStringLiteral("audio"), QStringLiteral("audio")},
        {QStringLiteral("equalizer"), QStringLiteral("equalizer")},
        {QStringLiteral("video"), QStringLiteral("video")},
        {QStringLiteral("subtitles"), QStringLiteral("subtitles")},
        {QStringLiteral("library"), QStringLiteral("library")},
        {QStringLiteral("behavior"), QStringLiteral("behavior")},
    };
    const QString g = groups.value(category);
    if (g.isEmpty())
        return;
    m_s.beginGroup(g);
    m_s.remove(QString());
    m_s.endGroup();
    emit changed();
}
