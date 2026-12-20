// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QPointer>
#include <QQuickFramebufferObject>
#include <QQmlEngine>

class MpvPlayer;

// Superfície de vídeo no Qt Quick.
//
// A libmpv desenha cada quadro direto numa textura OpenGL do próprio Qt Quick (render API da
// libmpv, MPV_RENDER_API_TYPE_OPENGL). Com decodificação por hardware (VA-API) o quadro vai do
// decodificador para a textura sem passar pela memória da CPU.
//
// O item fica sempre na janela, por trás da interface. Sem vídeo ele fica TRANSPARENTE (nada é
// desenhado pela libmpv), e o vidro da Perspicio UI aparece normalmente; com vídeo ele é opaco e
// a imagem não recebe nenhuma transparência.
class MpvVideoItem : public QQuickFramebufferObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(MpvPlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);
    ~MpvVideoItem() override;

    Renderer *createRenderer() const override;

    MpvPlayer *player() const { return m_player; }
    void setPlayer(MpvPlayer *p);
    bool active() const { return m_active; }
    void setActive(bool a);

signals:
    void playerChanged();
    void activeChanged();

private:
    friend class MpvRenderer;
    QPointer<MpvPlayer> m_player;
    bool m_active = false;
};
