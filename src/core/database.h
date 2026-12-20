// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QSqlDatabase>
#include <QString>

// Conexões SQLite (Qt SQL, driver QSQLITE). Cada thread usa a sua conexão; o modo WAL deixa a
// interface ler enquanto a indexação grava em segundo plano.
//
// Arquivos (padrões XDG):
//   ~/.local/share/audire/library.db   índice da biblioteca, favoritos, listas de reprodução
//   ~/.local/state/audire/state.db     posições de retomada e arquivos recentes
// Apagar esses arquivos nunca apaga músicas ou vídeos: eles só guardam referências.
namespace Database {

QString defaultLibraryFile();
QString defaultStateFile();

// Abre (ou reaproveita) a conexão com este nome. Cria as tabelas se preciso.
// kind: "library" ou "state"
QSqlDatabase open(const QString &connectionName, const QString &file, const QString &kind);
void close(const QString &connectionName);

// Texto de busca: minúsculas, sem acentos ("Canção" -> "cancao")
QString searchKey(const QString &text);

// Chave de ordenação: sem artigos iniciais comuns ("The Beatles" -> "beatles")
QString sortKey(const QString &text);

// Texto para gravar: o Qt grava uma QString nula como NULL, e as colunas de texto são NOT NULL
inline QString text(const QString &s) { return s.isNull() ? QStringLiteral("") : s; }

constexpr int kLibrarySchemaVersion = 1;
constexpr int kStateSchemaVersion = 1;

}   // namespace Database
