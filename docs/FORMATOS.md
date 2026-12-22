# PMedia 0.1.1 — Formatos efetivamente suportados

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

Só está marcado como **verificado** o que foi testado de verdade nesta versão: um arquivo de
cada formato foi gerado pelo `ffmpeg`, identificado **pelo conteúdo** pela libavformat
(`MetadataReader`) e **tocado** pela libmpv (`pmediabench formats`: o tempo de reprodução precisa
avançar mais de 0,5 s sem erro). Resultado bruto em `docs/dados/formatos.tsv`.

Ambiente da verificação: libmpv do mpv 0.42 com FFmpeg 9.1 (conda-forge), não a compilação do
Debian 13 (libmpv 0.40, FFmpeg 7.1). Os decodificadores envolvidos existem nas duas versões, mas
**repita a verificação no Debian** com `pmediabench formats` (veja `DESEMPENHO.md`) antes de
publicar uma lista oficial.

## Áudio

| Formato | Arquivo de teste | Contêiner detectado | Codec | Resultado |
|---|---|---|---|---|
| MP3 | `a.mp3` | mp3 | mp3 | Verificado |
| MP2 | `a.mp2` | mp3 | mp2 | Verificado |
| FLAC 16 bits/44,1 kHz | `a.flac` | flac | flac | Verificado |
| FLAC 24/32 bits, 96 e 192 kHz (alta resolução) | `hires.flac`, testes | flac | flac | Verificado |
| FLAC 5.1 (multicanal) | teste `multichannel` | flac | flac | Verificado (6 canais lidos) |
| WAV (PCM 16 e 24 bits) | `a.wav` | wav | pcm_s16le / s24le | Verificado |
| AAC (ADTS) | `a.aac` | aac | aac | Verificado |
| M4A (AAC) | `a.m4a` | mov/mp4 | aac | Verificado |
| ALAC | `alac.m4a` | mov/mp4 | alac | Verificado |
| Ogg Vorbis | `a.ogg` | ogg | vorbis | Verificado |
| Opus | `a.opus` | ogg | opus | Verificado |
| WMA (v2) | `a.wma` | asf | wmav2 | Verificado |
| AIFF | `a.aiff` | aiff | pcm_s16be | Verificado |
| AC3 (5.1) | `a.ac3` | ac3 | ac3 | Verificado |
| DTS | `a.dts` | dts | dts | Verificado |
| WavPack | `a.wv` | wv | wavpack | Verificado |
| Matroska áudio (MKA) | `a.mka` | matroska | opus | Verificado |
| APE (Monkey's Audio) | — | — | — | **Não verificado**: o FFmpeg não tem codificador APE para gerar o arquivo de teste. O decodificador `ape` existe no FFmpeg; teste com um arquivo real |
| DSD (DSF/DFF), Musepack, TTA, AMR, CAF, SPX | — | — | — | **Não verificados** (estão na lista de extensões; dependem do FFmpeg) |

## Vídeo

| Contêiner | Codec de vídeo / áudio | Resultado |
|---|---|---|
| MP4 | H.264 / AAC | Verificado |
| MP4 | AV1 / AAC | Verificado (decodificação por software) |
| MKV | H.265/HEVC / AAC | Verificado |
| MKV | H.264 + 2 áudios + legenda SRT interna | Verificado (faixas e legenda) |
| WebM | VP8 / Vorbis | Verificado |
| WebM | VP9 / Opus | Verificado |
| AVI | MPEG-4 Part 2 / MP3 | Verificado |
| MOV | H.264 / AAC | Verificado |
| MPEG / MPG (programa) | MPEG-2 / MP2 | Verificado |
| WMV | WMV2 / WMA | Verificado |
| FLV | FLV1 (Sorenson) / MP3 | Verificado |
| M4V | H.264 / AAC | Verificado |
| TS | H.264 / AAC | Verificado |
| M2TS | H.264 / AC3 | Verificado |
| OGV | VP8 / Vorbis | Verificado |
| OGV | Theora | **Não verificado** (sem codificador Theora no ambiente) |
| WMV3/VC-1, RealVideo, DivX antigo, VOB, 3GP | — | **Não verificados** |

## Legendas

| Formato | Resultado |
|---|---|
| SRT externo (carregado pelo menu) | Verificado (`tst_engine`) |
| SRT com o mesmo nome do vídeo (`filme.srt`, `filme.pt-BR.srt`) | Verificado (`tst_controller`) |
| SRT interno em MKV | Verificado |
| ASS, SSA, VTT, PGS (SUP), VobSub | Suportados pela libmpv/libass; **não verificados** nesta versão |

## Identificação pelo conteúdo (item 23)

Testes `contentWinsOverExtension`: um MP3 com extensão `.flac` é lido como MP3, e um MP4 com
extensão `.mp3` é tratado como vídeo. Arquivos vazios, corrompidos ou que não têm áudio nem vídeo
são recusados pela biblioteca e geram aviso na reprodução.

## Codecs e o Debian 13

Todos os decodificadores acima fazem parte do FFmpeg do repositório `main` do Debian 13; não é
preciso `deb-multimedia` nem pacotes "non-free" para **decodificar**. Decodificação por hardware
na Intel UHD 620 (Gen 9.5): H.264, HEVC 8/10 bits, VP8, VP9 8/10 bits, MPEG-2 e JPEG pela VA-API
(`intel-media-va-driver`); **AV1 não tem decodificação por hardware nessa GPU** (só software).
Essas capacidades de hardware são as documentadas pela Intel/driver; não foram medidas aqui.
