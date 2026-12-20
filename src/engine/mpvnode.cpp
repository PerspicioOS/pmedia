// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "mpvnode.h"

namespace MpvNode {

QVariant toVariant(const mpv_node *node)
{
    if (!node)
        return {};
    switch (node->format) {
    case MPV_FORMAT_STRING:
        return QString::fromUtf8(node->u.string);
    case MPV_FORMAT_FLAG:
        return bool(node->u.flag);
    case MPV_FORMAT_INT64:
        return qint64(node->u.int64);
    case MPV_FORMAT_DOUBLE:
        return node->u.double_;
    case MPV_FORMAT_NODE_ARRAY: {
        QVariantList list;
        const mpv_node_list *l = node->u.list;
        for (int i = 0; l && i < l->num; ++i)
            list << toVariant(&l->values[i]);
        return list;
    }
    case MPV_FORMAT_NODE_MAP: {
        QVariantMap map;
        const mpv_node_list *l = node->u.list;
        for (int i = 0; l && i < l->num; ++i)
            map.insert(QString::fromUtf8(l->keys[i]), toVariant(&l->values[i]));
        return map;
    }
    default:
        return {};
    }
}

Builder::Builder(const QVariant &v)
{
    fill(&m_root, v);
}

char *Builder::keep(const QByteArray &bytes)
{
    m_strings.push_back(std::make_unique<QByteArray>(bytes));
    return m_strings.back()->data();
}

void Builder::fill(mpv_node *dst, const QVariant &v)
{
    switch (v.typeId()) {
    case QMetaType::Bool:
        dst->format = MPV_FORMAT_FLAG;
        dst->u.flag = v.toBool() ? 1 : 0;
        return;
    case QMetaType::Int:
    case QMetaType::LongLong:
    case QMetaType::UInt:
    case QMetaType::ULongLong:
        dst->format = MPV_FORMAT_INT64;
        dst->u.int64 = v.toLongLong();
        return;
    case QMetaType::Double:
    case QMetaType::Float:
        dst->format = MPV_FORMAT_DOUBLE;
        dst->u.double_ = v.toDouble();
        return;
    case QMetaType::QVariantList:
    case QMetaType::QStringList: {
        const QVariantList list = v.toList();
        auto values = std::make_unique<std::vector<mpv_node>>(size_t(list.size()));
        for (int i = 0; i < list.size(); ++i)
            fill(&(*values)[size_t(i)], list.at(i));
        auto l = std::make_unique<mpv_node_list>();
        l->num = int(list.size());
        l->values = values->data();
        l->keys = nullptr;
        dst->format = MPV_FORMAT_NODE_ARRAY;
        dst->u.list = l.get();
        m_values.push_back(std::move(values));
        m_lists.push_back(std::move(l));
        return;
    }
    case QMetaType::QVariantMap: {
        const QVariantMap map = v.toMap();
        auto values = std::make_unique<std::vector<mpv_node>>(size_t(map.size()));
        auto keys = std::make_unique<std::vector<char *>>(size_t(map.size()));
        int i = 0;
        for (auto it = map.constBegin(); it != map.constEnd(); ++it, ++i) {
            (*keys)[size_t(i)] = keep(it.key().toUtf8());
            fill(&(*values)[size_t(i)], it.value());
        }
        auto l = std::make_unique<mpv_node_list>();
        l->num = int(map.size());
        l->values = values->data();
        l->keys = keys->data();
        dst->format = MPV_FORMAT_NODE_MAP;
        dst->u.list = l.get();
        m_values.push_back(std::move(values));
        m_keys.push_back(std::move(keys));
        m_lists.push_back(std::move(l));
        return;
    }
    default:
        if (!v.isValid()) {
            dst->format = MPV_FORMAT_NONE;
            return;
        }
        dst->format = MPV_FORMAT_STRING;
        dst->u.string = keep(v.toString().toUtf8());
        return;
    }
}

}   // namespace MpvNode
