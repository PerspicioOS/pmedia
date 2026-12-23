// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

// Arquivos de mídia de teste, gerados na hora pelo ffmpeg (sons e imagens sintéticos: tons,
// ruído e barras de cor). Nenhum conteúdo de terceiros.

#include <QDir>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTest>

namespace Fixtures {

inline QString ffmpeg()
{
#ifdef PMEDIA_FFMPEG
    return QStringLiteral(PMEDIA_FFMPEG);
#else
    return QString();
#endif
}

inline bool available() { return !ffmpeg().isEmpty() && QFile::exists(ffmpeg()); }

inline bool run(const QStringList &args)
{
    QProcess p;
    p.setProgram(ffmpeg());
    p.setArguments(QStringList{QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                               QStringLiteral("-y")} + args);
    p.start();
    if (!p.waitForFinished(120000) || p.exitCode() != 0) {
        qWarning("ffmpeg falhou: %s\n%s", qPrintable(args.join(QLatin1Char(' '))), p.readAllStandardError().constData());
        return false;
    }
    return true;
}

inline QStringList meta(std::initializer_list<std::pair<const char *, const char *>> tags)
{
    QStringList out;
    for (const auto &t : tags)
        out << QStringLiteral("-metadata") << QString::fromUtf8(t.first) + QLatin1Char('=') + QString::fromUtf8(t.second);
    return out;
}

// Tom senoidal de N segundos
inline QStringList tone(double seconds, int freq = 440, int rate = 44100, int channels = 2)
{
    // Os canais saem já no filtro de entrada (uma opção -ac aqui valeria para a próxima entrada)
    const QString layout = channels == 1 ? QStringLiteral("mono") : QStringLiteral("stereo");
    return {QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
            QStringLiteral("sine=frequency=%1:sample_rate=%2:duration=%3,aformat=channel_layouts=%4")
                .arg(freq).arg(rate).arg(seconds).arg(layout)};
}

inline QString makeCoverPng(const QString &file, int w = 300, int h = 300)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(QColor(0x1f, 0x6f, 0xc4));      // azul (tom bem definido para o teste de cor)
    QPainter p(&img);
    p.fillRect(w / 4, h / 4, w / 2, h / 2, QColor(0x8a, 0x4f, 0xd8));
    p.end();
    img.save(file, "PNG");
    return file;
}

// MP3 com etiquetas ID3v2 e capa embutida
inline bool mp3WithCover(const QString &file, const QString &cover, double seconds = 3.0)
{
    return run(tone(seconds) + QStringList{QStringLiteral("-i"), cover, QStringLiteral("-map"), QStringLiteral("0:a"),
                                           QStringLiteral("-map"), QStringLiteral("1:v"), QStringLiteral("-c:a"),
                                           QStringLiteral("libmp3lame"), QStringLiteral("-b:a"), QStringLiteral("128k"),
                                           QStringLiteral("-c:v"), QStringLiteral("png"), QStringLiteral("-disposition:v"),
                                           QStringLiteral("attached_pic"), QStringLiteral("-id3v2_version"), QStringLiteral("3")}
               + meta({{"title", "Canção de Teste"}, {"artist", "Artista Ç"}, {"album_artist", "Artista Ç"},
                       {"album", "Álbum Um"}, {"date", "2019-05-01"}, {"genre", "Rock"}, {"track", "3/12"},
                       {"disc", "1/2"}, {"composer", "Compositora"}})
               + QStringList{file});
}

inline bool flac(const QString &file, double seconds = 2.0, int rate = 96000, const char *title = "Faixa FLAC",
                 const char *album = "Álbum Hi-Res", const char *track = "1")
{
    return run(tone(seconds, 523, rate) + QStringList{QStringLiteral("-c:a"), QStringLiteral("flac"),
                                                      QStringLiteral("-sample_fmt"), QStringLiteral("s32")}
               + meta({{"title", title}, {"artist", "Orquestra"}, {"album", album}, {"track", track}, {"genre", "Clássica"}})
               + QStringList{file});
}

inline bool simpleAudio(const QString &file, const QStringList &codecArgs, double seconds = 2.0,
                        const QStringList &extra = {})
{
    return run(tone(seconds) + codecArgs + extra + QStringList{file});
}

// Vídeo com barras de cor e um tom
inline bool video(const QString &file, const QStringList &codecArgs, double seconds = 3.0,
                  const QString &size = QStringLiteral("320x240"), int fps = 25)
{
    return run(QStringList{QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                           QStringLiteral("testsrc2=size=%1:rate=%2:duration=%3").arg(size).arg(fps).arg(seconds),
                           QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                           QStringLiteral("sine=frequency=330:duration=%1").arg(seconds)}
               + codecArgs + QStringList{QStringLiteral("-shortest"), file});
}

inline QString writeSrt(const QString &file)
{
    QFile f(file);
    if (f.open(QIODevice::WriteOnly)) {
        f.write("1\n00:00:00,200 --> 00:00:02,500\nLegenda de teste\n\n"
                "2\n00:00:02,600 --> 00:00:04,000\nSegunda linha\n");
    }
    return file;
}

// MKV com duas faixas de áudio (com idiomas) e uma legenda interna
inline bool mkvMultiTrack(const QString &file, const QString &srt, double seconds = 4.0)
{
    return run({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                QStringLiteral("testsrc2=size=320x240:rate=25:duration=%1").arg(seconds),
                QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                QStringLiteral("sine=frequency=330:duration=%1").arg(seconds),
                QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                QStringLiteral("sine=frequency=660:duration=%1").arg(seconds),
                QStringLiteral("-i"), srt,
                QStringLiteral("-map"), QStringLiteral("0:v"), QStringLiteral("-map"), QStringLiteral("1:a"),
                QStringLiteral("-map"), QStringLiteral("2:a"), QStringLiteral("-map"), QStringLiteral("3:s"),
                QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-preset"), QStringLiteral("veryfast"),
                QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                QStringLiteral("-c:a"), QStringLiteral("aac"), QStringLiteral("-c:s"), QStringLiteral("srt"),
                QStringLiteral("-metadata:s:a:0"), QStringLiteral("language=por"),
                QStringLiteral("-metadata:s:a:1"), QStringLiteral("language=eng"),
                QStringLiteral("-metadata:s:s:0"), QStringLiteral("language=por"),
                QStringLiteral("-metadata:s:a:1"), QStringLiteral("title=Comentário"),
                file});
}

inline QString writeGarbage(const QString &file, int bytes = 64 * 1024)
{
    QFile f(file);
    if (f.open(QIODevice::WriteOnly)) {
        QByteArray b(bytes, '\0');
        for (int i = 0; i < bytes; ++i)
            b[i] = char((i * 7919 + 13) & 0xFF);
        f.write(b);
    }
    return file;
}

}   // namespace Fixtures

#define REQUIRE_FFMPEG() \
    do { if (!Fixtures::available()) QSKIP("ffmpeg não encontrado: arquivos de teste não podem ser gerados"); } while (0)
