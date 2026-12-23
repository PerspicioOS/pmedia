// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QBuffer>
#include <QElapsedTimer>
#include <QtEndian>
#include <QTemporaryDir>
#include <QTest>

#include "core/coverart.h"
#include "fixtures.h"

class TestCoverArt : public QObject
{
    Q_OBJECT

private slots:
    void folderCoverNames()
    {
        QTemporaryDir dir;
        auto touch = [&](const char *n) {
            QFile f(dir.filePath(QString::fromLatin1(n)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        };
        QVERIFY(CoverArt::findFolderCover(dir.path()).isEmpty());
        touch("Folder.JPG");
        QCOMPARE(QFileInfo(CoverArt::findFolderCover(dir.path())).fileName(), QStringLiteral("Folder.JPG"));
        touch("cover.png");             // "cover" tem prioridade sobre "folder"
        QCOMPARE(QFileInfo(CoverArt::findFolderCover(dir.path())).fileName(), QStringLiteral("cover.png"));
        touch("notas.txt");
        touch("cover.gif");             // formato não usado
        QCOMPARE(QFileInfo(CoverArt::findFolderCover(dir.path())).fileName(), QStringLiteral("cover.png"));
    }

    void corruptedAndHugeImagesAreRejected()
    {
        QTemporaryDir dir;
        const QString bad = Fixtures::writeGarbage(dir.filePath(QStringLiteral("cover.jpg")), 2048);
        QVERIFY(CoverArt::decodeFile(bad, 256).isNull());
        QVERIFY(CoverArt::decode(QByteArray("\x89PNG\r\n\x1a\n lixo", 16), 256).isNull());

        // Um PNG pequeno no disco que declara 50000×50000 px (bomba de descompressão)
        QImage tiny(4, 4, QImage::Format_RGB32);
        tiny.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        tiny.save(&buf, "PNG");
        // IHDR: largura e altura nos bytes 16..23
        const quint32 big = qToBigEndian<quint32>(50000);
        memcpy(png.data() + 16, &big, 4);
        memcpy(png.data() + 20, &big, 4);
        QElapsedTimer t;
        t.start();
        QVERIFY(CoverArt::decode(png, 256).isNull());
        QVERIFY(t.elapsed() < 2000);
    }

    void scaledDecode()
    {
        QTemporaryDir dir;
        const QString f = Fixtures::makeCoverPng(dir.filePath(QStringLiteral("big.png")), 2000, 1500);
        const QImage img = CoverArt::decodeFile(f, 256);
        QCOMPARE(img.width(), 256);
        QCOMPARE(img.height(), 192);
    }

    void cacheAndTint()
    {
        REQUIRE_FFMPEG();
        QTemporaryDir dir;
        const QString cover = Fixtures::makeCoverPng(dir.filePath(QStringLiteral("capa.png")), 800, 800);
        const QString mp3 = dir.filePath(QStringLiteral("musica.mp3"));
        QVERIFY(Fixtures::mp3WithCover(mp3, cover, 1.0));
        const QString wav = dir.filePath(QStringLiteral("sem capa/x.wav"));
        QDir().mkpath(QFileInfo(wav).absolutePath());
        QVERIFY(Fixtures::simpleAudio(wav, {QStringLiteral("-c:a"), QStringLiteral("pcm_s16le")}, 0.5));

        CoverArt::Cache cache(dir.filePath(QStringLiteral("cache")));
        const QString t256 = cache.thumbnail(mp3, 200);          // arredonda para 256
        QVERIFY(t256.endsWith(QStringLiteral("-256.jpg")));
        QImage img(t256);
        QCOMPARE(img.width(), 256);
        QCOMPARE(cache.thumbnail(mp3, 256), t256);               // segunda vez: do cache
        const QString t64 = cache.thumbnail(mp3, 50);
        QVERIFY(t64.endsWith(QStringLiteral("-64.jpg")));
        QVERIFY(cache.thumbnail(wav, 128).isEmpty());            // sem capa
        QVERIFY(cache.thumbnail(wav, 128).isEmpty());            // lembrado (arquivo .none)

        // Capa da pasta quando não há capa embutida
        Fixtures::makeCoverPng(QFileInfo(wav).absolutePath() + QStringLiteral("/folder.png"));
        CoverArt::Cache cache2(dir.filePath(QStringLiteral("cache2")));
        QVERIFY(!cache2.thumbnail(wav, 128).isEmpty());

        const QColor c = CoverArt::tint(img);
        QVERIFY(c.isValid());
        QVERIFY(c.hslHue() > 200 && c.hslHue() < 290);           // azul/violeta da capa de teste
        QImage gray(32, 32, QImage::Format_RGB32);
        gray.fill(QColor(128, 128, 128));
        QVERIFY(!CoverArt::tint(gray).isValid());                // cinza: sem tom

        QVERIFY(cache.clear() >= 3);
        QVERIFY(cache.thumbnail(mp3, 64).endsWith(QStringLiteral(".jpg")));
    }
};

QTEST_GUILESS_MAIN(TestCoverArt)
#include "tst_coverart.moc"
