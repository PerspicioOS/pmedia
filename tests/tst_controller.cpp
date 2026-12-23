// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "app/library.h"
#include "app/playbackcontroller.h"
#include "app/settings.h"
#include "core/playlistio.h"
#include "core/statestore.h"
#include "fixtures.h"

// Controlador de reprodução com o motor real (sem tela e sem som): fila mista de áudio e vídeo,
// transições automáticas, erros, retomada, pastas, listas e preferências de som.
class TestController : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    Settings *m_settings = nullptr;
    StateStore *m_state = nullptr;
    Library *m_lib = nullptr;
    MpvPlayer *m_engine = nullptr;
    PlaybackController *m_c = nullptr;

    QString p(const char *n) const { return m_dir.filePath(QString::fromUtf8(n)); }

    void reset()
    {
        m_c->stop();
        QTRY_VERIFY(m_engine->idle());
        m_c->clearQueue();
        m_c->queue()->setRepeatMode(PlayQueue::RepeatOff);
        m_c->queue()->setShuffle(false);
    }

private slots:
    void initTestCase()
    {
        REQUIRE_FFMPEG();
        m_settings = new Settings(p("pmedia.conf"), this);
        m_state = new StateStore(p("state.db"));
        m_lib = new Library(p("library.db"), this);
        MpvPlayer::Options o;
        o.vo = QStringLiteral("null");
        o.ao = QStringLiteral("null");
        o.hwdec = QStringLiteral("no");
        m_engine = new MpvPlayer(o, this);
        m_c = new PlaybackController(m_engine, m_state, this);

        QVERIFY(Fixtures::simpleAudio(p("a1.flac"), {QStringLiteral("-c:a"), QStringLiteral("flac")}, 1.0,
                                      Fixtures::meta({{"title", "Primeira"}})));
        QVERIFY(Fixtures::video(p("v1.mp4"), {QStringLiteral("-c:v"), QStringLiteral("libx264"),
                                              QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                                              QStringLiteral("-c:a"), QStringLiteral("aac")}, 1.2));
        QVERIFY(Fixtures::simpleAudio(p("a2.opus"), {QStringLiteral("-c:a"), QStringLiteral("libopus")}, 1.0));
        Fixtures::writeGarbage(p("ruim.mp3"));
        QVERIFY(Fixtures::simpleAudio(p("longo.mp3"), {QStringLiteral("-c:a"), QStringLiteral("libmp3lame"),
                                                       QStringLiteral("-b:a"), QStringLiteral("32k")}, 40.0));
        QDir().mkpath(p("pasta"));
        for (const char *n : {"2.ogg", "10.ogg", "1.ogg"})
            QVERIFY(Fixtures::simpleAudio(m_dir.filePath(QStringLiteral("pasta/") + QString::fromLatin1(n)),
                                          {QStringLiteral("-c:a"), QStringLiteral("libvorbis")}, 0.5));
    }

    void init()
    {
        // Cada teste começa com a fila vazia e o motor parado, mesmo se o anterior falhou
        if (m_c)
            reset();
    }

    void cleanupTestCase()
    {
        delete m_c;
        delete m_engine;
        delete m_lib;
        delete m_state;
    }

    void mixedQueueSwitchesModes()
    {
        QStringList modes;
        connect(m_c, &PlaybackController::modeChanged, this, [&] { modes << m_c->mode(); });
        QSignalSpy end(m_c, &PlaybackController::reachedEnd);
        QCOMPARE(m_c->open({p("a1.flac"), p("v1.mp4"), p("a2.opus")}, true), 3);
        QCOMPARE(m_c->mode(), QStringLiteral("audio"));
        QVERIFY(end.wait(20000));
        QTRY_COMPARE(m_c->mode(), QStringLiteral("none"));
        // áudio -> vídeo -> áudio, e volta ao estado inicial no fim da fila (sem piscar)
        QStringList seen;
        for (const QString &m : std::as_const(modes))
            seen << m;
        QVERIFY2(seen == (QStringList{QStringLiteral("audio"), QStringLiteral("video"), QStringLiteral("audio"), QStringLiteral("none")}),
                 qPrintable(seen.join(QLatin1Char(','))));
        QTRY_COMPARE(m_c->mode(), QStringLiteral("none"));
        QCOMPARE(m_c->queue()->count(), 3);       // a fila continua guardada
        disconnect(m_c, &PlaybackController::modeChanged, this, nullptr);
        reset();
    }

    void titlesFromMetadata()
    {
        m_c->enqueue({p("a1.flac")});
        QTRY_COMPARE(m_c->queue()->get(0).value(QStringLiteral("title")).toString(), QStringLiteral("Primeira"));
        reset();
    }

    void nextPreviousStop()
    {
        m_c->open({p("a1.flac"), p("a2.opus"), p("pasta/1.ogg")}, true);
        QTRY_VERIFY(m_c->playing());
        m_c->next();
        QTRY_COMPARE(m_c->queue()->currentIndex(), 1);
        m_c->previous();
        QTRY_COMPARE(m_c->queue()->currentIndex(), 0);
        m_c->playIndex(2);
        QTRY_COMPARE(m_c->queue()->currentIndex(), 2);
        m_c->stop();
        QTRY_VERIFY(!m_c->active());
        QCOMPARE(m_c->mode(), QStringLiteral("none"));
        m_c->togglePlay();                         // continua de onde a fila parou
        QTRY_VERIFY(m_c->playing());
        QCOMPARE(m_c->queue()->currentIndex(), 2);
        reset();
    }

    void repeatOne()
    {
        m_c->open({p("a2.opus")}, true);
        m_c->queue()->setRepeatMode(PlayQueue::RepeatOne);
        QSignalSpy end(m_c, &PlaybackController::reachedEnd);
        QTest::qWait(2600);
        QCOMPARE(end.count(), 0);
        QVERIFY(m_c->active());
        reset();
    }

    void errorIsSkipped()
    {
        QSignalSpy notes(m_c, &PlaybackController::notify);
        m_c->open({p("a1.flac"), p("ruim.mp3"), p("a2.opus")}, true);
        QTRY_VERIFY_WITH_TIMEOUT(m_c->queue()->currentIndex() == 2, 15000);
        bool reported = false;
        for (const auto &n : std::as_const(notes))
            if (n.at(0).toString().contains(QStringLiteral("ruim.mp3")))
                reported = true;
        QVERIFY(reported);
        reset();
    }

    void allBrokenDoesNotLoopForever()
    {
        m_c->open({p("ruim.mp3"), p("ruim.mp3")}, true);
        QTest::qWait(3000);
        QVERIFY(!m_c->active());
        reset();
    }

    void fileRemovedWhilePlaying()
    {
        QFile::copy(p("a1.flac"), p("temporario.flac"));
        m_c->open({p("temporario.flac"), p("a2.opus")}, true);
        QTRY_VERIFY(m_c->playing());
        QVERIFY(QFile::remove(p("temporario.flac")));
        QTRY_VERIFY_WITH_TIMEOUT(m_c->queue()->currentIndex() == 1, 10000);
        reset();
    }

    void folderInNaturalOrder()
    {
        QCOMPARE(m_c->enqueue({p("pasta")}), 3);
        QCOMPARE(QFileInfo(m_c->queue()->get(0).value(QStringLiteral("path")).toString()).fileName(), QStringLiteral("1.ogg"));
        QCOMPARE(QFileInfo(m_c->queue()->get(1).value(QStringLiteral("path")).toString()).fileName(), QStringLiteral("2.ogg"));
        QCOMPARE(QFileInfo(m_c->queue()->get(2).value(QStringLiteral("path")).toString()).fileName(), QStringLiteral("10.ogg"));
        reset();
    }

    void playlistFile()
    {
        const QString m3u = p("lista.m3u8");
        QVERIFY(PlaylistIO::write(m3u, {{p("a1.flac"), QString(), -1}, {QStringLiteral("http://rede/x.mp3"), QString(), -1},
                                        {p("a2.opus"), QString(), -1}}, PlaylistIO::Format::M3U8, true));
        QCOMPARE(m_c->enqueue({m3u}), 2);          // o endereço de rede fica de fora
        reset();
    }

    void resumeLongContent()
    {
        m_settings->setResumeSongs(true);
        m_settings->setResumeMode(QStringLiteral("ask"));
        m_c->open({p("longo.mp3")}, true);
        m_c->seek(20.0);                           // pedido antes de o arquivo abrir: fica guardado
        QTRY_VERIFY_WITH_TIMEOUT(m_engine->position() > 19.5, 5000);
        m_c->stop();                               // grava a posição
        QTRY_VERIFY(!m_c->active());
        m_c->clearQueue();

        m_c->open({p("longo.mp3")}, true);
        QTRY_VERIFY(!m_c->resumeOffer().isEmpty());
        QVERIFY(qAbs(m_c->resumeOffer().value(QStringLiteral("positionMs")).toLongLong() - 20000) < 1500);
        QTRY_VERIFY(m_engine->paused());           // espera a escolha
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(m_engine->position() - 20.0) < 1.5, 5000);
        m_c->acceptResume(false);                  // "Do início"
        QTRY_VERIFY_WITH_TIMEOUT(m_engine->position() < 2.0, 5000);
        QVERIFY(m_c->playing());
        QVERIFY(m_c->resumeOffer().isEmpty());
        // Músicas comuns não retomam sem a preferência
        m_settings->setResumeSongs(false);
        reset();
        m_c->clearResumePositions();
    }

    void equalizerAndReplayGainReachTheEngine()
    {
        m_settings->setEqEnabled(true);
        m_settings->setEqGains(QStringLiteral("3,0,0,0,0,0,0,0,0,0"));
        QTRY_VERIFY(m_engine->getMpv(QStringLiteral("af")).toList().size() > 0
                    || m_engine->getMpv(QStringLiteral("af")).toString().contains(QStringLiteral("equalizer")));
        m_settings->setEqEnabled(false);
        QTRY_VERIFY(m_engine->getMpv(QStringLiteral("af")).toList().isEmpty()
                    && m_engine->getMpv(QStringLiteral("af")).toString().isEmpty());
        m_settings->setReplayGain(QStringLiteral("album"));
        QTRY_COMPARE(m_engine->getMpv(QStringLiteral("replaygain")).toString(), QStringLiteral("album"));
        m_settings->setReplayGain(QStringLiteral("no"));
        m_settings->setHwdec(QStringLiteral("software"));
        // Na libmpv recente "hwdec" é uma lista de métodos
        auto hwdec = [this] {
            const QVariant v = m_engine->getMpv(QStringLiteral("hwdec"));
            return v.typeId() == QMetaType::QVariantList ? v.toStringList().join(QLatin1Char(',')) : v.toString();
        };
        QTRY_COMPARE(hwdec(), QStringLiteral("no"));
        m_settings->setHwdec(QStringLiteral("auto"));
        QTRY_COMPARE(hwdec(), QStringLiteral("auto-safe"));
    }

    void sessionRoundTrip()
    {
        m_c->enqueue({p("a1.flac"), p("a2.opus")});
        m_c->queue()->setCurrentIndex(1);
        m_c->saveSession();
        m_c->clearQueue();
        QCOMPARE(m_c->queue()->count(), 0);
        m_c->restoreSession();
        QCOMPARE(m_c->queue()->count(), 2);
        QCOMPARE(m_c->queue()->currentIndex(), 1);
        QVERIFY(!m_c->active());                   // restaurar não sai tocando
        reset();
    }

    void recentHistory()
    {
        m_c->clearRecent();
        m_c->open({p("a1.flac")}, true);
        QTRY_VERIFY(!m_c->recent().isEmpty());
        QCOMPARE(m_c->recent().first().toMap().value(QStringLiteral("path")).toString(), p("a1.flac"));
        m_settings->setHistory(false);
        QVERIFY(m_c->recent().isEmpty());
        m_settings->setHistory(true);
        QCOMPARE(m_c->clearRecent(), 1);
        reset();
    }

    void sideSubtitleIsFound()
    {
        Fixtures::writeSrt(p("v1.pt-BR.srt"));
        Fixtures::writeSrt(p("v1x.srt"));          // outro nome: não é deste vídeo
        m_c->open({p("v1.mp4")}, true);
        QTRY_COMPARE(m_c->mode(), QStringLiteral("video"));
        QTRY_COMPARE(m_engine->subtitleTracks().size(), 1);
        QTRY_VERIFY(m_engine->subtitleTrack() > 0);
        reset();
    }

    void screenshotOnlyInVideo()
    {
        QVERIFY(m_c->takeScreenshot().contains(QStringLiteral("vídeo")));
    }
};

QTEST_GUILESS_MAIN(TestController)
#include "tst_controller.moc"
