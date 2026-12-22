# PMedia 0.1.1 — Escolha do motor multimídia

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

**Decisão: libmpv (biblioteca do mpv), um único motor para áudio e vídeo.**

Versões consideradas: as do Debian 13 Trixie — libmpv2 0.40.0, FFmpeg 7.1.x, libVLC 3.0.21,
Qt Multimedia 6.8.2. O desenvolvimento e os testes deste relatório usaram libmpv do mpv 0.42 e
FFmpeg 9.1 (ambiente conda-forge, porque a máquina de compilação não era Debian); a API usada
existe desde a libmpv 0.38 (Debian tem 0.40).

## Comparação

| Critério | libmpv | libVLC 3 | Qt Multimedia 6.8 |
|---|---|---|---|
| Formatos | Tudo o que o FFmpeg abre, mais demuxers próprios (Matroska, EDL…) | Muito amplo (FFmpeg + módulos próprios) | Backend FFmpeg: amplo, mas sem várias funções de player |
| Qualidade | Escalonamento, gerência de cor e sincronização de referência (o "MPV" citado na especificação) | Boa | Básica |
| Memória/CPU | Baixos — medido: 60 MB RSS com o motor tocando MP3, 1% de CPU (veja `DESEMPENHO.md`) | Maior (carga de muitos módulos) | Comparável ao FFmpeg puro |
| GPU / hardware | VA-API, VDPAU, NVDEC, Vulkan; método em uso consultável (`hwdec-current`) | VA-API, VDPAU | VA-API pelo FFmpeg, menos controle |
| Legendas | SRT, ASS/SSA completo (libass), VTT, PGS, embutidas; atraso, estilo | Completo | Limitado (texto simples) |
| Várias faixas de áudio | Sim | Sim | Sim |
| Sem intervalos | Sim (`gapless-audio`, `prefetch-playlist`) | Parcial | Não |
| Equalização | Qualquer filtro do libavfilter (`af`) | Equalizador embutido de 10 bandas | Não |
| Integração Qt Quick | Render API OpenGL → textura do Qt Quick (sem cópia pela CPU) | Desenha em janela própria ou callbacks com cópia pela CPU (libVLC 3) | Nativa (`VideoOutput`) |
| Wayland | Sim, pela render API (o Qt Quick é quem apresenta) | Embutir janela no Wayland é problemático em libVLC 3 | Sim |
| Debian 13 | `libmpv2` 0.40 / `libmpv-dev` | `libvlc5` 3.0.21 | `libqt6multimedia6` 6.8.2 |
| Licença | GPL-2+ por padrão; LGPL-2.1+ se compilada com `-Dgpl=false` (veja abaixo) | LGPL-2.1+ (núcleo); muitos módulos GPL | LGPL-3 / GPL; backend FFmpeg conforme a compilação |
| Manutenção | Ativa; base do Haruna (KDE) e do IINA | Ativa, mas libVLC 4 ainda não estável | Ativa (Qt) |

## Por que libmpv

1. **Integração correta com Qt Quick e Wayland**: a render API desenha direto numa textura do
   scene graph — a interface de vidro fica por cima, a imagem não passa pela CPU e não há janela
   nativa embutida (problema conhecido da libVLC 3 no Wayland).
2. **Tudo que a especificação pede já existe no motor**: sem intervalos, ReplayGain, filtros de
   áudio para o equalizador e a normalização, libass, capítulos, rotação, zoom, ajustes de
   imagem, captura de quadro, faixas de áudio/vídeo/legenda, dispositivo de saída.
3. **Verificação do hardware**: `hwdec-current` diz o método realmente em uso (item 24), e o
   PMedia mostra isso nas Informações técnicas e nas Configurações.
4. **Controle de segurança fino**: dá para desligar configuração externa, scripts, yt-dlp,
   referências e protocolos de rede, e isso foi testado.
5. **Eficiência medida**: mesma CPU que o mpv de linha de comando nos mesmos arquivos.

Qt Multimedia foi descartado por não ter sem intervalos, equalização e legendas ASS; libVLC 3,
pela integração com Qt Quick/Wayland e pela licença mista dos módulos (não é mais simples que a
libmpv nesse ponto).

## Como o motor é usado

- Um `mpv_handle` por janela (`MpvPlayer`), eventos por *wakeup callback* entregues na thread
  principal, propriedades observadas (`time-pos`, `pause`, `track-list`…).
- `MpvVideoItem` cria o `mpv_render_context` OpenGL com `MPV_RENDER_PARAM_WL_DISPLAY` ou
  `X11_DISPLAY` para a VA-API funcionar sem cópia.
- Decodificação: Automática = `hwdec=auto-safe` (métodos testados pelo mpv, volta ao software);
  Por hardware = `hwdec=auto`; Só software = `hwdec=no`.
- Áudio: `ao=pipewire,pulse,alsa`, `audio-fallback-to-null=yes` (sem dispositivo, o vídeo ainda
  toca e o usuário é avisado).

## Licença: o ponto que precisa da sua decisão

Detalhes em `LICENCIAMENTO.md`. Resumo: o código do PMedia continua MIT, mas a libmpv e o FFmpeg
**do Debian** incluem partes GPL, então o **binário instalado, como conjunto**, segue a GPL-2+.
Isso não conflita com o software livre do Perspicio, mas significa que um derivado proprietário
pode reaproveitar o código do PMedia e não pode distribuir esse conjunto com a libmpv do Debian;
precisaria de uma libmpv compilada com `-Dgpl=false` e de um FFmpeg sem `--enable-gpl` (ambos
LGPL), ou de outro motor. Para facilitar isso, o motor fica isolado em `src/engine/` (três
arquivos).
