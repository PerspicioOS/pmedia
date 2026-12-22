# PMedia 0.1.1 — Uso da Perspicio UI

> Relatório feito na versão 0.1.0, quando o aplicativo se chamava Audire. A 0.1.1 muda só a identidade
> (nome PMedia); as capturas de tela e os números são daquela versão.

O PMedia importa o módulo instalado (`import Perspicio.UI`), sem cópia e **sem nenhuma alteração
na biblioteca**. Compilado e testado contra a Perspicio UI 0.1.0 do repositório
`PerspicioOS/perspicio-ui`.

## Componentes usados

`GlassWindow`, `TitleBar` (com os botões amarelo/verde/vermelho), `Theme` (tema claro/escuro,
cor de destaque, tipografia, raios, durações), `Sidebar`, `SidebarSection`, `SidebarItem`,
`GlassPanel`, `GlassMenu`, `GlassMenuItem`, `GlassMenuSeparator`, `GlassDialog`, `AboutDialog`,
`ConfirmDialog`, `TextInputDialog`, `PillButton`, `SearchField`, `GlassTextField`, `GlassSlider`,
`GlassProgressBar`, `Separator`, `EmptyState`, `Toast`, `FocusRing`, `WindowControlButton`.

## Copiados de outros apps (mesmo padrão do Vox e do PText)

`SettingRow`, `SettingSwitch`, `OptionSelector`, `NumberStepper` (do Vox 0.1.1 / PText, então Textus 0.1.0),
`SingleInstance` (do PText) e `IconProvider` (origem Fine). São candidatos naturais a entrar na
biblioteca, como já registrado nos relatórios do Vox e do PText.

O `IconProvider` do PMedia ganhou um acréscimo: o sufixo `@dark` (`image://icon/nome@dark`) usa a
variante escura do tema de ícones quando o app está no tema escuro e o sistema no claro — sem isso
os ícones monocromáticos do Breeze somem na barra lateral. Vale levar para a biblioteca (o Fine e o
PText têm o mesmo problema quando o tema do app difere do sistema).

## Componentes novos do PMedia (precisam de aprovação visual)

| Componente | O que é | Por que não usar algo existente |
|---|---|---|
| `MediaIcon` | Ícones de mídia vetoriais (play, pausa, próxima, aleatório, repetir, volume, legenda, tela cheia…) desenhados com `QtQuick.Shapes`, traço arredondado na cor do tema | O `ToolbarButton` usa glifos de texto; símbolos como ⏮ dependem da fonte instalada |
| `IconButton` | O `ToolbarButton` (34 × 34, raio 10, mesmos estados) com um `MediaIcon` e estado "ligado" na cor de destaque | Idem |
| `EqSlider` | `GlassSlider` na vertical (mesmo trilho e alça), com marca do zero | Não há slider vertical na biblioteca |
| `CoverArt` | Capa com cantos arredondados e capa padrão minimalista | Específico de mídia |
| `TimeSlider`, `VolumeControl`, `TrackRow` | Composições de componentes da biblioteca | Específicos de mídia |

Nenhum valor visual foi inventado: raios, espaçamentos, cores, durações e tamanhos vêm do `Theme`.

## Observação para a Perspicio UI (não alterada)

No Qt 6, um singleton QML com construtor padrão **é criado pelo construtor, não pelo
`create()`**: o QML ganha uma instância separada da que o C++ usa. No PMedia isso aparecia como
"as configurações não chegam ao motor" e foi corrigido exigindo o argumento `parent`. O PText tem
`Settings(QObject *parent = nullptr)` com `create()` — vale conferir se ele tem o mesmo efeito
(não verifiquei rodando o PText).
