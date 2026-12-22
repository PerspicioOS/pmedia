// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "application.h"

#include "app/playbackcontroller.h"
#include "app/settings.h"
#include "core/coverart.h"
#include "core/mediaformats.h"
#include "core/metadatareader.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QQmlComponent>
#include <QStandardPaths>

namespace {
PMediaApp *g_app = nullptr;
}

PMediaApp::PMediaApp(QObject *parent)
    : QObject(parent)
{
    if (!g_app)
        g_app = this;
}

PMediaApp *PMediaApp::instance() { return g_app; }

PMediaApp *PMediaApp::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_app, QJSEngine::CppOwnership);
    return g_app;
}

QString PMediaApp::version() const { return QStringLiteral(PMEDIA_VERSION); }
QString PMediaApp::qtVersion() const { return QString::fromLatin1(qVersion()); }

QString PMediaApp::mpvVersion() const
{
    PlaybackController *c = PlaybackController::instance();
    return c ? c->engine()->version() : QString();
}

QString PMediaApp::ffmpegVersion() const
{
    return QStringLiteral("libavformat ") + MetadataReader::libraryVersion();
}

QString PMediaApp::settingsFile() const
{
    return Settings::instance() ? Settings::instance()->fileName() : QString();
}

QString PMediaApp::audioNameFilter() const { return MediaFormats::audioNameFilter(); }
QString PMediaApp::videoNameFilter() const { return MediaFormats::videoNameFilter(); }

QUrl PMediaApp::musicFolder() const
{
    const QString p = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    return QUrl::fromLocalFile(QFileInfo(p).isDir() ? p : QDir::homePath());
}

QUrl PMediaApp::videosFolder() const
{
    const QString p = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return QUrl::fromLocalFile(QFileInfo(p).isDir() ? p : QDir::homePath());
}

QUrl PMediaApp::homeFolder() const { return QUrl::fromLocalFile(QDir::homePath()); }

QString PMediaApp::formatTime(double seconds) const
{
    if (!(seconds >= 0) || seconds > 1e7)
        seconds = 0;
    const qint64 s = qint64(seconds);
    const qint64 h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sec, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QLatin1Char('0'));
}

QString PMediaApp::formatDuration(qint64 ms) const
{
    const qint64 totalMin = (ms + 30000) / 60000;
    if (totalMin < 60)
        return tr("%1 min").arg(totalMin);
    return tr("%1 h %2 min").arg(totalMin / 60).arg(totalMin % 60);
}

QString PMediaApp::formatSize(qint64 bytes) const
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

QString PMediaApp::displayPath(const QString &path) const
{
    const QString home = QDir::homePath();
    if (path == home)
        return QStringLiteral("~");
    if (path.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + path.mid(home.size());
    return path;
}

QString PMediaApp::urlToPath(const QUrl &url) const { return url.isLocalFile() ? url.toLocalFile() : url.toString(); }
QUrl PMediaApp::pathToUrl(const QString &path) const { return QUrl::fromLocalFile(path); }

QUrl PMediaApp::folderUrl(const QString &filePath) const
{
    if (filePath.isEmpty())
        return musicFolder();
    const QFileInfo fi(filePath);
    return QUrl::fromLocalFile(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
}

bool PMediaApp::fileExists(const QString &path) const { return QFileInfo::exists(path); }

QString PMediaApp::coverUrl(const QString &mediaPath) const
{
    if (mediaPath.isEmpty())
        return {};
    return QStringLiteral("image://cover/") + QString::fromLatin1(QUrl::toPercentEncoding(mediaPath));
}

int PMediaApp::clearCoverCache()
{
    CoverArt::Cache cache;
    return cache.clear();
}

QString PMediaApp::coverCacheSize() const
{
    CoverArt::Cache cache;
    return formatSize(cache.sizeOnDisk());
}

void PMediaApp::showInFolder(const QString &path)
{
    // Pede ao gerenciador de arquivos (Fine, Dolphin…) para mostrar o arquivo selecionado, pela
    // interface padrão org.freedesktop.FileManager1; sem ela, abre a pasta
    QDBusMessage msg = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.FileManager1"),
                                                      QStringLiteral("/org/freedesktop/FileManager1"),
                                                      QStringLiteral("org.freedesktop.FileManager1"),
                                                      QStringLiteral("ShowItems"));
    msg << QStringList{QUrl::fromLocalFile(path).toString()} << QString();
    const QDBusMessage reply = QDBusConnection::sessionBus().call(msg, QDBus::Block, 1500);
    if (reply.type() != QDBusMessage::ReplyMessage)
        QDesktopServices::openUrl(folderUrl(path));
}

QPointer<QQuickWindow> PMediaApp::openWindow(const char *component, QPointer<QQuickWindow> &slot)
{
    if (slot) {
        slot->show();
        slot->raise();
        slot->requestActivate();
        return slot;
    }
    if (!m_engine)
        return {};
    QQmlComponent comp(m_engine, QStringLiteral("PMedia"), QString::fromLatin1(component));
    if (qEnvironmentVariableIsSet("PMEDIA_DEBUG"))
        qDebug("PMedia: abrindo %s (status %d)", component, int(comp.status()));
    QObject *obj = comp.create();
    if (!obj) {
        qWarning("PMedia: %s", qPrintable(comp.errorString()));
        return {};
    }
    auto *w = qobject_cast<QQuickWindow *>(obj);
    if (!w) {
        delete obj;
        return {};
    }
    if (m_window)
        w->setTransientParent(m_window);
    connect(w, &QWindow::visibleChanged, w, [w](bool visible) {
        if (!visible)
            w->deleteLater();
    });
    slot = w;
    w->show();
    w->requestActivate();
    return slot;
}

void PMediaApp::openSettings(const QString &page)
{
    QPointer<QQuickWindow> w = openWindow("SettingsWindow", m_settingsWindow);
    if (w && !page.isEmpty())
        w->setProperty("page", page);
}

void PMediaApp::openEqualizer()
{
    openWindow("EqualizerWindow", m_equalizerWindow);
}

void PMediaApp::raiseMainWindow()
{
    if (!m_window)
        return;
    if (m_window->visibility() == QWindow::Minimized || !m_window->isVisible())
        m_window->showNormal();
    m_window->raise();
    m_window->requestActivate();
}
