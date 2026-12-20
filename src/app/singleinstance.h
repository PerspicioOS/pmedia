// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QStringList>

class QLocalServer;
class QLocalSocket;

// Uma só janela do Audire por usuário: "audire musica.flac" com o Audire já aberto entrega o
// arquivo para a janela existente (mesmo padrão do Textus).
//
// A conversa é por um soquete local em $XDG_RUNTIME_DIR (só o próprio usuário tem acesso).
// Só caminhos ABSOLUTOS de arquivos passam por ele, como texto (JSON); nada é executado e nenhum
// valor recebido vira opção do motor de reprodução.
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);
    ~SingleInstance() override;

    static QString socketPath();

    // Cliente: entrega os arquivos a um Audire aberto. Devolve false se não houver nenhum.
    // enqueue = só acrescentar à fila (sem interromper o que está tocando).
    static bool sendToRunning(const QStringList &files, bool enqueue);

    // Servidor: passa a receber pedidos
    bool listen();

signals:
    void filesRequested(const QStringList &files, bool enqueue);

private:
    void onConnection();
    QLocalServer *m_server = nullptr;
};
