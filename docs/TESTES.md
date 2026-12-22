# PMedia 0.1.1 — Relatório de testes

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

## Ambiente

| Item | Valor |
|---|---|
| Sistema | Ubuntu 24.04 (máquina de desenvolvimento na nuvem), **não Debian 13** |
| Processador | 2 núcleos virtuais, Intel Xeon 2,1 GHz; 8 GB de RAM |
| Vídeo | Sem GPU; tela virtual Xvfb (X11) com OpenGL por software (Mesa llvmpipe) |
| Som | Sem dispositivo (saída nula da libmpv) |
| Qt / libmpv / FFmpeg | 6.8.4 / mpv 0.42.0 / FFmpeg 9.1 (conda-forge) |
| Perspicio UI | 0.1.0, compilada do repositório e instalada à parte (não modificada) |

## Testes automáticos — executados

`ctest` na pasta de compilação: **13 de 13 passaram** (≈ 30 s). Os arquivos de mídia são gerados
na hora pelo `ffmpeg` (tons e barras de cor), então nenhum arquivo com direitos autorais é usado.

| Programa | Funções | O que cobre (item da especificação) |
|---|---|---|
| `tst_playlistio` | 8 | M3U/M3U8/PLS: leitura, escrita e ida e volta; caminhos do Windows; nomes com `:`; Latin-1; **injeção de quebra de linha**; limites de tamanho; URLs descartadas (13, 31) |
| `tst_playqueue` | 10 | Ordem, "tocar em seguida", remover/mover, identificadores estáveis, **aleatório** sem repetir e com "anterior", itens adicionados durante o aleatório (13) |
| `tst_equalizer` | 7 | Desligado = nenhum filtro; 10 bandas e margem de volume; limitador com pré-amplificação positiva; normalização; 12 predefinições; independência da vírgula decimal do idioma (15) |
| `tst_metadata` | 10 | ID3, capa embutida, FLAC 24/192, 5.1, vários formatos, número da faixa no fluxo, vídeo, **conteúdo vence a extensão**, arquivos vazios/corrompidos (10, 23, 31) |
| `tst_coverart` | 4 | Capas de pasta, **imagens corrompidas e gigantes recusadas**, decodificação reduzida, cache e tom (11, 31) |
| `tst_library` | 8 | Indexar pasta, pastas aninhadas e repetidas sem duplicar, **mudanças incrementais** (novos, alterados, removidos), modelos e busca, carga em blocos (5 000 linhas), listas, remover pasta sem apagar arquivos (9) |
| `tst_statestore` | 4 | Retomada, recentes com limite, fila salva, permissão 0600 (21) |
| `tst_settings` | 3 | Padrões neutros (sem efeitos), validação de valores, persistência e restauração (14, 30) |
| `tst_engine` (libmpv real) | 12 | **Opções seguras**, áudio com capa não vira vídeo, pausa/salto, volume/mudo/velocidade, faixas de vídeo/áudio/legenda, **o motor não abre arquivos vizinhos sozinho**, opções por arquivo, **transição sem intervalos**, arquivo corrompido gera erro, **nenhum acesso à rede a partir de conteúdo local** (lista disfarçada de `.mp3` e HLS local apontando para um servidor de teste), cadeia de filtros (6, 15, 31) |
| `tst_controller` (controlador + libmpv real) | 15 | **Fila mista áudio → vídeo → áudio muda o modo exatamente nessa ordem**, títulos dos metadados, próxima/anterior/parar, repetir uma, **erro pula para a próxima**, tudo quebrado não entra em laço, **arquivo apagado durante a reprodução**, pasta em ordem natural, abrir lista, **retomada** de conteúdo longo, equalizador e ReplayGain chegam ao motor, sessão salva e restaurada, histórico, **legenda com o mesmo nome**, captura só em vídeo (4, 7, 21, 22) |
| `cli_help`, `cli_version`, `cli_bad_option` | — | `--help`, `--version`, opção inválida retorna erro (27) |

O teste do controlador também foi rodado três vezes seguidas sem falha intermitente.

## Verificações manuais — executadas (tela virtual, X11)

Feitas abrindo o PMedia de verdade e tirando capturas de tela (`docs/imagens/`):

- tela inicial (tema claro e escuro), biblioteca (músicas, álbuns em grade, detalhe do álbum),
  pastas autorizadas e indexação em segundo plano;
- modo áudio com capa, tom de cor da capa e fila lateral; minirreprodutor;
- modo vídeo: orientação correta, barra de controles que some sozinha, legenda vizinha carregada,
  barras pretas na proporção certa;
- menus (principal, ajustes do vídeo), janela de Configurações (Aparência, Áudio), Equalizador
  (predefinição Rock e aviso de redução da entrada em 4 dB);
- **instância única**: `pmedia <pasta>` com o app aberto saiu com código 0 e a pasta foi entregue
  à janela existente;
- **sem intervalos**: transição automática entre três faixas observada;
- restaurar a fila da sessão anterior ("Fila pronta");
- `.desktop` validado por `desktop-file-validate`; AppStream validado por `appstreamcli validate`;
- 31 formatos de áudio e vídeo identificados e tocados (`FORMATOS.md`).

## Itens da seção 33 — o que não foi testado

Não foi possível testar sem o hardware ou o ambiente gráfico real. **Precisam ser verificados no
notebook (Debian 13 + KDE Plasma + Wayland)** antes de considerar a versão pronta:

| Item | Por quê não |
|---|---|
| Transparência e desfoque reais da janela (KWin) | Sem compositor |
| Wayland (vídeo, tela cheia, minirreprodutor acima) | Só X11 virtual disponível |
| VA-API na Intel UHD 620, uso da GPU, 4K fluido | Sem GPU (`hwdec-current` mostrou `no`) |
| PipeWire, Bluetooth, troca e desconexão de dispositivo | Sem som |
| MPRIS com o widget de mídia do Plasma e teclas multimídia | Sem sessão Plasma (a interface MPRIS foi registrada no D-Bus de sessão de teste, sem cliente real) |
| Inibição de suspensão durante vídeo | Sem serviço de energia do KDE |
| Atalhos de teclado | A tela virtual sem gerenciador de janelas não entrega foco; conferidos por leitura do código |
| Abrir pelo Fine (associação de arquivos) e pelo menu do KDE | Sem Plasma; o `.desktop` foi validado |
| Instalação e remoção do `.deb` | O pacote não pôde ser gerado aqui |
| Comparação com VLC e Elisa | Não instaláveis no ambiente; só o mpv de linha de comando foi comparado |
| Arquivos APE e Theora, legendas ASS/VTT/PGS | Sem codificador para gerar o arquivo de teste |

## Como repetir

As pastas `tests/` e `bench/` não estão no repositório publicado da 0.1.0, de onde este código partiu.
Sem elas, o CMake compila só o aplicativo; os comandos abaixo valem quando elas forem recolocadas.

```sh
cmake -S . -B build -G Ninja -DPMEDIA_BUILD_TESTS=ON -DPMEDIA_BUILD_BENCH=ON
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

Os testes do motor e do controlador precisam do executável `ffmpeg` (pacote `ffmpeg`).
