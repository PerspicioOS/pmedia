// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>
#include <QStringList>

// Tipos de arquivo que o PMedia conhece.
//
// A extensão só serve como FILTRO RÁPIDO (para não abrir todo arquivo de uma pasta) e como
// palpite inicial. Quem decide de verdade se um arquivo é áudio ou vídeo é o conteúdo: o
// MetadataReader abre o arquivo com a libavformat, que identifica o formato pelos bytes, e
// conta as faixas de vídeo reais (uma capa embutida não é vídeo).
namespace MediaFormats {

enum class Kind { Unknown = 0, Audio = 1, Video = 2, Playlist = 3 };

Kind kindFromExtension(const QString &path);
bool isPlaylistFile(const QString &path);
bool isSubtitleFile(const QString &path);
bool looksLikeMedia(const QString &path);           // áudio ou vídeo, pela extensão

const QStringList &audioExtensions();               // sem ponto, minúsculas
const QStringList &videoExtensions();
const QStringList &subtitleExtensions();

// Filtros para os diálogos de abrir arquivo ("*.mp3 *.flac …")
QString audioNameFilter();
QString videoNameFilter();

// Tipos MIME declarados no .desktop (para o Fine e o "Abrir com")
const QStringList &mimeTypes();

}   // namespace MediaFormats
