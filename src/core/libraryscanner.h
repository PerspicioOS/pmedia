// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QStringList>

#include <atomic>

// Indexação da biblioteca musical. Roda numa thread própria, com prioridade baixa, e nunca
// bloqueia a interface.
//
//  - Só percorre as pastas que o usuário adicionou (nada de examinar o computador inteiro).
//  - Só lê: nenhum arquivo é copiado, movido, renomeado ou alterado.
//  - Incremental: compara data de modificação e tamanho com o índice; só arquivos novos ou
//    alterados são lidos de novo, e os que sumiram saem do índice.
//  - Pastas e arquivos ocultos são ignorados; atalhos (links simbólicos) para pastas não são
//    seguidos, para não entrar em laços nem sair da pasta escolhida.
//  - O formato é confirmado pelo conteúdo: um arquivo .mp3 que na verdade não tem áudio não
//    entra; vídeos dentro das pastas de música também não.
class LibraryScanner : public QObject
{
    Q_OBJECT

public:
    explicit LibraryScanner(const QString &databaseFile, QObject *parent = nullptr);
    ~LibraryScanner() override;

    void cancel() { m_cancel = true; }

public slots:
    // folders: todas as pastas da biblioteca. full = ler de novo todos os arquivos.
    void scan(const QStringList &folders, bool full);

signals:
    void started();
    void progress(int done, int total);
    void batchCommitted();                  // a interface pode atualizar as listas
    void finished(int added, int updated, int removed, bool canceled);

private:
    QString m_dbFile;
    QString m_connection;
    std::atomic_bool m_cancel{false};
};
