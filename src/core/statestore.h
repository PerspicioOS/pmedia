// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QList>
#include <QString>
#include <QVariantList>

#include "playqueue.h"

// Histórico local: posições de retomada, arquivos recentes e a fila da última sessão.
// Tudo em ~/.local/state/audire/state.db. Limpar qualquer parte nunca apaga arquivos pessoais.
class StateStore
{
public:
    explicit StateStore(const QString &file = QString());
    ~StateStore();

    struct Resume
    {
        bool valid = false;
        qint64 positionMs = 0;
        qint64 durationMs = 0;
        int aid = -1;           // faixa de áudio escolhida (-1 = automática)
        int sid = -1;           // legenda escolhida (-1 = automática, 0 = desligada)
    };

    // O arquivo é identificado pelo caminho e pelo tamanho: se outro arquivo for salvo com o
    // mesmo nome, a posição antiga não vale para ele.
    Resume resume(const QString &path, qint64 fileSize) const;
    void saveResume(const QString &path, qint64 fileSize, qint64 positionMs, qint64 durationMs, int aid, int sid);
    void forgetResume(const QString &path);
    int clearResume();

    void addRecent(const QString &path, const QString &title, int kind, int limit);
    QVariantList recent(int limit) const;           // [{path, title, kind, openedAt}]
    void removeRecent(const QString &path);
    int clearRecent();

    void saveQueue(const QList<QueueItem> &items, int current, qint64 positionMs);
    QList<QueueItem> loadQueue(int *current, qint64 *positionMs) const;
    void clearQueue();

    QString value(const QString &key) const;
    void setValue(const QString &key, const QString &value);

    QString fileName() const { return m_file; }

private:
    QString m_file;
    QString m_connection;
};
