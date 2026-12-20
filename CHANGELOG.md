# Changelog

## 0.1.0 — 2026-12-20

Primeira versão.

### Reprodução
- Motor único libmpv para áudio e vídeo, com opções de isolamento (sem arquivos de configuração
  do mpv, sem scripts, sem yt-dlp, sem referências externas, sem rede vinda de arquivos locais).
- Vídeo desenhado direto numa textura OpenGL do Qt Quick (render API da libmpv); VA-API com volta
  automática ao software; método de decodificação em uso mostrado nas Informações técnicas.
- Reprodução sem intervalos (próximo item engatilhado no motor), ReplayGain, normalização
  opcional, equalizador de 10 bandas com redução automática de entrada e limitador.
- Queda para saída de som nula quando não há dispositivo (o vídeo continua; o usuário é avisado).

### Interface (Perspicio UI)
- Estados inicial, áudio e vídeo, com troca automática, inclusive em filas mistas.
- Biblioteca com barra lateral, grade de álbuns, listas, pesquisa e ordenações.
- Fila em painel lateral (arrastar, seleção múltipla, menu de contexto).
- Minirreprodutor; configurações em sete categorias; equalizador em janela própria.
- Ícones de mídia vetoriais próprios (MediaIcon) e ícone oficial em SVG.

### Biblioteca e dados
- Índice SQLite (WAL) com indexação incremental em thread de baixa prioridade.
- Metadados e capas pela libavformat (ID3, Vorbis Comment, MP4, APE, ASF, Matroska).
- Cache de miniaturas em tamanhos fixos; capas embutidas e da pasta; tom de cor local.
- Listas M3U/M3U8/PLS (somente arquivos locais), favoritos, recentes, retomada, última fila.

### Sistema
- MPRIS 2, inibição de proteção de tela (vídeo) e de suspensão (reprodução), instância única
  por soquete local, linha de comando, `.desktop`, AppStream, página de manual.

### Correções encontradas durante o desenvolvimento
- Singletons do QML: no Qt 6 um construtor padrão tem prioridade sobre `create()`, o que criaria
  cópias separadas de Settings, Library e AudireApp. Os construtores agora exigem o argumento.
- Lista de faixas lida de forma síncrona no evento "arquivo carregado" (a interface não pisca
  entre vídeo e áudio).
- Arquivos da linha de comando só abrem depois do primeiro quadro (antes a superfície de vídeo
  ainda não existia e a imagem ficava preta).
