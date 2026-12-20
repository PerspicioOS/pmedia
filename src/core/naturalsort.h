// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>

// Ordem "natural" de nomes de arquivo: "2 faixa" vem antes de "10 faixa", sem diferenciar
// maiúsculas. Não depende de ICU nem do idioma do sistema.
namespace NaturalSort {

inline int compare(const QString &a, const QString &b)
{
    int i = 0, j = 0;
    const int na = int(a.size()), nb = int(b.size());
    while (i < na && j < nb) {
        const QChar ca = a.at(i), cb = b.at(j);
        if (ca.isDigit() && cb.isDigit()) {
            // Compara os números inteiros (ignorando zeros à esquerda)
            int si = i, sj = j;
            while (si < na && a.at(si) == QLatin1Char('0')) ++si;
            while (sj < nb && b.at(sj) == QLatin1Char('0')) ++sj;
            int ei = si, ej = sj;
            while (ei < na && a.at(ei).isDigit()) ++ei;
            while (ej < nb && b.at(ej).isDigit()) ++ej;
            const int la = ei - si, lb = ej - sj;
            if (la != lb)
                return la < lb ? -1 : 1;
            for (int k = 0; k < la; ++k) {
                if (a.at(si + k) != b.at(sj + k))
                    return a.at(si + k) < b.at(sj + k) ? -1 : 1;
            }
            i = ei;
            j = ej;
            continue;
        }
        const QChar la = ca.toCaseFolded(), lb = cb.toCaseFolded();
        if (la != lb)
            return la < lb ? -1 : 1;
        ++i;
        ++j;
    }
    if (i < na) return 1;
    if (j < nb) return -1;
    return QString::compare(a, b);      // desempate estável
}

inline bool less(const QString &a, const QString &b) { return compare(a, b) < 0; }

}   // namespace NaturalSort
