// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <mpv/client.h>

#include <memory>
#include <vector>

// Conversão entre mpv_node (estrutura de dados da libmpv) e QVariant.
namespace MpvNode {

QVariant toVariant(const mpv_node *node);

// Monta um mpv_node a partir de um QVariant; os dados ficam vivos enquanto o Builder existir.
class Builder
{
public:
    explicit Builder(const QVariant &v);
    mpv_node *node() { return &m_root; }

private:
    void fill(mpv_node *dst, const QVariant &v);
    char *keep(const QByteArray &bytes);
    mpv_node m_root{};
    std::vector<std::unique_ptr<QByteArray>> m_strings;
    std::vector<std::unique_ptr<mpv_node_list>> m_lists;
    std::vector<std::unique_ptr<std::vector<mpv_node>>> m_values;
    std::vector<std::unique_ptr<std::vector<char *>>> m_keys;
};

}   // namespace MpvNode
