// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Audire
import Perspicio.UI

// Configurações do Audire, no mesmo padrão do Vox e do Textus. Tudo é salvo na hora
// (~/.config/Perspicio/Audire.conf).
GlassWindow {
    id: settingsWindow

    property string page: "appearance"

    width: 820
    height: 620
    minimumWidth: 660
    minimumHeight: 460
    title: qsTr("Configurações do Audire")
    frameColor: Qt.rgba(Theme.windowBg.r, Theme.windowBg.g, Theme.windowBg.b,
                        Theme.blur && Settings.blur ? Settings.opacity / 100 : Math.max(0.95, Settings.opacity / 100))

    Shortcut { sequence: "Escape"; onActivated: settingsWindow.close() }

    component Heading: Text {
        Layout.fillWidth: true
        Layout.topMargin: 14
        Layout.bottomMargin: 2
        color: Theme.subtext
        font.pixelSize: Theme.fontCaption
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
    }
    component Line: Separator { Layout.fillWidth: true }
    component Info: Text {
        Layout.fillWidth: true
        color: Theme.subtext
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }
    component Page_: ColumnLayout {
        x: 22
        width: parent.width - 44
        spacing: 0
    }

    readonly property var pageTitles: ({
        appearance: qsTr("Aparência"), audio: qsTr("Áudio"), video: qsTr("Vídeo"), subtitles: qsTr("Legendas"),
        library: qsTr("Biblioteca"), behavior: qsTr("Comportamento"), about: qsTr("Sobre")
    })

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Sidebar {
            title: qsTr("Configurações")
            cornerRadius: settingsWindow.innerCornerRadius
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true

            component PageItem: SidebarItem {
                id: pi
                property string key
                current: settingsWindow.page === pi.key
                onClicked: settingsWindow.page = pi.key
            }
            PageItem { key: "appearance"; text: qsTr("Aparência"); iconSource: "image://icon/preferences-desktop-theme" + (Theme.dark ? "@dark" : "") }
            PageItem { key: "audio"; text: qsTr("Áudio"); iconSource: "image://icon/audio-volume-high" + (Theme.dark ? "@dark" : "") }
            PageItem { key: "video"; text: qsTr("Vídeo"); iconSource: "image://icon/video-x-generic" + (Theme.dark ? "@dark" : "") }
            PageItem { key: "subtitles"; text: qsTr("Legendas"); iconSource: "image://icon/media-view-subtitles-symbolic" + (Theme.dark ? "@dark" : "") }
            PageItem { key: "library"; text: qsTr("Biblioteca"); iconSource: "image://icon/folder-music" + (Theme.dark ? "@dark" : "") }
            PageItem { key: "behavior"; text: qsTr("Comportamento"); iconSource: "image://icon/preferences-system" + (Theme.dark ? "@dark" : "") }
            PageItem { key: "about"; text: qsTr("Sobre"); iconSource: "image://icon/help-about" + (Theme.dark ? "@dark" : "") }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            TitleBar {
                leftMargin: 18
                Text {
                    Layout.fillWidth: true
                    text: settingsWindow.pageTitles[settingsWindow.page]
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.Heading
                }
            }

            Flickable {
                id: flick
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentHeight: pages.implicitHeight + 28
                boundsBehavior: Flickable.StopAtBounds
                ScrollIndicator.vertical: ScrollIndicator {}

                Item {
                    id: pages
                    width: flick.width
                    implicitHeight: {
                        for (let i = 0; i < children.length; ++i)
                            if (children[i].visible) return children[i].implicitHeight
                        return 0
                    }

                    // ---------- Aparência ----------
                    Page_ {
                        visible: settingsWindow.page === "appearance"
                        Heading { text: qsTr("JANELA") }
                        SettingRow {
                            text: qsTr("Tema")
                            description: qsTr("Claro, escuro ou igual ao sistema.")
                            OptionSelector {
                                options: [{ value: "system", text: qsTr("Igual ao sistema") }, { value: "light", text: qsTr("Claro") }, { value: "dark", text: qsTr("Escuro") }]
                                value: Settings.theme
                                onActivated: v => Settings.theme = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Transparência do fundo")
                            description: qsTr("Opacidade da janela. Mínimo de 74%. Vídeos nunca ficam transparentes.")
                            Row {
                                spacing: 10
                                GlassSlider {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 160
                                    from: 74; to: 100; stepSize: 1
                                    value: Settings.opacity
                                    onMoved: Settings.opacity = Math.round(value)
                                    Accessible.name: qsTr("Opacidade do fundo")
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 44
                                    text: Settings.opacity + "%"
                                    color: Theme.text
                                    font.pixelSize: Theme.fontBody
                                }
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Desfoque do fundo")
                            description: qsTr("Feito pelo KDE Plasma. Desligado, o fundo fica mais firme (95%).")
                            SettingSwitch { checked: Settings.blur; Accessible.name: qsTr("Desfoque do fundo"); onToggled: c => Settings.blur = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Cor de destaque")
                            description: qsTr("Segue a cor de destaque escolhida nas configurações do sistema.")
                            Rectangle { width: 26; height: 26; radius: 13; color: Theme.accent; border.color: Theme.border }
                        }
                        Heading { text: qsTr("CAPA DO ÁLBUM") }
                        SettingRow {
                            text: qsTr("Tom da capa no fundo")
                            description: qsTr("Um tom discreto tirado das cores da capa, calculado aqui mesmo, sem internet.")
                            SettingSwitch { checked: Settings.coverTint; Accessible.name: qsTr("Tom da capa no fundo"); onToggled: c => Settings.coverTint = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Capa desfocada ao fundo")
                            description: qsTr("A própria capa, bem suave, atrás do Tocando agora.")
                            SettingSwitch { checked: Settings.coverBackdrop; Accessible.name: qsTr("Capa desfocada ao fundo"); onToggled: c => Settings.coverBackdrop = c }
                        }
                        Heading { text: qsTr("CONTROLES") }
                        SettingRow {
                            text: qsTr("Ocultar os controles do vídeo")
                            description: qsTr("Durante a reprodução, depois de alguns segundos sem mexer o mouse.")
                            OptionSelector {
                                options: [{ value: 2, text: qsTr("Após 2 s") }, { value: 3, text: qsTr("Após 3 s") }, { value: 5, text: qsTr("Após 5 s") },
                                          { value: 10, text: qsTr("Após 10 s") }, { value: 0, text: qsTr("Nunca") }]
                                value: Settings.controlsHideDelay
                                onActivated: v => Settings.controlsHideDelay = v
                            }
                        }
                    }

                    // ---------- Áudio ----------
                    Page_ {
                        visible: settingsWindow.page === "audio"
                        Info {
                            Layout.topMargin: 12
                            text: qsTr("De fábrica, o som sai exatamente como está no arquivo: nenhum efeito, normalização ou equalização é aplicado sem você ligar.")
                        }
                        Heading { text: qsTr("SAÍDA") }
                        SettingRow {
                            text: qsTr("Dispositivo de saída")
                            description: qsTr("Alto-falantes, fones, HDMI ou Bluetooth, pelo PipeWire.")
                            OptionSelector {
                                options: {
                                    const list = [{ value: "", text: qsTr("Automático (sistema)") }]
                                    for (const d of Player.engine.audioDevices) {
                                        if (d.name === "auto") continue
                                        list.push({ value: d.name, text: d.description || d.name })
                                    }
                                    return list
                                }
                                value: Settings.audioDevice
                                onActivated: v => Settings.audioDevice = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Volume ao abrir")
                            description: Settings.volumeMode === "fixed" ? qsTr("Sempre começa neste volume.") : qsTr("Continua com o volume da última vez.")
                            Row {
                                spacing: 8
                                NumberStepper {
                                    visible: Settings.volumeMode === "fixed"
                                    anchors.verticalCenter: parent.verticalCenter
                                    value: Settings.initialVolume
                                    from: 0; to: 100; stepSize: 5
                                    suffix: "%"
                                    accessibleName: qsTr("Volume inicial")
                                    onEdited: v => Settings.initialVolume = v
                                }
                                OptionSelector {
                                    options: [{ value: "remember", text: qsTr("Último usado") }, { value: "fixed", text: qsTr("Fixo") }]
                                    value: Settings.volumeMode
                                    onActivated: v => Settings.volumeMode = v
                                }
                            }
                        }
                        Heading { text: qsTr("VOLUME E EFEITOS") }
                        SettingRow {
                            text: qsTr("ReplayGain")
                            description: qsTr("Usa as etiquetas de ganho gravadas nos arquivos para igualar o volume entre músicas ou álbuns.")
                            OptionSelector {
                                options: [{ value: "no", text: qsTr("Desligado") }, { value: "track", text: qsTr("Por faixa") }, { value: "album", text: qsTr("Por álbum") }]
                                value: Settings.replayGain
                                onActivated: v => Settings.replayGain = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Normalização de volume")
                            description: qsTr("Aproxima o volume de trechos baixos e altos. Altera a dinâmica do som.")
                            SettingSwitch { checked: Settings.normalize; Accessible.name: qsTr("Normalização de volume"); onToggled: c => Settings.normalize = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Equalizador")
                            description: Settings.eqEnabled ? qsTr("Ligado") : qsTr("Desligado")
                            PillButton { text: qsTr("Abrir equalizador"); onClicked: AudireApp.openEqualizer() }
                        }
                        Heading { text: qsTr("TRANSIÇÕES") }
                        SettingRow {
                            text: qsTr("Reprodução sem intervalos")
                            description: qsTr("Emenda faixas seguidas sem silêncio (álbuns ao vivo, música clássica). Funciona entre arquivos com o mesmo formato de áudio.")
                            SettingSwitch { checked: Settings.gapless; Accessible.name: qsTr("Reprodução sem intervalos"); onToggled: c => Settings.gapless = c }
                        }
                    }

                    // ---------- Vídeo ----------
                    Page_ {
                        visible: settingsWindow.page === "video"
                        Heading { text: qsTr("DECODIFICAÇÃO") }
                        SettingRow {
                            text: qsTr("Aceleração por hardware")
                            description: qsTr("Automática usa a placa de vídeo quando é seguro e volta ao processador se algo falhar.")
                            OptionSelector {
                                options: [{ value: "auto", text: qsTr("Automática") }, { value: "hardware", text: qsTr("Por hardware") }, { value: "software", text: qsTr("Só por software") }]
                                value: Settings.hwdec
                                onActivated: v => Settings.hwdec = v
                            }
                        }
                        Info {
                            visible: Player.mode === "video"
                            Layout.bottomMargin: 8
                            text: Player.engine.hwdecCurrent !== "" && Player.engine.hwdecCurrent !== "no"
                                  ? qsTr("Em uso agora: por hardware (%1).").arg(Player.engine.hwdecCurrent)
                                  : qsTr("Em uso agora: por software.")
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Qualidade da imagem")
                            description: qsTr("Rápida economiza bateria; Alta deixa a ampliação mais nítida e usa mais a placa de vídeo.")
                            OptionSelector {
                                options: [{ value: "fast", text: qsTr("Rápida") }, { value: "default", text: qsTr("Padrão") }, { value: "high", text: qsTr("Alta") }]
                                value: Settings.renderQuality
                                onActivated: v => Settings.renderQuality = v
                            }
                        }
                        Heading { text: qsTr("REPRODUÇÃO") }
                        SettingRow {
                            text: qsTr("Proporção padrão")
                            description: qsTr("A proporção original do arquivo é sempre respeitada, a menos que você escolha outra.")
                            OptionSelector {
                                options: [{ value: "auto", text: qsTr("Do arquivo") }, { value: "16:9", text: "16:9" }, { value: "4:3", text: "4:3" }, { value: "2.35:1", text: "2,35:1" }]
                                value: Settings.defaultAspect
                                onActivated: v => Settings.defaultAspect = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Velocidade padrão")
                            description: qsTr("Só para vídeos. Músicas tocam sempre na velocidade normal.")
                            OptionSelector {
                                options: [{ value: 0.75, text: "0,75×" }, { value: 1.0, text: qsTr("Normal") }, { value: 1.25, text: "1,25×" }, { value: 1.5, text: "1,5×" }, { value: 2.0, text: "2×" }]
                                value: Settings.defaultSpeed
                                onActivated: v => Settings.defaultSpeed = v
                            }
                        }
                        Heading { text: qsTr("TELA CHEIA") }
                        SettingRow {
                            text: qsTr("Abrir vídeos em tela cheia")
                            SettingSwitch { checked: Settings.fullscreenOnVideo; Accessible.name: qsTr("Abrir vídeos em tela cheia"); onToggled: c => Settings.fullscreenOnVideo = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Sair da tela cheia quando o vídeo terminar")
                            SettingSwitch { checked: Settings.exitFullscreenOnEnd; Accessible.name: qsTr("Sair da tela cheia no fim"); onToggled: c => Settings.exitFullscreenOnEnd = c }
                        }
                        Heading { text: qsTr("CAPTURA DE QUADRO") }
                        SettingRow {
                            text: qsTr("Salvar capturas em")
                            description: AudireApp.displayPath(Settings.screenshotFolder)
                            PillButton { text: qsTr("Escolher…"); onClicked: shotFolderDialog.open() }
                        }
                        Info { text: qsTr("Ctrl+S durante o vídeo salva o quadro em PNG, na resolução original, sem legendas nem controles.") }
                    }

                    // ---------- Legendas ----------
                    Page_ {
                        visible: settingsWindow.page === "subtitles"
                        Heading { text: qsTr("IDIOMAS") }
                        SettingRow {
                            text: qsTr("Legenda preferida")
                            description: qsTr("Códigos separados por vírgula, em ordem de preferência (ex.: pt-BR,pt,por).")
                            GlassTextField {
                                width: 200
                                text: Settings.subtitleLanguages
                                onEditingFinished: Settings.subtitleLanguages = text
                                Accessible.name: qsTr("Idiomas de legenda")
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Áudio preferido")
                            description: qsTr("Para vídeos com várias faixas de áudio (ex.: por,eng). Vazio = a faixa padrão do arquivo.")
                            GlassTextField {
                                width: 200
                                text: Settings.audioLanguages
                                onEditingFinished: Settings.audioLanguages = text
                                Accessible.name: qsTr("Idiomas de áudio")
                            }
                        }
                        Heading { text: qsTr("APARÊNCIA") }
                        // Prévia
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            Layout.preferredHeight: 90
                            radius: Theme.itemRadius
                            color: "#202428"
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: parent.height * (Settings.subtitlePosition / 100) - height - 6
                                text: qsTr("Exemplo de legenda")
                                color: Settings.subtitleColor
                                font.family: Settings.subtitleFont !== "" ? Settings.subtitleFont : Qt.application.font.family
                                font.pixelSize: Settings.subtitleSize * 0.45
                                style: Settings.subtitleBorder > 0 ? Text.Outline : Text.Normal
                                styleColor: Settings.subtitleBorderColor
                            }
                        }
                        SettingRow {
                            text: qsTr("Fonte")
                            description: qsTr("Nome da fonte instalada. Vazio = fonte padrão.")
                            GlassTextField {
                                width: 200
                                text: Settings.subtitleFont
                                placeholderText: qsTr("Padrão")
                                onEditingFinished: Settings.subtitleFont = text
                                Accessible.name: qsTr("Fonte das legendas")
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Tamanho")
                            NumberStepper {
                                value: Settings.subtitleSize
                                from: 20; to: 100; stepSize: 2
                                accessibleName: qsTr("Tamanho da legenda")
                                onEdited: v => Settings.subtitleSize = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Cor")
                            OptionSelector {
                                options: [{ value: "#FFFFFF", text: qsTr("Branco") }, { value: "#FFE14D", text: qsTr("Amarelo") },
                                          { value: "#D9D9D9", text: qsTr("Cinza claro") }, { value: "#7FE0FF", text: qsTr("Ciano") }]
                                value: Settings.subtitleColor
                                onActivated: v => Settings.subtitleColor = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Posição")
                            description: qsTr("100% = na base da imagem.")
                            Row {
                                spacing: 10
                                GlassSlider {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 140
                                    from: 50; to: 100; stepSize: 1
                                    value: Settings.subtitlePosition
                                    onMoved: Settings.subtitlePosition = Math.round(value)
                                    Accessible.name: qsTr("Posição da legenda")
                                }
                                Text { anchors.verticalCenter: parent.verticalCenter; width: 44; text: Settings.subtitlePosition + "%"; color: Theme.text; font.pixelSize: Theme.fontBody }
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Contorno")
                            Row {
                                spacing: 8
                                NumberStepper {
                                    anchors.verticalCenter: parent.verticalCenter
                                    value: Settings.subtitleBorder
                                    from: 0; to: 6; stepSize: 0.5; decimals: 1
                                    accessibleName: qsTr("Espessura do contorno")
                                    onEdited: v => Settings.subtitleBorder = v
                                }
                                OptionSelector {
                                    options: [{ value: "#000000", text: qsTr("Preto") }, { value: "#3A3A3A", text: qsTr("Cinza escuro") }, { value: "#0B2A4A", text: qsTr("Azul-marinho") }]
                                    value: Settings.subtitleBorderColor
                                    onActivated: v => Settings.subtitleBorderColor = v
                                }
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Manter o estilo das legendas ASS e SSA")
                            description: qsTr("Legendas com estilo próprio (cores, posições, karaokê) aparecem como o autor fez. Desligado, usam o estilo acima.")
                            SettingSwitch { checked: Settings.subtitleKeepAssStyle; Accessible.name: qsTr("Manter estilo ASS e SSA"); onToggled: c => Settings.subtitleKeepAssStyle = c }
                        }
                        Info {
                            Layout.topMargin: 10
                            text: qsTr("O Audire carrega legendas do arquivo de vídeo e da mesma pasta (mesmo nome do vídeo). Nada é baixado da internet.")
                        }
                    }

                    // ---------- Biblioteca ----------
                    Page_ {
                        visible: settingsWindow.page === "library"
                        Heading { text: qsTr("PASTAS DA BIBLIOTECA") }
                        Info { text: qsTr("Só estas pastas são lidas. Nada é copiado, movido ou alterado nelas.") }
                        Repeater {
                            model: Library.folders
                            delegate: SettingRow {
                                id: folderRow
                                required property string modelData
                                text: AudireApp.displayPath(folderRow.modelData)
                                PillButton { text: qsTr("Remover"); onClicked: Library.removeFolder(folderRow.modelData) }
                            }
                        }
                        RowLayout {
                            Layout.topMargin: 8
                            spacing: 8
                            PillButton { text: qsTr("Adicionar pasta…"); primary: true; onClicked: libFolderDialog.open() }
                            PillButton { text: qsTr("Atualizar agora"); enabled: Library.folders.length > 0 && !Library.scanning; onClicked: Library.rescan(false) }
                            PillButton { text: qsTr("Ler tudo de novo"); enabled: Library.folders.length > 0 && !Library.scanning; onClicked: Library.rescan(true) }
                        }
                        Info {
                            Layout.topMargin: 6
                            text: Library.scanning ? qsTr("Atualizando… %1 de %2").arg(Library.scanDone).arg(Library.scanTotal)
                                                   : qsTr("%n música(s) na biblioteca.", "", Library.trackCount)
                        }
                        Heading { text: qsTr("ATUALIZAÇÃO") }
                        SettingRow {
                            text: qsTr("Procurar mudanças ao abrir")
                            description: qsTr("Encontra músicas novas, alteradas ou apagadas alguns segundos depois de abrir, em segundo plano.")
                            SettingSwitch { checked: Settings.scanOnStartup; Accessible.name: qsTr("Procurar mudanças ao abrir"); onToggled: c => Settings.scanOnStartup = c }
                        }
                        Heading { text: qsTr("DADOS") }
                        SettingRow {
                            id: coverCacheRow
                            property string size: AudireApp.coverCacheSize()
                            text: qsTr("Cache de capas")
                            description: qsTr("Miniaturas guardadas para abrir a biblioteca rápido (%1).").arg(coverCacheRow.size)
                            PillButton {
                                text: qsTr("Limpar")
                                onClicked: { AudireApp.clearCoverCache(); coverCacheRow.size = AudireApp.coverCacheSize() }
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Índice da biblioteca")
                            description: qsTr("Esvazia o índice (favoritos incluídos). As pastas continuam e podem ser lidas de novo. Nenhum arquivo é apagado.")
                            PillButton { text: qsTr("Limpar índice"); danger: true; onClicked: Library.clearIndex() }
                        }
                    }

                    // ---------- Comportamento ----------
                    Page_ {
                        visible: settingsWindow.page === "behavior"
                        Heading { text: qsTr("RETOMAR") }
                        SettingRow {
                            text: qsTr("Continuar de onde parou")
                            description: qsTr("Para vídeos, filmes, audiolivros e gravações longas.")
                            OptionSelector {
                                options: [{ value: "ask", text: qsTr("Perguntar") }, { value: "always", text: qsTr("Sempre") }, { value: "never", text: qsTr("Nunca") }]
                                value: Settings.resumeMode
                                onActivated: v => Settings.resumeMode = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Áudios a partir de")
                            description: qsTr("Áudios mais curtos (músicas) recomeçam do início.")
                            NumberStepper {
                                value: Settings.resumeMinMinutes
                                from: 1; to: 240; stepSize: 5
                                suffix: " min"
                                accessibleName: qsTr("Duração mínima para retomar áudio")
                                onEdited: v => Settings.resumeMinMinutes = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Retomar também músicas")
                            SettingSwitch { checked: Settings.resumeSongs; Accessible.name: qsTr("Retomar também músicas"); onToggled: c => Settings.resumeSongs = c }
                        }
                        Heading { text: qsTr("AO ABRIR E FECHAR") }
                        SettingRow {
                            text: qsTr("Começar a tocar ao abrir um arquivo")
                            SettingSwitch { checked: Settings.autoplay; Accessible.name: qsTr("Reprodução automática"); onToggled: c => Settings.autoplay = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Restaurar a fila anterior")
                            description: qsTr("A fila volta como estava, sem começar a tocar sozinha.")
                            SettingSwitch { checked: Settings.restoreQueue; Accessible.name: qsTr("Restaurar a fila"); onToggled: c => Settings.restoreQueue = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Ao fechar a janela durante a reprodução")
                            OptionSelector {
                                options: [{ value: "quit", text: qsTr("Encerrar") }, { value: "mini", text: qsTr("Ir para o minirreprodutor") }]
                                value: Settings.closeBehavior
                                onActivated: v => Settings.closeBehavior = v
                            }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Minirreprodutor acima das outras janelas")
                            description: qsTr("No KDE Plasma com Wayland, use também Alt+F3 › Mais ações › Manter acima das outras.")
                            SettingSwitch { checked: Settings.miniKeepAbove; Accessible.name: qsTr("Manter acima"); onToggled: c => Settings.miniKeepAbove = c }
                        }
                        Heading { text: qsTr("HISTÓRICO") }
                        SettingRow {
                            text: qsTr("Guardar histórico")
                            description: qsTr("Arquivos recentes e posições de retomada, só neste computador.")
                            SettingSwitch { checked: Settings.history; Accessible.name: qsTr("Guardar histórico"); onToggled: c => Settings.history = c }
                        }
                        Line {}
                        SettingRow {
                            text: qsTr("Itens recentes")
                            NumberStepper {
                                value: Settings.recentLimit
                                from: 0; to: 200; stepSize: 10
                                accessibleName: qsTr("Quantidade de itens recentes")
                                onEdited: v => Settings.recentLimit = v
                            }
                        }
                        RowLayout {
                            Layout.topMargin: 10
                            spacing: 8
                            PillButton { text: qsTr("Limpar recentes"); onClicked: { const n = Player.clearRecent(); clearedText.text = qsTr("%n item(ns) removido(s) dos recentes.", "", n) } }
                            PillButton { text: qsTr("Limpar posições de retomada"); onClicked: { const n = Player.clearResumePositions(); clearedText.text = qsTr("%n posição(ões) apagada(s).", "", n) } }
                        }
                        Info { id: clearedText; Layout.topMargin: 6; text: qsTr("Limpar o histórico nunca apaga seus arquivos.") }
                    }

                    // ---------- Sobre ----------
                    Page_ {
                        visible: settingsWindow.page === "about"
                        Image {
                            Layout.topMargin: 18
                            source: "qrc:/audire/icons/audire.svg"
                            sourceSize: Qt.size(72, 72)
                        }
                        Text {
                            Layout.topMargin: 10
                            text: "Audire " + AudireApp.version
                            color: Theme.text
                            font.pixelSize: Theme.fontHeader
                            font.weight: Font.DemiBold
                        }
                        Text { text: "Listen. Watch. Experience."; color: Theme.subtext; font.pixelSize: Theme.fontBody }
                        Info {
                            Layout.topMargin: 12
                            color: Theme.text
                            text: qsTr("Reprodutor de mídia nativo, leve e minimalista do Perspicio OS. Músicas, gravações, audiolivros, vídeos e filmes num só aplicativo. Sem anúncios, sem rastreamento, sem contas, funciona sem internet.")
                        }
                        Heading { text: qsTr("LICENÇA") }
                        Info { color: Theme.text; text: qsTr("Código do Audire: licença MIT. Use, altere, redistribua e venda à vontade, mantendo o aviso de créditos.") }
                        Info { text: qsTr("O pacote para o Debian usa bibliotecas do sistema com licenças próprias (veja abaixo e /usr/share/doc/audire/copyright).") }
                        Heading { text: qsTr("MOTOR E BIBLIOTECAS") }
                        Info { color: Theme.text; text: qsTr("Motor de reprodução: libmpv %1 (GPL 2+ na compilação do Debian; LGPL 2.1+ quando compilada sem partes GPL)").arg(AudireApp.mpvVersion) }
                        Info { color: Theme.text; text: qsTr("Formatos e metadados: FFmpeg — %1 (LGPL 2.1+/GPL 2+ conforme a compilação)").arg(AudireApp.ffmpegVersion) }
                        Info { color: Theme.text; text: qsTr("Interface: Qt %1 (LGPL 3) e Perspicio UI (MIT)").arg(AudireApp.qtVersion) }
                        Info { color: Theme.text; text: qsTr("Banco de dados: SQLite (domínio público), pelo Qt SQL") }
                        Heading { text: qsTr("CRÉDITOS") }
                        Info { color: Theme.text; text: qsTr("Perspicio OS. Agradecimentos aos projetos mpv, FFmpeg, Qt, SQLite e KDE.") }
                        Heading { text: qsTr("REPOSITÓRIO") }
                        Text {
                            text: "<a href=\"https://github.com/PerspicioOS/audire\">github.com/PerspicioOS/audire</a>"
                            color: Theme.text
                            linkColor: Theme.accent
                            font.pixelSize: Theme.fontBody
                            onLinkActivated: link => Qt.openUrlExternally(link)
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                        Info { Layout.topMargin: 10; text: qsTr("Configurações em %1").arg(AudireApp.displayPath(AudireApp.settingsFile)) }
                    }
                }
            }
        }
    }

    FolderDialog {
        id: shotFolderDialog
        title: qsTr("Pasta das capturas de quadro")
        currentFolder: AudireApp.pathToUrl(Settings.screenshotFolder)
        onAccepted: Settings.screenshotFolder = AudireApp.urlToPath(selectedFolder)
    }
    FolderDialog {
        id: libFolderDialog
        title: qsTr("Adicionar pasta à biblioteca")
        currentFolder: AudireApp.musicFolder
        onAccepted: Library.addFolder(selectedFolder.toString())
    }
}
