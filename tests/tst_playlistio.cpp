// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QTemporaryDir>
#include <QTest>

#include "core/playlistio.h"
#include "fixtures.h"

class TestPlaylistIO : public QObject
{
    Q_OBJECT

private slots:
    void m3uBasics()
    {
        const QByteArray data =
            "#EXTM3U\n"
            "#EXTINF:215,Artista - Música Um\n"
            "musica1.mp3\n"
            "\n"
            "#EXTINF:-1,Sem duração\n"
            "/abs/caminho/musica2.flac\n"
            "file:///tmp/com%20espaco.opus\n"
            "http://exemplo.com/radio.mp3\n"
            "https://exemplo.com/x.m3u8\n"
            "edl://arquivo.mkv\n"
            "rtsp://camera/stream\n";
        const PlaylistReadResult r = PlaylistIO::parse(data, QStringLiteral("/base/dir"), true, false);
        QCOMPARE(r.entries.size(), 3);
        QCOMPARE(r.skipped, 4);         // rede e esquemas do motor são recusados
        QCOMPARE(r.entries.at(0).path, QStringLiteral("/base/dir/musica1.mp3"));
        QCOMPARE(r.entries.at(0).title, QStringLiteral("Artista - Música Um"));
        QCOMPARE(r.entries.at(0).durationMs, 215000);
        QCOMPARE(r.entries.at(1).path, QStringLiteral("/abs/caminho/musica2.flac"));
        QCOMPARE(r.entries.at(1).durationMs, -1);
        QCOMPARE(r.entries.at(2).path, QStringLiteral("/tmp/com espaco.opus"));
    }

    void windowsPaths()
    {
        const QByteArray data = "C:\\Musicas\\Album\\faixa.mp3\nsub\\outra.mp3\n";
        const PlaylistReadResult r = PlaylistIO::parse(data, QStringLiteral("/base"), true, false);
        QCOMPARE(r.entries.size(), 2);
        QCOMPARE(r.entries.at(0).path, QStringLiteral("/base/faixa.mp3"));
        QCOMPARE(r.entries.at(1).path, QStringLiteral("/base/sub/outra.mp3"));
    }

    void colonInLocalName()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath(QStringLiteral("Faixa 1: Abertura.mp3")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        const QByteArray data = "Faixa 1: Abertura.mp3\nmailto:alguem@x\n";
        const PlaylistReadResult r = PlaylistIO::parse(data, dir.path(), true, false);
        QCOMPARE(r.entries.size(), 1);
        QCOMPARE(r.skipped, 1);
    }

    void latin1Fallback()
    {
        QByteArray data = "#EXTM3U\n#EXTINF:10,Can\xe7\xe3o\n/m/can\xe7\xe3o.mp3\n";   // Latin-1
        const PlaylistReadResult r = PlaylistIO::parse(data, QStringLiteral("/"), false, false);
        QCOMPARE(r.entries.size(), 1);
        QCOMPARE(r.entries.at(0).title, QStringLiteral("Canção"));
        QCOMPARE(r.entries.at(0).path, QStringLiteral("/m/canção.mp3"));
    }

    void pls()
    {
        const QByteArray data =
            "[playlist]\n"
            "File1=a.mp3\nTitle1=Primeira\nLength1=61\n"
            "File2=http://radio/stream\n"
            "File3=/abs/c.ogg\n"
            "NumberOfEntries=3\nVersion=2\n";
        const PlaylistReadResult r = PlaylistIO::parse(data, QStringLiteral("/p"), true, true);
        QCOMPARE(r.entries.size(), 2);
        QCOMPARE(r.skipped, 1);
        QCOMPARE(r.entries.at(0).path, QStringLiteral("/p/a.mp3"));
        QCOMPARE(r.entries.at(0).title, QStringLiteral("Primeira"));
        QCOMPARE(r.entries.at(0).durationMs, 61000);
        QCOMPARE(r.entries.at(1).path, QStringLiteral("/abs/c.ogg"));
    }

    void roundTrip_data()
    {
        QTest::addColumn<int>("format");
        QTest::newRow("m3u") << int(PlaylistIO::Format::M3U);
        QTest::newRow("m3u8") << int(PlaylistIO::Format::M3U8);
        QTest::newRow("pls") << int(PlaylistIO::Format::PLS);
    }

    void roundTrip()
    {
        QFETCH(int, format);
        QTemporaryDir dir;
        const QString ext = format == int(PlaylistIO::Format::PLS) ? QStringLiteral("pls")
                          : format == int(PlaylistIO::Format::M3U) ? QStringLiteral("m3u") : QStringLiteral("m3u8");
        const QString file = dir.filePath(QStringLiteral("lista.") + ext);
        QList<PlaylistEntry> in = {
            {dir.filePath(QStringLiteral("música 1.flac")), QStringLiteral("Música Um"), 180000},
            {dir.filePath(QStringLiteral("sub/中文.opus")), QStringLiteral("中文"), 61000},
            {QStringLiteral("/outro/lugar/x.mp3"), QString(), -1},
        };
        QString err;
        QVERIFY2(PlaylistIO::write(file, in, PlaylistIO::Format(format), true, &err), qPrintable(err));
        const PlaylistReadResult r = PlaylistIO::read(file);
        QVERIFY(r.error.isEmpty());
        QCOMPARE(r.entries.size(), in.size());
        for (int i = 0; i < in.size(); ++i) {
            QCOMPARE(r.entries.at(i).path, in.at(i).path);
            if (!in.at(i).title.isEmpty())
                QCOMPARE(r.entries.at(i).title, in.at(i).title);
        }
        // Relativo à pasta da lista quando possível
        QFile f(file);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(f.readAll());
        QVERIFY(text.contains(QStringLiteral("música 1.flac")) || format == int(PlaylistIO::Format::M3U));
        QVERIFY(!text.contains(dir.path() + QStringLiteral("/música")));
    }

    void newlineInjection()
    {
        // Um título com quebra de linha não pode criar uma entrada nova ao salvar
        QList<PlaylistEntry> in = {{QStringLiteral("/a/b.mp3"), QStringLiteral("x\nhttp://mal/y"), 1000}};
        const QByteArray out = PlaylistIO::serialize(in, PlaylistIO::Format::M3U8, QStringLiteral("/"), false);
        const PlaylistReadResult r = PlaylistIO::parse(out, QStringLiteral("/"), true, false);
        QCOMPARE(r.entries.size(), 1);
        QCOMPARE(r.skipped, 0);
    }

    void limits()
    {
        QTemporaryDir dir;
        const QString big = dir.filePath(QStringLiteral("grande.m3u"));
        QFile f(big);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(11 * 1024 * 1024, 'a'));
        f.close();
        const PlaylistReadResult r = PlaylistIO::read(big);
        QVERIFY(!r.error.isEmpty());
        QVERIFY(r.entries.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPlaylistIO)
#include "tst_playlistio.moc"
