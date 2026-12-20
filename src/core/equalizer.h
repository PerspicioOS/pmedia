// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <array>

// Equalizador gráfico de 10 bandas (oitavas de 31 Hz a 16 kHz) e normalização opcional.
//
// O processamento é feito pela própria libmpv, com os filtros "equalizer" e "dynaudnorm" do
// FFmpeg (libavfilter). Este módulo só monta a descrição dos filtros para a opção "af" do motor.
//
// Contra distorção (clipping): quando alguma banda é reforçada, o volume de entrada é reduzido
// automaticamente pelo maior reforço ("headroom"). Assim, mesmo com +12 dB numa banda, o sinal
// não passa de 0 dBFS por causa das bandas. Se o próprio usuário puser pré-amplificação
// positiva, entra um limitador (alimiter) no fim da cadeia.
namespace Equalizer {

constexpr int kBands = 10;
constexpr double kMinGain = -12.0;
constexpr double kMaxGain = 12.0;

using Gains = std::array<double, kBands>;

const std::array<int, kBands> &frequencies();     // 31, 62, 125, … 16000 Hz
QString bandLabel(int band);                       // "31", "1k", "16k"

struct Preset
{
    QString id;                 // estável (gravado nas configurações)
    QString name;               // para a interface
    Gains gains;
};
const QList<Preset> &presets();
const Preset *findPreset(const QString &id);

// Redução automática de entrada (dB, ≤ 0) que compensa o maior reforço entre as bandas
double headroom(const Gains &gains, double preamp);

struct Settings
{
    bool enabled = false;
    double preamp = 0.0;        // -12 … +12 dB
    Gains gains{};
    bool normalize = false;     // normalização de volume (dynaudnorm)
};

// Valor para a opção "af" da libmpv. Vazio = nenhum filtro (som original, sem processamento).
QString filterChain(const Settings &s);

// "0,0,1.5,…" <-> ganhos (para guardar nas configurações)
QString gainsToString(const Gains &g);
Gains gainsFromString(const QString &s);

}   // namespace Equalizer
