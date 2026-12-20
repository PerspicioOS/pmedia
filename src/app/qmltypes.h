// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QQmlEngine>

#include "core/playqueue.h"

// Tipos do núcleo que o QML enxerga por propriedades (Player.queue) sem poder criá-los
struct PlayQueueForeign
{
    Q_GADGET
    QML_FOREIGN(PlayQueue)
    QML_NAMED_ELEMENT(PlayQueue)
    QML_UNCREATABLE("A fila pertence ao Player")
};
