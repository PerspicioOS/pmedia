// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QTemporaryDir>
#include <QTest>

#include "core/statestore.h"
#include "fixtures.h"

class TestStateStore : public QObject
{
    Q_OBJECT

private slots:
    void resume()
    {
        QTemporaryDir dir;
        StateStore s(dir.filePath(QStringLiteral("state.db")));
        QVERIFY(!s.resume(QStringLiteral("/f.mkv"), 100).valid);
        s.saveResume(QStringLiteral("/f.mkv"), 100, 125000, 5400000, 2, 0);
        const StateStore::Resume r = s.resume(QStringLiteral("/f.mkv"), 100);
        QVERIFY(r.valid);
        QCOMPARE(r.positionMs, 125000);
        QCOMPARE(r.durationMs, 5400000);
        QCOMPARE(r.aid, 2);
        QCOMPARE(r.sid, 0);
        // Outro arquivo com o mesmo nome (tamanho diferente): a posição não vale
        QVERIFY(!s.resume(QStringLiteral("/f.mkv"), 101).valid);
        s.forgetResume(QStringLiteral("/f.mkv"));
        QVERIFY(!s.resume(QStringLiteral("/f.mkv"), 100).valid);
        s.saveResume(QStringLiteral("/a"), 1, 1, 1, -1, -1);
        s.saveResume(QStringLiteral("/b"), 1, 1, 1, -1, -1);
        QCOMPARE(s.clearResume(), 2);
    }

    void recentWithLimit()
    {
        QTemporaryDir dir;
        StateStore s(dir.filePath(QStringLiteral("state.db")));
        for (int i = 0; i < 10; ++i) {
            s.addRecent(QStringLiteral("/f%1").arg(i), QStringLiteral("F%1").arg(i), 1, 5);
            QTest::qWait(2);
        }
        const QVariantList r = s.recent(100);
        QCOMPARE(r.size(), 5);
        QCOMPARE(r.first().toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/f9"));
        s.addRecent(QStringLiteral("/f5"), QStringLiteral("F5"), 1, 5);      // reabrir sobe para o topo
        QCOMPARE(s.recent(1).first().toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/f5"));
        s.removeRecent(QStringLiteral("/f5"));
        QCOMPARE(s.recent(100).size(), 4);
        QCOMPARE(s.clearRecent(), 4);
        s.addRecent(QStringLiteral("/x"), QString(), 1, 0);                   // limite 0 = não guardar
        QCOMPARE(s.recent(10).size(), 0);
    }

    void savedQueue()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("state.db"));
        {
            StateStore s(file);
            QList<QueueItem> items;
            for (int i = 0; i < 3; ++i) {
                QueueItem it;
                it.path = QStringLiteral("/m/%1.flac").arg(i);
                it.title = QStringLiteral("Título %1").arg(i);
                it.kind = i == 2 ? 2 : 1;
                items << it;
            }
            s.saveQueue(items, 1, 42000);
        }
        StateStore s(file);         // reabrir: sobreviveu
        int current = -1;
        qint64 pos = 0;
        const QList<QueueItem> back = s.loadQueue(&current, &pos);
        QCOMPARE(back.size(), 3);
        QCOMPARE(current, 1);
        QCOMPARE(pos, 42000);
        QCOMPARE(back.at(2).kind, 2);
        QCOMPARE(back.at(0).title, QStringLiteral("Título 0"));
        s.clearQueue();
        QCOMPARE(s.loadQueue(nullptr, nullptr).size(), 0);
    }

    void filePermissions()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("state.db"));
        StateStore s(file);
        const QFileDevice::Permissions p = QFile::permissions(file);
        QVERIFY(!(p & QFileDevice::ReadOther));
        QVERIFY(!(p & QFileDevice::ReadGroup));
    }
};

QTEST_GUILESS_MAIN(TestStateStore)
#include "tst_statestore.moc"
