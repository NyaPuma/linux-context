# Matriz de capacidades — KDE Plasma 6 / Wayland

Estado verificado em 2026-11-29 (Fase 9; o estado original de 2026-11-27 das Fases 3.1/3.2
permanece registado abaixo): KWin 6.8.3, Qt 6.12.1, Plasma Wayland. Sessão real do
utilizador com 1 ecrã (`eDP-1`, 1920x1080, escala 1), 1 área de trabalho virtual; sessão KWin
**virtual isolada com 2 ecrãs** (`Virtual-0`/`Virtual-1`, 1280x800 cada, escala 1) usada apenas
para investigação multi-monitor (evidência em `docs/evidence/p32-two-output-kwin-virtual.md`).
A Fase 10 (Task 5) acrescentou `listDisplays()` real nesse mesmo tipo de sessão com duas
saídas — sempre com o rótulo **`virtual`** (`docs/evidence/p10-two-output-kwin-virtual.md`),
nunca `actual compositor verification`. A Task 8 acrescentou registo/conflito/persistência reais
de `KGlobalAccel` e a confirmação por atalho na aplicação real, também em KWin virtual com o
rótulo **`virtual`** (`docs/evidence/p10t8-global-shortcuts.md`).
A Fase 3.1 elevou o protocolo para a versão 2 e a Fase 3.2 acrescentou instância única, limites
D-Bus e atribuição global. A Fase 4 acrescentou `listDisplays`, perfis por workspace/escala, regras
do utilizador por igualdade exacta, editor visual e compatibilidade falha fechada — `unit-tested`
mais interface do editor em Wayland real. Desde 2026-11-29 (Fase 9, Task 7), **`listDisplays` e o
restauro por perfil passaram a ter evidência `actual compositor verification` em KWin real com
**um ecrã físico** (`eDP-1`, 1920x1080, escala 1); continua sem evidência de restauro por perfil
com dois monitores físicos.
A Fase 5 acrescenta automatizações com variáveis/condições, gatilhos com consentimento, permissões
e repetição: `unit-tested` (17/17 alvos em dev e release), com a interface do editor exercitada em
Wayland real na Task 4 (`p5-automation-*.png`); **nenhum gatilho automático foi observado a
disparar no compositor**. A Fase 6 acrescenta atalhos globais (`KF6::GlobalAccel`), acções rápidas
e ferramentas/exemplos declarativos de plugins: o menu foi exercitado em Wayland real
(`task2-*.png`) e a lógica do manager/CLI é `unit-tested`; **um conflito real entre processos na
sessão live, a leitura de alterações do kcm dentro do processo GUI e a execução de plugins não
foram verificados**. Na Fase 11, os sinais D-Bus do `KGlobalAccel` passaram a ser espelhados em
runtime sem polling (`virtual`, helper de código de produto), e o QuickTest entrou no CTest
(`qml-layout-editor`, **23/23**) — ver as secções da Fase 11 no fim deste ficheiro. A matriz continua
limitada ao que foi realmente exercitado — ver os quatro graus de evidência no fim deste ficheiro,
ADR-0008, ADR-0009 e `docs/decisions/ADR-0010-extensibility.md`.

## Matriz por compositor detectado

A detecção usa apenas variáveis de ambiente locais (`docs/PLATFORM_SUPPORT.md`). O conjunto
devolvido por `CompositorBackends::capabilities()` é explícito e não é inferido da existência de
um IPC qualquer.

| Compositor detectado | Backend validado | Capacidades anunciadas | Apresentação na interface |
|---|---|---|---|
| `PlasmaWayland` | Sim — KWin Script `org.linuxcontext.kwin.v3` | As cinco capacidades abaixo, em interseção com as declaradas pelo backend | Estado real da sondagem D-Bus |
| `PlasmaX11` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `GnomeWayland` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `Sway` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `Hyprland` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `Unknown` | Não | Nenhuma | «sem backend validado — capacidades por validar» |

Nenhuma operação de janela (`listWindows`, `captureLayout`, `restoreLayout`) é iniciada para um
compositor sem backend validado. GNOME, Sway e Hyprland **não** têm prova de conceito nesta versão:
não devem ser anunciados como suporte completo. As linhas abaixo descrevem apenas Plasma Wayland
e, quando uma capacidade não foi exercitada em sessão múltipla, o limite está indicado.

## Matriz Fase 7 — compositor / versão / capacidade

Os quatro graus de evidência usados abaixo são os definidos em `## Graus de evidência` e em
ADR-0007: `unit-tested`, `simulated backend`, `actual compositor verification` e `unverified`.
Um servidor IPC falso em QtTest prova apenas o protocolo implementado; **nenhum** servidor falso é
evidência de Sway, Hyprland ou GNOME reais. `backendVersion()` expõe apenas a versão sondada pelo
adaptador (Sway/Hyprland via IPC; GNOME devolve vazio) — nenhuma versão destes compositores foi
observada em sessão real nesta máquina.

| Compositor / versão observada | Capacidade | Grau de evidência | Próximo passo para POC |
|---|---|---|---|
| KWin 6.8.3, protocolo `org.linuxcontext.kwin.v3` (Plasma Wayland) | `EnumerateWindows`, `MoveResizeWindows`, `SwitchVirtualDesktop`, `MoveWindowBetweenDesktops`, `IdentifyDisplays` | `actual compositor verification` para 1 monitor físico; 2 ecrãs apenas em KWin virtual com rótulo **`virtual`**; `listDisplays` e restauro por perfil verificados em KWin real num ecrã físico (Task 7) e `listDisplays` com duas saídas virtuais (Task 5). Fase 16: topologia completa, origem lógica, compatibilidade estrita, captura transaccional e remapeamento por delta `unit-tested`; evidência física multi-monitor continua `unverified` neste host (1 saída `eDP-1`) | Validar em 2 monitores físicos e escala mista, incluindo perfil com `outputSerial` não vazio e topologia dinâmica |
| Sway/i3 IPC — versão lida por `GET_VERSION`, **nenhuma versão real observada** | Leitura (`EnumerateWindows`/`IdentifyDisplays` via `GET_TREE`, `GET_OUTPUTS`, `GET_WORKSPACES`), mapeamento B1, parsing fail-closed, `SwayCommandBuilder` tipado e preflight C1 de captura/restauro POC-gated | `unit-tested` contra IPC falso; compositor real `unverified`; **produção não anunciada (A1)** | Abrir sessão Sway real, validar semântica IPC/`RUN_COMMAND`, outputs/workspaces e identidade B1; só depois propor alteração explícita da policy A1 com evidência |
| Sway/i3 IPC (idem) | Escrita/captura/restauro no compositor (`MoveResizeWindows`, `SwitchVirtualDesktop`, `MoveWindowBetweenDesktops`, `captureLayout`/`restoreLayout`) | `unverified` em compositor real; caminho POC-gated exercitado apenas por seam de teste com IPC falso; **não anunciado em produção** | POC controlada em sessão Sway real, com evidência reproduzível, antes de qualquer anúncio de capacidade |
| Hyprland IPC — versão lida por `j/version`, **nenhuma versão real observada** | Leitura (`EnumerateWindows`/`IdentifyDisplays` via `j/clients`, `j/monitors`, `j/workspaces`), parsing fail-closed, `HyprlandCommandBuilder` tipado e preflight C1 de captura/restauro POC-gated | `unit-tested` contra IPC falso; compositor real `unverified`; **produção não anunciada (A1)** | Abrir sessão Hyprland real, validar semântica IPC/`dispatch hl.dsp.*`, outputs/workspaces e identidade B1; só depois propor alteração explícita da policy A1 com evidência |
| Hyprland IPC (idem) | Escrita/captura/restauro no compositor (`MoveResizeWindows`, `SwitchVirtualDesktop`, `MoveWindowBetweenDesktops`, `captureLayout`/`restoreLayout`) | `unverified` em compositor real; caminho POC-gated exercitado apenas por seam de teste com IPC falso; **não anunciado em produção** | POC controlada em sessão Hyprland real, com evidência reproduzível, antes de qualquer anúncio de capacidade |
| GNOME Shell (sem versão sondada; sem API documentada de janelas sem extensão) | Todas: `initialize` e todas as operações devolvem `Unsupported` com `backendId()` `gnome-unsupported` | `unverified`; nenhuma prova de conceito realizada e nenhum serviço D-Bus registado ou chamado | Decidir e validar uma extensão do Shell com API documentada e consentimento explícito; repetir POC em sessão GNOME real |

Não há linha Fase 7 com `simulated backend`: o único simulador novo é o servidor IPC local dos
testes (`unit-tested`). `CompositorBackends::capabilities()` continua a devolver conjunto vazio
para Sway/Hyprland/GNOME e outros não-Plasma (A1). Sway e Hyprland podem ser seleccionados por
detecção, mas sem capabilities anunciadas não há inicialização de acções de janela; GNOME mantém
adaptador explícito `Unsupported`.

**Leitura obrigatória das linhas Fase 7 / Phase 14 / Phase 15:** `unit-tested` aqui significa
apenas que o framing, parsing, mapeamento B1, builders tipados (`RUN_COMMAND` Sway,
`dispatch hl.dsp.*` Hyprland) e preflight C1 estão cobertos contra `QLocalServer`/IPC falso.
**Não** é evidência de Sway, Hyprland ou GNOME reais: nenhuma sessão destes compositores correu
nesta máquina, logo o compositor real continua `unverified` e nenhuma captura/restauro real é
reivindicada. Na Phase 14 (Sway) e Phase 15 (Hyprland) existem caminhos de escrita POC-gated e
selecção em `main.cpp`, mas a policy A1 mantém **nenhuma capacidade anunciada em produção**; seams
de teste não promovem capacidades. Os quatro graus (`unit-tested`, `simulated backend`,
`actual compositor verification`, `unverified`) mantêm o significado de ADR-0007.

Limitações conhecidas que acompanham a matriz (ADR-0011, actualizadas pela Phase 14 em ADR-0014 e
Phase 15 em ADR-0015): o Sway valida geometria/numéricos de forma explícita (finito, `qRound`,
limites; sem truncamento silencioso) e rejeita em bloco IDs fora de `[0, 2^53-1]`; `RUN_COMMAND` é
apenas tipado/validado (`SwayCommandBuilder`), sem shell nem payload arbitrário, com preflight C1
tudo-ou-nada e seam de teste POC-gated — **não** anunciado em produção (A1) e **não** verificado em
compositor real. O Hyprland usa transporte `.socket.sock` (nunca `.socket2.sock`), parsing
fail-closed e `HyprlandCommandBuilder` tipado (`dispatch hl.dsp.*`), sem shell/`exec_cmd`/
`exec_raw`/`keyword`/Lua arbitrário; escrita exige versão documentada >= 0.57.0, monitor serial não
é inventado, nomes com espaços são rejeitados pela allowlist `[A-Za-z0-9_.:-]`, e
captura/restauro são POC-gated com C1 tudo-ou-nada — **não** anunciado em produção (A1) e **não**
verificado em compositor real. O Hyprland preenche `resourceName` com o mesmo valor de
`resourceClass` (não há `instance` no IPC). O GNOME não foi observado com barramento D-Bus espião
— a ausência de D-Bus é garantida pelo código e pelo teste de callbacks síncronos. IDs de
Sway/Hyprland são apenas de sessão e nunca chaves persistidas.

## Protocolo

- Nome/versão: `org.linuxcontext.kwin.v3`, versão `3`. Versões anteriores são recusadas nos dois lados
  (sem degrade silencioso); o script e o agente têm de ser actualizados em conjunto.
- Transporte: barramento D-Bus de sessão (sempre local). A aplicação expõe
  `org.linuxcontext.Agent`, objecto `/linuxcontext`, interface `org.linuxcontext.Agent1`:
  as três entradas abaixo verificam o UID do chamador contra o UID do processo e rejeitam payloads
  com mais de 64 KiB antes de os analisar (`NextCommand` também consome a fila apenas após essa
  verificação). Processos com o mesmo UID continuam autorizados — decisão documentada em ADR-0007.
  - `NextCommand() -> s`: devolve o próximo comando JSON (ou `""`).
  - `PushResult(id, json)` (`ss`): **conclui** pedidos.
  - `PushState(id, json)` (`ss`): publica apenas eventos de estado
    `{"kind":"windowAdded"|"windowRemoved","window":{...}}`; o agente encaminha-os para o
    acompanhamento de arranque, nunca para a conclusão de comandos. Eventos malformados são
    rejeitados.
- Cada `WindowInfo` inclui `internalId`, `caption`, `appId`, `desktopFileName`,
  `resourceClass`, `resourceName`, `windowRole`, `normalWindow`, `transient`, `pid`, `geometry`,
  `desktop`, `screen`, `output.name` e `output.serialNumber` (campos limitados por tamanho).
- Cada `WindowTarget` de `restore`/`move` pode transportar `outputName` e `outputSerial` além do
  índice legado. O script resolve o ecrã por `serialNumber` ou `name` primeiro; se o alvo não
  existir, devolve `unavailable` com o nome/serial em falta e não move a janela.
- Comandos: `list`, `capture`, `restore`, `move`, `switchDesktop` e `listDisplays` (Fase 4), com
  `id`, `protocol`, `version` e `payload` validados nos dois lados. `listDisplays` devolve
  `{name, serialNumber, width, height, scale, desktopCount, x, y, hasLogicalOrigin}`; `desktopCount` vem de
  `workspace.desktops.length`. Resultados antigos sem `displays` continuam válidos, mas não produzem inventário.
- Resultados: `ok`, `unsupported`, `unavailable`, `permission-required`, `failed`, `timeout`.
  `timeout` é exposto à aplicação como `Failed`, nunca como sucesso.
- Timeout de pedido: 3 s. O restauro com selectores persistentes acrescenta uma espera central
  de 20 s (configurável) com progresso `matched/total` e cancelamento; se algum selector ficar em
  falta, fraco, provável ou ambíguo, **nenhuma** janela é movida.
- Todo o comando enviado é revalidado pelo mesmo validador antes de entrar na fila; um comando
  inválido devolve `Failed` sem chegar ao script. O script exige `targets` como lista (máx. 256),
  coordenadas finitas e largura/altura positivas.
- Restauro/move com janelas ainda ausentes reenvia o comando até 3 vezes (150 ms entre tentativas,
  sem bloquear a interface); cada tentativa é registada no log e o resultado final só é `Failed`
  com os IDs em falta se as janelas nunca aparecerem.
- O script é instalado por utilizador em `$XDG_DATA_HOME/kwin/scripts/linux-context/`
  (`metadata.json` + `contents/code/main.js`), sem root, recusa symlinks. Não executa comandos externos:
  usa apenas `callDBus`, `workspace.stackingOrder`, a API documentada de `window`
  (`internalId`, `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`,
  `normalWindow`, `transient`, `pid`, `frameGeometry`, `desktops`, `moveable`, `resizeable`),
  `output.name`/`output.serialNumber`, `sendClientToScreen` e `setCurrentDesktopForScreen`.

## Capacidades

| Capacidade | Estado | Evidência | Limites reais |
|---|---|---|---|
| `EnumerateWindows` | `Supported` | Sessão real devolveu 2 janelas com `internalId`, `appId`, título, geometria, desktop e ecrã | Exclui janelas apagadas, `outline`, fundo de ecrã e painéis (`dock`); IDs são `{uuid}` válidos apenas durante a sessão |
| `MoveResizeWindows` | `Supported` por janela | `move` com a geometria actual de uma janela Dolphin devolveu `ok` | `moveable === false` ou `resizeable === false` (ex.: painéis Plasmashell) devolve `Failed` com `immutableWindows`; não é ignorado |
| `SwitchVirtualDesktop` | `Supported` | `switchDesktop(0, ecrã actual)` devolveu `ok` | Sessão de teste tem apenas 1 desktop; troca entre vários desktops não foi exercitada |
| `MoveWindowBetweenDesktops` | `Supported` por API; não verificado em sessão múltipla | Script usa `window.desktops = [workspace.desktops[i]]` | Índice de desktop é posicional e pode mudar se a topologia virtual mudar; sessão de teste tem 1 desktop |
| `IdentifyDisplays` | `Supported` por `output.name` | Sessão real: `screen = 0` = `eDP-1`. KWin virtual com 2 ecrãs: `workspace.screens` devolveu `Virtual-0` (0,0 1280x800) e `Virtual-1` (1280,0 1280x800); `list` no script v2 reportou `screen`/`outputName` correctos por janela; `move` por nome com coordenadas dentro do outro ecrã e com nome ausente (`unavailable`) observados no compositor; reordenação espacial com `kscreen-doctor` e novo `move` por nome verificado (`p32-two-outputs-final-geometry.log`). Em 2026-11-29 (Task 7), `listDisplays` foi corrido em **KWin real** e devolveu `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`, `serialNumber:""` (id `ad0edb0a-…`, `docs/evidence/p7-real-kwin-dbus.log`). Task 5 (Fase 10): no mesmo backend real mas em **KWin virtual com duas saídas**, `listDisplays` devolveu `Virtual-0` e `Virtual-1`, ambos `1280x800`, `scale:1`, `desktopCount:1`, `serialNumber:""`, em três execuções e após troca espacial das posições; `PushResult` bruto capturado em `docs/evidence/p10-two-output-list-displays.log` — rótulo **`virtual`**, não `actual compositor verification`. Fase 16 (v3, `unit-tested`): `listDisplays` inclui `x,y,hasLogicalOrigin`; captura/restauro usam topologia completa e delta de origem lógica com fail-closed. | `output.serialNumber` veio **vazio** nos ecrãs virtuais e também no ecrã físico observado, pelo que matching por serial não foi verificado em execução com serial real; escala mista, desconexão e **dois monitores físicos** permanecem `unverified`; evidência multi-monitor física continua necessária. |
| Perfis, regras do utilizador e compatibilidade (Fase 4/16) | Implementado; falha fechada antes de mover janelas | `ctest` 16/16 na Fase 4 (17/17 na QA da Fase 5): migração 5, esquema 3, `LayoutCompatibility` (15 casos), regras no matcher, restauro por perfil e edição com validação em C++ (`docs/screenshots/task5-*.png`). Task 7 (2026-11-29): restauro por perfil em **KWin real com um ecrã físico**, tanto por selecção automática (`Repor janelas`) como por ID (`Restaurar este perfil`), com geometria antes/depois e rótulo `Disposição reposta: 5 janela(s) [backend: supported]` (`docs/evidence/p7-real-kwin-geometry.log`, `p7-04`/`p7-05`). Task 6 (Fase 10): restauro por perfil com **duas saídas virtuais** reais, por selecção automática e por ID, com geometria/output observados e negativos em `docs/evidence/p10t6-two-output-restore-virtual.log` — rótulo **`virtual`**, não `actual compositor verification`. Fase 16 (`unit-tested`, dev/release 26/26): topologia completa `displays`, migração 8, schema 5, compatibilidade estrita exact-topology, captura transaccional A/B, remap por delta de origem lógica com legado sem delta, UI com todos os monitores e razões. | Sem restauro por perfil em **dois** monitores físicos, escala mista, `outputSerial` não vazio em hardware real, topologia dinâmica/desconexão real e GTK/XWayland com perfis; `Weak`/`Probable` não foram promovidos; ambiguidade e timeout com selector em falta foram observados apenas no KWin virtual (Task 6), não em KWin real com monitor físico |
| Automatizações (Fase 5) | Implementadas; permissões v1 *fail-closed*, consentimento por revisão e repetição só de `Completed` | `ctest` 17/17 na Fase 5: `automation-engine` 32 casos, `automation-triggers` 12 casos (15 slots após a Fase 9 Task 5 acrescentar `synchronousConsentChecksStayCheap()`), migração 6, esquema 4 e importação com verificação de referências; editor de automatizações e botão "Repetir" vistos em Wayland real (`docs/screenshots/p5-automation-*.png`, capturas da Task 4); repetição após reinício `unit-tested` na Fase 9 (migração 7) | Gatilhos automáticos não observados a disparar no compositor **até Fase 10**; na Fase 10 Task 7 a execução de `SessionStart`/`FileAppeared`/`Timer` foi observada em Plasma Wayland live com linhas brutas de `automation_history` (`docs/evidence/p10-automation-triggers.md`) — rótulo `actual compositor verification` para esses casos; `setDesktop` sem backend de áreas de trabalho; rascunhos e histórico legado sem origem gravada não repetíveis; ids órfãos em registos legados recusados ao regravar |
| Atalhos globais e acções rápidas (Fase 6; evidência real na Fase 10 Task 8) | Registo explícito via `KF6::GlobalAccel`; activação pelo diálogo de confirmação; menu com sete acções sobre invokables existentes | `ctest` 22/22 em dev; `global-shortcuts` com `kglobalaccel` vivo (KWin virtual, PID 46378): **13/13, 0 `QSKIP`**, `invokeShortcut` D-Bus ao ID único em F31. Task 8: conflito real com processo independente (sonda PID 46728 a deter F35) rejeitado por `Essa sequência está ocupada por outra aplicação.`; duplicado F33 recusado e F29 aceite; F30 restaurado após **reinício do daemon** (KWin 46676 → 46761); limpeza por `clearShortcut`/`sync({})` observada no `kglobalshortcutsrc` isolado. Aplicação real PID 47314 com `confirmBeforeActivate=true`, F28 e AT-SPI: diálogo «Confirmar acções», cancelamento sem activar, acção sem entradas com botão desactivado e confirmação com «Iniciado: Aplicação iniciada.» + Konsole PID 47436 (`docs/evidence/p10t8-global-shortcuts.md`, `p10t8-gui-transcript.log` — transcrição literal, e `p10t8-*.png`). Menu e confirmações em Plasma Wayland real (`task2-*.png`). Fase 11 Task 2: `yourShortcutsChanged` espelhado pelo código de produto num helper (`virtual`), sem polling | Persistência depende do `kglobalacceld` (agora KWin, não binário autónomo); toda a evidência nova de atalho é em KWin **virtual** — nenhuma repetição em Plasma live com monitor físico; a API crua do `KGlobalAccel` aceitou F35 em dois componentes (a protecção está no `GlobalShortcutManager`, não no daemon); alterações no kcm **dentro do processo GUI** e espelho por `setShortcut` continuam `unverified` (Fase 11); tema escuro, escala 150 % e setas/Enter no menu não exercitados; nenhum plugin executado |
| Ferramentas de plugins (Fase 6) | API declarativa; `plugin_tool` reutiliza o analisador e o limite de 256 KiB | `plugin-tool` valida exemplos e rejeita manifesto inválido/oversizado; nenhum código de plugin é carregado | IDs duplicados rejeitados só na descoberta (a CLI valida um ficheiro); nenhuma prova de plugin nativo, que exigiria nova decisão |
| Tema e acessibilidade (Fase 10 Task 9) | Preferência `System`/`Light`/`Dark` e estilo `org.kde.desktop`; descrições AT-SPI nos botões de remoção | Matriz amostrada em Plasma Wayland live com `XDG_CONFIG_HOME` isolado: `BreezeLight`+`System`, `BreezeDark`+`System`, `Light` explícito e mudança em runtime `System`→`Dark`, com `TextField`/`SpinBox`/`ComboBox`/botões/diálogos em estados vazio e povoado (`docs/evidence/p10-theme-a11y.md`, `p10t9-*.png`). `qmllint` 0 erros; descrições e nomes/estados/foco lidos por AT-SPI em KWin isolado com registryd (`p10t9-a11y-transcript.log`). Fase 11 Task 4: árvore lida directamente com `pyatspi` 1.9.0 num `dbus-run-session` + `kwin_wayland --virtual --output-count 2`, com socket AT-SPI isolado (`/tmp/opencode/p11-atspi-runtime/at-spi/bus_0`, distinto de `/run/user/1000/at-spi/bus_0`); probe `timeout 60s` exit 0 na primeira tentativa, `# SUMMARY nodes=193` (**soma de dois snapshots**, não nós simultâneos) com nomes/descrições/estados/ações, botões «Remover perfil» e «Remover regra do utilizador» presentes; diálogo de confirmação **não exercitado** e «Remover regra» de janela **não alcançado** (`rules=[]`) (`docs/evidence/p11-atspi.md`, `p11-atspi-tree.log`, `tests/qml/p11_atspi_probe.py`) — rótulo **`virtual`** | Fundos dos campos não mudaram com a paleta; bug histórico do `Light` não reproduzido e não afirmado como corrigido; AT-SPI em sessão live falhou (`worker exited -6`); `Fusion` só comparação; sem pixel-diff, leitor de ecrã real, traduções ou escala 150 %; QuickTest: o bloqueio histórico (`i18n`/`workspaceModel`/`settingsModel` sem wiring) foi superado na Fase 11 Task 3 — `qml-layout-editor` no CTest, 3 casos, suíte **23/23** em dev e release |

- `desktop` e `screen` de cada janela são opcionais no formato exportado (compatível com exports
  antigos) e reaplicados por janela no restauro; valores inválidos falham em vez de serem ignorados.
- O esquema 2 acrescenta `selector` por janela. Layouts antigos (esquema 1) são migrados na
  importação e pela migração SQLite 4; quando todas as regras só têm `legacyWindowId`, o restauro
  mantém o caminho directo original. Confiança: `Exact`/`High` movem; `Weak`/`Probable`/ambíguo
  bloqueiam. Ver `docs/decisions/ADR-0006-window-identity.md`.
- Esquema 3 (Fase 4) acrescenta `profiles` e `matchRules`; a importação aceita 1/2/3 e rejeita
  versões futuras. Migração SQLite 5 cria `layout_profiles`/`match_rules` com FK apenas para
  `workspaces`. Regras do utilizador usam igualdade exacta; o motivo `user-rule:<id>` é um contrato
  de facto (consumidores usam `startsWith`). Ver ADR-0008.
- Fase 17 (ADR-0017): fallback por `resourceClass` quando `desktopFileName` está ausente/inutilizável,
  com conflito de `desktopFileName` conhecido a bloquear fallback e promoção por `UserMatchRule`.
  Sem migração SQLite ou bump de esquema JSON/exportação (campos já persistidos). `unit-tested` em
  matcher, `ActivationService` e `WindowStartupTracker`; validação real GTK/XWayland sem
  `desktopFileName` em KWin Wayland permanece `unverified`.

## Estados explícitos

- `Unsupported`: sessão não Plasma Wayland, KWin < 6, versão de protocolo diferente ou capacidade
  ausente do conjunto anunciado pelo backend.
- `Unavailable`: sessão/compositor não detectado, KWin sem resposta D-Bus, script não instalado
  ou não carregado, serviço de agente não registado.
- `PermissionRequired`: reservado para futuras capacidades que exijam consentimento; o KWin
  não exige uma autorização adicional para as operações acima.
- `Failed`: timeout, payload inválido, janela desaparecida, janela não movível ou erro do compositor.

## Limitações documentadas

- A aplicação não controla janelas arbitrárias fora do script KWin; Wayland não oferece uma API
  universal para isso.
- A captura guarda geometria da moldura (`frameGeometry`), não o estado completo (minimizada,
  ecrã inteiro, maximização, actividades ou estado de tiling).
- Fase 16: a captura guarda topologia completa (`displays`) com origem lógica; a compatibilidade é
  estrita/fail-closed (topologia exacta, serial autoritário, sem fallback por nome quando há serial,
  1-para-1, resolução/escala por monitor) e o restauro aplica delta de origem lógica apenas quando
  ambos os lados têm origem conhecida (legado sem origem mantém coordenadas absolutas). Isto está
  **`unit-tested`**. Continua **`unverified`** em dois monitores físicos, escala mista,
  `outputSerial` não vazio em hardware real e topologia dinâmica/desconexão em compositor real.
- Janelas XWayland, diálogos transitórios, GTK e aplicações Qt não foram todas exercitadas; a matriz
  acima não afirma compatibilidade para esses casos. O matcher exclui janelas transitórias e não
  normais em vez de arriscar movê-las.
- O nome D-Bus `org.linuxcontext.Agent` é exclusivo por sessão. Desde a Fase 3.2, uma **segunda
  instância** chama `org.linuxcontext.App.Raise()`, levanta a primeira janela e termina com código 0
  sem registar o agente nem mostrar «Backend indisponível» (ADR-0007). A captura histórica
  `p3-light-150-scale.png` mostra o comportamento **anterior** a essa política; não é uma prova de
  restauro nem do comportamento actual. O KWin pode recusar a mudança de foco por prevenção de roubo
  de foco: o efeito garantido é sinal + `show`/`raise`, não janela activa.
- A sonda ao vivo de 2026-11-27 confirmou o registo de `org.linuxcontext.Agent` e o script v2
  instalado ao nível do utilizador, com «Backend kwin-wayland pronto» na primeira instância. A Fase
  16 actualizou o contrato para `org.linuxcontext.kwin.v3` (origem lógica em `listDisplays`); versões
  anteriores são recusadas sem degrade silencioso.
- O script pode permanecer carregado no KWin se o agente terminar abruptamente; nesse caso faz
  polling de `NextCommand` sem efeito. Pode ser descarregado com
  `org.kde.kwin.Scripting.unloadScript`.
- `org.kde.kwin.Scripting.start()` inicia todos os scripts carregados, não apenas este.
- Não há telemetria, sincronização remota, root ou comandos de shell no protocolo.
- Fase 4: `listDisplays`, perfis e regras não tinham sido exercitados contra um compositor real
  **até 2026-11-29**. A Task 7 (Fase 9) cobriu `listDisplays` e o restauro por perfil em KWin real,
  mas apenas com **um** ecrã físico (`eDP-1`, serial vazio, escala 1). A Task 5 acrescentou
  inventário real com **duas saídas virtuais**, rótulo `virtual`; não prova dois monitores
  físicos, escala mista, matching por serial, GTK/XWayland/transitórias com perfis nem troca real
  entre vários desktops — esses casos continuam `unverified` (ADR-0008).
- Fase 4 (UX): apagar perfis/regras persistentes está ligado na interface e limitado ao workspace
  da chamada; o botão **Restaurar este perfil** foi revalidado por AT-SPI em Wayland real na
  Task 7, mas os botões de remoção e o campo `userRuleId` não foram. `saveLayoutDraft` passou a
  gravar numa única transacção na Fase 9 (Task 1), sem apagar omissos. No tema `Light` o sintoma
  histórico (`task5-editor-light.png`) não se reproduziu na Task 6; a paleta global é protecção
  declarativa, sem mudança visual atribuível com `org.kde.desktop` (ADR-0012).
- Fase 5: os gatilhos automáticos foram exercitados com repositório SQLite, pasteiras e timers
  reais em testes C++, e a lista de registos aparece na interface em Wayland real, mas **nenhum
  disparo automático foi provocado no compositor** nesta fase (`unverified`). `SessionStart`
  regista todas as automações activas com consentimento válido em todos os workspaces; a interface
  mostra o workspace de cada registo. `FileAppeared` vigia a pasta-mãe e filtra pelo nome do
  ficheiro; se a pasta não existir, fica `trigger path unavailable` sem watcher.
- Fase 5: `repeat()` só aceita runs `Completed` e cria sempre novo UUID; rascunhos são recusados
  por decisão de segurança. Desde a Fase 9 (migração 7, ADR-0012), as execuções guardadas com
  origem persistida são repetíveis após reinício do motor: a automatização e o consentimento
  correntes são relidos da BD (`unit-tested`). O histórico legado sem origem gravada continua
  recusado. `setDesktop` continua sem backend de áreas de trabalho e falha explicitamente após
  confirmação. Ids de condição órfãos em registos legados são recusados ao regravar (sem migração
  de saneamento), o aviso de consentimento é impreciso para automatização nova e `consentValid()`
  faz leitura SQLite na thread da interface. Ver ADR-0009 e ADR-0012.

## Graus de evidência (não confundir)

Os quatro nomes abaixo são os definidos em
`docs/decisions/ADR-0007-instance-and-hardening.md` e devem ser usados em qualquer relatório.

| Grau | O que é | O que prova | O que **não** prova |
|---|---|---|---|
| `unit-tested` | C++/Qt Test com backend falso e compositor simulado (`ctest`: 16/16 na Fase 4, 17/17 na Fase 5, 19/19 na Fase 6, **21/21** em dev e release na Fase 7, **22/22** em dev na Fase 10 Task 6, **23/23** em dev e release na Fase 11 com `qml-layout-editor`) | Contratos, validação, tudo-ou-nada, matching global, `Raise()`, UID/limite D-Bus, `0600`, monitor ausente por serial/nome, migrações 5/6, esquemas 3/4, `listDisplays`, compatibilidade, restauro por perfil, automatizações (motor, gatilhos, consentimento, permissões, repetição), atalhos/CLI (persistência, conflito por seam, despacho D-Bus e limite de manifesto) e, na Fase 7, o framing IPC e o mapeamento de campos contra servidor `QLocalServer` falso | Comportamento do compositor real; em particular os gatilhos automáticos e os casos `Weak`/`Probable`/ambíguos não foram corridos no compositor. `listDisplays` e o restauro por perfil **passaram** a ter evidência real em 2026-11-29 (Task 7) num ecrã físico; a Task 5 acrescentou `listDisplays` real com duas saídas **virtuais** e a Task 6 acrescentou o restauro por perfil multi-saída e os negativos de selector nesse mesmo rótulo `virtual` (não `actual compositor verification`); conflito de atalho entre processos reais passou a ter evidência `virtual` na Task 8 (deixou de ser apenas costura `unit-tested`); **nenhum servidor IPC falso prova Sway, Hyprland ou GNOME reais** |
| `simulated backend` | `tests/js/kwin-restore-atomicity.cjs` com `workspace`/`callDBus` falsos e adaptadores D-Bus/launcher/repositório falsos nos testes C++ | Lógica do `main.js`, dos adaptadores e do motor/dispatcher de automatizações sem compositor | Geometria, `output.name` e D-Bus reais; disparo de `FileAppeared`/`Timer` no compositor |
| `actual compositor verification` | KWin 6.8.3 real: sessão live com 1 ecrã físico `eDP-1`. O KWin isolado `--virtual --output-count 2` é real mas, desde a Fase 10, é sempre rotulado **`virtual`** e não é promovido a este grau (na Fase 3.2 a fonte de comandos Python do teste de dois ecrãs era simulada e está identificada como tal); nas Fases 4/5, apenas a **interface dos editores** foi aberta em Wayland real (`task5-*.png`, `p5-automation-*.png`, AT-SPI na Task 4); na Fase 6, apenas o menu de acções rápidas e as confirmações (`task2-*.png`); na Fase 9 Task 7, ciclo completo com `listDisplays` e restauro por perfil em live, um ecrã físico (`p7-*.png`, `p7-real-kwin-*.log`) | Ciclo real fechar→reabrir→restaurar (legado e por perfil), `listDisplays` em KWin real (`eDP-1`, serial vazio, `desktopCount:1`), restauro por perfil por selecção automática e por ID, navegação/validação das interfaces e fluxo de gravação/repetição da automatização, abertura do menu e diálogos | Dois monitores físicos, escala mista, ordem numérica dos ecrãs, desconexão, serial não vazio, `Weak`/`Probable`/ambiguidade em sessão real, janela activa após `Raise()`, escrita «Disposição guardada.» capturada, rótulos de estado na UI e reentrância de `Timer` com intervalo < 60 s |
| `unverified` | Sem execução observada neste ambiente | Nada: não deve ser apresentado como suporte | Dois monitores físicos, escala mista, `outputSerial` não vazio, topologia dinâmica, GTK/XWayland/transitórias, chamador D-Bus com UID estrangeiro real, Flatpak/CI, restauro por perfil com **dois monitores físicos** e casos `Weak`/`Probable` no compositor (ambiguidade observada apenas em KWin virtual), remoção de registos na interface, plugins executados, alterações no kcm em tempo real observadas dentro do processo GUI (o espelho por sinais do `KGlobalAccel` foi observado no helper de código de produto em `virtual`, mas o estado interno da GUI não foi introspectado), espelho por `org.kde.KGlobalAccel.setShortcut` (sem sinal no daemon desta sessão), confirmação por atalho em Plasma live com monitor físico, menu em tema escuro/escala 150 % e navegação por setas no menu, e **todas as sessões reais Sway/Hyprland/GNOME** (incluindo qualquer observação de D-Bus no GNOME), e AT-SPI na sessão live do utilizador (o worker morreu com `-6` na Fase 10; o socket isolado da Task 4 é `virtual` e não revalida a sessão live) |

**Rótulo `virtual` (Fase 10, Task 5):** sessão KWin 6.8.3 real com
`--virtual --output-count 2`, script v2 e protocolo reais, mas ecrãs `Virtual-0`/`Virtual-1`
**virtuais**. `listDisplays()` devolveu duas entradas válidas e estáveis em três execuções e
após troca espacial, com `PushResult` bruto capturado
(`docs/evidence/p10-two-output-kwin-virtual.md`,
`docs/evidence/p10-two-output-list-displays.log`). A Task 6 acrescentou, no mesmo rótulo,
o ciclo fechar→reabrir→restaurar com duas janelas em saídas diferentes (auto e por ID),
a troca de ordem das saídas e os negativos de selector/compatibilidade
(`docs/evidence/p10t6-two-output-restore-virtual.log`). `virtual` é apenas a classificação
desta sessão de dois ecrãs, não um quinto grau: os quatro nomes acima mantêm-se. As
observações históricas de `workspace.screens`, `output.name` por janela, `move` por nome
com coordenadas no outro ecrã, `unavailable` com nome ausente e reordenação espacial por
`kscreen-doctor` também pertencem a esta classe `virtual` (Fase 3.2,
`docs/evidence/p32-two-output-kwin-virtual.md` e
`docs/evidence/p32-two-outputs-final-geometry.log`; a reordenação foi repetida na Task 5),
nunca ao grau `actual compositor verification`. A Task 8 acrescentou, no mesmo rótulo
`virtual`, o daemon `org.kde.kglobalaccel` real (KWin 46378/46676/46761/46921), o conflito
com processo independente, a persistência após reinício do daemon e a confirmação por atalho
na aplicação real com AT-SPI (`docs/evidence/p10t8-global-shortcuts.md`). Nada aqui prova serial
não vazio, escala mista ou dois monitores físicos.

**Rótulo `virtual` (Fase 11, Task 2):** num `dbus-run-session` isolado com KWin 6.8.3
`--virtual --output-count 2` (PID 8482, socket `p11-kwin`), o `GlobalShortcutManager` de produto
compilado num helper (`docs/evidence/p11-shortcut-probe.cpp`) registou `Ctrl+Alt+Shift+F33` e
recebeu `yourShortcutsChanged` quando uma ligação D-Bus **independente** chamou
`org.kde.KGlobalAccel.setForeignShortcut` com F35 e depois com a lista de keys vazia; emitiu
`shortcutChanged`/`contextsChanged` nos dois casos (`docs/evidence/p11-shortcut-external-change.md`).
Isto cobre o código de produto usado pela GUI, **não** o estado interno do processo GUI (PID 9434):
esse sub-claim continua `unverified`. `org.kde.KGlobalAccel.setShortcut` alterou o valor no daemon
mas não emitiu sinal nesta sessão, pelo que o espelho por esse método também é `unverified`.
Nada aqui é monitor físico ou `actual compositor verification`.

**Rótulo `virtual` (Fase 11, Task 4):** num `dbus-run-session` isolado com KWin 6.8.3
`--virtual --output-count 2` (socket `p11-atspi-kwin`), `at-spi-bus-launcher
--launch-immediately` criou `unix:path=/tmp/opencode/p11-atspi-runtime/at-spi/bus_0`, distinto
do socket da sessão do utilizador `/run/user/1000/at-spi/bus_0`. Com `at-spi2-registryd` no
mesmo bus, o script `tests/qml/p11_atspi_probe.py` leu via `pyatspi` a árvore da aplicação
isolada (`timeout 60s`, exit 0, uma tentativa, `# SUMMARY nodes=193` = soma de dois snapshots), incluindo os botões «Remover perfil» e
«Remover regra do utilizador» com descrições e estados (`docs/evidence/p11-atspi.md`,
`p11-atspi-tree.log`). Não houve worker `-6` nem repetição. Não é monitor físico, não prova
AT-SPI na sessão live e não é `actual compositor verification`.

**Fase 11, Task 5 — hardware real (2026-11-30):** `kscreen-doctor -o` e `wayland-info` na
sessão do utilizador mostram **uma** saída física `eDP-1`, `1920x1080@60.05`, `Scale: 1`,
`Built-in Screen` (`docs/evidence/p11-hardware.md`, com as saídas brutas). É o único caso novo
com grau `actual compositor verification`, e apenas para esta saída: nenhuma saída virtual foi
criada na Task 5 e `Virtual-0`/`Virtual-1` das fases anteriores continuam `virtual`. Dois
monitores físicos, escala mista, `outputSerial` não vazio e topologia dinâmica permanecem
`unverified`/`blocked`.

**Fase 11, Task 3 — QuickTest:** `qml-layout-editor` (`tests/qml/tst_layout_editor.cpp`) corre
no CTest com `WorkspaceListModel` real sobre SQLite temporário e context properties fornecidos
antes de `create()`; 3 casos, suíte **23/23** em dev e release. Grau `unit-tested`/`virtual`
(com `offscreen`), sem pixel-diff e sem `actual compositor verification`.

**CI remoto (facto observado):** as runs
`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
`https://github.com/NyaPuma/linux-context/actions/runs/46306674576` terminaram `success` com
19/19 passos, mas precedem a Fase 11; o CI do código actual deste branch **não correu**. Os
quatro graus acima mantêm-se — `virtual` é rótulo de sessão, não um quinto grau.

**Não é `actual compositor verification`:** o smoke de arranque da Fase 6 (`timeout -s TERM 8s`, saída vazia, exit 124) prova apenas ausência de erros de runtime. Na Task 8, o daemon `org.kde.kglobalaccel` é o próprio KWin virtual e a persistência/conflito/confirmação foram exercitados com ele (`p10t8-*.log`, `p10t8-*.png`), mas o rótulo continua **`virtual`**: não houve repetição em Plasma live com ecrã físico. O nome `kglobalacceld` não existe como binário autónomo nesta máquina.

O MCP `kwin-mcp` instalado não expõe `output_count` em `session_start` (o parâmetro é
ignorado); os dois ecrãs foram obtidos com `kwin_wayland --virtual --output-count 2`
e ligados por `session_connect` (com o caminho absoluto do socket quando este não está em
`/run/user/1000/`). A Task 5 repetiu o inventário com duas saídas nesse tipo de sessão e
classificou-o como `virtual`. Nenhum resultado é apresentado como prova de monitores físicos.
