// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "coverprovider.h"

#include "core/coverart.h"

#include <QImage>
#include <QQuickTextureFactory>
#include <QRunnable>
#include <QUrl>

namespace {

class CoverResponse : public QQuickImageResponse, public QRunnable
{
public:
    CoverResponse(const QString &path, int size, CoverArt::Cache *cache)
        : m_path(path), m_size(size), m_cache(cache)
    {
        setAutoDelete(false);
    }

    void run() override
    {
        const QString thumb = m_cache->thumbnail(m_path, m_size);
        if (!thumb.isEmpty())
            m_image = CoverArt::decodeFile(thumb, m_size);
        if (m_image.isNull()) {
            // Sem capa não é erro: devolve 1×1 transparente (a interface mostra a capa padrão)
            m_image = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
            m_image.fill(Qt::transparent);
        }
        emit finished();
    }

    QQuickTextureFactory *textureFactory() const override
    {
        return m_image.isNull() ? nullptr : QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    QString errorString() const override { return m_error; }

private:
    QString m_path;
    int m_size;
    CoverArt::Cache *m_cache;
    QImage m_image;
    QString m_error;
};

}   // namespace

CoverProvider::CoverProvider()
    : m_cache(new CoverArt::Cache)
{
    m_pool.setMaxThreadCount(2);
    m_pool.setThreadPriority(QThread::LowPriority);
}

CoverProvider::~CoverProvider()
{
    m_pool.clear();
    m_pool.waitForDone();
    delete m_cache;
}

QQuickImageResponse *CoverProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    // O id pode trazer "?…" depois do caminho (para forçar recarga); só o caminho interessa
    QString encoded = id;
    const int q = encoded.indexOf(QLatin1Char('?'));
    if (q >= 0)
        encoded.truncate(q);
    // O Qt pode entregar o id já parcialmente decodificado ("Raízes"): UTF-8 cobre os dois casos
    const QString path = QUrl::fromPercentEncoding(encoded.toUtf8());
    const int size = requestedSize.isValid() && requestedSize.width() > 0
                         ? qMax(requestedSize.width(), requestedSize.height()) : 256;
    auto *response = new CoverResponse(path, size, m_cache);
    m_pool.start(response);
    return response;
}
