// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QUrl>
#include <QVariantList>

// Utilidades para a interface e integração com o sistema. Exposto ao QML como "AudireApp".
class AudireApp : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString qtVersion READ qtVersion CONSTANT)
    Q_PROPERTY(QString mpvVersion READ mpvVersion CONSTANT)
    Q_PROPERTY(QString ffmpegVersion READ ffmpegVersion CONSTANT)
    Q_PROPERTY(QString settingsFile READ settingsFile CONSTANT)
    Q_PROPERTY(QString audioNameFilter READ audioNameFilter CONSTANT)
    Q_PROPERTY(QString videoNameFilter READ videoNameFilter CONSTANT)
    Q_PROPERTY(QUrl musicFolder READ musicFolder CONSTANT)
    Q_PROPERTY(QUrl videosFolder READ videosFolder CONSTANT)
    Q_PROPERTY(QUrl homeFolder READ homeFolder CONSTANT)

public:
    // Sem argumento padrão de propósito (veja Settings): o QML usa create() e a mesma instância
    explicit AudireApp(QObject *parent);
    static AudireApp *create(QQmlEngine *, QJSEngine *);
    static AudireApp *instance();

    void setEngine(QQmlEngine *engine) { m_engine = engine; }
    void setMainWindow(QQuickWindow *w) { m_window = w; }
    QQuickWindow *mainWindow() const { return m_window; }

    QString version() const;
    QString qtVersion() const;
    QString mpvVersion() const;
    QString ffmpegVersion() const;
    QString settingsFile() const;
    QString audioNameFilter() const;
    QString videoNameFilter() const;
    QUrl musicFolder() const;
    QUrl videosFolder() const;
    QUrl homeFolder() const;

    Q_INVOKABLE QString formatTime(double seconds) const;          // 3:07, 1:02:45
    Q_INVOKABLE QString formatDuration(qint64 ms) const;           // "1 h 12 min"
    Q_INVOKABLE QString formatSize(qint64 bytes) const;
    Q_INVOKABLE QString displayPath(const QString &path) const;    // /home/ana/x -> ~/x
    Q_INVOKABLE QString urlToPath(const QUrl &url) const;
    Q_INVOKABLE QUrl pathToUrl(const QString &path) const;
    Q_INVOKABLE QUrl folderUrl(const QString &filePath) const;
    Q_INVOKABLE bool fileExists(const QString &path) const;
    Q_INVOKABLE QString coverUrl(const QString &mediaPath) const;  // "image://cover/…"
    Q_INVOKABLE int clearCoverCache();
    Q_INVOKABLE QString coverCacheSize() const;
    Q_INVOKABLE void showInFolder(const QString &path);

    Q_INVOKABLE void openSettings(const QString &page = QString());
    Q_INVOKABLE void openEqualizer();
    Q_INVOKABLE void raiseMainWindow();

signals:
    void notify(const QString &message);

private:
    QPointer<QQuickWindow> openWindow(const char *component, QPointer<QQuickWindow> &slot);
    QQmlEngine *m_engine = nullptr;
    QPointer<QQuickWindow> m_window;
    QPointer<QQuickWindow> m_settingsWindow;
    QPointer<QQuickWindow> m_equalizerWindow;
};
