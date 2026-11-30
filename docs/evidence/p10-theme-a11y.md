# Evidência — Fase 10, Task 9: matriz de temas, AT-SPI e QuickTest

- Data: 2026-11-29. HEAD de entrada `9a832bf`. Uma única alteração de produto: duas
  `Accessible.description` nos botões de remoção de `src/qml/LayoutEditor.qml` (a11y-only).
- Nenhuma mudança de comportamento de tema, confirmação ou atalho. O bug histórico do tema
  `Light` **não foi reproduzido nesta máquina** e **não é afirmado como corrigido**.
- Quatro graus de ADR-0007 mantêm-se. Capturas e transcrições abaixo são observações reais,
  sem pixel-diff.

## 1. Ambiente e comandos

Sessão live: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, KWin 6.8.3, um ecrã
físico `eDP-1` 1920x1080@100 %. `session_connect(enable_accessibility=true,
keep_screenshots=true)` → `launch_app(...)` com `XDG_CONFIG_HOME`/`XDG_DATA_HOME`/`HOME`
isolados em `/tmp/opencode/p10t9/<caso>/`; `session_stop` no fim. As janelas pré-existentes do
utilizador (OpenCode; Chromium no início) não foram fechadas, movidas ou redimensionadas.
`grim` continua sem protocolo de captura: as imagens vêm do backend `screenshot2` do
`kwin-mcp`, região `(420,143 1080x748)` em resolução total.

Preparação (esquema isolado, nunca `kdeglobals` do utilizador):

```sh
BASE=/tmp/opencode/p10t9
printf '[General]\nColorScheme=BreezeLight\n' > "$BASE/<caso>/config/kdeglobals"
printf '[General]\ntheme=System\n'            > "$BASE/<caso>/config/linuxcontextrc"
# base SQLite isolada com ws-t9 (1 perfil com nome de 61 caracteres + 1 regra de utilizador)
# e ws-t9-empty (sem perfis nem regras), copiada de um arranque descartável.
```

Estilo: `org.kde.desktop` por omissão (`src/main.cpp:41-43` define esse estilo quando
`QT_QUICK_CONTROLS_STYLE` está vazio); a variável não foi definida nos casos
`light-system`/`dark-system`/`explicit-light`/`runtime`. Comparação opcional com
`QT_QUICK_CONTROLS_STYLE=Fusion` (plugin instalado em
`/usr/lib/qt6/qml/QtQuick/Controls/Fusion`).

Comando de lançamento (exemplo):

```text
launch_app(command="build/dev/bin/linux-context",
  env={HOME:"/tmp/opencode/p10t9/light-system/home",
       XDG_CONFIG_HOME:"/tmp/opencode/p10t9/light-system/config",
       XDG_DATA_HOME:"/tmp/opencode/p10t9/light-system/data", QT_ACCESSIBILITY:"1"})
```

Navegação: botão «Editar disposição» da cartão do workspace (segundo lápis) abre
`LayoutEditor.qml`; «Cancelar» no editor volta à página inicial. A preferência é lida de
`linuxcontextrc` ao arrancar e alterada pelo `ComboBox` **Tema** em `Preferences.qml`.

## 2. Matriz (cobertura real exigida pelo builder-check)

| Caso | `kdeglobals` isolado | Preferência da app | Estilo | Captura | Observação |
|---|---|---|---|---|---|
| BreezeLight + `System` | `BreezeLight` | `System` | `org.kde.desktop` | `p10t9-light-system-populated.png`, `p10t9-light-system-empty.png`, `p10t9-light-system-preferences.png` | Editor com fundo claro, `TextField`/`SpinBox` claros e texto escuro; nome longo do perfil lido por inteiro sem clipping; estado vazio mostra «Adicionar perfil»/«Adicionar regra de correspondência»; `Preferences` mostra três `ComboBox` (`System`, `Comfortable`, `List`), checkbox de confirmação marcada e «Criar» desactivado no diálogo vazio |
| BreezeDark + `System` | `BreezeDark` | `System` | `org.kde.desktop` | `p10t9-dark-system-populated.png`, `p10t9-dark-system-dialog-create.png`, `p10t9-dark-system-dialog-remove.png` | Mesma aparência do caso anterior: com `System` e este estilo, o esquema global **não** alterou os fundos dos campos; diálogo «Criar contexto» com «Cancelar» activo e «Criar» desactivado; diálogo «Remover contexto» modal com «Cancelar»/«Remover» |
| Preferência explícita clara | `BreezeDark` | `Light` | `org.kde.desktop` | `p10t9-explicit-light-populated.png`, `p10t9-explicit-light-preferences.png` | `Preferences` mostra `Tema=Light` apesar do esquema global escuro; editor permanece legível com campos claros. Confirma que a preferência explícita é lida, **não** que a paleta do sistema tenha mudado |
| Mudança em runtime | `BreezeLight` | `System` → `Dark` na interface, com a app aberta | `org.kde.desktop` | `p10t9-runtime-before.png`, `p10t9-runtime-after.png`, `p10t9-runtime-editor-dark-relaunch.png` | Abrir `Preferences`, clicar no `ComboBox` **Tema** (popup `System`/`Light`/`Dark`) e escolher `Dark`: fundo da página, cabeçalho, campo de pesquisa e botões passaram a escuro **sem reiniciar**; os `TextField`/`SpinBox` do editor continuaram claros. `linuxcontextrc` passou a `theme=Dark`; a última captura do editor é de **novo arranque** com essa preferência já gravada e está rotulada como tal |
| Comparação opcional | `BreezeLight` | `System` | `Fusion` | `p10t9-fusion-home.png` | `QT_QUICK_CONTROLS_STYLE=Fusion` altera visivelmente o desenho (botões/cartões); nesta captura os botões icon-only dos cartões não aparecem, pelo que o editor não foi alcançado pelo mesmo clique. Não é usada como prova de tema |

Cobertura: um par por esquema global com `System`, uma preferência explícita clara e uma
mudança em runtime. As outras combinações (9 possíveis) ficam `unverified`, por decisão do
builder-check. `Dark` explícito desde o arranque tem captura histórica
`docs/screenshots/p9-dark-editor-after.png` (Fase 9, Task 6, `kdeglobals=BreezeDark`).

**Limitação honesta:** em `org.kde.desktop` os fundos dos `TextField`/`SpinBox` são desenhados
pela paleta QStyle e não mudaram com nenhuma combinação aqui amostrada — igual ao registado em
`docs/TESTING.md` («Fase 9, Task 6»). Nenhuma mudança visual é atribuída à ligação declarativa
de `palette` em `Main.qml`. Não foi usado leitor de ecrã real nem pixel-diff.

## 3. AT-SPI — remoções, nomes, estados, foco e diálogos

A sessão live não conseguiu expor a árvore AT-SPI: `find_ui_elements`/`accessibility_tree`
devolveram `AT-SPI2 worker exited (status -6)` (três tentativas). Causa observada no sistema:
três `dbus-broker` do a11y partilham `/run/user/1000/at-spi/bus_0`; a ligação é
não-determinística. Para não alterar processos do utilizador, a verificação AT-SPI foi feita
num KWin isolado (`dbus-run-session` + `kwin_wayland --virtual --output-count 1`, bus
`unix:path=/tmp/dbus-fMBXdWTCif,guid=475004edb77ad084ca81e1f86b0c7e88`, socket
`/tmp/opencode/p10t9/a11y/runtime/p10t9-a11y-kwin`), com
`at-spi2-registryd` iniciado nesse bus (PID 50337) e a app relançada depois — mesmo padrão da
Task 8. Grau: **`virtual`** (KWin real, AT-SPI real, ecrã virtual). Saídas literais em
`docs/evidence/p10t9-a11y-transcript.log`; captura `p10t9-a11y-editor-populated.png`.

Antes da alteração QML, ambos os botões tinham `description:""`; depois da alteração:

```text
[button] "Remover perfil" description="Remove este perfil e recarrega a lista de perfis."
         states=[enabled,focusable,sensitive,showing,visible] actions=[Press,Set Focus]
[button] "Remover regra do utilizador" description="Remove esta regra do utilizador e recarrega a lista de regras."
         states=[enabled,focusable,sensitive] actions=[Press,Set Focus]
```

O segundo botão ficava fora da área visível (`ScrollView`) e por isso não traz `showing`/
`visible`; continua focável e accionável por AT-SPI.

Ordem de foco observada com `Tab` a partir de `Nome do perfil` (36 passos, transcrição no
ficheiro de log): `Nome da saída do perfil` → `Serial da saída do perfil` → `Largura`/`Altura`/
`Escala` → `Perfil por omissão` → identificador/classe/papel/título/saída/serial da regra →
`Identificador da regra do utilizador` → `Área de trabalho virtual`/`Ecrã`/`x`/`y`/`Largura`/
`Altura` da janela → **Remover regra** → Adicionar regra → Restaurar este perfil →
**Remover perfil** → Adicionar perfil → campos da regra do utilizador → **Remover regra do
utilizador** → Adicionar regra de correspondência → Cancelar → Validar → Guardar → campo de
pesquisa da página inicial. Nomes acessíveis presentes em todos os passos medidos.

Estados: o botão «Restaurar este perfil» do perfil gravado estava `enabled`; o de um perfil
novo (draft, `id` vazio) tinha a lista de estados vazia, ou seja, desactivado — coerente com
`enabled: editor.workspaceId.length > 0 && profileRow.form.id.length > 0`.

Remoção: `Press` em «Remover perfil» apagou o registo gravado, actualizou o rótulo para
`Perfis (0)` e **não abriu diálogo de confirmação** (comportamento existente, inalterado). O
foco depois da remoção ficou no painel sem nome do editor (`Editor de disposição`), não num
botão com nome — não há reposição explícita de foco. O mesmo foi observado para «Remover
regra do utilizador» (`Regras do utilizador (0)`).

Confirmação/cancelamento: o botão «Remover» de um workspace abriu o diálogo modal
`Remover contexto` (estados `focused`,`modal`,`showing`,`visible`) com texto
«Vais remover o contexto 'Contexto Tema' … Esta operação não pode ser anulada.», `Close`,
`Cancelar` e `Remover`, todos `enabled`. Ordem `Tab`: `Close` → `Cancelar` → `Remover`.
`Press` em `Cancelar` fechou o diálogo, manteve o workspace e devolveu o foco ao botão
«Remover» que o abriu. A confirmação por atalho com `confirmBeforeActivate=true` já está
verificada na Task 8 (`p10t8-confirm-dialog.png`); `Main.qml` não foi alterado nesta task.

**Não verificado:** indicador visual de foco em cada passo, leitor de ecrã real, navegação por
setas no diálogo, escala 150 %, traduções alternativas, e a repetição desta árvore AT-SPI em
sessão live com ecrã físico (bloqueio descrito acima).

## 4. QuickTest — bloqueio documentado (`unverified` na Fase 10)

> **Actualização (Fase 11, Task 3):** o bloqueio abaixo é histórico. O harness passou a fornecer
> os context properties antes de `create()` e `qml-layout-editor` corre no CTest (3 casos, suíte
> **23/23** em dev e release). Sem pixel-diff. Ver `docs/TESTING.md`, secção da Fase 11.

`Qt6::QuickTest` está instalado (`/usr/lib/cmake/Qt6QuickTest`) e um teste mínimo compila e
passa. O spike está copiado em `docs/evidence/p10t9-quicktest/` (`CMakeLists.txt`,
`tst_qml_load.cpp`, logs). **Para reproduzir noutro checkout é preciso editar a linha 11 de
`tst_qml_load.cpp`**, que contém o caminho absoluto do worktree usado na execução; nenhum ficheiro
de produção depende desse caminho. Comando executado:

```sh
cmake -S /tmp/opencode/p10t9-quicktest -B /tmp/opencode/p10t9-quicktest/build -G Ninja
cmake --build /tmp/opencode/p10t9-quicktest/build
cd /tmp/opencode/p10t9-quicktest/build && QT_QPA_PLATFORM=offscreen ctest --output-on-failure
```

Resultado: `1/1 Test #1: qml-load ... Passed`; `Totals: 3 passed, 0 failed`. Porém, ao criar
uma instância real de `LayoutEditor.qml` sem o wiring de `src/main.cpp`, o registo contém:

```text
QWARN : ... LayoutEditor.qml:33: ReferenceError: workspaceModel is not defined
QWARN : ... LayoutEditor.qml:8:   ReferenceError: i18n is not defined
QWARN : ... LayoutEditor.qml:17:  ReferenceError: settingsModel is not defined
```

A página depende de nove context properties (`workspaceModel`, `activationService`,
`settingsModel`, `globalShortcuts`, `automationEngine`, `automationTriggers`,
`pluginRegistry`, `instanceController` e o contexto de localização `i18n`) e o módulo
`org.linuxcontext.app` é compilado dentro do executável por `ecm_add_qml_module`, sem
`qmldir` instalado para um binário de teste separado. Um teste de validação/remoção estável
exigiria reproduzir o `main.cpp` (base SQLite, repositório, backend KWin, KGlobalAccel,
KLocalization) no alvo de teste — não é pequeno, nem independente de mudanças de produção.
Decisão do builder-check aplicada: **sem QuickTest integrado, sem pixel-diff, sem novas
dependências de produto**; o bloqueio fica `unverified`. Nenhum teste foi enfraquecido.

## 5. Estado final e CI

| Item | Grau | Limite |
|---|---|---|
| Matriz de temas em Plasma Wayland live, 1 ecrã físico | `actual compositor verification` para a observação visual | Só as combinações amostradas; sem pixel-diff; fundos dos campos não mudam em `org.kde.desktop` |
| Descrições/nomes/estados/foco/remoções em AT-SPI | `virtual` (KWin isolado + registryd) | Não repetido em sessão live; foco após remoção vai para painel sem nome |
| Mudança de comportamento por atalho/confirmação | Nenhuma | Task 8 já verificou `confirmBeforeActivate=true`; preferência falsa continua a activar directamente |
| QuickTest / pixel-diff | `unverified` | Bloqueio concreto com comando e saída acima |
| CI remoto | `verified` apenas como baseline anterior | `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` — `success`, 19/19 passos, `headSha=e8e2268`; **precede os commits desta fase** e não foi reexecutado |

Verificação local após a alteração QML: `/usr/lib/qt6/bin/qmllint src/qml/*.qml` → exit 0,
0 erros, 786 avisos (784 antes; +2 `unqualified` das duas novas chamadas `i18n`);
`cmake --build --preset dev` regenerou a cache QML; `ctest --preset dev` **22/22** (17,27 s);
`cmake --build --preset release` + `ctest --preset release` **22/22** (20,42 s).
