// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QList>
#include <QString>

// Leitura e gravação de listas de reprodução M3U, M3U8 e PLS.
//
// As listas são conteúdo NÃO CONFIÁVEL (podem vir de qualquer lugar):
//  - só entram arquivos locais. Endereços de rede (http://, rtsp://, …) e esquemas especiais
//    do motor (edl://, av://, lavf://, memory://…) são descartados e contados em "skipped";
//  - caminhos relativos são resolvidos a partir da pasta da lista;
//  - o arquivo é lido com limite de tamanho (10 MB) e de entradas (100 000);
//  - nada da lista é passado ao motor como opção: só caminhos de arquivo.
// Remover uma entrada de uma lista nunca apaga o arquivo do computador.
struct PlaylistEntry
{
    QString path;               // absoluto
    QString title;              // do #EXTINF ou TitleN= (pode ficar vazio)
    qint64 durationMs = -1;
};

struct PlaylistReadResult
{
    QList<PlaylistEntry> entries;
    int skipped = 0;            // entradas ignoradas (rede, esquema não permitido, linha inválida)
    QString error;              // vazio se deu certo
};

namespace PlaylistIO {

enum class Format { M3U, M3U8, PLS };

PlaylistReadResult read(const QString &file);
PlaylistReadResult parse(const QByteArray &data, const QString &baseDir, bool forceUtf8, bool pls);

// relative = gravar caminhos relativos à pasta da lista quando possível (portabilidade)
bool write(const QString &file, const QList<PlaylistEntry> &entries, Format format, bool relative, QString *error = nullptr);
QByteArray serialize(const QList<PlaylistEntry> &entries, Format format, const QString &baseDir, bool relative);

Format formatForFile(const QString &file);

}   // namespace PlaylistIO
