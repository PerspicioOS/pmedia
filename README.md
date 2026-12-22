# PMedia

**Listen. Watch. Experience.**

Native, lightweight and minimalist universal media player for Perspicio OS.

O PMedia é o quinto aplicativo nativo do Perspicio OS: um só programa para músicas, gravações,
podcasts, audiolivros, vídeos, filmes, séries e documentários guardados no computador. A
interface se adapta sozinha ao que está tocando — inclusive numa fila que mistura músicas e
vídeos — e segue a Perspicio UI (Liquid Glass, temas claro e escuro, cor de destaque do sistema).

- Versão: 0.1.2 · Licença do código: MIT · Repositório: https://github.com/PerspicioOS/pmedia
- Referência: Debian 13 Trixie, KDE Plasma 6 com Wayland
- Tecnologia: C++17, Qt 6 (Qt Quick/QML), CMake, libmpv, FFmpeg (libavformat), SQLite (Qt SQL), D-Bus

## O que ele faz

| | |
|---|---|
| **Três estados** | Inicial (abrir arquivo ou pasta, biblioteca, listas, recentes, arrastar e soltar) · Áudio (“Tocando agora” com a capa em destaque e tom da capa no fundo) · Vídeo (imagem na janela toda, controles que somem sozinhos) |
| **Biblioteca** | Só as pastas que você escolher; indexação incremental em segundo plano; músicas, artistas, álbuns, gêneros, pastas, favoritos, adicionados recentemente; pesquisa instantânea sem acentos; cinco ordenações |
| **Fila e listas** | Fila única para áudio e vídeo: tocar agora, a seguir, no fim, remover, limpar, arrastar para reordenar, seleção múltipla, salvar como lista; listas persistentes com importação e exportação M3U, M3U8 e PLS |
| **Som** | Reprodução sem intervalos, ReplayGain, normalização opcional, equalizador de 10 bandas com proteção contra distorção, seleção do dispositivo de saída (PipeWire). Nenhum efeito vem ligado de fábrica |
| **Vídeo** | Legendas internas e externas (SRT, ASS, SSA, VTT…), legenda com o mesmo nome do vídeo, sincronização, tamanho, posição, cor e contorno; faixas de áudio e de vídeo; capítulos; velocidade; proporção; rotação; zoom; brilho, contraste, saturação e gama; captura de quadro; VA-API com volta automática ao software |
| **Retomada** | Vídeos, audiolivros e conteúdos longos continuam de onde pararam (com a faixa de áudio e a legenda escolhidas); músicas comuns, não |
| **Sistema** | MPRIS 2 (teclas multimídia, widget de mídia do Plasma, tela de bloqueio), inibe a suspensão só durante a reprodução, instância única, `.desktop` com associações MIME, AppStream |
| **Privacidade** | Sem telemetria, anúncios, contas, nuvem ou serviços externos. Funciona sem internet. Nunca altera, copia ou move seus arquivos |

## Compilar e instalar (Debian 13)

O PMedia usa a Perspicio UI instalada no sistema. Instale-a antes (na pasta do `perspicio-ui`:
`./build-deb.sh && sudo apt install ../qml6-module-perspicio-ui_*.deb`).

```sh
./build-deb.sh                                  # instala as dependências e gera o .deb
sudo apt install ../pmedia_0.1.2_amd64.deb
```

Para desenvolvimento, sem pacote:

```sh
sudo apt install cmake ninja-build pkgconf qt6-base-dev qt6-declarative-dev \
    qt6-declarative-dev-tools libmpv-dev libavformat-dev libavcodec-dev libavutil-dev \
    libqt6sql6-sqlite ffmpeg qml6-module-qtquick-shapes qml6-module-qtquick-effects \
    qml6-module-qtquick-dialogs
./build.sh                                      # compila e roda os testes
./build/pmedia
```

Instalar o PMedia não muda o reprodutor padrão nem remove VLC, Elisa, Haruna ou Dragon Player.
Para abrir músicas e vídeos pelo Fine: clique direito › Abrir com › PMedia (ou Configurações do
sistema › Aplicativos padrão). Desinstalar não apaga músicas, vídeos nem as suas configurações.

## Linha de comando

```sh
pmedia                          # janela inicial
pmedia musica.flac              # toca
pmedia filme.mkv
pmedia musica1.mp3 musica2.flac
pmedia ~/Músicas/Álbum          # pasta inteira, em ordem natural
pmedia --enqueue outra.opus     # só acrescenta à fila do PMedia aberto
pmedia --help | --version
```

## Atalhos

| Tecla | Ação | Tecla | Ação |
|---|---|---|---|
| Ctrl+O | Abrir arquivo | Ctrl+Shift+O | Abrir pasta |
| Espaço | Reproduzir/pausar | ← / → | Retroceder/avançar (5 s; 10 s em vídeo) |
| Shift+← / → | 1 minuto | ↑ / ↓ | Volume |
| M | Silenciar | F ou F11 | Tela cheia |
| Esc | Sair da tela cheia / do minirreprodutor | N / P | Próxima / anterior |
| S | Parar | [ / ] / Backspace | Velocidade −/+ / normal |
| V | Próxima legenda | Ctrl+S | Capturar quadro |
| Ctrl+L | Fila | Ctrl+F | Pesquisar na biblioteca |
| Ctrl+M | Minirreprodutor | Ctrl+E | Equalizador |
| Ctrl+I | Informações técnicas | Ctrl+, | Configurações |
| Ctrl+Q | Encerrar | | |

Teclas simples não valem enquanto você digita num campo de texto.

## Onde ficam os dados (XDG)

| Arquivo | Conteúdo |
|---|---|
| `~/.config/Perspicio/PMedia.conf` | Configurações |
| `~/.local/share/pmedia/library.db` | Índice da biblioteca, favoritos, listas |
| `~/.local/state/pmedia/state.db` | Posições de retomada, recentes, última fila |
| `~/.cache/pmedia/covers/` | Miniaturas das capas |

Tudo pode ser limpo pelas Configurações; isso nunca apaga arquivos pessoais.

## Vindo do Audire

O PMedia é o antigo Audire, com outro nome. Instale o pacote novo por cima, sem desinstalar o antigo: ele substitui o `audire` sozinho. Feche o
Audire antes, para que as últimas alterações dele entrem na cópia.

    sudo apt install ../pmedia_0.1.2_amd64.deb

Na primeira abertura, o PMedia **copia** os dados do Audire:

| Antes | Agora |
|---|---|
| `~/.config/Perspicio/Audire.conf` | `~/.config/Perspicio/PMedia.conf` |
| `~/.local/share/audire/library.db` | `~/.local/share/pmedia/library.db` |
| `~/.local/state/audire/state.db` | `~/.local/state/pmedia/state.db` |

Nada do Audire é apagado, e nada que o PMedia já tenha é sobrescrito. As miniaturas das capas são refeitas
conforme o uso. As capturas de vídeo já feitas continuam em `~/Imagens/Audire`; as novas vão para
`~/Imagens/PMedia`, a menos que você tenha escolhido outra pasta nas Configurações.

As associações de arquivos (`mimeapps.list`) passam de `audire.desktop` para `pmedia.desktop`. O pacote
mantém um `audire.desktop` oculto e o comando `audire` como ponte: imagens, documentos e atalhos fixados
que ainda usem o nome antigo abrem o PMedia.

## Documentação

| Documento | Assunto |
|---|---|
| [docs/ARQUITETURA.md](docs/ARQUITETURA.md) | Módulos, fluxo de dados, decisões |
| [docs/MOTOR.md](docs/MOTOR.md) | Escolha do motor (libmpv × libVLC × Qt Multimedia) |
| [docs/LICENCIAMENTO.md](docs/LICENCIAMENTO.md) | Licenças do código, do motor e dos codecs; obrigações |
| [docs/TESTES.md](docs/TESTES.md) | O que foi testado, como, e o que não foi |
| [docs/DESEMPENHO.md](docs/DESEMPENHO.md) | Medições reais e metodologia |
| [docs/FORMATOS.md](docs/FORMATOS.md) | Formatos efetivamente verificados |
| [docs/DEPENDENCIAS.md](docs/DEPENDENCIAS.md) | Dependências de compilação e execução |
| [docs/LIMITACOES.md](docs/LIMITACOES.md) | Limitações conhecidas |
| [docs/PERSPICIO-UI.md](docs/PERSPICIO-UI.md) | Uso da Perspicio UI e componentes candidatos |
| [docs/imagens/](docs/imagens) | Capturas de tela |
| [docs/dados/](docs/dados) | Dados brutos das medições |

## Licença

Código do PMedia: MIT (veja `LICENSE`). O pacote do Debian liga dinamicamente a libmpv e o FFmpeg
do sistema, que têm licenças próprias — veja [docs/LICENCIAMENTO.md](docs/LICENCIAMENTO.md).
