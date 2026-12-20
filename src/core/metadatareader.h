// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QByteArray>
#include <QString>

#include "mediaformats.h"

// Informações de um arquivo de mídia, lidas sem alterar o arquivo.
struct TrackInfo
{
    bool valid = false;                 // o arquivo abriu e tem pelo menos uma faixa de áudio ou vídeo
    MediaFormats::Kind kind = MediaFormats::Kind::Unknown;   // Audio ou Video (pelo conteúdo)

    QString title;                      // vazio = sem etiqueta (a interface usa o nome do arquivo)
    QString artist;
    QString albumArtist;
    QString album;
    QString genre;
    QString composer;
    int year = 0;
    int trackNumber = 0;
    int discNumber = 0;

    qint64 durationMs = 0;
    int bitrate = 0;                    // bits por segundo (do arquivo inteiro, ou da faixa de áudio)
    int sampleRate = 0;                 // Hz
    int channels = 0;
    int bitsPerSample = 0;              // 0 quando não se aplica (formatos com perdas)
    QString codec;                      // "flac", "mp3", "aac", "h264"…
    QString container;                  // "flac", "mp3", "mov,mp4,m4a…", "matroska,webm"…
    int videoWidth = 0;
    int videoHeight = 0;
    QString videoCodec;
    bool hasEmbeddedCover = false;
};

// Leitura de metadados e capas embutidas pela libavformat (FFmpeg), a mesma biblioteca que a
// libmpv já usa: nenhuma dependência nova. Cobre ID3v1/ID3v2 (MP3, AIFF, WAV), Vorbis Comment
// (FLAC, Ogg, Opus), átomos do MP4/M4A/ALAC, APEv2 (APE, WavPack, Musepack), ASF/WMA e Matroska.
//
// Segurança: o arquivo é tratado como conteúdo NÃO CONFIÁVEL. Só o protocolo "file" é
// permitido (uma lista M3U8 ou HLS dentro do arquivo não consegue abrir endereços de rede), o
// tamanho da sondagem é limitado e nada é gravado. O texto das etiquetas é cortado em 1024
// caracteres.
namespace MetadataReader {

TrackInfo read(const QString &path);

// Capa embutida (bytes da imagem, normalmente JPEG ou PNG). Vazio se não houver.
// Imagens maiores que maxBytes são ignoradas (proteção contra arquivos maliciosos).
QByteArray embeddedCover(const QString &path, qint64 maxBytes = 16 * 1024 * 1024);

// Versão da libavformat em uso ("61.7.100"), para a janela Sobre
QString libraryVersion();

}   // namespace MetadataReader
