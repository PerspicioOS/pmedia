// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QTemporaryDir>
#include <QTest>

#include "core/coverart.h"
#include "core/metadatareader.h"
#include "fixtures.h"

using MediaFormats::Kind;

class TestMetadata : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QString p(const char *name) const { return m_dir.filePath(QString::fromUtf8(name)); }

private slots:
    void initTestCase()
    {
        REQUIRE_FFMPEG();
        const QString cover = Fixtures::makeCoverPng(p("capa.png"));
        QVERIFY(Fixtures::mp3WithCover(p("ção 中文.mp3"), cover));
        QVERIFY(Fixtures::flac(p("hires.flac")));
        QVERIFY(Fixtures::simpleAudio(p("a.wav"), {QStringLiteral("-c:a"), QStringLiteral("pcm_s24le")}));
        QVERIFY(Fixtures::simpleAudio(p("a.opus"), {QStringLiteral("-c:a"), QStringLiteral("libopus")}, 2.0,
                                      Fixtures::meta({{"title", "Opus Título"}, {"artist", "Opus Artista"}})));
        QVERIFY(Fixtures::simpleAudio(p("a.ogg"), {QStringLiteral("-c:a"), QStringLiteral("libvorbis")}, 2.0,
                                      Fixtures::meta({{"title", "Vorbis"}, {"tracknumber", "7"}})));
        QVERIFY(Fixtures::simpleAudio(p("a.m4a"), {QStringLiteral("-c:a"), QStringLiteral("aac")}, 2.0,
                                      Fixtures::meta({{"title", "AAC"}, {"album", "M4A Álbum"}})));
        QVERIFY(Fixtures::simpleAudio(p("alac.m4a"), {QStringLiteral("-c:a"), QStringLiteral("alac")}));
        QVERIFY(Fixtures::simpleAudio(p("a.wma"), {QStringLiteral("-c:a"), QStringLiteral("wmav2")}));
        QVERIFY(Fixtures::simpleAudio(p("a.aiff"), {QStringLiteral("-c:a"), QStringLiteral("pcm_s16be")}));
        QVERIFY(Fixtures::simpleAudio(p("a.ac3"), {QStringLiteral("-c:a"), QStringLiteral("ac3")}));
        QVERIFY(Fixtures::simpleAudio(p("surround.flac"), {QStringLiteral("-c:a"), QStringLiteral("flac")}, 1.0,
                                      {QStringLiteral("-ac"), QStringLiteral("6")}));
        QVERIFY(Fixtures::video(p("v.mp4"), {QStringLiteral("-c:v"), QStringLiteral("libx264"),
                                             QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                                             QStringLiteral("-c:a"), QStringLiteral("aac")}));
        QVERIFY(Fixtures::video(p("v.webm"), {QStringLiteral("-c:v"), QStringLiteral("libvpx-vp9"),
                                              QStringLiteral("-b:v"), QStringLiteral("200k"),
                                              QStringLiteral("-c:a"), QStringLiteral("libopus")}));
        QVERIFY(Fixtures::mkvMultiTrack(p("multi.mkv"), Fixtures::writeSrt(p("multi.srt"))));
        // Extensão mentirosa: o conteúdo é que manda
        QFile::copy(p("ção 中文.mp3"), p("na-verdade-mp3.flac"));
        QFile::copy(p("v.mp4"), p("na-verdade-video.mp3"));
        Fixtures::writeGarbage(p("corrompido.mp3"));
        QFile empty(p("vazio.flac"));
        QVERIFY(empty.open(QIODevice::WriteOnly));
        empty.close();
    }

    void mp3Id3()
    {
        const TrackInfo t = MetadataReader::read(p("ção 中文.mp3"));
        QVERIFY(t.valid);
        QCOMPARE(t.kind, Kind::Audio);          // capa embutida não vira vídeo
        QCOMPARE(t.title, QStringLiteral("Canção de Teste"));
        QCOMPARE(t.artist, QStringLiteral("Artista Ç"));
        QCOMPARE(t.albumArtist, QStringLiteral("Artista Ç"));
        QCOMPARE(t.album, QStringLiteral("Álbum Um"));
        QCOMPARE(t.year, 2019);
        QCOMPARE(t.genre, QStringLiteral("Rock"));
        QCOMPARE(t.trackNumber, 3);
        QCOMPARE(t.discNumber, 1);
        QCOMPARE(t.composer, QStringLiteral("Compositora"));
        QCOMPARE(t.codec, QStringLiteral("mp3"));
        QCOMPARE(t.sampleRate, 44100);
        QCOMPARE(t.channels, 2);
        QVERIFY(t.bitrate > 100000 && t.bitrate < 160000);
        QVERIFY(qAbs(t.durationMs - 3000) < 150);
        QVERIFY(t.hasEmbeddedCover);
    }

    void embeddedCover()
    {
        const QByteArray bytes = MetadataReader::embeddedCover(p("ção 中文.mp3"));
        QVERIFY(!bytes.isEmpty());
        const QImage img = CoverArt::decode(bytes, 128);
        QVERIFY(!img.isNull());
        QVERIFY(img.width() <= 128 && img.height() <= 128);
        QVERIFY(MetadataReader::embeddedCover(p("a.wav")).isEmpty());
    }

    void flacHiRes()
    {
        const TrackInfo t = MetadataReader::read(p("hires.flac"));
        QVERIFY(t.valid);
        QCOMPARE(t.codec, QStringLiteral("flac"));
        QCOMPARE(t.sampleRate, 96000);
        QVERIFY(t.bitsPerSample >= 24);
        QCOMPARE(t.title, QStringLiteral("Faixa FLAC"));
        QCOMPARE(t.album, QStringLiteral("Álbum Hi-Res"));
        QCOMPARE(t.genre, QStringLiteral("Clássica"));
    }

    void multichannel()
    {
        const TrackInfo t = MetadataReader::read(p("surround.flac"));
        QVERIFY(t.valid);
        QCOMPARE(t.channels, 6);
    }

    void otherAudio_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("codec");
        QTest::addColumn<QString>("title");
        QTest::newRow("wav") << "a.wav" << "pcm_s24le" << "";
        QTest::newRow("opus") << "a.opus" << "opus" << "Opus Título";
        QTest::newRow("vorbis") << "a.ogg" << "vorbis" << "Vorbis";
        QTest::newRow("aac") << "a.m4a" << "aac" << "AAC";
        QTest::newRow("alac") << "alac.m4a" << "alac" << "";
        QTest::newRow("wma") << "a.wma" << "wmav2" << "";
        QTest::newRow("aiff") << "a.aiff" << "pcm_s16be" << "";
        QTest::newRow("ac3") << "a.ac3" << "ac3" << "";
    }

    void otherAudio()
    {
        QFETCH(QString, file);
        QFETCH(QString, codec);
        QFETCH(QString, title);
        const TrackInfo t = MetadataReader::read(m_dir.filePath(file));
        QVERIFY2(t.valid, qPrintable(file));
        QCOMPARE(t.kind, Kind::Audio);
        QCOMPARE(t.codec, codec);
        QCOMPARE(t.title, title);
        QVERIFY2(qAbs(t.durationMs - 2000) < 200, qPrintable(QString::number(t.durationMs)));
    }

    void vorbisTrackNumberOnStream()
    {
        QCOMPARE(MetadataReader::read(p("a.ogg")).trackNumber, 7);
        QCOMPARE(MetadataReader::read(p("a.opus")).artist, QStringLiteral("Opus Artista"));
    }

    void video_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("vcodec");
        QTest::newRow("mp4") << "v.mp4" << "h264";
        QTest::newRow("webm") << "v.webm" << "vp9";
        QTest::newRow("mkv") << "multi.mkv" << "h264";
    }

    void video()
    {
        QFETCH(QString, file);
        QFETCH(QString, vcodec);
        const TrackInfo t = MetadataReader::read(m_dir.filePath(file));
        QVERIFY(t.valid);
        QCOMPARE(t.kind, Kind::Video);
        QCOMPARE(t.videoCodec, vcodec);
        QCOMPARE(t.videoWidth, 320);
        QCOMPARE(t.videoHeight, 240);
    }

    void contentWinsOverExtension()
    {
        const TrackInfo a = MetadataReader::read(p("na-verdade-mp3.flac"));
        QVERIFY(a.valid);
        QCOMPARE(a.codec, QStringLiteral("mp3"));
        QCOMPARE(a.kind, Kind::Audio);
        const TrackInfo v = MetadataReader::read(p("na-verdade-video.mp3"));
        QVERIFY(v.valid);
        QCOMPARE(v.kind, Kind::Video);
    }

    void brokenFiles()
    {
        QVERIFY(!MetadataReader::read(p("corrompido.mp3")).valid);
        QVERIFY(!MetadataReader::read(p("vazio.flac")).valid);
        QVERIFY(!MetadataReader::read(p("nao-existe.mp3")).valid);
        QVERIFY(MetadataReader::embeddedCover(p("corrompido.mp3")).isEmpty());
    }

    void extensionTables()
    {
        QCOMPARE(MediaFormats::kindFromExtension(QStringLiteral("/x/Y.FLAC")), Kind::Audio);
        QCOMPARE(MediaFormats::kindFromExtension(QStringLiteral("/x/y.mkv")), Kind::Video);
        QCOMPARE(MediaFormats::kindFromExtension(QStringLiteral("/x/y.m3u8")), Kind::Playlist);
        QCOMPARE(MediaFormats::kindFromExtension(QStringLiteral("/x/y.txt")), Kind::Unknown);
        QVERIFY(MediaFormats::isSubtitleFile(QStringLiteral("a.ass")));
        QVERIFY(MediaFormats::mimeTypes().contains(QStringLiteral("audio/flac")));
        QVERIFY(MediaFormats::mimeTypes().contains(QStringLiteral("video/x-matroska")));
    }
};

QTEST_GUILESS_MAIN(TestMetadata)
#include "tst_metadata.moc"
