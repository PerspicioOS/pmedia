// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "mediaformats.h"

#include <QFileInfo>

namespace MediaFormats {

const QStringList &audioExtensions()
{
    static const QStringList list = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"), QStringLiteral("wave"),
        QStringLiteral("aac"), QStringLiteral("m4a"), QStringLiteral("m4b"), QStringLiteral("alac"),
        QStringLiteral("ogg"), QStringLiteral("oga"), QStringLiteral("opus"), QStringLiteral("wma"),
        QStringLiteral("aif"), QStringLiteral("aiff"), QStringLiteral("aifc"), QStringLiteral("ape"),
        QStringLiteral("ac3"), QStringLiteral("eac3"), QStringLiteral("dts"), QStringLiteral("mka"),
        QStringLiteral("wv"), QStringLiteral("mpc"), QStringLiteral("tta"), QStringLiteral("dsf"),
        QStringLiteral("dff"), QStringLiteral("mp2"), QStringLiteral("amr"), QStringLiteral("au"),
        QStringLiteral("caf"), QStringLiteral("spx"), QStringLiteral("weba"), QStringLiteral("3ga"),
    };
    return list;
}

const QStringList &videoExtensions()
{
    static const QStringList list = {
        QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("avi"), QStringLiteral("mov"),
        QStringLiteral("webm"), QStringLiteral("mpeg"), QStringLiteral("mpg"), QStringLiteral("wmv"),
        QStringLiteral("flv"), QStringLiteral("m4v"), QStringLiteral("ts"), QStringLiteral("m2ts"),
        QStringLiteral("mts"), QStringLiteral("ogv"), QStringLiteral("3gp"), QStringLiteral("3g2"),
        QStringLiteral("vob"), QStringLiteral("divx"), QStringLiteral("asf"), QStringLiteral("mxf"),
        QStringLiteral("rm"), QStringLiteral("rmvb"), QStringLiteral("f4v"), QStringLiteral("y4m"),
    };
    return list;
}

const QStringList &subtitleExtensions()
{
    static const QStringList list = {
        QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"), QStringLiteral("vtt"),
        QStringLiteral("sub"), QStringLiteral("idx"), QStringLiteral("sup"), QStringLiteral("smi"),
    };
    return list;
}

static QString ext(const QString &path)
{
    return QFileInfo(path).suffix().toLower();
}

Kind kindFromExtension(const QString &path)
{
    const QString e = ext(path);
    if (e.isEmpty())
        return Kind::Unknown;
    if (audioExtensions().contains(e))
        return Kind::Audio;
    if (videoExtensions().contains(e))
        return Kind::Video;
    if (e == QLatin1String("m3u") || e == QLatin1String("m3u8") || e == QLatin1String("pls"))
        return Kind::Playlist;
    return Kind::Unknown;
}

bool isPlaylistFile(const QString &path)
{
    return kindFromExtension(path) == Kind::Playlist;
}

bool isSubtitleFile(const QString &path)
{
    return subtitleExtensions().contains(ext(path));
}

bool looksLikeMedia(const QString &path)
{
    const Kind k = kindFromExtension(path);
    return k == Kind::Audio || k == Kind::Video;
}

static QString filterFor(const QStringList &exts)
{
    QStringList parts;
    parts.reserve(exts.size());
    for (const QString &e : exts)
        parts << QStringLiteral("*.") + e;
    return parts.join(QLatin1Char(' '));
}

QString audioNameFilter() { return filterFor(audioExtensions()); }
QString videoNameFilter() { return filterFor(videoExtensions()); }

const QStringList &mimeTypes()
{
    static const QStringList list = {
        // Áudio
        QStringLiteral("audio/mpeg"), QStringLiteral("audio/mp3"), QStringLiteral("audio/x-mp3"),
        QStringLiteral("audio/flac"), QStringLiteral("audio/x-flac"), QStringLiteral("audio/wav"),
        QStringLiteral("audio/x-wav"), QStringLiteral("audio/vnd.wave"), QStringLiteral("audio/aac"),
        QStringLiteral("audio/x-aac"), QStringLiteral("audio/mp4"), QStringLiteral("audio/x-m4a"),
        QStringLiteral("audio/x-m4b"), QStringLiteral("audio/ogg"), QStringLiteral("audio/x-vorbis+ogg"),
        QStringLiteral("audio/vorbis"), QStringLiteral("audio/opus"), QStringLiteral("audio/x-opus+ogg"),
        QStringLiteral("audio/x-ms-wma"), QStringLiteral("audio/x-aiff"), QStringLiteral("audio/aiff"),
        QStringLiteral("audio/x-ape"), QStringLiteral("audio/ac3"), QStringLiteral("audio/vnd.dts"),
        QStringLiteral("audio/x-matroska"), QStringLiteral("audio/x-wavpack"), QStringLiteral("audio/x-musepack"),
        QStringLiteral("audio/webm"), QStringLiteral("audio/x-mpegurl"), QStringLiteral("audio/mpegurl"),
        QStringLiteral("audio/x-scpls"), QStringLiteral("application/vnd.apple.mpegurl"),
        // Vídeo
        QStringLiteral("video/mp4"), QStringLiteral("video/x-matroska"), QStringLiteral("video/x-msvideo"),
        QStringLiteral("video/avi"), QStringLiteral("video/quicktime"), QStringLiteral("video/webm"),
        QStringLiteral("video/mpeg"), QStringLiteral("video/x-ms-wmv"), QStringLiteral("video/x-flv"),
        QStringLiteral("video/x-m4v"), QStringLiteral("video/mp2t"), QStringLiteral("video/vnd.dlna.mpeg-tts"),
        QStringLiteral("video/ogg"), QStringLiteral("video/x-ogm+ogg"), QStringLiteral("video/3gpp"),
        QStringLiteral("video/3gpp2"), QStringLiteral("video/x-ms-asf"), QStringLiteral("video/dv"),
    };
    return list;
}

}   // namespace MediaFormats
