// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "inhibitor.h"

#include "app/playbackcontroller.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>

namespace {

QDBusMessage call(const QString &service, const QString &path, const QString &iface,
                  const QString &method, const QVariantList &args)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(service, path, iface, method);
    msg.setArguments(args);
    return QDBusConnection::sessionBus().call(msg, QDBus::Block, 2000);
}

const QString kReason = QStringLiteral("Reproduzindo mídia no PMedia");

}   // namespace

Inhibitor::Inhibitor(PlaybackController *controller, QObject *parent)
    : QObject(parent)
    , m_c(controller)
{
    // Pequena espera: trocar de faixa ou pausar por um instante não liga e desliga à toa
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(800);
    connect(&m_debounce, &QTimer::timeout, this, &Inhibitor::update);
    auto schedule = [this] { m_debounce.start(); };
    connect(m_c, &PlaybackController::playingChanged, this, schedule);
    connect(m_c, &PlaybackController::modeChanged, this, schedule);
    connect(m_c, &PlaybackController::activeChanged, this, schedule);
}

Inhibitor::~Inhibitor()
{
    setScreen(false);
    setSleep(false);
}

void Inhibitor::update()
{
    const bool playing = m_c->playing();
    const bool video = m_c->mode() == QLatin1String("video");
    setScreen(playing && video);
    setSleep(playing);
}

void Inhibitor::setScreen(bool on)
{
    if (on == (m_screenCookie != 0))
        return;
    if (on) {
        const QDBusMessage r = call(QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("/org/freedesktop/ScreenSaver"),
                                    QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("Inhibit"),
                                    {QStringLiteral("PMedia"), kReason});
        if (r.type() == QDBusMessage::ReplyMessage && !r.arguments().isEmpty())
            m_screenCookie = r.arguments().constFirst().toUInt();
    } else {
        call(QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("/org/freedesktop/ScreenSaver"),
             QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("UnInhibit"), {m_screenCookie});
        m_screenCookie = 0;
    }
}

void Inhibitor::setSleep(bool on)
{
    if (on == (m_sleepCookie != 0))
        return;
    if (on) {
        const QDBusMessage r = call(QStringLiteral("org.freedesktop.PowerManagement"),
                                    QStringLiteral("/org/freedesktop/PowerManagement/Inhibit"),
                                    QStringLiteral("org.freedesktop.PowerManagement.Inhibit"), QStringLiteral("Inhibit"),
                                    {QStringLiteral("PMedia"), kReason});
        if (r.type() == QDBusMessage::ReplyMessage && !r.arguments().isEmpty())
            m_sleepCookie = r.arguments().constFirst().toUInt();
    } else {
        call(QStringLiteral("org.freedesktop.PowerManagement"), QStringLiteral("/org/freedesktop/PowerManagement/Inhibit"),
             QStringLiteral("org.freedesktop.PowerManagement.Inhibit"), QStringLiteral("UnInhibit"), {m_sleepCookie});
        m_sleepCookie = 0;
    }
}
