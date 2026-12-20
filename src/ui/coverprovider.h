// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QQuickAsyncImageProvider>
#include <QThreadPool>

namespace CoverArt { class Cache; }

// Capas para o QML: source: "image://cover/<caminho codificado>" com sourceSize definido.
// Tudo acontece fora da thread da interface (duas threads de baixa prioridade), usando o cache
// de miniaturas: rolar uma grade de álbuns nunca decodifica imagens grandes.
class CoverProvider : public QQuickAsyncImageProvider
{
public:
    CoverProvider();
    ~CoverProvider() override;
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    QThreadPool m_pool;
    CoverArt::Cache *m_cache;
};
