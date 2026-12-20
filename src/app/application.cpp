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
AudireApp *g_app = nullptr;
}

AudireApp::AudireApp(QObject *parent)
    : QObject(parent)
{
    if (!g_app)
        g_app = this;
}

AudireApp *AudireApp::instance() { return g_app; }

AudireApp *AudireApp::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_app, QJSEngine::CppOwnership);
    return g_app;
}

QString AudireApp::version() const { return QStringLiteral(AUDIRE_VERSION); }
QString AudireApp::qtVersion() const { return QString::fromLatin1(qVersion()); }

QString AudireApp::mpvVersion() const
{
    PlaybackController *c = PlaybackController::instance();
    return c ? c->engine()->version() : QString();
}

QString AudireApp::ffmpegVersion() const
{
    return QStringLiteral("libavformat ") + MetadataReader::libraryVersion();
}

QString AudireApp::settingsFile() const
{
    return Settings::instance() ? Settings::instance()->fileName() : QString();
}

QString AudireApp::audioNameFilter() const { return MediaFormats::audioNameFilter(); }
QString AudireApp::videoNameFilter() const { return MediaFormats::videoNameFilter(); }

QUrl AudireApp::musicFolder() const
{
    const QString p = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    return QUrl::fromLocalFile(QFileInfo(p).isDir() ? p : QDir::homePath());
}

QUrl AudireApp::videosFolder() const
{
    const QString p = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return QUrl::fromLocalFile(QFileInfo(p).isDir() ? p : QDir::homePath());
}

QUrl AudireApp::homeFolder() const { return QUrl::fromLocalFile(QDir::homePath()); }

QString AudireApp::formatTime(double seconds) const
{
    if (!(seconds >= 0) || seconds > 1e7)
        seconds = 0;
    const qint64 s = qint64(seconds);
    const qint64 h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sec, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QLatin1Char('0'));
}

QString AudireApp::formatDuration(qint64 ms) const
{
    const qint64 totalMin = (ms + 30000) / 60000;
    if (totalMin < 60)
        return tr("%1 min").arg(totalMin);
    return tr("%1 h %2 min").arg(totalMin / 60).arg(totalMin % 60);
}

QString AudireApp::formatSize(qint64 bytes) const
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

QString AudireApp::displayPath(const QString &path) const
{
    const QString home = QDir::homePath();
    if (path == home)
        return QStringLiteral("~");
    if (path.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + path.mid(home.size());
    return path;
}

QString AudireApp::urlToPath(const QUrl &url) const { return url.isLocalFile() ? url.toLocalFile() : url.toString(); }
QUrl AudireApp::pathToUrl(const QString &path) const { return QUrl::fromLocalFile(path); }

QUrl AudireApp::folderUrl(const QString &filePath) const
{
    if (filePath.isEmpty())
        return musicFolder();
    const QFileInfo fi(filePath);
    return QUrl::fromLocalFile(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
}

bool AudireApp::fileExists(const QString &path) const { return QFileInfo::exists(path); }

QString AudireApp::coverUrl(const QString &mediaPath) const
{
    if (mediaPath.isEmpty())
        return {};
    return QStringLiteral("image://cover/") + QString::fromLatin1(QUrl::toPercentEncoding(mediaPath));
}

int AudireApp::clearCoverCache()
{
    CoverArt::Cache cache;
    return cache.clear();
}

QString AudireApp::coverCacheSize() const
{
    CoverArt::Cache cache;
    return formatSize(cache.sizeOnDisk());
}

void AudireApp::showInFolder(const QString &path)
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

QPointer<QQuickWindow> AudireApp::openWindow(const char *component, QPointer<QQuickWindow> &slot)
{
    if (slot) {
        slot->show();
        slot->raise();
        slot->requestActivate();
        return slot;
    }
    if (!m_engine)
        return {};
    QQmlComponent comp(m_engine, QStringLiteral("Audire"), QString::fromLatin1(component));
    if (qEnvironmentVariableIsSet("AUDIRE_DEBUG"))
        qDebug("Audire: abrindo %s (status %d)", component, int(comp.status()));
    QObject *obj = comp.create();
    if (!obj) {
        qWarning("Audire: %s", qPrintable(comp.errorString()));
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

void AudireApp::openSettings(const QString &page)
{
    QPointer<QQuickWindow> w = openWindow("SettingsWindow", m_settingsWindow);
    if (w && !page.isEmpty())
        w->setProperty("page", page);
}

void AudireApp::openEqualizer()
{
    openWindow("EqualizerWindow", m_equalizerWindow);
}

void AudireApp::raiseMainWindow()
{
    if (!m_window)
        return;
    if (m_window->visibility() == QWindow::Minimized || !m_window->isVisible())
        m_window->showNormal();
    m_window->raise();
    m_window->requestActivate();
}
