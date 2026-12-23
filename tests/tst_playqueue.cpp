// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QSet>
#include <QSignalSpy>
#include <QTest>

#include "core/playqueue.h"
#include "fixtures.h"

static QList<QueueItem> items(int n, const QString &prefix = QStringLiteral("f"))
{
    QList<QueueItem> list;
    for (int i = 0; i < n; ++i) {
        QueueItem it;
        it.path = QStringLiteral("/m/%1%2.mp3").arg(prefix).arg(i);
        it.title = prefix + QString::number(i);
        it.durationMs = 1000;
        list << it;
    }
    return list;
}

class TestPlayQueue : public QObject
{
    Q_OBJECT

private slots:
    void sequential()
    {
        PlayQueue q;
        q.append(items(3));
        QCOMPARE(q.count(), 3);
        QCOMPARE(q.totalDurationMs(), 3000);
        q.setCurrentIndex(0);
        QCOMPARE(q.nextIndex(true), 1);
        q.setCurrentIndex(2);
        QCOMPARE(q.nextIndex(true), -1);           // fim, sem repetição
        QCOMPARE(q.previousIndex(), 1);
        q.setRepeatMode(PlayQueue::RepeatAll);
        QCOMPARE(q.nextIndex(true), 0);
        q.setRepeatMode(PlayQueue::RepeatOne);
        QCOMPARE(q.nextIndex(true), 2);            // fim natural: repete a faixa
        QCOMPARE(q.nextIndex(false), 0);           // botão "próxima": avança (e a lista volta)
    }

    void insertNextAndCurrentTracking()
    {
        PlayQueue q;
        q.append(items(3));
        q.setCurrentIndex(1);
        const int first = q.insertNext(items(2, QStringLiteral("n")));
        QCOMPARE(first, 2);
        QCOMPARE(q.currentIndex(), 1);
        QCOMPARE(q.at(2)->title, QStringLiteral("n0"));
        QCOMPARE(q.nextIndex(true), 2);
        // Inserir antes do atual desloca o índice atual
        q.insertAt(0, items(1, QStringLiteral("x")));
        QCOMPARE(q.currentIndex(), 2);
        QCOMPARE(q.current()->title, QStringLiteral("f1"));
    }

    void removeAndMove()
    {
        PlayQueue q;
        q.append(items(5));
        q.setCurrentIndex(2);
        QSignalSpy removed(&q, &PlayQueue::currentRemoved);
        q.removeRows({0, 4});
        QCOMPARE(q.count(), 3);
        QCOMPARE(q.currentIndex(), 1);
        QCOMPARE(q.current()->title, QStringLiteral("f2"));
        q.move(1, 2);                               // move o atual para o fim
        QCOMPARE(q.currentIndex(), 2);
        QCOMPARE(q.current()->title, QStringLiteral("f2"));
        q.move(0, 2);                               // outro item passa por cima do atual
        QCOMPARE(q.currentIndex(), 1);
        QCOMPARE(q.current()->title, QStringLiteral("f2"));
        QCOMPARE(removed.count(), 0);
        q.remove(q.currentIndex());
        QCOMPARE(removed.count(), 1);
        QCOMPARE(q.currentIndex(), -1);
        q.clear();
        QCOMPARE(q.count(), 0);
    }

    void uidsAreStable()
    {
        PlayQueue q;
        q.append(items(3));
        const quint64 uid = q.at(1)->uid;
        q.move(1, 0);
        QCOMPARE(q.indexOfUid(uid), 0);
        QVERIFY(q.at(0)->uid != q.at(1)->uid);
    }

    void shuffleVisitsEverythingOnce()
    {
        PlayQueue q;
        q.setRandomSeed(42);
        q.append(items(50));
        q.setCurrentIndex(0);
        q.setShuffle(true);
        QSet<int> seen{0};
        int idx = 0;
        for (int i = 0; i < 49; ++i) {
            idx = q.nextIndex(true);
            QVERIFY(idx >= 0);
            QVERIFY2(!seen.contains(idx), "item repetido antes de tocar todos");
            seen.insert(idx);
            q.setCurrentIndex(idx);
        }
        QCOMPARE(seen.size(), 50);
        QCOMPARE(q.nextIndex(true), -1);            // sem repetição, acaba
        q.setRepeatMode(PlayQueue::RepeatAll);
        QVERIFY(q.nextIndex(true) >= 0);
    }

    void shuffleIsNotIdentity()
    {
        PlayQueue q;
        q.setRandomSeed(7);
        q.append(items(20));
        q.setCurrentIndex(0);
        q.setShuffle(true);
        int sequentialSteps = 0;
        int idx = 0;
        for (int i = 0; i < 19; ++i) {
            const int n = q.nextIndex(true);
            if (n == idx + 1)
                ++sequentialSteps;
            idx = n;
            q.setCurrentIndex(n);
        }
        QVERIFY(sequentialSteps < 10);
    }

    void shufflePreviousWalksBack()
    {
        PlayQueue q;
        q.setRandomSeed(3);
        q.append(items(10));
        q.setCurrentIndex(0);
        q.setShuffle(true);
        QList<int> path{0};
        for (int i = 0; i < 4; ++i) {
            const int n = q.nextIndex(true);
            q.setCurrentIndex(n);
            path << n;
        }
        QCOMPARE(q.previousIndex(), path.at(3));
    }

    void shuffleInsertNextGoesNext()
    {
        PlayQueue q;
        q.setRandomSeed(9);
        q.append(items(10));
        q.setCurrentIndex(0);
        q.setShuffle(true);
        const int row = q.insertNext(items(1, QStringLiteral("agora")));
        QCOMPARE(q.nextIndex(true), row);
    }

    void shuffleAppendedItemsArePlayed()
    {
        PlayQueue q;
        q.setRandomSeed(11);
        q.append(items(5));
        q.setCurrentIndex(0);
        q.setShuffle(true);
        q.append(items(5, QStringLiteral("novo")));
        QSet<int> seen{0};
        for (int i = 0; i < 9; ++i) {
            const int n = q.nextIndex(true);
            QVERIFY(n >= 0);
            seen.insert(n);
            q.setCurrentIndex(n);
        }
        QCOMPARE(seen.size(), 10);
    }

    void modelRoles()
    {
        PlayQueue q;
        q.append(items(2));
        q.setCurrentIndex(1);
        const QHash<int, QByteArray> roles = q.roleNames();
        QVERIFY(roles.values().contains("isCurrent"));
        QCOMPARE(q.data(q.index(1), PlayQueue::CurrentRole).toBool(), true);
        QCOMPARE(q.data(q.index(0), PlayQueue::TitleRole).toString(), QStringLiteral("f0"));
        q.updateItem(q.at(0)->uid, QStringLiteral("Novo título"), QStringLiteral("A"), QStringLiteral("B"), 5000, 1);
        QCOMPARE(q.get(0).value(QStringLiteral("title")).toString(), QStringLiteral("Novo título"));
        QCOMPARE(q.totalDurationMs(), 6000);
    }
};

QTEST_GUILESS_MAIN(TestPlayQueue)
#include "tst_playqueue.moc"
