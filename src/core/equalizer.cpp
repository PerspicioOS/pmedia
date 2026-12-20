// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "equalizer.h"

#include <QLocale>

#include <algorithm>
#include <cmath>

namespace Equalizer {

const std::array<int, kBands> &frequencies()
{
    static const std::array<int, kBands> f = {31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    return f;
}

QString bandLabel(int band)
{
    const int f = frequencies().at(size_t(qBound(0, band, kBands - 1)));
    return f >= 1000 ? QString::number(f / 1000) + QLatin1Char('k') : QString::number(f);
}

const QList<Preset> &presets()
{
    // Curvas suaves, sem exageros (o objetivo é ajustar, não deformar o som)
    static const QList<Preset> list = {
        {QStringLiteral("flat"),       QStringLiteral("Plano"),           { 0,  0,  0,  0,  0,  0,  0,  0,  0,  0}},
        {QStringLiteral("rock"),       QStringLiteral("Rock"),            { 4,  3,  2,  0, -1, -1,  1,  2,  3,  4}},
        {QStringLiteral("pop"),        QStringLiteral("Pop"),             {-1,  1,  2,  3,  2,  0, -1, -1,  1,  1}},
        {QStringLiteral("jazz"),       QStringLiteral("Jazz"),            { 3,  2,  1,  2, -1, -1,  0,  1,  2,  3}},
        {QStringLiteral("classical"),  QStringLiteral("Clássica"),        { 3,  2,  1,  0,  0,  0, -1, -1,  0,  2}},
        {QStringLiteral("electronic"), QStringLiteral("Eletrônica"),      { 5,  4,  1,  0, -2,  1,  0,  1,  4,  5}},
        {QStringLiteral("hiphop"),     QStringLiteral("Hip-hop"),         { 5,  4,  1,  2, -1, -1,  1, -1,  1,  2}},
        {QStringLiteral("acoustic"),   QStringLiteral("Acústico"),        { 3,  3,  2,  1,  1,  1,  2,  2,  2,  1}},
        {QStringLiteral("vocal"),      QStringLiteral("Voz"),             {-2, -2, -1,  1,  3,  3,  3,  2,  0, -1}},
        {QStringLiteral("bass"),       QStringLiteral("Reforço de graves"), { 6,  5,  4,  2,  1,  0,  0,  0,  0,  0}},
        {QStringLiteral("treble"),     QStringLiteral("Reforço de agudos"), { 0,  0,  0,  0,  0,  1,  2,  4,  5,  6}},
        {QStringLiteral("loudness"),   QStringLiteral("Volume baixo"),    { 5,  4,  2,  0, -1,  0,  0,  1,  3,  4}},
    };
    return list;
}

const Preset *findPreset(const QString &id)
{
    for (const Preset &p : presets())
        if (p.id == id)
            return &p;
    return nullptr;
}

double headroom(const Gains &gains, double preamp)
{
    Q_UNUSED(preamp)
    double maxBoost = 0.0;
    for (double g : gains)
        maxBoost = std::max(maxBoost, std::clamp(g, kMinGain, kMaxGain));
    return -maxBoost;
}

static QString num(double v)
{
    // Sempre com ponto decimal, independente do idioma do sistema
    return QString::number(v, 'f', 2);
}

QString filterChain(const Settings &s)
{
    QStringList filters;
    if (s.enabled) {
        const auto &f = frequencies();
        bool any = std::abs(s.preamp) > 0.01;
        for (int i = 0; i < kBands; ++i) {
            const double g = std::clamp(s.gains[size_t(i)], kMinGain, kMaxGain);
            if (std::abs(g) < 0.01)
                continue;
            any = true;
            // Filtro de pico com largura de uma oitava, centrado na banda
            filters << QStringLiteral("equalizer=f=%1:t=o:w=1:g=%2").arg(f[size_t(i)]).arg(num(g));
        }
        if (any) {
            const double pre = std::clamp(s.preamp, kMinGain, kMaxGain) + headroom(s.gains, s.preamp);
            if (std::abs(pre) > 0.01)
                filters.prepend(QStringLiteral("volume=volume=%1dB").arg(num(pre)));
            // Pré-amplificação positiva escolhida pelo usuário: um limitador impede que o sinal
            // passe do máximo (sem ele haveria distorção nos trechos mais altos)
            if (s.preamp > 0.01)
                filters << QStringLiteral("alimiter=limit=0.98:level=0");
        }
    }
    if (s.normalize)
        filters << QStringLiteral("dynaudnorm=f=500:g=31:p=0.9:m=8");
    if (filters.isEmpty())
        return {};
    return QStringLiteral("lavfi=[") + filters.join(QLatin1Char(',')) + QLatin1Char(']');
}

QString gainsToString(const Gains &g)
{
    QStringList parts;
    for (double v : g)
        parts << num(v);
    return parts.join(QLatin1Char(','));
}

Gains gainsFromString(const QString &s)
{
    Gains g{};
    const QStringList parts = s.split(QLatin1Char(','));
    for (int i = 0; i < kBands && i < parts.size(); ++i) {
        bool ok = false;
        const double v = parts.at(i).trimmed().toDouble(&ok);
        g[size_t(i)] = ok ? std::clamp(v, kMinGain, kMaxGain) : 0.0;
    }
    return g;
}

}   // namespace Equalizer
