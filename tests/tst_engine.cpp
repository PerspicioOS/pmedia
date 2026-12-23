// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QSignalSpy>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>

#include "engine/mpvplayer.h"
#include "fixtures.h"

// Motor de reprodução real (libmpv) sem tela e sem som: vo=null e ao=null.
class TestEngine : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    MpvPlayer *m_p = nullptr;
    QString p(const char *n) const { return m_dir.filePath(QString::fromUtf8(n)); }

    bool waitLoaded(qint64 entry, int ms = 15000)
    {
        QSignalSpy spy(m_p, &MpvPlayer::fileLoaded);
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            for (const auto &args : std::as_const(spy))
                if (args.at(0).toLongLong() == entry)
                    return true;
            spy.wait(200);
        }
        return false;
    }

private slots:
    void initTestCase()
    {
        REQUIRE_FFMPEG();
        MpvPlayer::Options o;
        o.vo = QStringLiteral("null");
        o.ao = QStringLiteral("null");
        o.hwdec = QStringLiteral("no");
        m_p = new MpvPlayer(o, this);
        QVERIFY(m_p->isValid());
        const QString cover = Fixtures::makeCoverPng(p("capa.png"));
        QVERIFY(Fixtures::mp3WithCover(p("a.mp3"), cover, 3.0));
        QVERIFY(Fixtures::flac(p("b.flac"), 1.5, 44100));
        QVERIFY(Fixtures::simpleAudio(p("c.opus"), {QStringLiteral("-c:a"), QStringLiteral("libopus")}, 1.0));
        QVERIFY(Fixtures::mkvMultiTrack(p("multi.mkv"), Fixtures::writeSrt(p("interno.srt"))));
        QVERIFY(Fixtures::video(p("v.mp4"), {QStringLiteral("-c:v"), QStringLiteral("libx264"),
                                             QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                                             QStringLiteral("-c:a"), QStringLiteral("aac")}, 2.0));
        Fixtures::writeSrt(p("v.srt"));            // legenda com o mesmo nome do vídeo
        Fixtures::writeSrt(p("externa.srt"));
        Fixtures::writeGarbage(p("lixo.mp3"));
    }

    void secureDefaults()
    {
        QCOMPARE(m_p->getMpv(QStringLiteral("ytdl")).toBool(), false);
        QCOMPARE(m_p->getMpv(QStringLiteral("load-scripts")).toBool(), false);
        QCOMPARE(m_p->getMpv(QStringLiteral("access-references")).toBool(), false);
        QCOMPARE(m_p->getMpv(QStringLiteral("load-unsafe-playlists")).toBool(), false);
        QCOMPARE(m_p->getMpv(QStringLiteral("input-default-bindings")).toBool(), false);
        QCOMPARE(m_p->getMpv(QStringLiteral("audio-display")).toBool(), false);
        const QString lavf = m_p->getMpv(QStringLiteral("demuxer-lavf-o")).toMap().value(QStringLiteral("protocol_whitelist")).toString();
        QCOMPARE(lavf, QStringLiteral("file,crypto,data"));
        QVERIFY(!m_p->version().isEmpty());
    }

    void audioWithCoverIsNotVideo()
    {
        const qint64 e = m_p->load(p("a.mp3"));
        QVERIFY(e >= 0);
        QVERIFY(waitLoaded(e));
        QTRY_VERIFY(m_p->duration() > 2.8);
        QVERIFY(m_p->duration() < 3.3);
        QCOMPARE(m_p->hasVideo(), false);
        QCOMPARE(m_p->audioTracks().size(), 1);
        QVERIFY(!m_p->idle());
        QTRY_VERIFY(m_p->position() > 0.2);
    }

    void pauseAndSeek()
    {
        m_p->pause();
        QTRY_VERIFY(m_p->paused());
        m_p->seek(2.0);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(m_p->position() - 2.0) < 0.3, 5000);
        m_p->play();
        QTRY_VERIFY(!m_p->paused());
        m_p->seekRelative(-1.0);
        QTRY_VERIFY_WITH_TIMEOUT(m_p->position() < 1.8, 5000);
    }

    void volumeMuteSpeed()
    {
        m_p->setVolume(40);
        QTRY_COMPARE(m_p->volume(), 40.0);
        m_p->setVolume(500);
        QTRY_COMPARE(m_p->volume(), 100.0);
        m_p->setMuted(true);
        QTRY_VERIFY(m_p->muted());
        m_p->setMuted(false);
        m_p->setSpeed(2.0);
        QTRY_COMPARE(m_p->speed(), 2.0);
        m_p->setSpeed(1.0);
    }

    void videoTracksAndSubtitles()
    {
        const qint64 e = m_p->load(p("multi.mkv"));
        QVERIFY(waitLoaded(e));
        QTRY_VERIFY(m_p->hasVideo());
        QCOMPARE(m_p->audioTracks().size(), 2);
        QCOMPARE(m_p->audioTracks().at(0).toMap().value(QStringLiteral("lang")).toString(), QStringLiteral("por"));
        QCOMPARE(m_p->audioTracks().at(1).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Comentário"));
        QCOMPARE(m_p->subtitleTracks().size(), 1);
        m_p->setAudioTrack(2);
        QTRY_COMPARE(m_p->audioTrack(), 2);
        m_p->setSubtitleTrack(1);
        QTRY_COMPARE(m_p->subtitleTrack(), 1);
        m_p->setSubtitleTrack(0);
        QTRY_COMPARE(m_p->subtitleTrack(), 0);
        QVERIFY(m_p->addSubtitle(p("externa.srt")));
        QTRY_COMPARE(m_p->subtitleTracks().size(), 2);
        QVERIFY(m_p->subtitleTracks().at(1).toMap().value(QStringLiteral("external")).toBool());
        m_p->setMpv(QStringLiteral("sub-delay"), 0.5);
        QCOMPARE(m_p->getMpv(QStringLiteral("sub-delay")).toDouble(), 0.5);
        m_p->setMpv(QStringLiteral("sub-delay"), 0.0);
    }

    void engineDoesNotOpenSideFilesByItself()
    {
        // Com access-references=no o motor não abre arquivos vizinhos sozinho; a legenda com o
        // mesmo nome do vídeo é procurada pelo Audire (veja tst_controller)
        const qint64 e = m_p->load(p("v.mp4"));
        QVERIFY(waitLoaded(e));
        QTest::qWait(300);
        QCOMPARE(m_p->subtitleTracks().size(), 0);
    }

    void perFileOptions()
    {
        const qint64 e = m_p->load(p("a.mp3"), {{QStringLiteral("start"), 1.5}, {QStringLiteral("pause"), true}});
        QVERIFY(waitLoaded(e));
        QTRY_VERIFY(m_p->paused());
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(m_p->position() - 1.5) < 0.3, 5000);
        m_p->play();
    }

    void gaplessTransition()
    {
        QSignalSpy started(m_p, &MpvPlayer::fileStarted);
        QSignalSpy ended(m_p, &MpvPlayer::fileEnded);
        const qint64 first = m_p->load(p("b.flac"));
        QVERIFY(waitLoaded(first));
        const qint64 second = m_p->appendNext(p("c.opus"));
        QVERIFY(second >= 0 && second != first);
        // O motor passa sozinho para o engatilhado, sem nova chamada a load()
        QTRY_VERIFY_WITH_TIMEOUT([&] {
            for (const auto &a : std::as_const(started))
                if (a.at(0).toLongLong() == second) return true;
            return false;
        }(), 10000);
        bool firstEof = false;
        for (const auto &a : std::as_const(ended))
            if (a.at(0).toLongLong() == first && a.at(1).toString() == QStringLiteral("eof"))
                firstEof = true;
        QVERIFY(firstEof);
        QCOMPARE(m_p->currentEntryId(), second);
    }

    void clearNextRemovesQueued()
    {
        const qint64 first = m_p->load(p("b.flac"));
        QVERIFY(waitLoaded(first));
        m_p->appendNext(p("c.opus"));
        QCOMPARE(m_p->getMpv(QStringLiteral("playlist-count")).toInt(), 2);
        m_p->clearNext();
        QCOMPARE(m_p->getMpv(QStringLiteral("playlist-count")).toInt(), 1);
    }

    void corruptedFileReportsError()
    {
        QSignalSpy ended(m_p, &MpvPlayer::fileEnded);
        const qint64 e = m_p->load(p("lixo.mp3"));
        QTRY_VERIFY_WITH_TIMEOUT([&] {
            for (const auto &a : std::as_const(ended))
                if (a.at(0).toLongLong() == e) return a.at(1).toString() == QStringLiteral("error");
            return false;
        }(), 10000);
    }

    void noNetworkFromLocalContent()
    {
        // Um "mp3" que na verdade é uma lista M3U apontando para um servidor: o motor não pode
        // se conectar (nem a uma porta local)
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        bool connected = false;
        connect(&server, &QTcpServer::newConnection, this, [&] { connected = true; });
        QFile f(p("falso.mp3"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("#EXTM3U\nhttp://127.0.0.1:%1/musica.mp3\n").arg(server.serverPort()).toUtf8());
        f.close();
        QFile hls(p("falso.m3u8"));
        QVERIFY(hls.open(QIODevice::WriteOnly));
        hls.write(QStringLiteral("#EXTM3U\n#EXT-X-TARGETDURATION:10\n#EXTINF:10,\nhttp://127.0.0.1:%1/seg.ts\n#EXT-X-ENDLIST\n")
                      .arg(server.serverPort()).toUtf8());
        hls.close();
        m_p->load(p("falso.mp3"));
        QTest::qWait(1500);
        m_p->load(p("falso.m3u8"));
        QTest::qWait(1500);
        QVERIFY2(!connected, "o motor tentou abrir um endereço de rede vindo de um arquivo local");
        m_p->stop();
        QTRY_VERIFY(m_p->idle());
    }

    void audioFilterChain()
    {
        QVERIFY(m_p->setMpv(QStringLiteral("af"), QStringLiteral("lavfi=[volume=volume=-6.00dB,equalizer=f=31:t=o:w=1:g=6.00]")));
        const qint64 e = m_p->load(p("b.flac"));
        QVERIFY(waitLoaded(e));
        QTRY_VERIFY(m_p->position() > 0.2);       // toca com o equalizador sem erro
        QVERIFY(m_p->setMpv(QStringLiteral("af"), QString()));
        m_p->stop();
    }
};

QTEST_GUILESS_MAIN(TestEngine)
#include "tst_engine.moc"
