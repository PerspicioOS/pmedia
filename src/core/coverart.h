// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QColor>
#include <QImage>
#include <QString>

// Capas de álbum: só fontes LOCAIS, nada de internet.
//   1. capa embutida no arquivo (ID3 APIC, FLAC PICTURE, MP4 covr…)
//   2. imagem na pasta do álbum: cover, folder, front, album, albumart… (.jpg, .jpeg, .png, .webp)
//
// As miniaturas ficam em cache em ~/.cache/pmedia/covers ($XDG_CACHE_HOME respeitado), em JPEG,
// em tamanhos fixos. Assim uma grade com mil álbuns não decodifica mil imagens grandes.
// Imagens corrompidas, enormes ou com dimensões absurdas são recusadas sem travar.
namespace CoverArt {

// Imagem de capa na pasta (vazio se não houver)
QString findFolderCover(const QString &directory);

// Decodifica com limites de segurança, já reduzida para caber em maxSide × maxSide
QImage decode(const QByteArray &bytes, int maxSide);
QImage decodeFile(const QString &file, int maxSide);

// Capa do arquivo de mídia (embutida ou da pasta), reduzida. Imagem nula se não houver.
QImage load(const QString &mediaPath, int maxSide);

// Tamanhos guardados em cache (o pedido é arredondado para cima)
int cacheBucket(int requested);

class Cache
{
public:
    // dir vazio = ~/.cache/pmedia/covers
    explicit Cache(const QString &dir = QString());

    QString directory() const { return m_dir; }

    // Caminho de uma miniatura pronta (cria se preciso). Vazio se o arquivo não tem capa.
    // Seguro para chamar de várias threads.
    QString thumbnail(const QString &mediaPath, int requestedSize);

    // Apaga todas as miniaturas. Devolve quantos arquivos foram apagados.
    int clear();
    qint64 sizeOnDisk() const;

private:
    QString keyFor(const QString &mediaPath) const;
    QString m_dir;
};

// Tom de cor discreto derivado da capa, calculado aqui mesmo (sem serviços externos). Cor
// inválida se a imagem for quase cinza (aí a interface fica com o fundo normal do tema).
QColor tint(const QImage &image);

}   // namespace CoverArt
