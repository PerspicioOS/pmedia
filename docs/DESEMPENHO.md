# PMedia 0.1.1 — Relatório de desempenho

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

**Todos os números abaixo foram medidos de verdade**, mas num ambiente bem diferente do notebook
de referência. Leia a seção "Limites" antes de comparar com as metas da especificação.

## Ambiente

| Item | Valor |
|---|---|
| Máquina | Máquina virtual na nuvem, 2 núcleos Intel Xeon 2,1 GHz, 8 GB |
| Gráficos | **Sem GPU**: Xvfb (X11) com Mesa llvmpipe (OpenGL desenhado pela CPU) |
| Som | Sem dispositivo (saída nula) |
| Software | Ubuntu 24.04; Qt 6.8.4; libmpv do mpv 0.42.0; FFmpeg 9.1 |
| Decodificação | Por software (`hwdec-current` = `no`: não há VA-API) |
| Compilação | `Release` (-O2) |

Método: cada medida foi repetida (3 vezes no motor, 3 a 8 vezes na interface) e o valor indicado é
a **mediana**. Os dados brutos estão em `docs/dados/`.

## 1. Interface completa (executável `pmedia`)

| Medida | Mediana | Meta (item 32) |
|---|---|---|
| Abrir até o primeiro quadro, execuções seguintes | **444 ms** (7 execuções: 426–482 ms) | < 1 s |
| Abrir pela primeira vez no sistema (caches de fontes e QML vazios) | 7,1 s (1 execução) | — |
| Abrir com um MP3 até o som começar | **477 ms** (6 execuções: 450–500 ms) | — |
| Memória parada (tela inicial) | 237 MB | — |
| Memória tocando MP3 320 kbit/s | 244 MB | < 150 MB |
| Memória tocando FLAC | 244 MB | < 150 MB |
| CPU tocando MP3 / FLAC, janela visível | **11,0 % / 11,5 %** de um núcleo | baixo |
| CPU parado | 0 % | — |
| Memória em 6 min de reprodução contínua | 243,5 → 247,5 MB (+0,6 MB/min nos 2 primeiros minutos, depois +0,1 MB/min) | estável |
| Vídeo 1080p na janela | 373 MB; os dois núcleos saturados (193 %) | — |

**Para comparar**: uma janela Qt Quick vazia (só um texto), compilada com o mesmo Qt e a mesma
configuração gráfica, ocupa **165 MB** neste ambiente. Ou seja, a maior parte da memória medida é
do desenho por software (llvmpipe) e do próprio Qt Quick; o PMedia acrescenta cerca de 72 MB
(interface, Perspicio UI, motor, banco, capas). Com uma GPU Intel e o driver `iris` a base do Qt
Quick costuma ser bem menor, mas **isso não foi medido** — a meta de 150 MB precisa ser conferida
no notebook.

O vídeo dentro da interface **não é representativo**: sem GPU, cada quadro 1080p é escalado e
desenhado pela CPU (llvmpipe), além de decodificado por software. No notebook isso fica com a
VA-API e a GPU.

### Otimização feita durante a medição

A primeira medição mostrou **44 % de CPU** tocando só áudio. A causa: a libmpv publica a posição
dezenas de vezes por segundo e cada aviso redesenhava a janela (caro sem GPU). O `MpvPlayer`
passou a avisar a interface no máximo 4 vezes por segundo (saltos, recuos e o fim avisam na hora).
Resultado: **44 % → 11 %**, sem perda visível (o relógio mostra segundos). Os 13 testes
continuaram passando.

## 2. Motor sozinho, comparado com o mpv

`pmediabench play` usa as mesmas classes do PMedia (`MpvPlayer` com as opções seguras), sem
interface, com `vo=null`/`ao=null`. O `mpv` de linha de comando (mesma libmpv) tocou os mesmos
arquivos com as mesmas saídas nulas, medido por `/usr/bin/time`. 3 execuções de cada; arquivos
gerados pelo `ffmpeg` (MP3 320 kbit/s e FLAC de 10 min; H.264 30 fps; HEVC).

| Arquivo | Início (ms) | CPU PMedia | CPU mpv | Memória PMedia* | Memória mpv | Salto (ms) | Quadros perdidos |
|---|---|---|---|---|---|---|---|
| MP3 320k | 6,1 | 1,0 % | 1,1 % | 58,6 MB | 49,3 MB | 3,9 | — |
| FLAC 16/44 | 4,5 | 0,9 % | 0,9 % | 58,1 MB | 48,7 MB | 1,0 | — |
| H.264 720p | 22,9 | 10,5 % | 10,3 % | 82,2 MB | 72,7 MB | 33,8 | 0 |
| H.264 1080p | 41,0 | 19,8 % | 20,3 % | 106,3 MB | 96,8 MB | 34,0 | 0 |
| H.264 4K (30 fps) | 126,1 | 76,3 % | 79,6 % | 235,2 MB | 225,6 MB | 106,2 | 0 |
| HEVC 4K | 148,3 | 96,2 % | 87,9 % | 258,7 MB | 248,6 MB | 190,1 | 0** |

\* O processo de teste carrega Qt Core/Gui/Sql e o banco (cerca de 49 MB antes de abrir o motor);
o motor em si somou 9,8 MB no MP3 e 57,6 MB no 1080p.
\*\* Com `vo=null` não há quadros atrasados na tela; a CPU próxima de 100 % de 2 núcleos indica
que o **HEVC 4K por software está no limite** desta máquina. Não declaramos 4K fluido.

Conclusão: o PMedia gasta o mesmo que o mpv (diferença dentro do ruído); as opções de segurança
não custam desempenho.

## 3. Biblioteca

Bibliotecas sintéticas: 100 MP3 distintos (3 s, etiquetas completas, 20 artistas, 200 álbuns, 10
gêneros) repetidos em 10 e 100 pastas. Os arquivos estavam no cache do sistema (disco "quente");
num SSD frio a primeira indexação será mais lenta.

| Medida | Mediana (3 execuções) |
|---|---|
| Indexar 1 000 faixas do zero | **416 ms** |
| Indexar 10 000 faixas do zero | **4,41 s** (≈ 2 270 faixas/s) |
| Verificar 1 000 faixas sem mudanças | 6 ms |
| Verificar 10 000 faixas sem mudanças | **71 ms** |
| 10 000 faixas com 100 removidas e 100 novas | 114 ms (1 execução) |
| Memória extra durante a indexação de 10 000 | 9,1 MB |
| Tamanho do banco com 10 000 faixas | 4,1 MB |
| Busca em 10 000 faixas (contagem + primeiro bloco de 200, ordenado) | 7–21 ms conforme o termo (21 repetições cada) |

A indexação roda numa thread de prioridade baixa; a interface lê o banco durante a gravação (WAL).

## 4. Metas da especificação (item 32)

| Meta | Situação |
|---|---|
| Iniciar em menos de 1 s | **Atendida aqui** (444 ms, depois da primeira execução) |
| Menos de 150 MB tocando áudio | **Não atendida neste ambiente** (244 MB, dos quais 165 MB são a base do Qt Quick com desenho por software). Precisa ser medida no notebook |
| CPU baixa tocando áudio | 11 % de um núcleo com a janela visível e desenho por software; o motor sozinho usa 1 % |
| Biblioteca grande sem travar | Atendida: 10 000 faixas em 4,4 s em segundo plano, busca em até 21 ms |
| 4K fluido | **Não verificado** (sem GPU); o HEVC 4K por software ficou no limite |

## Limites destas medições

- Sem GPU, sem VA-API, sem PipeWire, sem KDE Plasma, sem Wayland.
- **VLC e Elisa não puderam ser comparados** (não instaláveis no ambiente); só o mpv.
- Versões de Qt/libmpv/FFmpeg diferentes das do Debian 13.
- Medições de 15 a 20 s por arquivo; a reprodução longa foi de 6 minutos.

## Como repetir no notebook

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPMEDIA_BUILD_BENCH=ON
cmake --build build
# motor: arquivo, segundos
./build/pmediabench play ~/Música/faixa.flac 20
./build/pmediabench play ~/Vídeos/filme-4k.mkv 20                     # software
./build/pmediabench play ~/Vídeos/filme-4k.mkv 20 --hwdec=auto-copy   # VA-API; a saída mostra o método em uso
# opções: --hwdec=, --vo=, --ao= (padrão: no, null, null)
# biblioteca: banco temporário + pasta
./build/pmediabench index /tmp/teste.db ~/Música
./build/pmediabench search /tmp/teste.db "beatles"
# formatos: verifica e toca cada arquivo
./build/pmediabench formats ~/amostras/*
# interface: tempo até o primeiro quadro (o app fecha sozinho)
s=$(date +%s%3N); p=$(PMEDIA_BENCH_PROBE=frame ./build/pmedia | awk '/PROBE/{print $2}'); echo $((p-s)) ms
```

Para memória e CPU da interface: abra o PMedia, toque uma música e use
`ps -o rss,%cpu -p $(pidof pmedia)`. Para comparar com o VLC e o Elisa, faça o mesmo com eles
tocando o mesmo arquivo.
