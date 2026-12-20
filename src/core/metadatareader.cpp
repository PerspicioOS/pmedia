// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "metadatareader.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/dict.h>
}

namespace {

constexpr int kMaxTagLength = 1024;

// Abre o arquivo para leitura de cabeçalhos, só pelo protocolo "file"
struct FormatContext
{
    AVFormatContext *ctx = nullptr;

    explicit FormatContext(const QString &path)
    {
        AVDictionary *opts = nullptr;
        av_dict_set(&opts, "protocol_whitelist", "file", 0);
        av_dict_set(&opts, "probesize", "2000000", 0);          // 2 MB bastam para identificar
        av_dict_set(&opts, "analyzeduration", "3000000", 0);    // 3 s (em microssegundos)
        // Não seguir referências externas (EDL, listas, mov com referências)
        av_dict_set(&opts, "enable_drefs", "0", 0);
        const QByteArray native = QFile::encodeName(path);
        if (avformat_open_input(&ctx, native.constData(), nullptr, &opts) < 0)
            ctx = nullptr;
        av_dict_free(&opts);
    }
    ~FormatContext()
    {
        if (ctx)
            avformat_close_input(&ctx);
    }
    FormatContext(const FormatContext &) = delete;
    FormatContext &operator=(const FormatContext &) = delete;
};

QString tag(AVDictionary *dict, const char *key)
{
    if (!dict)
        return {};
    const AVDictionaryEntry *e = av_dict_get(dict, key, nullptr, 0);
    if (!e || !e->value)
        return {};
    QString v = QString::fromUtf8(e->value).trimmed();
    if (v.size() > kMaxTagLength)
        v.truncate(kMaxTagLength);
    // Caracteres de controle não têm lugar numa etiqueta (e atrapalham a interface)
    for (QChar &c : v)
        if (c.category() == QChar::Other_Control)
            c = QLatin1Char(' ');
    return v;
}

// Procura a etiqueta no contêiner e, se não houver, na faixa de áudio (Ogg e Opus guardam os
// comentários na faixa)
QString findTag(AVFormatContext *ctx, int audioStream, std::initializer_list<const char *> keys)
{
    for (const char *k : keys) {
        QString v = tag(ctx->metadata, k);
        if (!v.isEmpty())
            return v;
    }
    if (audioStream >= 0) {
        for (const char *k : keys) {
            QString v = tag(ctx->streams[audioStream]->metadata, k);
            if (!v.isEmpty())
                return v;
        }
    }
    return {};
}

// "3/12" -> 3 ; "2019-05-01" -> 2019 (com limites razoáveis)
int leadingNumber(const QString &s, int maxValue)
{
    static const QRegularExpression re(QStringLiteral("^\\s*(\\d{1,6})"));
    const auto m = re.match(s);
    if (!m.hasMatch())
        return 0;
    const int n = m.captured(1).toInt();
    return (n > 0 && n <= maxValue) ? n : 0;
}

int yearFrom(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("(\\d{4})"));
    const auto m = re.match(s);
    if (!m.hasMatch())
        return 0;
    const int y = m.captured(1).toInt();
    return (y >= 1000 && y <= 9999) ? y : 0;
}

bool isAttachedPicture(const AVStream *st)
{
    return (st->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0;
}

}   // namespace

namespace MetadataReader {

TrackInfo read(const QString &path)
{
    TrackInfo info;
    if (QFileInfo(path).size() <= 0)
        return info;
    FormatContext fc(path);
    AVFormatContext *ctx = fc.ctx;
    if (!ctx)
        return info;

    // Alguns formatos (MPEG-TS, AAC cru, MP3 sem cabeçalho Xing) só informam duração e
    // parâmetros depois de analisar alguns pacotes
    bool needInfo = ctx->duration == AV_NOPTS_VALUE || ctx->nb_streams == 0;
    for (unsigned i = 0; !needInfo && i < ctx->nb_streams; ++i) {
        const AVCodecParameters *p = ctx->streams[i]->codecpar;
        if (p->codec_type == AVMEDIA_TYPE_AUDIO && (p->sample_rate == 0 || p->ch_layout.nb_channels == 0))
            needInfo = true;
        if (p->codec_type == AVMEDIA_TYPE_VIDEO && !isAttachedPicture(ctx->streams[i]) && p->width == 0)
            needInfo = true;
    }
    if (needInfo)
        avformat_find_stream_info(ctx, nullptr);

    int audioStream = -1;
    int videoStream = -1;
    for (unsigned i = 0; i < ctx->nb_streams; ++i) {
        const AVStream *st = ctx->streams[i];
        const AVCodecParameters *p = st->codecpar;
        if (p->codec_type == AVMEDIA_TYPE_AUDIO && audioStream < 0)
            audioStream = int(i);
        else if (p->codec_type == AVMEDIA_TYPE_VIDEO) {
            if (isAttachedPicture(st))
                info.hasEmbeddedCover = true;
            else if (videoStream < 0)
                videoStream = int(i);
        }
    }
    if (audioStream < 0 && videoStream < 0)
        return info;
    // Faixa sem parâmetros mesmo depois da análise: o arquivo está vazio ou quebrado
    if (audioStream >= 0) {
        const AVCodecParameters *p = ctx->streams[audioStream]->codecpar;
        if (p->sample_rate <= 0 || p->ch_layout.nb_channels <= 0)
            audioStream = -1;
    }
    if (videoStream >= 0 && ctx->streams[videoStream]->codecpar->width <= 0)
        videoStream = -1;
    if (audioStream < 0 && videoStream < 0)
        return info;

    info.valid = true;
    info.kind = videoStream >= 0 ? MediaFormats::Kind::Video : MediaFormats::Kind::Audio;
    info.container = QString::fromLatin1(ctx->iformat->name);

    info.title = findTag(ctx, audioStream, {"title"});
    info.artist = findTag(ctx, audioStream, {"artist", "author"});
    info.albumArtist = findTag(ctx, audioStream, {"album_artist", "albumartist", "album artist"});
    info.album = findTag(ctx, audioStream, {"album"});
    info.genre = findTag(ctx, audioStream, {"genre"});
    info.composer = findTag(ctx, audioStream, {"composer"});
    info.year = yearFrom(findTag(ctx, audioStream, {"date", "year", "originaldate"}));
    info.trackNumber = leadingNumber(findTag(ctx, audioStream, {"track", "tracknumber"}), 9999);
    info.discNumber = leadingNumber(findTag(ctx, audioStream, {"disc", "discnumber"}), 999);

    if (ctx->duration != AV_NOPTS_VALUE && ctx->duration > 0)
        info.durationMs = ctx->duration / (AV_TIME_BASE / 1000);

    if (audioStream >= 0) {
        const AVStream *st = ctx->streams[audioStream];
        const AVCodecParameters *p = st->codecpar;
        info.sampleRate = p->sample_rate;
        info.channels = p->ch_layout.nb_channels;
        info.bitsPerSample = p->bits_per_raw_sample > 0 ? p->bits_per_raw_sample : p->bits_per_coded_sample;
        info.codec = QString::fromLatin1(avcodec_get_name(p->codec_id));
        if (p->bit_rate > 0)
            info.bitrate = int(qMin<int64_t>(p->bit_rate, INT32_MAX));
        if (info.durationMs <= 0 && st->duration != AV_NOPTS_VALUE && st->time_base.den > 0)
            info.durationMs = qint64(st->duration * av_q2d(st->time_base) * 1000.0);
    }
    if (info.bitrate <= 0 && ctx->bit_rate > 0)
        info.bitrate = int(qMin<int64_t>(ctx->bit_rate, INT32_MAX));

    if (videoStream >= 0) {
        const AVCodecParameters *p = ctx->streams[videoStream]->codecpar;
        info.videoWidth = p->width;
        info.videoHeight = p->height;
        info.videoCodec = QString::fromLatin1(avcodec_get_name(p->codec_id));
    }
    return info;
}

QByteArray embeddedCover(const QString &path, qint64 maxBytes)
{
    FormatContext fc(path);
    AVFormatContext *ctx = fc.ctx;
    if (!ctx)
        return {};
    // Preferência: a capa marcada como "frente" (comment = "Cover (front)"), senão a primeira
    QByteArray first;
    for (unsigned i = 0; i < ctx->nb_streams; ++i) {
        const AVStream *st = ctx->streams[i];
        if (!isAttachedPicture(st))
            continue;
        const AVPacket &pkt = st->attached_pic;
        if (pkt.size <= 0 || pkt.size > maxBytes || !pkt.data)
            continue;
        const QString comment = tag(st->metadata, "comment").toLower();
        QByteArray bytes(reinterpret_cast<const char *>(pkt.data), pkt.size);
        if (comment.contains(QLatin1String("front")))
            return bytes;
        if (first.isEmpty())
            first = bytes;
    }
    return first;
}

QString libraryVersion()
{
    const unsigned v = avformat_version();
    return QStringLiteral("%1.%2.%3").arg(AV_VERSION_MAJOR(v)).arg(AV_VERSION_MINOR(v)).arg(AV_VERSION_MICRO(v));
}

}   // namespace MetadataReader
