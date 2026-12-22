// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "mpvvideoitem.h"

#include "mpvplayer.h"

#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QtGui/qguiapplication_platform.h>

#include <mpv/client.h>
#include <mpv/render_gl.h>

namespace {

void *getProcAddress(void *, const char *name)
{
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    return ctx ? reinterpret_cast<void *>(ctx->getProcAddress(QByteArray(name))) : nullptr;
}

}   // namespace

class MpvRenderer : public QQuickFramebufferObject::Renderer
{
public:
    explicit MpvRenderer(const MpvVideoItem *item)
        : m_item(const_cast<MpvVideoItem *>(item))
    {
    }

    ~MpvRenderer() override
    {
        if (m_ctx) {
            mpv_render_context_set_update_callback(m_ctx, nullptr, nullptr);
            mpv_render_context_free(m_ctx);
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        if (!m_ctx && m_handle)
            initContext();
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        auto *v = static_cast<MpvVideoItem *>(item);
        m_active = v->m_active;
        mpv_handle *h = v->m_player ? v->m_player->handle() : nullptr;
        if (h != m_handle) {
            m_handle = h;
            if (m_handle && !m_ctx)
                initContext();
        }
    }

    void render() override
    {
        QOpenGLFramebufferObject *fbo = framebufferObject();
        QOpenGLFunctions *gl = QOpenGLContext::currentContext()->functions();
        if (!m_ctx || !m_active) {
            // Sem vídeo: superfície transparente (o vidro da janela aparece por trás)
            gl->glBindFramebuffer(GL_FRAMEBUFFER, fbo->handle());
            gl->glClearColor(0, 0, 0, 0);
            gl->glClear(GL_COLOR_BUFFER_BIT);
            QQuickOpenGLUtils::resetOpenGLState();
            return;
        }
        mpv_opengl_fbo mpfbo{int(fbo->handle()), fbo->width(), fbo->height(), 0};
        int flipY = 0;      // orientação padrão do OpenGL, a mesma da textura do Qt Quick
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &mpfbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        mpv_render_context_render(m_ctx, params);
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    static void onUpdate(void *ctx)
    {
        // Thread da libmpv: pede um novo quadro ao Qt Quick na thread principal
        auto *item = static_cast<MpvVideoItem *>(ctx);
        QMetaObject::invokeMethod(item, "update", Qt::QueuedConnection);
    }

    void initContext()
    {
        mpv_opengl_init_params glInit{&getProcAddress, nullptr};
        int advanced = 0;
        QList<mpv_render_param> params = {
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit},
            {MPV_RENDER_PARAM_ADVANCED_CONTROL, &advanced},
        };
        // Exibição nativa: necessária para a VA-API entregar quadros direto à GPU (interop)
#if QT_CONFIG(wayland)
        if (auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
            if (wl->display())
                params << mpv_render_param{MPV_RENDER_PARAM_WL_DISPLAY, wl->display()};
        }
#endif
#if QT_CONFIG(xcb)
        if (auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
            if (x11->display())
                params << mpv_render_param{MPV_RENDER_PARAM_X11_DISPLAY, x11->display()};
        }
#endif
        params << mpv_render_param{MPV_RENDER_PARAM_INVALID, nullptr};
        if (mpv_render_context_create(&m_ctx, m_handle, params.data()) < 0) {
            qWarning("PMedia: não foi possível criar a superfície de vídeo (OpenGL)");
            m_ctx = nullptr;
            return;
        }
        mpv_render_context_set_update_callback(m_ctx, &MpvRenderer::onUpdate, m_item);
    }

    MpvVideoItem *m_item;
    mpv_handle *m_handle = nullptr;
    mpv_render_context *m_ctx = nullptr;
    bool m_active = false;
};

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
}

MpvVideoItem::~MpvVideoItem() = default;

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const
{
    return new MpvRenderer(this);
}

void MpvVideoItem::setPlayer(MpvPlayer *p)
{
    if (m_player == p)
        return;
    m_player = p;
    emit playerChanged();
    update();
}

void MpvVideoItem::setActive(bool a)
{
    if (m_active == a)
        return;
    m_active = a;
    emit activeChanged();
    update();
}
