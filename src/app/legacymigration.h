// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

// Continuidade com o Audire (nome do PMedia na versão 0.1.0). Os dados são COPIADOS para os nomes
// novos: nada do Audire é apagado ou alterado, e nada que o PMedia já tenha é sobrescrito.
namespace LegacyMigration {
    // Associações de arquivos do usuário (mimeapps.list): troca o atalho antigo pelo novo, sem
    // mexer em mais nada no arquivo. Não faz nada se o antigo não aparecer.
    void fileAssociations();
    // Configurações, biblioteca, favoritos, listas, retomada, recentes e fila. Chamar depois de
    // criar o aplicativo e antes de Settings, StateStore e Library.
    void userData();
}
