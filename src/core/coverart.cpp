// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "coverart.h"

#include "metadatareader.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QSaveFile>
#include <QStandardPaths>

#include <cmath>

namespace CoverArt {

namespace {

constexpr int kMaxDimension = 12000;                  // acima disso a imagem é recusada
constexpr qint64 kMaxFolderImageBytes = 40 * 1024 * 1024;
const int kBuckets[] = {64, 128, 256, 512};

QImage decodeFrom(QImageReader &reader, int maxSide)
{
    reader.setAutoTransform(true);
    reader.setAllocationLimit(256);                   // MB; o Qt recusa imagens maiores
    const QSize size = reader.size();
    if (size.isValid()) {
        if (size.width() > kMaxDimension || size.height() > kMaxDimension
            || size.width() <= 0 || size.height() <= 0)
            return {};
        if (maxSide > 0 && (size.width() > maxSide || size.height() > maxSide))
            reader.setScaledSize(size.scaled(maxSide, maxSide, Qt::KeepAspectRatio));
    }
    QImage img;
    if (!reader.read(&img))
        return {};
    if (maxSide > 0 && (img.width() > maxSide || img.height() > maxSide))
        img = img.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img;
}

}   // namespace

QString findFolderCover(const QString &directory)
{
    static const char *const names[] = {"cover", "folder", "front", "album", "albumart",
                                        "albumartsmall", "thumb", "art"};
    static const char *const exts[] = {"jpg", "jpeg", "png", "webp"};
    QDir dir(directory);
    if (!dir.exists())
        return {};
    // Uma só listagem da pasta, comparando sem diferenciar maiúsculas
    const QStringList files = dir.entryList(QDir::Files | QDir::Readable);
    QString best;
    int bestRank = INT_MAX;
    for (const QString &f : files) {
        const QString lower = f.toLower();
        const int dot = lower.lastIndexOf(QLatin1Char('.'));
        if (dot <= 0)
            continue;
        const QString base = lower.left(dot);
        const QString ext = lower.mid(dot + 1);
        bool okExt = false;
        for (const char *e : exts)
            okExt = okExt || ext == QLatin1String(e);
        if (!okExt)
            continue;
        for (int i = 0; i < int(std::size(names)); ++i) {
            if (base == QLatin1String(names[i]) && i < bestRank) {
                bestRank = i;
                best = dir.filePath(f);
            }
        }
    }
    return best;
}

QImage decode(const QByteArray &bytes, int maxSide)
{
    if (bytes.isEmpty())
        return {};
    QByteArray copy(bytes);
    QBuffer buffer(&copy);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    return decodeFrom(reader, maxSide);
}

QImage decodeFile(const QString &file, int maxSide)
{
    QFileInfo fi(file);
    if (!fi.isFile() || fi.size() <= 0 || fi.size() > kMaxFolderImageBytes)
        return {};
    QImageReader reader(file);
    return decodeFrom(reader, maxSide);
}

QImage load(const QString &mediaPath, int maxSide)
{
    QImage img = decode(MetadataReader::embeddedCover(mediaPath), maxSide);
    if (!img.isNull())
        return img;
    const QString folder = findFolderCover(QFileInfo(mediaPath).absolutePath());
    if (!folder.isEmpty())
        img = decodeFile(folder, maxSide);
    return img;
}

int cacheBucket(int requested)
{
    for (int b : kBuckets)
        if (requested <= b)
            return b;
    return kBuckets[std::size(kBuckets) - 1];
}

Cache::Cache(const QString &dir)
    : m_dir(dir)
{
    if (m_dir.isEmpty())
        m_dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/pmedia/covers");
    QDir().mkpath(m_dir);
}

QString Cache::keyFor(const QString &mediaPath) const
{
    // A chave muda quando o arquivo muda (data e tamanho): a capa nova aparece sozinha
    const QFileInfo fi(mediaPath);
    const QString folderCover = findFolderCover(fi.absolutePath());
    const QFileInfo ci(folderCover);
    const QByteArray id = QFile::encodeName(fi.absoluteFilePath()) + '|'
                          + QByteArray::number(fi.lastModified().toMSecsSinceEpoch()) + '|'
                          + QByteArray::number(fi.size()) + '|'
                          + QFile::encodeName(folderCover) + '|'
                          + QByteArray::number(folderCover.isEmpty() ? 0 : ci.lastModified().toMSecsSinceEpoch());
    return QString::fromLatin1(QCryptographicHash::hash(id, QCryptographicHash::Sha1).toHex().left(24));
}

QString Cache::thumbnail(const QString &mediaPath, int requestedSize)
{
    if (!QFileInfo::exists(mediaPath))
        return {};
    const int size = cacheBucket(requestedSize);
    const QString key = keyFor(mediaPath);
    const QString file = m_dir + QLatin1Char('/') + key + QLatin1Char('-') + QString::number(size) + QStringLiteral(".jpg");
    const QString none = m_dir + QLatin1Char('/') + key + QStringLiteral(".none");
    if (QFileInfo::exists(file))
        return file;
    if (QFileInfo::exists(none))
        return {};

    // Gera a partir do maior tamanho já em cache, se houver (evita abrir o arquivo de mídia)
    QImage img;
    for (int b : kBuckets) {
        if (b <= size)
            continue;
        const QString bigger = m_dir + QLatin1Char('/') + key + QLatin1Char('-') + QString::number(b) + QStringLiteral(".jpg");
        if (QFileInfo::exists(bigger)) {
            img = decodeFile(bigger, size);
            break;
        }
    }
    if (img.isNull())
        img = load(mediaPath, size);
    if (img.isNull()) {
        // Lembra que não há capa: não procura de novo a cada abertura
        QFile f(none);
        if (f.open(QIODevice::WriteOnly))
            f.close();
        return {};
    }
    if (img.hasAlphaChannel()) {
        // JPEG não tem transparência: compõe sobre preto discreto
        QImage flat(img.size(), QImage::Format_RGB32);
        flat.fill(QColor(0x1a, 0x1c, 0x20));
        QPainter p(&flat);
        p.drawImage(0, 0, img);
        p.end();
        img = flat;
    }
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly))
        return {};
    if (!img.save(&out, "JPEG", 88) || !out.commit())
        return {};
    return file;
}

int Cache::clear()
{
    int n = 0;
    QDirIterator it(m_dir, QDir::Files);
    while (it.hasNext()) {
        const QString f = it.next();
        if (f.endsWith(QLatin1String(".jpg")) || f.endsWith(QLatin1String(".none")) || f.endsWith(QLatin1String(".png")))
            n += QFile::remove(f) ? 1 : 0;
    }
    return n;
}

qint64 Cache::sizeOnDisk() const
{
    qint64 total = 0;
    QDirIterator it(m_dir, QDir::Files);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

QColor tint(const QImage &image)
{
    if (image.isNull())
        return {};
    const QImage small = image.scaled(24, 24, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_RGB32);
    // Média ponderada pela saturação: cores vivas pesam mais que cinzas e brancos
    double r = 0, g = 0, b = 0, wsum = 0;
    for (int y = 0; y < small.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(small.constScanLine(y));
        for (int x = 0; x < small.width(); ++x) {
            const QColor c = QColor::fromRgb(line[x]);
            const double s = c.hsvSaturationF();
            const double v = c.valueF();
            const double w = s * s * (0.25 + v);
            r += c.redF() * w;
            g += c.greenF() * w;
            b += c.blueF() * w;
            wsum += w;
        }
    }
    if (wsum < 1.0)        // imagem praticamente sem cor
        return {};
    QColor c = QColor::fromRgbF(float(r / wsum), float(g / wsum), float(b / wsum));
    // Discreto: saturação moderada e brilho médio, para não brigar com o texto
    float h, s, l;
    c.getHslF(&h, &s, &l);
    if (s < 0.12f)
        return {};
    return QColor::fromHslF(h, std::min(s, 0.55f), std::clamp(l, 0.35f, 0.55f));
}

}   // namespace CoverArt
