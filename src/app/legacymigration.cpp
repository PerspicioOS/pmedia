// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "legacymigration.h"

#include "core/database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

namespace {

constexpr char kOldDesktopId[] = "audire.desktop";
constexpr char kNewDesktopId[] = "pmedia.desktop";

void updateMimeappsList(const QString &path)
{
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        return;
    const QByteArray original = in.readAll();
    in.close();
    if (!original.contains(kOldDesktopId))
        return;

    QByteArrayList lines = original.split('\n');
    for (QByteArray &line : lines) {
        const qsizetype eq = line.indexOf('=');
        if (eq < 0 || line.startsWith('#') || !line.contains(kOldDesktopId))
            continue;
        QByteArrayList out;
        for (const QByteArray &id : line.mid(eq + 1).split(';')) {
            const QByteArray t = id.trimmed();
            const QByteArray n = t == kOldDesktopId ? QByteArray(kNewDesktopId) : id;
            if (n.trimmed() != kNewDesktopId || !out.contains(n))
                out << n;                   // o novo aparece uma vez só, na posição mais alta
        }
        line = line.left(eq + 1) + out.join(';');
    }
    const QByteArray updated = lines.join('\n');
    if (updated == original)
        return;
    QSaveFile f(path);                      // gravação atômica: ou troca tudo, ou nada
    if (!f.open(QIODevice::WriteOnly) || f.write(updated) != updated.size() || !f.commit())
        qWarning("PMedia: não foi possível atualizar %s", qPrintable(path));
}

constexpr auto kOwnerOnlyFile = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

// Copia para um nome temporário e só então dá o nome final (que nunca é sobrescrito)
bool copyFile(const QString &from, const QString &to)
{
    if (!QFile::exists(from) || QFile::exists(to))
        return true;
    if (!QDir().mkpath(QFileInfo(to).absolutePath()))
        return false;
    const QString tmp = to + QStringLiteral(".migrando");
    QFile::remove(tmp);
    return QFile::copy(from, tmp) && (QFile::rename(tmp, to) || QFile::exists(to));
}

// O próprio SQLite faz a cópia: sai completa e coerente mesmo que o Audire tenha fechado mal
// (alterações ainda no arquivo -wal) ou continue aberto. O original é aberto só para leitura.
bool copyDatabase(const QString &from, const QString &to)
{
    if (!QFile::exists(from) || QFile::exists(to))
        return true;
    if (!QDir().mkpath(QFileInfo(to).absolutePath()))
        return false;
    const QString tmp = to + QStringLiteral(".migrando");
    QFile::remove(tmp);
    const QString connection = QStringLiteral("pmedia-migration");
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        db.setDatabaseName(from);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=5000"));
        if (db.open()) {
            QSqlQuery q(db);
            q.prepare(QStringLiteral("VACUUM INTO ?"));
            q.addBindValue(tmp);
            ok = q.exec();
            if (!ok)
                qWarning("PMedia: %s", qPrintable(q.lastError().text()));
        }
    }
    QSqlDatabase::removeDatabase(connection);
    if (!ok) {
        QFile::remove(tmp);
        return false;
    }
    QFile::setPermissions(tmp, kOwnerOnlyFile);
    return QFile::rename(tmp, to) || QFile::exists(to);
}

}   // namespace

namespace LegacyMigration {

void fileAssociations()
{
    const QStringList dirs{
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation),
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications"),
    };
    for (const QString &dir : dirs)
        for (const QString &name : QDir(dir).entryList({QStringLiteral("*mimeapps.list")}, QDir::Files))
            updateMimeappsList(dir + QLatin1Char('/') + name);
}

void userData()
{
    // Mesma pasta-mãe, nome antigo: …/pmedia/library.db → …/audire/library.db
    const auto legacy = [](const QString &file) {
        const QFileInfo fi(file);
        return QFileInfo(fi.absolutePath()).absolutePath() + QStringLiteral("/audire/") + fi.fileName();
    };
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                           + QStringLiteral("/Perspicio/");
    const QString library = Database::defaultLibraryFile();
    const QString state = Database::defaultStateFile();

    // Uma vez só: depois, limpar dados no PMedia não traz os antigos de volta
    QFile marker(QFileInfo(state).absolutePath() + QStringLiteral("/migrated-from-audire"));
    if (marker.exists()
        || (!QFile::exists(config + QStringLiteral("Audire.conf")) && !QFile::exists(legacy(library))
            && !QFile::exists(legacy(state))))
        return;

    const bool configOk = copyFile(config + QStringLiteral("Audire.conf"), config + QStringLiteral("PMedia.conf"));
    const bool libraryOk = copyDatabase(legacy(library), library);
    const bool stateOk = copyDatabase(legacy(state), state);
    if (!configOk || !libraryOk || !stateOk)
        qWarning("PMedia: não foi possível copiar todos os dados do Audire; os originais continuam em %s e %s",
                 qPrintable(QFileInfo(legacy(library)).absolutePath()), qPrintable(QFileInfo(legacy(state)).absolutePath()));
    QDir().mkpath(QFileInfo(state).absolutePath());
    if (!marker.open(QIODevice::WriteOnly))
        qWarning("PMedia: não foi possível gravar %s", qPrintable(marker.fileName()));
}

}   // namespace LegacyMigration
