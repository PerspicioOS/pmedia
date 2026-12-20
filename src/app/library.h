// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QAbstractListModel>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QVariantList>

class LibraryScanner;

// Biblioteca musical local: pastas autorizadas, indexação em segundo plano, favoritos e listas
// de reprodução. Exposta ao QML como o singleton "Library".
class Library : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QStringList folders READ folders NOTIFY foldersChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scanDone READ scanDone NOTIFY scanProgressChanged)
    Q_PROPERTY(int scanTotal READ scanTotal NOTIFY scanProgressChanged)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY contentChanged)
    Q_PROPERTY(int revision READ revision NOTIFY contentChanged)       // muda a cada atualização do índice
    Q_PROPERTY(int playlistRevision READ playlistRevision NOTIFY playlistsChanged)

public:
    // Sem argumento padrão de propósito (veja Settings): o QML usa create() e a mesma instância
    explicit Library(QObject *parent);
    explicit Library(const QString &databaseFile, QObject *parent = nullptr);
    ~Library() override;

    static Library *instance();
    static Library *create(QQmlEngine *, QJSEngine *);

    QString databaseFile() const { return m_dbFile; }
    QString connectionName() const { return m_connection; }

    QStringList folders() const { return m_folders; }
    bool scanning() const { return m_scanning; }
    int scanDone() const { return m_scanDone; }
    int scanTotal() const { return m_scanTotal; }
    int trackCount() const;
    int revision() const { return m_revision; }
    int playlistRevision() const { return m_playlistRevision; }

    // Pastas. Devolve uma mensagem para o usuário (vazio = deu certo).
    Q_INVOKABLE QString addFolder(const QString &pathOrUrl);
    Q_INVOKABLE void removeFolder(const QString &path);
    Q_INVOKABLE void rescan(bool full = false);
    Q_INVOKABLE void cancelScan();
    Q_INVOKABLE int clearIndex();               // esvazia o índice (as pastas continuam)

    // Favoritos
    Q_INVOKABLE bool isFavorite(const QString &path) const;
    Q_INVOKABLE bool toggleFavorite(const QString &path);
    Q_INVOKABLE bool contains(const QString &path) const;

    // Detalhes de uma faixa indexada (para a janela de informações)
    Q_INVOKABLE QVariantMap trackDetails(const QString &path) const;

    // Listas de reprodução (guardadas no banco; cada item é um caminho de arquivo)
    Q_INVOKABLE QVariantList playlists() const;                       // [{id, name, count}]
    Q_INVOKABLE int createPlaylist(const QString &name, const QStringList &paths = {});
    Q_INVOKABLE bool renamePlaylist(int id, const QString &name);
    Q_INVOKABLE bool deletePlaylist(int id);
    Q_INVOKABLE QVariantList playlistItems(int id) const;             // [{path, title, durationMs, exists}]
    Q_INVOKABLE QString playlistName(int id) const;
    Q_INVOKABLE bool addToPlaylist(int id, const QStringList &paths);
    Q_INVOKABLE bool removeFromPlaylist(int id, const QList<int> &positions);
    Q_INVOKABLE bool movePlaylistItem(int id, int from, int to);
    Q_INVOKABLE QString importPlaylist(const QString &fileOrUrl);     // mensagem para o usuário
    Q_INVOKABLE QString exportPlaylist(int id, const QString &fileOrUrl);

    // Títulos conhecidos no índice (para a fila mostrar nomes sem abrir o arquivo)
    struct Brief { QString title, artist, album; qint64 durationMs = 0; bool found = false; };
    Brief brief(const QString &path) const;

signals:
    void foldersChanged();
    void scanningChanged();
    void scanProgressChanged();
    void contentChanged();
    void playlistsChanged();
    void notify(const QString &message);
    void startScan(const QStringList &folders, bool full);   // interno (para a thread)

private:
    void init();
    void loadFolders();
    void setPlaylistItems(int id, const QStringList &paths, const QStringList &titles, const QList<qint64> &durations);
    void bump();

    QString m_dbFile;
    QString m_connection;
    QStringList m_folders;
    QThread m_thread;
    LibraryScanner *m_scanner = nullptr;
    bool m_scanning = false;
    bool m_rescanPending = false;
    bool m_rescanFull = false;
    int m_scanDone = 0;
    int m_scanTotal = 0;
    int m_revision = 0;
    int m_playlistRevision = 0;
    QTimer m_bumpTimer;
};

// Lista de faixas da biblioteca, carregada aos poucos (blocos de 200 conforme a rolagem): uma
// biblioteca com dezenas de milhares de músicas não vai inteira para a memória.
class TracksModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY queryChanged)   // all, favorites, recent, album, artist, genre, folder
    Q_PROPERTY(QVariantMap filterValue READ filterValue WRITE setFilterValue NOTIFY queryChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY queryChanged)
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY queryChanged)              // title, artist, album, duration, added
    Q_PROPERTY(bool descending READ descending WRITE setDescending NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)                              // total (não só o carregado)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY countChanged)

public:
    enum Roles { PathRole = Qt::UserRole + 1, TitleRole, ArtistRole, AlbumRole, AlbumArtistRole,
                 DurationRole, TrackRole, DiscRole, YearRole, GenreRole, FavoriteRole, CodecRole };

    explicit TracksModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

    QString category() const { return m_category; }
    void setCategory(const QString &c);
    QVariantMap filterValue() const { return m_filterValue; }
    void setFilterValue(const QVariantMap &v);
    QString search() const { return m_search; }
    void setSearch(const QString &s);
    QString sort() const { return m_sort; }
    void setSort(const QString &s);
    bool descending() const { return m_desc; }
    void setDescending(bool d);
    int count() const { return m_total; }
    qint64 totalDurationMs() const { return m_totalDuration; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE QVariantMap get(int row);
    // Todos os caminhos da consulta atual, na ordem (para "tocar tudo")
    Q_INVOKABLE QStringList allPaths() const;

signals:
    void queryChanged();
    void countChanged();

private:
    struct Row { QString path, title, artist, album, albumArtist, genre, codec;
                 qint64 duration = 0; int track = 0, disc = 0, year = 0; bool favorite = false; };
    QString whereClause(QVariantList *binds) const;
    QString orderClause() const;
    void scheduleReload();

    QList<Row> m_rows;
    QString m_category = QStringLiteral("all");
    QVariantMap m_filterValue;
    QString m_search;
    QString m_sort = QStringLiteral("title");
    bool m_desc = false;
    int m_total = 0;
    qint64 m_totalDuration = 0;
    QTimer m_reloadTimer;
};

// Agrupamentos da biblioteca: álbuns, artistas, gêneros ou pastas
class CategoryModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY queryChanged)        // album, artist, genre, folder
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles { NameRole = Qt::UserRole + 1, SubtitleRole, CountRole, CoverPathRole, FilterRole, YearRole };

    explicit CategoryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString kind() const { return m_kind; }
    void setKind(const QString &k);
    QString search() const { return m_search; }
    void setSearch(const QString &s);
    int count() const { return int(m_rows.size()); }

    Q_INVOKABLE void reload();
    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void queryChanged();
    void countChanged();

private:
    struct Row { QString name, subtitle, coverPath; int count = 0; int year = 0; QVariantMap filter; };
    QList<Row> m_rows;
    QString m_kind = QStringLiteral("album");
    QString m_search;
    QTimer m_reloadTimer;
};
