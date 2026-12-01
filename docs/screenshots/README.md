# Capturas de validação visual

Este directório guarda capturas da interface em sessão **Plasma Wayland real**
(KWin 6.8.3, ecrã `eDP-1` 1920x1080), recolhidas em 2026-11-26; as capturas `p3-*` em
2026-11-27 durante a validação da Fase 3.1 e as capturas `task5-*` em 2026-11-27 durante a
validação da Fase 4.

| Ficheiro | Estado verificado |
|---|---|
| `dark-capabilities.png` | Tema escuro, painel de capacidades expandido com os cinco estados reais devolvidos pelo backend `kwin-wayland`. |
| `dark-editor-error.png` | Tema escuro, diálogo de edição com nome, descrição, ícone, cor e etiquetas; erro de cor inválida visível dentro do diálogo. |
| `dark-preview-empty.png` | Tema escuro, contexto sem acções: estado vazio explícito na pré-visualização. |
| `light-main.png` | Tema claro (`BreezeLight` através de `XDG_CONFIG_HOME` isolado), lista com ícone, cor de destaque e etiquetas. |
| `light-scaled-150.png` | Tema claro com `QT_SCALE_FACTOR=1.5`: sem clipping ou sobreposição, texto longo elidido correctamente. |
| `p3-dark-main.png` | Fase 3.1, tema escuro: janela principal com «Backend kwin-wayland pronto», contexto de nome longo elidido e acções de janela disponíveis. |
| `p3-light-preferences.png` | Fase 3.1, tema `Light` seleccionado em Preferências e aplicado sem sobreposição; o tema foi reposto para `System` depois da captura. |
| `p3-light-150-scale.png` | Fase 3.1, `QT_SCALE_FACTOR=1.5`, layout legível e sem clipping. Mostra «Backend indisponível» porque era uma **segunda instância** capturada antes da política de instância única da Fase 3.2. Hoje a segunda instância levanta a primeira via `Raise()` e termina com código 0 — ver ADR-0007. Não é sucesso de restauro. |
| `task5-editor-empty-dark.png` | Fase 4, editor de disposição aberto num contexto sem perfis nem regras: estados vazio e botões `Cancelar`/`Validar`/`Guardar`. |
| `task5-editor-error-dark.png` | Editor com perfil inválido (`x;rm`): erro C++ «Nome do perfil inválido.» visível. |
| `task5-editor-success-dark.png` | Editor com um perfil e **uma regra do utilizador** carregados do SQLite e **zero regras de janela**; mostra «Rascunho válido. Nada foi guardado.» após `Validar` — não é uma captura de gravação. |
| `task5-editor-light.png` | Tema `Light` aplicado à página do editor; os campos mantêm a paleta do estilo KDE (limitação já presente nas outras páginas). O tema foi reposto para `System` depois da captura. |
| `task2-context-menu.png` | Fase 6, menu aberto pelo botão «Acções rápidas»: sete acções na ordem activar, capturar, repor, favorito, duplicar, arquivar, remover, com ícones e nome longo do contexto elidido no cartão. |
| `task2-context-menu-right-click.png` | O mesmo menu aberto por clique direito no cartão, posicionado no cursor. |
| `task2-activate-confirmation.png` | «Activar contexto» abriu o diálogo existente «Confirmar acções»; o cartão mostra ★ após a alternação de favorito pelo menu. |
| `task2-remove-confirmation.png` | «Remover» abriu o diálogo de confirmação existente com o nome do contexto; a remoção não foi confirmada. |
| `p9-light-editor-before.png` / `p9-dark-editor-before.png` | Fase 9 Task 6, antes da ligação explícita da paleta: editor em tema `Light` e após mudança para `Dark` com o editor aberto. O sintoma histórico «campos escuros no tema Light» não se reproduziu nesta sessão. |
| `p9-light-editor-empty-after.png` / `p9-light-editor-after.png` / `p9-dark-editor-after.png` / `p9-dark-editor-runtime-switch-after.png` | Depois da alteração: estado vazio, nome longo sem clipping, tema `Dark` desde o arranque e mudança de tema em execução. Contrastes legíveis; o fundo dos campos continua a ser desenhado pelo estilo `org.kde.desktop`. |
| `p10t9-*.png` | Fase 10 Task 9: matriz de temas em Wayland live com XDG isolado (`light-system`, `dark-system`, `explicit-light`, `runtime`, comparação `fusion`), editor vazio/povoado, `ComboBox`/diálogos e descrições AT-SPI. `p10t9-a11y-editor-populated.png` vem do KWin isolado com registryd — rótulo `virtual`, não ecrã físico. Detalhes em `docs/evidence/p10-theme-a11y.md`. |

A captura `p7-01-capture-success-real.png` (Fase 9, Task 7) mostra o estado «Disposição
guardada.» (sucesso de `Guardar`) em Plasma Wayland real. Nas fases anteriores a mensagem tinha
sido observada e confirmada no SQLite sem captura: `task5-editor-success-dark.png` mostra apenas
a validação de um rascunho.

## Como foram obtidas

`grim` falha nesta sessão com `compositor doesn't support the screen capture protocol`.
As capturas `dark-*`, `light-*`, `light-scaled-150.png` e `p3-*` foram obtidas com o backend
`screenshot2` do MCP `kwin-mcp` (`session_connect` → `screenshot`), que funciona nesta sessão e
devolve coordenadas lógicas. As capturas `task5-*` (Fase 4) foram obtidas com `spectacle` — ver
secção abaixo —, não com `screenshot2`. As capturas `dark-*`, `light-*` e `light-scaled-150.png`
são recortes da janela da aplicação; as capturas `p3-*` são capturas completas do ecrã (1920x1080),
com o ambiente de trabalho à volta da janela. Nenhuma das imagens é uma prova de restauro de janelas.

Para repetir sem alterar a sessão do utilizador:

```sh
cmake --build --preset dev
./build/dev/bin/linux-context
```

Capturas da Fase 4: `grim` falha nesta sessão com
`compositor doesn't support the screen capture protocol` (exit 1); as imagens `task5-*`
foram obtidas na sessão Plasma Wayland real com
`spectacle -b -n -o docs/screenshots/<nome>.png` (exit 0), sem montagem ou simulação.
A navegação e a leitura dos campos foram feitas pela árvore AT-SPI (pyatspi) com
`QT_ACCESSIBILITY=1 QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`; `ydotool` esteve disponível para
movimento, mas os eventos de teclado sintético não chegaram à aplicação.

Tema claro isolado:

```sh
mkdir -p /tmp/lc-light-config
printf '[General]\nColorScheme=BreezeLight\nColorSchemeHash=\n' > /tmp/lc-light-config/kdeglobals
XDG_CONFIG_HOME=/tmp/lc-light-config ./build/dev/bin/linux-context
```

Escala 150 %: acrescentar `QT_SCALE_FACTOR=1.5` ao comando anterior.

`qmllint` e `qmlcachegen` não estão no `PATH`, mas existem em `/usr/lib/qt6/bin/qmllint` e
`/usr/lib/qt6/qmlcachegen`. Em 2026-11-27, `qmllint -E src/qml/*.qml` terminou com 0 erros de
sintaxe (avisos de `unqualified access` para propriedades injectadas por C++), o `qmlcachegen`
correu durante `cmake --build --preset dev/release` e a interface foi executada em Wayland real.
Ver `docs/TESTING.md` para os resultados completos e limitações.

As capturas `task2-*` foram obtidas em 2026-11-28 na sessão Plasma Wayland real com o backend
`screenshot2` do MCP `kwin-mcp` (`session_connect` → `screenshot`/`mouse_click` com
`screenshot_after_ms`), com `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolados e uma cópia do base de
dados do utilizador; `grim` continua sem protocolo de captura nesta sessão. A árvore AT-SPI foi
lida com `enable_accessibility=true` e reposta pelo `session_stop`.

**QA final (Task 4):** não foi feita nenhuma verificação visual nova e nenhuma captura foi acrescentada —
as imagens `task2-*` acima são as capturas reais da Task 2, reutilizadas como evidência. As capturas
cobrem o menu aberto por botão e clique direito e os diálogos de activação/remoção; **não** cobrem
tema escuro, escala 150 %, navegação por setas/Enter dentro do menu nem todas as observações AT-SPI
(nomes/estados e ordem de `Tab`, que ficaram apenas nos relatórios da Task 2). A Task 1 não conseguiu
capturar a página de Preferências com os atalhos globais porque `grim` falha nesta sessão. Ver
`docs/TESTING.md` e ADR-0010.

## Fase 13 — consolidação UX (2026-11-30)

Capturas obtidas em sessão **Plasma Wayland real** (KDE, `eDP-1` 1920x1080, escala 1),
com `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolados e o binário `build/dev/bin/linux-context`
do worktree `phase13-ux-consolidation`. `grim` falha nesta sessão
(`compositor doesn't support the screen capture protocol`); capturas obtidas com
`spectacle -a -b -n -o` (janela activa). Navegação automatizada via AT-SPI
(`gi.repository.Atspi`, `QT_ACCESSIBILITY=1`) para acções de botões/menu; ydotool usado
apenas para foco da janela.

**Revisão de 2026-12-01:** estas capturas são evidência histórica do binário anterior às
correcções complementares desta revisão; não demonstram o estado visual actual do código. Em
particular, `phase13-contexts-populated-dark.png` e `phase13-context-automation-dark.png` mostram
fundo de página claro com cartões/conteúdo escuro, apesar do tema `Dark`. A propagação do tema foi
corrigida no código, mas não foi possível gerar novas capturas nem confirmar o resultado num Plasma
Wayland nesta sessão Windows. As linhas da tabela abaixo mantêm o contexto de quando as imagens
foram obtidas, não uma afirmação de validação pós-correcção.

| Ficheiro | Estado verificado |
|---|---|
| `phase13-overview-dark.png` | Visão geral, tema `Dark`, densidade `Comfortable`, dados isolados vazios. |
| `phase13-overview-light.png` | Visão geral, tema `Light` explícito, densidade `Comfortable`, dados semeados. |
| `phase13-overview-compact-dark.png` | Visão geral, tema `Dark`, densidade `Compact`, dados semeados. |
| `phase13-overview-populated-dark.png` | Visão geral, tema `Dark`, densidade `Comfortable`, dados semeados (2 contextos, 1 favorito). |
| `phase13-overview-system.png` | Visão geral, tema `System`, densidade `Comfortable`, dados isolados vazios. |
| `phase13-overview-150-scale-dark.png` | Visão geral, tema `Dark`, `QT_SCALE_FACTOR=1.5`, dados semeados. |
| `phase13-contexts-populated-dark.png` | Página Contextos, tema `Dark`, lista com contextos semeados. |
| `phase13-contexts-empty-dark.png` | Página Contextos, tema `Dark`, dados isolados vazios. |
| `phase13-contexts-filter-empty-dark.png` | Página Contextos, filtro de pesquisa sem resultados (`Nenhum contexto corresponde...`). |
| `phase13-contexts-light.png` | Página Contextos, tema `Light`. |
| `phase13-contexts-compact-dark.png` | Página Contextos, tema `Dark`, densidade `Compact`. |
| `phase13-plugins-dark.png` | Página Plugins, tema `Dark`. |
| `phase13-plugins-light.png` | Página Plugins, tema `Light`. |
| `phase13-preferences-dark.png` | Página Preferências, tema `Dark`. |
| `phase13-preferences-light.png` | Página Preferências, tema `Light`. |
| `phase13-context-overview-dark.png` | Subpágina Resumo do contexto, tema `Dark`. |
| `phase13-context-overview-light.png` | Subpágina Resumo do contexto, tema `Light`. |
| `phase13-context-apps-dark.png` | Subpágina Aplicações do contexto, tema `Dark`. |
| `phase13-context-layout-dark.png` | Subpágina Disposição do contexto, tema `Dark`. |
| `phase13-context-automation-dark.png` | Subpágina Automatizações do contexto, tema `Dark`. |
| `phase13-context-quick-actions.png` | Menu de acções rápidas do contexto (diálogo/menu). |
| `phase13-dialog-new-context-dark.png` | Diálogo "Novo contexto". |
| `phase13-dialog-remove-dark.png` | Diálogo de confirmação de remoção. |
| `phase13-dialog-activate-dark.png` | Diálogo de confirmação de activação. |

### Não verificado (unverified) — motivos específicos

| Item | Motivo |
|---|---|
| Matriz de responsividade 1280x800/900x700/620x600/560x480 | Sem ferramenta determinística de resize de janela Wayland nesta sessão automatizada; tentativa de KWin scripting (`org.kde.kwin.Scripting`) falhou com `UnknownObject /Scripting/Script/...`; ydotool drag de borda não fiável. |
| Runtime theme switching (captura antes/depois na mesma execução) | Mudança de tema via UI ComboBox por AT-SPI não exercitada de forma fiável; apenas capturas por relançamento com `theme=System/Light/Dark` foram obtidas. |
| Navegação por teclado completa / foco visível / ordem de tabulação | wtype indisponível (virtual keyboard protocol ausente); ydotoold requer socket/uinput e não foi validado para traversal de foco visual; AT-SPI confirmou presença de botões/roles mas não prova foco visível. |
| Inspeção AT-SPI completa (nomes/estados/descrições em todas as páginas) | AT-SPI usado para navegação pontual; não foi feita auditoria exaustiva de nomes/estados/descrições em todas as páginas/diálogos. |
| Estados de erro forçados em editores (layout/automação/lançamento) | Requerem interacção específica para gerar erros de validação em campos; não automatizados nesta ronda. |
| Diálogos de import/export e erro de importação | Não exercitados nesta ronda (exigem selecção de ficheiros/fluxo de diálogo de ficheiro). |
| Empty/filter states em Plugins/Preferências/Overview favoritos (além dos capturados) | Plugins capturado com ambiente isolado sem manifestos; estados específicos de favoritos/etiquetas adicionais não todos capturados individualmente. |
