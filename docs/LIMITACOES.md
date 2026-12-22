# PMedia 0.1.1 — Limitações conhecidas

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

## Do ambiente em que foi desenvolvido (importante)

- **Não foi testado no Debian 13, no KDE Plasma, no Wayland, com PipeWire nem com GPU real.** O
  ambiente de desenvolvimento era uma máquina Linux na nuvem, sem placa de vídeo, sem som e sem
  compositor. A interface foi exercitada numa tela virtual (Xvfb, OpenGL por software/llvmpipe);
  o motor foi testado com saídas nulas (`vo=null`, `ao=null`). Por isso **não foram verificados**:
  transparência real e desfoque do KWin, VA-API na Intel UHD 620, PipeWire/Bluetooth, troca e
  desconexão de dispositivo de áudio, teclas multimídia físicas, widget de mídia do Plasma,
  abertura pelo Fine, escala fracionária e o comportamento em tela cheia sob o KWin.
- **O `.deb` não foi gerado** aqui (a máquina não era Debian e tinha Qt 6.4). O empacotamento
  (`debian/`, `build-deb.sh`) segue o do PText e deve ser gerado no seu notebook com
  `./build-deb.sh`.
- Versões usadas nos testes: Qt 6.8.4, libmpv do mpv 0.42, FFmpeg 9.1. O Debian 13 tem Qt 6.8.2,
  libmpv 0.40 e FFmpeg 7.1. O código usa apenas APIs presentes nessas versões, mas a compilação no
  Debian é que vai confirmar.

## Reprodução e som

- **Sem intervalos**: emenda perfeita quando as faixas têm o mesmo formato de áudio (taxa e
  canais). Entre faixas com formatos diferentes a saída de som é reconfigurada e pode haver uma
  pausa curtíssima (comportamento da libmpv, `gapless-audio=weak`). Desligando a opção, toda troca
  reinicia a saída.
- Mudar o equalizador ou a normalização durante a reprodução reconstrói a cadeia de filtros: pode
  haver um clique ou corte de alguns milissegundos.
- **Alta resolução**: a libmpv entrega ao PipeWire a taxa e a profundidade do arquivo quando o
  sistema aceita; o PipeWire pode reamostrar para a taxa configurada no sistema
  (`default.clock.rate`, normalmente 48 kHz). Reprodução "bit-perfect" depende da configuração do
  PipeWire, não do PMedia. As Informações técnicas mostram a taxa na saída.
- **Dispositivo de saída**: a lista vem da libmpv (`audio-device-list`). Com "Automático", o som
  segue o dispositivo padrão do sistema (inclusive Bluetooth). Se o dispositivo escolhido for
  desconectado, o PipeWire move o som para o padrão; isso não pôde ser testado aqui.
- Sem nenhuma saída de som, a libmpv continua com saída nula (o vídeo toca) e o PMedia avisa.
- ReplayGain depende de etiquetas já gravadas nos arquivos; o PMedia não as calcula.

## Vídeo

- A superfície de vídeo usa OpenGL (`QQuickWindow::setGraphicsApi(OpenGL)`); Vulkan não é usado.
- **AV1 não tem decodificação por hardware na Intel UHD 620**: AV1 é sempre por software nessa
  máquina.
- 4K por software: no ambiente de teste (2 núcleos virtuais de 2,1 GHz), 4K H.264 a 30 fps usou
  quase todo um núcleo e **HEVC 4K não acompanhou o tempo real** (veja `DESEMPENHO.md`). No i5-8265U
  o 4K deve depender da VA-API — não afirmamos 4K fluido sem medir no notebook.
- As legendas ficam embaixo da barra de controles enquanto ela está visível (ela some sozinha).
- Capítulos ordenados (Matroska com segmentos ligados) e arquivos de referência do QuickTime estão
  desligados de propósito (`access-references=no`, segurança).
- A captura de quadro vai para a pasta escolhida nas Configurações (padrão `~/Imagens/PMedia`),
  sem diálogo a cada captura.

## Biblioteca e metadados

- Metadados pela libavformat: cobre ID3v1/v2, Vorbis Comment, MP4, APEv2, ASF e Matroska. Alguns
  campos raros (ex.: várias capas, letras) não são lidos. A edição de etiquetas não existe nesta
  versão (de propósito).
- Álbuns são agrupados por álbum + artista do álbum (ou artista). Coletâneas sem a etiqueta
  "artista do álbum" aparecem divididas por artista.
- A detecção de mudanças é por varredura (ao abrir, se ligado, e manual), comparando data e
  tamanho; não há monitoramento contínuo de pastas (economia de recursos). A data de modificação
  tem resolução de 1 s.
- Durante a indexação a lista é recarregada a cada 1,5 s e volta ao topo.
- Favoritos valem para músicas da biblioteca.

## Janela e sistema

- **Manter o minirreprodutor acima das outras janelas no Wayland**: o protocolo não deixa um
  aplicativo se colocar acima dos outros sozinho. O PMedia pede (`WindowStaysOnTopHint`, que
  funciona no X11); no KDE Plasma com Wayland use Alt+F3 › Mais ações › Manter acima das outras (ou
  uma regra de janela do KWin).
- A inibição de suspensão usa `org.freedesktop.ScreenSaver` e `org.freedesktop.PowerManagement.Inhibit`
  (KDE). Em outros ambientes pode não haver esse serviço; nada quebra, só não inibe.
- Tradução: textos em português (pt-BR) no código; ainda não há arquivos de tradução.
- Na tela virtual sem gerenciador de janelas os atalhos de teclado não puderam ser exercitados por
  simulação; foram verificados por leitura do código e pelos testes das funções que eles chamam.
