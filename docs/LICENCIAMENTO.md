# PMedia 0.1.1 — Relatório de licenciamento

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

> Este relatório não é parecer jurídico. Ele descreve as licenças declaradas pelos projetos e as
> obrigações usuais de distribuição.

## 1. Código do PMedia

Todo o código original (C++, QML, CMake, scripts, documentação e o ícone) é **MIT**,
Copyright (c) 2026 Perspicio OS (`LICENSE`). Os arquivos copiados do Fine, do Vox e do PText
(`singleinstance.*`, `iconprovider.*`, `SettingRow`, `SettingSwitch`, `OptionSelector`,
`NumberStepper`) são do mesmo autor e já estavam em MIT. Nenhum código de terceiros foi copiado
para dentro do repositório; nenhum componente de terceiros foi relicenciado. Os arquivos de mídia
dos testes são gerados na hora pelo `ffmpeg` (tons e barras de cor sintéticos).

## 2. Bibliotecas usadas (ligação dinâmica, pacotes do Debian)

| Biblioteca | Para quê | Licença declarada | Observação |
|---|---|---|---|
| libmpv (`libmpv2` 0.40) | Motor | GPL-2+ por padrão; LGPL-2.1+ se compilada com `-Dgpl=false` | O mpv decide pelo parâmetro de compilação `gpl` |
| FFmpeg (`libavformat61`, `libavcodec61`, `libavutil59`…) | Usado pela libmpv; metadados e capas no PMedia | LGPL-2.1+; **GPL-2+ quando compilado com `--enable-gpl`** | Debian compila com componentes GPL |
| Qt 6.8 (Core, Gui, Qml, Quick, Sql, DBus, OpenGL) | Interface | LGPL-3 / GPL-2/3 | Ligação dinâmica: obrigações da LGPL atendidas pelo próprio Debian |
| SQLite (pelo plugin QSQLITE) | Banco de dados | Domínio público | — |
| Perspicio UI | Aparência | MIT | Mesmo autor |
| libass, libplacebo, PipeWire/Pulse, Mesa, drivers VA-API… | Dependências transitivas da libmpv | ISC, LGPL-2.1+, MIT e outras | Instaladas pelo Debian |

### Como conferir no Debian 13 (não presumir pelo nome)

Não foi possível rodar Debian 13 no ambiente deste desenvolvimento nem baixar os arquivos de
compilação do Debian (o acesso foi recusado). Antes de publicar o pacote, confirme no notebook:

```sh
ffmpeg -version | tr ' ' '\n' | grep -E 'enable-(gpl|version3|nonfree)'
mpv -v --version | head -3                     # mostra a configuração do mpv do Debian
less /usr/share/doc/libmpv2/copyright
less /usr/share/doc/libavcodec61/copyright
```

Se aparecer `--enable-gpl` no FFmpeg (o esperado no Debian), a combinação é GPL-2+ mesmo que a
libmpv fosse LGPL. Se aparecer `--enable-nonfree`, o pacote **não poderia** ser redistribuído —
isso não acontece no Debian (repositório `main`).

## 3. Consequência para o pacote `pmedia_0.1.1_amd64.deb`

- O **código-fonte do PMedia** continua MIT: qualquer um pode reutilizá-lo, inclusive em projetos
  proprietários, mantendo o aviso de copyright.
- O **programa instalado** liga a libmpv e o FFmpeg do Debian, que contêm partes GPL. Quem
  distribui esse binário distribui uma obra combinada que deve respeitar a **GPL-2+** como um todo.
  A licença MIT é compatível com a GPL, então isso é permitido sem mudar a licença do PMedia.
- O pacote **não embute** nenhuma dessas bibliotecas: usa as do Debian (`Depends` gerado por
  `${shlibs:Depends}`), o que evita duplicação e deixa as atualizações de segurança com o Debian.

### Obrigações ao distribuir

| Distribuindo | Obrigação |
|---|---|
| Código-fonte do PMedia | Manter `LICENSE` (MIT) e os avisos de copyright |
| O `.deb` do PMedia | Incluir `LICENSE`/`debian/copyright` (o pacote já instala em `/usr/share/doc/pmedia/`); como é uma obra combinada com bibliotecas GPL, oferecer o código-fonte correspondente — o do PMedia (público) e o das bibliotecas (o Debian já disponibiliza em `deb-src`) |
| Uma ISO do Perspicio OS com o PMedia | O mesmo, para cada pacote: o arquivo de fontes do Debian cumpre a parte das bibliotecas, desde que a ISO use os pacotes do Debian sem alteração e você indique onde obter as fontes (ou as forneça junto) |
| libmpv/FFmpeg próprios, recompilados | Publicar as fontes e as opções de compilação usadas (GPL/LGPL) |

## 4. Derivados proprietários (item 5 da especificação)

A arquitetura preserva essa possibilidade:

1. O código do PMedia é MIT — pode ser usado em produto fechado.
2. O motor está isolado em `src/engine/` (`MpvPlayer`, `MpvVideoItem`, `MpvNode`). Um derivado
   fechado teria duas saídas:
   - ligar dinamicamente uma **libmpv compilada com `-Dgpl=false`** e um **FFmpeg sem
     `--enable-gpl`** (resultado LGPL-2.1+, que permite ligação dinâmica com código fechado,
     cumprindo as regras da LGPL: permitir troca da biblioteca e fornecer as fontes dela);
   - ou trocar o motor nesses três arquivos.
3. Codecs patenteados (H.264, HEVC…) seguem a legislação de cada país; o PMedia não inclui
   nenhum codec próprio.

## 5. Ponto para a sua decisão

Não há conflito com a filosofia do Perspicio OS (todo o conjunto é software livre, sem DRM,
telemetria ou restrições artificiais). O único ponto a registrar: **o .deb, como conjunto, fica
sob GPL-2+** por causa das bibliotecas do Debian, enquanto o código do PMedia permanece MIT. Se
quiser que o binário distribuído também seja reutilizável em produtos fechados, a alternativa é
manter um pacote próprio de libmpv/FFmpeg LGPL — mais trabalho de manutenção e perda de alguns
codecs/filtros GPL. A recomendação deste relatório é **seguir com as bibliotecas do Debian**.
