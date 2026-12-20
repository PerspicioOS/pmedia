// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QVariantMap>

// Um item da fila. A fila guarda só caminhos e o que a interface precisa mostrar; tirar um item
// da fila nunca apaga o arquivo.
struct QueueItem
{
    quint64 uid = 0;            // identidade estável dentro da sessão (sobrevive a reordenações)
    QString path;
    QString title;              // já com o nome do arquivo quando não há etiqueta
    QString artist;
    QString album;
    qint64 durationMs = 0;
    int kind = 0;               // MediaFormats::Kind (0 desconhecido, 1 áudio, 2 vídeo)
};

// Fila de reprodução única para áudio e vídeo.
//
// Ordem de reprodução:
//  - normal: a ordem da lista;
//  - aleatória: uma permutação guardada à parte (m_order). Itens novos entram em posição
//    aleatória entre os que ainda não tocaram; "anterior" volta pelo caminho já percorrido.
// Repetição: desligada, repetir a lista ou repetir a faixa (a faixa só se repete sozinha; com
// "próxima" o usuário sempre avança).
class PlayQueue : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(int repeatMode READ repeatMode WRITE setRepeatMode NOTIFY repeatModeChanged)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY countChanged)

public:
    enum Roles { PathRole = Qt::UserRole + 1, TitleRole, ArtistRole, AlbumRole, DurationRole,
                 KindRole, UidRole, CurrentRole };
    enum Repeat { RepeatOff = 0, RepeatAll = 1, RepeatOne = 2 };
    Q_ENUM(Repeat)

    explicit PlayQueue(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_items.size()); }
    int currentIndex() const { return m_current; }
    bool shuffle() const { return m_shuffle; }
    void setShuffle(bool on);
    int repeatMode() const { return m_repeat; }
    void setRepeatMode(int mode);
    qint64 totalDurationMs() const;

    const QList<QueueItem> &items() const { return m_items; }
    const QueueItem *at(int row) const;
    const QueueItem *current() const { return at(m_current); }
    int indexOfUid(quint64 uid) const;

    // Edição. Devolvem a linha do primeiro item inserido.
    int append(const QList<QueueItem> &items);
    int insertNext(const QList<QueueItem> &items);        // logo depois do atual
    int insertAt(int row, const QList<QueueItem> &items);
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void removeRows(const QList<int> &rows);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void clear();
    void replace(const QList<QueueItem> &items, int current);

    void setCurrentIndex(int row);

    // Próximo e anterior segundo a ordem (normal ou aleatória) e a repetição.
    // automatic = fim natural da faixa (repetir faixa vale); false = botão "próxima".
    // -1 = acabou.
    int nextIndex(bool automatic) const;
    int previousIndex() const;

    // Atualiza título, artista, álbum, duração e tipo depois de ler os metadados
    void updateItem(quint64 uid, const QString &title, const QString &artist, const QString &album,
                    qint64 durationMs, int kind);

    Q_INVOKABLE QVariantMap get(int row) const;

    // Para testes: semente fixa do aleatório
    void setRandomSeed(quint32 seed) { m_seed = seed; m_seeded = true; }

signals:
    void countChanged();
    void currentIndexChanged();
    void shuffleChanged();
    void repeatModeChanged();
    void currentRemoved();              // o item que estava tocando saiu da fila

private:
    quint64 nextUid() { return ++m_uidCounter; }
    void rebuildOrder(bool keepPlayed);
    void insertIntoOrder(const QList<quint64> &uids);
    int orderPosOfCurrent() const;
    quint32 random(quint32 bound);
    void emitCurrentRoleChange(int oldRow, int newRow);

    QList<QueueItem> m_items;
    int m_current = -1;
    bool m_shuffle = false;
    int m_repeat = RepeatOff;
    QList<quint64> m_order;             // ordem aleatória, por uid
    quint64 m_uidCounter = 0;
    quint32 m_seed = 0;
    bool m_seeded = false;
};
