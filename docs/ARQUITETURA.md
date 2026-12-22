# PMedia 0.1.1 — Relatório de arquitetura

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

## Visão geral

```
┌──────────────────────────── QML (interface, Perspicio UI) ───────────────────────────┐
│ Main.qml  HomePage  LibrarySidebar/LibraryPage  NowPlayingPage  VideoPage/Controls   │
│ TransportBar  QueuePanel  MiniPlayer  SettingsWindow  EqualizerWindow  diálogos       │
└───────▲──────────────▲──────────────▲───────────────▲─────────────────▲─────────────┘
        │ Player       │ Library      │ Settings      │ PMediaApp       │ MpvVideoItem
┌───────┴──────────────┴──────────────┴───────────────┴─────────────────┴─────────────┐
│ src/app  PlaybackController · Library (+TracksModel, CategoryModel) · Settings       │
│          PMediaApp · Mpris · Inhibitor · SingleInstance        src/ui  CoverProvider │
└───────▲──────────────────────────────▲─────────────────────────────────▲────────────┘
        │                              │                                 │
┌───────┴───────────── src/engine ─────┴──────┐  ┌──────────── src/core (sem interface) ┴──┐
│ MpvPlayer   (única ponte com a libmpv)       │  │ MediaFormats  MetadataReader  CoverArt  │
│ MpvVideoItem (render API → textura OpenGL)   │  │ PlaylistIO  PlayQueue  Equalizer        │
│ MpvNode     (mpv_node ⇄ QVariant)            │  │ Database  LibraryScanner  StateStore    │
└───────────────────▲──────────────────────────┘  └─────────▲───────────────────────────────┘
                    │ libmpv                                │ libavformat (FFmpeg), Qt SQL
```

Três camadas, como no Vox e no PText:

1. **`src/core`** — biblioteca estática `pmediacore`, só Qt Core/Gui/Sql e libavformat. Nada de
   QML. É o que os testes exercitam diretamente.
2. **`src/engine`** — a única parte que inclui `<mpv/client.h>`. Trocar de motor (por exemplo
   por uma compilação LGPL da libmpv ou por outro motor) afeta só estes três arquivos.
3. **`src/app` + `src/ui` + `qml/`** — controlador, integração com o sistema e interface.

## Responsabilidades (item 3 da especificação)

| Responsabilidade | Onde |
|---|---|
| Motor de reprodução | `engine/mpvplayer.*` (opções seguras, eventos, propriedades observadas, comandos) |
| Gerenciamento de áudio | `MpvPlayer` (volume, mudo, dispositivo, faixas) + `PlaybackController::applySettings` (ReplayGain, sem intervalos, filtros) |
| Gerenciamento de vídeo | `engine/mpvvideoitem.*` (superfície), `PlaybackController` (proporção, rotação, zoom, imagem, captura) |
| Biblioteca musical | `core/libraryscanner.*` (indexação), `app/library.*` (pastas, favoritos, listas, modelos) |
| Metadados | `core/metadatareader.*` |
| Capas | `core/coverart.*` (busca, decodificação segura, cache, tom), `ui/coverprovider.*` |
| Listas de reprodução | `core/playlistio.*` (M3U/M3U8/PLS) + tabelas `playlists`/`playlist_items` |
| Fila | `core/playqueue.*` (modelo, aleatório, repetição) |
| Legendas | `MpvPlayer` (faixas, `sub-add`), `PlaybackController::loadSideSubtitles` e estilo |
| Histórico e retomada | `core/statestore.*` |
| Configurações | `app/settings.*` (QSettings, valores validados) |
| Banco de dados | `core/database.*` (conexões por thread, WAL, esquema versionado) |
| Integração com o sistema | `app/mpris.*`, `app/inhibitor.*`, `app/singleinstance.*`, `main.cpp`, `data/` |
| Interface | `qml/` |

## Fluxos principais

### Abrir um arquivo

`pmedia filme.mkv` → `main.cpp` converte o argumento em caminho absoluto (nada passa por shell)
→ se houver um PMedia aberto, `SingleInstance` entrega o caminho pelo soquete local
(`$XDG_RUNTIME_DIR/pmedia-<uid>.socket`, JSON) → `PlaybackController::open()` → `makeItems()`
(pastas viram arquivos em ordem natural; listas são lidas pelo `PlaylistIO`; títulos vêm do índice
quando a faixa já está na biblioteca) → `loadItem()`:

1. se o tipo é desconhecido, a `libavformat` identifica **pelo conteúdo** (áudio × vídeo);
2. o modo da interface muda já (`mode` = `audio` ou `video`), antes do primeiro quadro;
3. retomada: se houver posição salva e o conteúdo for longo, o arquivo abre parado na posição
   (opções por arquivo `start` e `pause`, montadas pelo PMedia, nunca vindas do arquivo);
4. `MpvPlayer::load()` → `loadfile` com argumentos nomeados.

No evento *arquivo carregado* o motor lê a lista de faixas **de forma síncrona** e o controlador
confirma o modo (o conteúdo manda), procura legendas vizinhas e engatilha o próximo item.

### Reprodução sem intervalos

O controlador mantém **no máximo dois itens** na lista interna da libmpv: o atual e o próximo
(segundo a ordem da fila, o aleatório e a repetição). Com `gapless-audio` e `prefetch-playlist`, a
libmpv abre o próximo antes do fim e emenda o áudio. Quando a fila muda, o próximo é refeito
(`playlist-clear` + `loadfile … append`). Os identificadores de entrada (`playlist_entry_id`)
ligam cada evento do motor ao item da fila, mesmo com reordenação.

### Vídeo no Qt Quick

`MpvVideoItem` é um `QQuickFramebufferObject` sempre presente atrás da interface. O renderizador
cria o `mpv_render_context` (OpenGL) com o display nativo do Wayland ou X11 — necessário para a
VA-API entregar quadros direto à GPU — e a libmpv desenha na textura do Qt Quick. Sem vídeo, a
superfície é limpa com transparência (o vidro aparece); com vídeo, a imagem é opaca e nunca recebe
transparência. O aplicativo força a API gráfica OpenGL do Qt Quick (`QQuickWindow::setGraphicsApi`).
Arquivos abertos pela linha de comando só são carregados depois do primeiro quadro, quando o
contexto de renderização já existe.

### Biblioteca

`Library` (thread principal) cadastra pastas e dispara o `LibraryScanner` numa `QThread` de
prioridade baixa, com conexão SQLite própria. A varredura lista os arquivos (filtro rápido por
extensão), compara data e tamanho com o índice, lê só os novos ou alterados (o conteúdo confirma o
formato) e grava em lotes de 200 numa transação. O modo WAL permite que a interface leia durante a
gravação; a interface recarrega no máximo a cada 1,5 s. `TracksModel` carrega 200 linhas por vez
(`canFetchMore/fetchMore`): a biblioteca inteira nunca vai para a memória.

### Capas

`image://cover/<caminho>` → `CoverProvider` (duas threads de baixa prioridade) → `CoverArt::Cache`:
miniaturas JPEG em 64/128/256/512 px, chave derivada de caminho + data + tamanho do arquivo e da
imagem da pasta. Arquivos sem capa ganham um marcador `.none` (não são abertos de novo).
Decodificação com `QImageReader::setScaledSize` (JPEG reduzido já na decodificação), limite de
alocação de 256 MB e recusa acima de 12 000 px. O tom de cor do fundo é calculado da miniatura.

## Decisões e alternativas consideradas

| Decisão | Motivo |
|---|---|
| libmpv como motor único | Veja `MOTOR.md` |
| libavformat em vez de TagLib para metadados | Já vem com a libmpv (nenhuma dependência nova); identifica o formato pelo conteúdo (item 23); dá duração, taxa, canais e bits; lê capas embutidas; só leitura (nunca abre para escrita). TagLib 2.0.2 do Debian lê mais etiquetas raras e é mais rápida, mas exigiria uma segunda biblioteca e ainda assim a libavformat seria necessária para identificar o conteúdo. A leitura fica atrás de `MetadataReader`; se um dia houver edição de etiquetas, a TagLib entra ali. |
| SQLite pelo Qt SQL | Já faz parte do Qt; sem dependência extra |
| Ícones de mídia vetoriais (MediaIcon) | Botões de transporte nítidos em qualquer escala e independentes do tema de ícones; os ícones de navegação continuam vindo do tema do sistema (Breeze), como no Fine |
| Um só processo, uma só janela | Áudio e vídeo compartilham motor, fila e configurações (item 7) |
| Fila e listas guardam caminhos | Remover da fila ou da lista nunca toca no arquivo; listas podem ter vídeos e arquivos fora da biblioteca |

## Segurança

- Motor: `config=no`, `load-scripts=no`, `ytdl=no`, `access-references=no`,
  `load-unsafe-playlists=no`, `demuxer-lavf-o`/`stream-lavf-o` com `protocol_whitelist=file,crypto,data`,
  atalhos e OSC do mpv desligados. Testado: um ".mp3" que é na verdade uma lista com
  `http://127.0.0.1:porta` e um `.m3u8` HLS local não fazem nenhuma conexão (`tst_engine`).
- Caminhos chegam ao motor como dados (`mpv_command_node`), nunca como texto de opção. As opções
  por arquivo são montadas pelo PMedia com valores numéricos ou fixos e recusam `,` e `=`.
- Listas M3U/PLS: só arquivos locais; URLs e esquemas especiais (`edl://`, `av://`…) são descartados;
  limite de 10 MB e 100 000 entradas.
- Metadados: texto truncado em 1024 caracteres, caracteres de controle removidos, `PlainText` na
  interface (nada de HTML vindo de etiquetas).
- Bancos com permissão 0600. Soquete da instância única no diretório de runtime do usuário.

## Testes

`tests/` — 10 programas QtTest (núcleo, biblioteca, estado, configurações, motor real,
controlador real) e 3 testes de linha de comando. Veja `TESTES.md`.
