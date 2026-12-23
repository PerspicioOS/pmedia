// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QTest>

#include "core/equalizer.h"
#include "fixtures.h"

class TestEqualizer : public QObject
{
    Q_OBJECT

private slots:
    void offByDefaultMeansNoFilter()
    {
        Equalizer::Settings s;
        QVERIFY(Equalizer::filterChain(s).isEmpty());       // som original, sem processamento
        s.enabled = true;                                    // ligado, mas plano
        QVERIFY(Equalizer::filterChain(s).isEmpty());
    }

    void bandsAndHeadroom()
    {
        Equalizer::Settings s;
        s.enabled = true;
        s.gains = {6, 0, 0, 0, 0, 0, 0, 0, 0, -3};
        const QString af = Equalizer::filterChain(s);
        QVERIFY(af.startsWith(QStringLiteral("lavfi=[")));
        QVERIFY(af.contains(QStringLiteral("equalizer=f=31:t=o:w=1:g=6.00")));
        QVERIFY(af.contains(QStringLiteral("equalizer=f=16000:t=o:w=1:g=-3.00")));
        QVERIFY(!af.contains(QStringLiteral("f=1000")));    // banda em 0 dB não entra
        // O maior reforço (+6) é compensado na entrada: não satura
        QVERIFY(af.contains(QStringLiteral("volume=volume=-6.00dB")));
        QVERIFY(!af.contains(QStringLiteral("alimiter")));
        QCOMPARE(Equalizer::headroom(s.gains, 0), -6.0);
    }

    void positivePreampGetsLimiter()
    {
        Equalizer::Settings s;
        s.enabled = true;
        s.preamp = 3;
        const QString af = Equalizer::filterChain(s);
        QVERIFY(af.contains(QStringLiteral("volume=volume=3.00dB")));
        QVERIFY(af.contains(QStringLiteral("alimiter=limit=0.98:level=0")));
    }

    void clampAndParse()
    {
        const Equalizer::Gains g = Equalizer::gainsFromString(QStringLiteral("20,-30,1.5,x,0,0,0,0,0,0"));
        QCOMPARE(g[0], 12.0);
        QCOMPARE(g[1], -12.0);
        QCOMPARE(g[2], 1.5);
        QCOMPARE(g[3], 0.0);
        QCOMPARE(Equalizer::gainsFromString(Equalizer::gainsToString(g)), g);
    }

    void normalizeOnly()
    {
        Equalizer::Settings s;
        s.normalize = true;
        QCOMPARE(Equalizer::filterChain(s), QStringLiteral("lavfi=[dynaudnorm=f=500:g=31:p=0.9:m=8]"));
    }

    void presets()
    {
        QVERIFY(Equalizer::presets().size() >= 10);
        QVERIFY(Equalizer::findPreset(QStringLiteral("flat")));
        for (const Equalizer::Preset &p : Equalizer::presets())
            for (double v : p.gains)
                QVERIFY(v >= Equalizer::kMinGain && v <= Equalizer::kMaxGain);
        QCOMPARE(Equalizer::bandLabel(0), QStringLiteral("31"));
        QCOMPARE(Equalizer::bandLabel(5), QStringLiteral("1k"));
        QCOMPARE(Equalizer::bandLabel(9), QStringLiteral("16k"));
    }

    void decimalSeparatorIndependentOfLocale()
    {
        QLocale::setDefault(QLocale(QLocale::Portuguese, QLocale::Brazil));
        Equalizer::Settings s;
        s.enabled = true;
        s.gains = {1.5, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        QVERIFY(Equalizer::filterChain(s).contains(QStringLiteral("g=1.50")));
    }
};

QTEST_GUILESS_MAIN(TestEqualizer)
#include "tst_equalizer.moc"
