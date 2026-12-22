# PMedia 0.1.1 — Dependências

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

## Compilação (Debian 13)

| Pacote | Uso |
|---|---|
| `cmake` (≥ 3.21), `ninja-build`, `pkgconf`, `debhelper` | Compilação e pacote |
| `qt6-base-dev` (≥ 6.7) | Qt Core, Gui, Sql, DBus, OpenGL |
| `qt6-declarative-dev`, `qt6-declarative-dev-tools` (≥ 6.7) | Qt Quick/QML, `qmltyperegistrar`, `qmlcachegen` |
| `libmpv-dev` (≥ 0.38) | Motor de reprodução |
| `libavformat-dev`, `libavcodec-dev`, `libavutil-dev` | Metadados, capas e identificação do formato |
| `qml6-module-perspicio-ui` (≥ 0.1.0) | Interface (verificada na compilação) |
| `libqt6sql6-sqlite` | Banco (testes) |
| `ffmpeg` (só testes, `<!nocheck>`) | Gera os arquivos de mídia dos testes |

## Execução

| Pacote | Uso |
|---|---|
| `libmpv2`, `libavformat61`, `libavcodec61`, `libavutil59`, `libqt6*` | Automático (`${shlibs:Depends}`) |
| `libqt6sql6-sqlite` | Driver SQLite do Qt |
| `qml6-module-qtquick`, `-controls`, `-layouts`, `-window`, `-templates`, `-dialogs`, `-shapes`, `-effects`, `qml6-module-qtqml-workerscript` | Módulos QML usados |
| `qml6-module-perspicio-ui` (≥ 0.1.0, < 0.2) | Aparência do ecossistema |
| `qt6-svg-plugins` | Ícones SVG (tema e ícone do app) |
| Recomendados: `breeze-icon-theme`, `pipewire-pulse` ou `pulseaudio`, `intel-media-va-driver` ou `va-driver-all` | Ícones, som e VA-API |

Não há dependência da Perspicio UI Gallery, de Qt Multimedia, de TagLib, de Lua, de yt-dlp nem de
nenhum serviço de rede. Nenhuma biblioteca é embutida no pacote.

## Ambiente usado neste desenvolvimento

A máquina de desenvolvimento era Ubuntu 24.04 (Qt 6.4, insuficiente). Para compilar e testar de
verdade foi montado um ambiente com **Qt 6.8.4, libmpv (mpv 0.42) e FFmpeg** do conda-forge, e a
Perspicio UI 0.1.0 do repositório foi compilada contra ele. Por isso o `.deb` não foi gerado
aqui (veja `LIMITACOES.md`).
