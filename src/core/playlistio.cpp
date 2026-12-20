// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "playlistio.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringDecoder>
#include <QUrl>

namespace PlaylistIO {

namespace {

constexpr qint64 kMaxFileSize = 10 * 1024 * 1024;
constexpr int kMaxEntries = 100000;

// "file:///…" vira caminho local; qualquer outro esquema é recusado
bool resolveEntry(QString raw, const QString &baseDir, QString *out)
{
    raw = raw.trimmed();
    if (raw.isEmpty())
        return false;
    // "C:\Musicas\x.mp3" (lista feita no Windows): esse caminho não existe aqui, mas o arquivo
    // costuma estar ao lado da lista. Fica só o nome do arquivo, relativo à pasta da lista.
    static const QRegularExpression drive(QStringLiteral("^[A-Za-z]:[\\\\/]"));
    if (drive.match(raw).hasMatch()) {
        raw.replace(QLatin1Char('\\'), QLatin1Char('/'));
        raw = raw.mid(raw.lastIndexOf(QLatin1Char('/')) + 1);
        if (raw.isEmpty())
            return false;
    }
    static const QRegularExpression scheme(QStringLiteral("^([A-Za-z][A-Za-z0-9+.-]{1,15}):"));
    const auto m = scheme.match(raw);
    if (m.hasMatch()) {
        const QString s = m.captured(1).toLower();
        if (s != QLatin1String("file")) {
            // Um arquivo local pode ter ":" no nome ("Faixa 1: Abertura.mp3"): vale se existir
            const QString local = QDir::cleanPath(QDir(baseDir).filePath(raw));
            if (QFileInfo(local).isFile()) {
                *out = local;
                return true;
            }
            return false;           // http, https, rtsp, edl, av, lavf, memory, …
        }
        const QUrl url(raw);
        if (!url.isLocalFile())
            return false;
        raw = url.toLocalFile();
    }
    // Barras invertidas de listas feitas no Windows
    if (!raw.contains(QLatin1Char('/')) && raw.contains(QLatin1Char('\\')))
        raw.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (raw.contains(QChar(0)))
        return false;
    const QString abs = QDir::isAbsolutePath(raw) ? raw : QDir(baseDir).filePath(raw);
    *out = QDir::cleanPath(abs);
    return true;
}

QString decode(const QByteArray &data, bool forceUtf8)
{
    QByteArray bytes = data;
    if (bytes.startsWith("\xEF\xBB\xBF"))
        bytes.remove(0, 3);
    if (forceUtf8)
        return QString::fromUtf8(bytes);
    // .m3u antigo: UTF-8 se for válido, senão Latin-1 / Windows-1252
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString s = utf8.decode(bytes);
    if (!utf8.hasError())
        return s;
    QStringDecoder latin(QStringDecoder::Latin1);
    return latin.decode(bytes);
}

}   // namespace

Format formatForFile(const QString &file)
{
    const QString e = QFileInfo(file).suffix().toLower();
    if (e == QLatin1String("pls"))
        return Format::PLS;
    if (e == QLatin1String("m3u"))
        return Format::M3U;
    return Format::M3U8;
}

PlaylistReadResult parse(const QByteArray &data, const QString &baseDir, bool forceUtf8, bool pls)
{
    PlaylistReadResult result;
    const QString text = decode(data, forceUtf8);
    const QStringList lines = text.split(QRegularExpression(QStringLiteral("\r\n|\n|\r")));

    if (pls || text.trimmed().startsWith(QLatin1String("[playlist]"), Qt::CaseInsensitive)) {
        // [playlist] File1=… Title1=… Length1=…
        QMap<int, PlaylistEntry> byIndex;
        static const QRegularExpression kv(QStringLiteral("^\\s*(File|Title|Length)(\\d{1,6})\\s*=(.*)$"),
                                           QRegularExpression::CaseInsensitiveOption);
        for (const QString &line : lines) {
            const auto m = kv.match(line);
            if (!m.hasMatch())
                continue;
            const QString key = m.captured(1).toLower();
            const int idx = m.captured(2).toInt();
            const QString value = m.captured(3).trimmed();
            PlaylistEntry &e = byIndex[idx];
            if (key == QLatin1String("file")) {
                QString path;
                if (resolveEntry(value, baseDir, &path))
                    e.path = path;
                else
                    ++result.skipped;
            } else if (key == QLatin1String("title")) {
                e.title = value.left(1024);
            } else {
                bool ok = false;
                const qint64 secs = value.toLongLong(&ok);
                if (ok && secs > 0)
                    e.durationMs = secs * 1000;
            }
            if (byIndex.size() > kMaxEntries)
                break;
        }
        for (const PlaylistEntry &e : std::as_const(byIndex))
            if (!e.path.isEmpty())
                result.entries << e;
        return result;
    }

    // M3U / M3U8 (com ou sem #EXTM3U)
    QString pendingTitle;
    qint64 pendingDuration = -1;
    static const QRegularExpression extinf(QStringLiteral("^#EXTINF:\\s*(-?\\d+(?:\\.\\d+)?)[^,]*,(.*)$"));
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith(QLatin1Char('#'))) {
            const auto m = extinf.match(line);
            if (m.hasMatch()) {
                const double secs = m.captured(1).toDouble();
                pendingDuration = secs > 0 ? qint64(secs * 1000) : -1;
                pendingTitle = m.captured(2).trimmed().left(1024);
            }
            continue;
        }
        QString path;
        if (resolveEntry(line, baseDir, &path)) {
            result.entries << PlaylistEntry{path, pendingTitle, pendingDuration};
            if (result.entries.size() >= kMaxEntries)
                break;
        } else {
            ++result.skipped;
        }
        pendingTitle.clear();
        pendingDuration = -1;
    }
    return result;
}

PlaylistReadResult read(const QString &file)
{
    PlaylistReadResult result;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("Não foi possível abrir a lista: %1").arg(f.errorString());
        return result;
    }
    if (f.size() > kMaxFileSize) {
        result.error = QStringLiteral("A lista é grande demais (mais de 10 MB).");
        return result;
    }
    const QByteArray data = f.read(kMaxFileSize);
    const Format fmt = formatForFile(file);
    result = parse(data, QFileInfo(file).absolutePath(), fmt == Format::M3U8, fmt == Format::PLS);
    return result;
}

QByteArray serialize(const QList<PlaylistEntry> &entries, Format format, const QString &baseDir, bool relative)
{
    const QDir base(baseDir);
    auto pathFor = [&](const QString &p) {
        if (relative && !baseDir.isEmpty()) {
            const QString rel = base.relativeFilePath(p);
            if (!rel.startsWith(QLatin1String("../../../")))
                return rel;
        }
        return p;
    };
    auto clean = [](QString s) {
        s.replace(QLatin1Char('\n'), QLatin1Char(' '));
        s.replace(QLatin1Char('\r'), QLatin1Char(' '));
        return s;
    };

    QString out;
    if (format == Format::PLS) {
        out += QStringLiteral("[playlist]\n");
        int n = 0;
        for (const PlaylistEntry &e : entries) {
            ++n;
            out += QStringLiteral("File%1=%2\n").arg(n).arg(clean(pathFor(e.path)));
            if (!e.title.isEmpty())
                out += QStringLiteral("Title%1=%2\n").arg(n).arg(clean(e.title));
            out += QStringLiteral("Length%1=%2\n").arg(n).arg(e.durationMs > 0 ? e.durationMs / 1000 : -1);
        }
        out += QStringLiteral("NumberOfEntries=%1\nVersion=2\n").arg(n);
        return out.toUtf8();
    }
    out += QStringLiteral("#EXTM3U\n");
    for (const PlaylistEntry &e : entries) {
        if (!e.title.isEmpty() || e.durationMs > 0)
            out += QStringLiteral("#EXTINF:%1,%2\n").arg(e.durationMs > 0 ? e.durationMs / 1000 : -1).arg(clean(e.title));
        out += clean(pathFor(e.path)) + QLatin1Char('\n');
    }
    if (format == Format::M3U) {
        // .m3u "clássico": Latin-1 quando todos os caracteres cabem, senão UTF-8
        bool latin = true;
        for (const QChar c : std::as_const(out))
            if (c.unicode() > 0xFF) { latin = false; break; }
        return latin ? out.toLatin1() : out.toUtf8();
    }
    return out.toUtf8();
}

bool write(const QString &file, const QList<PlaylistEntry> &entries, Format format, bool relative, QString *error)
{
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly)) {
        if (error)
            *error = out.errorString();
        return false;
    }
    out.write(serialize(entries, format, QFileInfo(file).absolutePath(), relative));
    if (!out.commit()) {
        if (error)
            *error = out.errorString();
        return false;
    }
    return true;
}

}   // namespace PlaylistIO
