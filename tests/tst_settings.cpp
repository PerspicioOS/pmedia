// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "app/settings.h"
#include "fixtures.h"

class TestSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultsAreNeutral()
    {
        QTemporaryDir dir;
        Settings s(dir.filePath(QStringLiteral("a.conf")));
        // Nenhum efeito de áudio ligado de fábrica
        QCOMPARE(s.eqEnabled(), false);
        QCOMPARE(s.normalize(), false);
        QCOMPARE(s.replayGain(), QStringLiteral("no"));
        QCOMPARE(s.gapless(), true);
        QCOMPARE(s.hwdec(), QStringLiteral("auto"));
        QCOMPARE(s.theme(), QStringLiteral("system"));
        QCOMPARE(s.resumeMode(), QStringLiteral("ask"));
        QCOMPARE(s.resumeSongs(), false);
        QCOMPARE(s.closeBehavior(), QStringLiteral("quit"));
        QVERIFY(s.screenshotFolder().endsWith(QStringLiteral("/PMedia")));
    }

    void validation()
    {
        QTemporaryDir dir;
        Settings s(dir.filePath(QStringLiteral("a.conf")));
        QSignalSpy spy(&s, &Settings::changed);
        s.setOpacity(10);
        QCOMPARE(s.opacity(), Settings::kMinOpacity);       // o vidro nunca abaixo de 74%
        s.setTheme(QStringLiteral("roxo"));
        QCOMPARE(s.theme(), QStringLiteral("system"));
        s.setSubtitleColor(QStringLiteral("não é cor"));
        QCOMPARE(s.subtitleColor(), QStringLiteral("#FFFFFF"));
        s.setSubtitleColor(QStringLiteral("#ffcc00"));
        QCOMPARE(s.subtitleColor(), QStringLiteral("#FFCC00"));
        s.setEqPreamp(99);
        QCOMPARE(s.eqPreamp(), 12.0);
        s.setDefaultSpeed(10);
        QCOMPARE(s.defaultSpeed(), 4.0);
        s.setScreenshotFolder(QStringLiteral("relativo/x"));
        QVERIFY(QDir::isAbsolutePath(s.screenshotFolder()));
        QVERIFY(spy.count() > 0);
        const int before = spy.count();
        s.setOpacity(Settings::kMinOpacity);                // mesmo valor: sem aviso
        QCOMPARE(spy.count(), before);
    }

    void persistsAndResets()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("a.conf"));
        {
            Settings s(file);
            s.setEqEnabled(true);
            s.setEqGains(QStringLiteral("1,2,3,4,5,6,7,8,9,10"));
            s.setHwdec(QStringLiteral("software"));
        }
        Settings s(file);
        QCOMPARE(s.eqEnabled(), true);
        QCOMPARE(s.hwdec(), QStringLiteral("software"));
        s.resetCategory(QStringLiteral("equalizer"));
        QCOMPARE(s.eqEnabled(), false);
        QCOMPARE(s.hwdec(), QStringLiteral("software"));     // outras categorias ficam
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
