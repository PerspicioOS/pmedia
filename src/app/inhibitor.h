// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QTimer>

class PlaybackController;

// Evita que a tela apague ou o computador suspenda no meio de um filme.
//
//  - vídeo tocando: impede o protetor de tela e a suspensão automática;
//  - áudio tocando: impede só a suspensão automática (a tela pode apagar normalmente);
//  - pausado, parado ou janela fechada: libera tudo na hora.
// Usa as interfaces padrão do D-Bus (org.freedesktop.ScreenSaver e
// org.freedesktop.PowerManagement.Inhibit), atendidas pelo KDE Plasma (PowerDevil).
class Inhibitor : public QObject
{
    Q_OBJECT

public:
    explicit Inhibitor(PlaybackController *controller, QObject *parent = nullptr);
    ~Inhibitor() override;

    bool screenInhibited() const { return m_screenCookie != 0; }
    bool sleepInhibited() const { return m_sleepCookie != 0; }

private:
    void update();
    void setScreen(bool on);
    void setSleep(bool on);

    PlaybackController *m_c;
    quint32 m_screenCookie = 0;
    quint32 m_sleepCookie = 0;
    bool m_screenWanted = false;
    bool m_sleepWanted = false;
    QTimer m_debounce;
};
