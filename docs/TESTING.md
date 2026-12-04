# Testes e validação

> As secções de evidência mais recentes ficam no fim deste ficheiro: Fase 9 (Task 7), Fase 10
> (Tasks 5–9), Fase 11 (Tasks 1–5), Fase 12 e Fase 13. As secções anteriores são o histórico
> das fases 0–6; a QA final da Fase 6 está na secção «Fase 6 — conclusão da extensibilidade».

## Camadas de teste

### Unidade C++

Usar Qt Test para entidades, regras de validação, repositórios, serialização e serviços. Cada teste deve ser independente e usar dados temporários.

O teste incluído cobre criação, listagem, validação de nome vazio e remoção de contextos através de uma base SQLite temporária.

### QML

Usar Qt Quick Test para:

- estado vazio;
- abertura/fecho de diálogos;
- validação de formulários;
- apresentação de erros;
- acessibilidade e foco de teclado;
- adaptação a diferentes dimensões.

Evitar colocar regras de negócio complexas em funções JavaScript dentro de QML; testar a camada C++ sempre que possível.

### Integração KDE/Wayland

Executar em sessão real, com diferentes configurações:

- um monitor e dois monitores;
- escalonamento 100%, 125%, 150% e 200%;
- Plasma Wayland em versão suportada;
- aplicações nativas Wayland e aplicações XWayland;
- janelas maximizada, minimizada, fullscreen e diálogo;
- mudança de monitor durante uma sessão;
- desconexão/reconexão de monitor;
- áreas de trabalho virtuais múltiplas.

A automação de janelas deve ser testada com o KWin real. Não aceitar sucesso com base apenas em mocks.

## Critérios para uma alteração visual

- [x] Tema claro e escuro (Fase 9 Task 6; Fase 10 Task 9 — não se afirma correcção do `Light`).
- [ ] Texto longo e traduções maiores — texto longo exercitado; traduções alternativas `unverified`.
- [ ] Escala de interface e ecrã pequeno — 150 % e ecrã pequeno não revalidados.
- [x] Navegação completa por teclado (36 passos de `Tab` medidos na Fase 10 Task 9).
- [x] Ordem de tabulação coerente — 36 passos de `Tab` com nomes acessíveis observados por AT-SPI em KWin virtual (Task 9).
- [ ] Indicador visual de foco em cada passo — `unverified` (não medido; a ordem de tabulação acima não implica foco visível confirmado).
- [x] Nomes/descrições/estados acessíveis lidos por AT-SPI em KWin virtual (Task 9) — inclui as descrições acrescentadas aos botões de remoção.
- [ ] Leitor de ecrã físico — `unverified`; apenas a árvore AT-SPI foi inspeccionada, sem leitor de ecrã real.
- [x] Estados vazio, carregamento, erro e sucesso (capturas `p9-*`, `p10t9-*`; carregamento/erro em fases anteriores).
- [x] Sem clipping nem sobreposição (nome longo de 61 caracteres lido por inteiro).
- [x] Captura de ecrã guardada para comparação quando útil (`docs/screenshots/`).

## Execução

```bash
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

## Desempenho

Medir antes de optimizar. Usar `perf` para CPU, `heaptrack` para alocações e o profiler do Qt Creator para aplicações Qt/QML. Evitar micro-optmizações sem medição reproduzível.

## Validação da gestão completa (2026-11-26)

### Testes C++ (TDD)

Foram acrescentados testes primeiro em `tests/tst_workspace_list_model.cpp` e
`tests/tst_activation_service.cpp`, antes da implementação:

- papéis `iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder`;
- edição de aparência com rejeição de cor inválida e de nome de ícone com caminho;
- sinais `countChanged` (só quando a conta muda), `errorMessageChanged`,
  `statusMessageChanged` e `showArchivedChanged`;
- pesquisa por descrição e etiquetas, com ignorar de espaços e estado vazio;
- favorito, arquivar/restaurar, duplicar e exportação com mensagem de sucesso;
- pré-visualização com estados `empty`, `ready` e `error`, sem lançar aplicações;
- painel de capacidades com backend falso: `checking`, `supported`, `unavailable`,
  mensagem de erro e lista de capacidades reais; sem backend, nunca `supported`.

**RED** (antes da implementação): `cmake --build --preset dev` falhou com
`no matching function for call to 'WorkspaceListModel::updateWorkspace(...)'` e
`'class ActivationService' has no member named 'refreshBackendStatus'`.

**GREEN** (depois da implementação):

```text
100% tests passed out of 7
Total Test time (real) = 0.94 sec
```

### Sintaxe e formatação

- `cmake --build --preset dev` — OK, incluindo `qmlcachegen` para `Main.qml`.
- `qmllint` — afirmação histórica da Fase 5: `command -v qmllint` não encontrava o executável.
  **Corrigido e verificado depois:** `/usr/lib/qt6/bin/qmllint` existe e foi executado na
  Fase 9 (Task 6) e na Fase 10 (Task 9); ver «Limitações» abaixo e as secções de evidência.
- `git clang-format HEAD -- '*.cpp' '*.h'` — aplicado apenas às linhas alteradas.

### Interface em Plasma Wayland real

Sessão nativa `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3. `grim` falha com
`compositor doesn't support the screen capture protocol`; as capturas foram
obtidas com o backend `screenshot2` do MCP `kwin-mcp` (ver `docs/screenshots/`).

- [x] Tema escuro e tema claro (`BreezeLight` com `XDG_CONFIG_HOME` isolado).
- [x] Escala 150 % (`QT_SCALE_FACTOR=1.5`), sem clipping ou sobreposição.
- [x] Texto longo: nome elidido no cartão, descrição e etiquetas com quebra.
- [x] Estados vazio (sem contextos e sem acções), carregamento (sonda do backend),
      erro (cor/ícone inválidos no diálogo; falha do backend) e sucesso (edição guardada,
      capacidades suportadas).
- [x] Navegação por teclado: `Tab` avança de "Pesquisar contextos" para "Arquivados";
      botões com `activeFocusOnTab` e `Accessible.name` verificados na árvore AT-SPI.
- [x] Painel de capacidades mostrou `kwin-wayland` com as cinco capacidades reais
      devolvidas pelo backend — nenhum sucesso simulado.
- [x] Pré-visualização de contexto sem acções mantém "Executar acções" desativado.
- [ ] Leitor de ecrã completo (apenas nomes/estados AT-SPI foram inspeccionados).
- [ ] Monitor múltiplo, escala mista e várias áreas de trabalho — fora do âmbito desta alteração.

## Verificação de Release e análise estática (2026-11-26, Task 13)

Duas correcções foram fechadas nesta fase, com evidência real:

- `src/qml/Main.qml`: os botões «Capturar janelas» e «Repor janelas» chamam apenas
  `captureWorkspaceLayout()` / `restoreWorkspaceLayout()`; deixaram de abrir `activationDialog`,
  para não esconder nem substituir o rótulo acessível `activationService.layoutStatus` da página.
  A activação normal continua a abrir o diálogo de resultados.
- `src/application/automation_engine.cpp`: `saveAutomation()` rejeita agora `target` não vazio em
  acções `delay`, alinhando-se com `WorkspaceSerializer::validateAutomation()` na importação.
  O teste `delayActionRejectsTarget()` em `tests/tst_automation_engine.cpp` verifica a rejeição e
  que `delay||100` continua a guardar: `PASS`, com `Totals: 10 passed, 0 failed` no binário.

`activationService.layoutStatus` persiste até à próxima captura/restauração; a Task 13 removeu o diálogo de resultados de activação obsoleto desses botões, mas o texto de estado em si não é limpo automaticamente, de forma intencional.

Comandos e resultados (exit 0 salvo indicação):

```text
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  100% tests passed out of 11   (Total Test time (real) = 3.80 sec)
cmake --build --preset dev && ctest --preset dev --output-on-failure
  100% tests passed out of 11   (5.12 sec)
clang-tidy -p /tmp/compile-db --quiet --warnings-as-errors=   (sobre find src -name '*.cpp')
  17 ficheiros, 149 avisos, 0 erros; compile DB filtrada com -mno-direct-extern-access removido
clazy-standalone -p /tmp/compile-db                            (mesmos 17 ficheiros)
  34 avisos únicos, 0 erros de compilação; ruído -Wlogical-op (flag GCC-only)
```

`clang-tidy` e `clazy-standalone` analisaram apenas os 17 ficheiros de `src/*.cpp` (o mesmo
âmbito do CI), não `tests/*.cpp`: 149 avisos/0 erros no clang-tidy e 34 avisos únicos/0 erros
de compilação no clazy-standalone. Nenhum aviso novo veio das linhas alteradas nesse âmbito
(`src/*.cpp`); o estado de `tests/*.cpp` quanto a avisos estáticos não foi medido.

```text
appstreamcli validate --no-net ...metainfo.xml     -> «Validação bem sucedida: redundante: 1»
desktop-file-validate ...desktop                    -> sem saída
msgfmt --check --check-header -o /dev/null ...pot  -> 4 avisos de cabeçalho
python3 JSON check (CMakePresets.json)             -> OK
git clang-format --diff HEAD                        -> "clang-format did not modify any files"
```

Limitações verificadas, não presumidas naquela data: `qmllint` e `flatpak-builder` não estavam
instalados (`command -v` não encontrava os executáveis) — `qmllint` passou a estar disponível
em `/usr/lib/qt6/bin/qmllint` e foi executado com 0 erros na Fase 9/Task 6 e na Fase 10/Task 9;
`flatpak-builder` continua ausente; o wrapper `clazy` 1.17 não aceita `-p`/`--quiet`
(`unsupported option '-p'`), tendo sido usado `clazy-standalone`; o módulo Python `yaml` não está
disponível localmente (`ModuleNotFoundError`), pelo que os ficheiros YAML não foram validados por
parser nesta máquina; GitHub Actions, build Flatpak, assinatura de artefactos e revisão de licenças
de terceiros não foram executados (exigem ambiente, decisão ou credenciais). Naquela data as
fases 7-8 da roadmap estavam em aberto; **ambas foram depois fechadas** — ver `docs/ROADMAP.md`
(«Fase 7 — portabilidade» e «Fase 8 — preparação para lançamento»). A publicação continua bloqueada.

## Fase 3.1 — restauro fiável de janelas (2026-11-27)

### 14 casos de aceitação

Os casos abaixo são executados por testes C++ com backend falso e compositor simulado, de forma
determinística. O comportamento em sessão KWin real foi verificado separadamente (secção seguinte);
**não** se afirma que cada um dos 14 casos foi repetido com janelas reais relançadas.

| # | Caso de aceitação | Teste(s) | Resultado |
|---:|---|---|---|
| 1 | Restaurar uma janela depois de a instância anterior ter sido fechada | `tst_activation_service.cpp::restoreAfterOriginalWindowClosed` | PASS |
| 2 | Restaurar depois de a aplicação ter sido relançada | `tst_activation_service.cpp::restoreAfterApplicationRelaunched` | PASS |
| 3 | Restaurar várias janelas da mesma aplicação | `tst_activation_service.cpp::restoreSeveralWindowsOfSameApp`; `tst_window_matcher.cpp::sameAppDistinctRolesMatchDeterministically` | PASS |
| 4 | Lidar com títulos dinâmicos | `tst_activation_service.cpp::restoreWithDynamicTitleUsesStableRole`; `tst_window_matcher.cpp::titleKeyWithDifferentTitleScoresProbable` | PASS |
| 5 | Resolver correspondências determinísticas | `tst_activation_service.cpp::matchingIsDeterministic`; `tst_window_matcher.cpp::identityTripleScoresHigh`, `uniqueNormalizedTitleScoresHigh`, `ordinalNeverPromotesToHigh`, `normalizeTitleNfkcCasefoldTrimAndCollapse` | PASS |
| 6 | Recusar correspondências ambíguas com segurança | `tst_activation_service.cpp::ambiguousMatchIsRejectedWithoutMovingWindows`, `weakAndProbableMatchesDoNotMoveWindows`; `tst_window_matcher.cpp::tieAtBestLevelIsAmbiguous`, `ordinalNeverPromotesToHigh`; `tst_window_startup_tracker.cpp::allOrNothingWhenSelectorMissing` | PASS |
| 7 | Reportar aplicação em falta | `tst_activation_service.cpp::missingApplicationIsReportedExplicitly`; `tst_window_matcher.cpp::missingApplicationReturnsNoneWithReason` | PASS |
| 8 | Reportar janela em falta | `tst_activation_service.cpp::missingWindowIsReportedExplicitly`; `tst_window_protocol.cpp::missingWindowIsNeverSuccess`; `tst_window_startup_tracker.cpp::timeoutReportsMissingSelector` | PASS |
| 9 | Lidar com arranque tardio da aplicação | `tst_activation_service.cpp::lateWindowStartIsTrackedWithoutBlocking`; `tst_window_startup_tracker.cpp::delayedWindowArrivesViaEvent`, `eventBeforeListSnapshotIsKept`, `removalBeforeListSnapshotIsHonoured` | PASS |
| 10 | Cancelar o restauro enquanto se espera | `tst_activation_service.cpp::cancelStopsSequence`, `cancelWhileWaitingClearsReasonAndProgress`; `tst_window_startup_tracker.cpp::cancelIgnoresLateCallbacks` | PASS |
| 11 | Lidar com monitor que já não existe | `tst_activation_service.cpp::missingMonitorIsReportedExplicitly`; `tst_window_protocol.cpp::unavailableMonitorIsNeverSuccess`, `outputResolutionPrefersIdentityThenIndex`, `restoreTargetsCarryOutputIdentity` | PASS |
| 12 | Importar exports antigos de esquema 1 | `tst_workspace_serializer.cpp::importsSchema1LegacyLayoutMigratingSelector`; `tst_activation_service.cpp::schema1ImportRestoresViaLegacyIdentity`; `tst_workspace_serializer.cpp::exportsSchema2WithSelectorsAndRoundTrips` | PASS |
| 13 | Validar migração e rollback de SQLite | `tst_activation_service.cpp::migration4AddsSelectorsAndRollsBack`; `tst_schema_migrations.cpp::migration4RollsBackOnFailure`, `migratesLegacyLayoutToV4WithoutDataLoss` | PASS |
| 14 | Preservar comportamento actual quando a instância original existe | `tst_activation_service.cpp::originalInstanceKeepsLegacyBehaviour`; `tst_window_matcher.cpp::legacyWindowIdWinsExactly` | PASS |

Protecções adicionais v2 verificadas nos mesmos alvos: `v2EnvelopeIsUsed`, `v1EnvelopeIsRejected`,
`versionMismatchIsRejected`, `pushStateEmitsWindowEventWithoutCompleting`,
`pushStateRejectsMalformedEvents`, `destroyedTrackerIgnoresWindowEvents`,
`rejectsUnknownSelectorKeysAndWrongTypes`, `rejectsFutureSchemaVersionWithActionableMessage`,
`allUnavailableMonitorsAreReported`, `reentrantRestoreDoesNotReportPreviousCancellation`.
A atomicidade do script KWin é exercitada à parte por
`node tests/js/kwin-restore-atomicity.cjs` (workspace/callDBus simulados; não é um alvo CTest).

### Comandos e resultados reais (2026-11-27)

```text
cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure
   14/14 aprovados (appstreamtest, workspace-repository, workspace-list-model,
   workspace-serializer, schema-migrations, activation-service, window-protocol,
   settings, automation-engine, plugin-registry, desktop-environment,
   window-identity, window-matcher, window-startup-tracker)
   Total Test time (real) = 2.56 sec
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
   14/14 aprovados; build completo de 136 passos; Total Test time (real) = 4.46 sec
git clang-format --diff HEAD                  -> "no modified files to format"
clang-tidy -p /tmp/opencode/compile-db --quiet --warnings-as-errors=   (19 ficheiros src/*.cpp)
   154 avisos, 0 erros; compile DB filtrada para remover -mno-direct-extern-access, como no CI
   (novos: window_matcher.cpp: complexidade cognitiva 30; window_startup_tracker.cpp: 2 avisos
   performance-unnecessary-value-param — nenhum erro)
clazy-standalone -p /tmp/opencode/compile-db (19 ficheiros src/*.cpp)
   0 erros; avisos conhecidos (range-loop-detach, qgetenv, empty-qstringliteral, etc.)
   A primeira tentativa com --quiet falhou (opção não suportada); repetida sem essa opção.
qmllint 6.12.1 (/usr/lib/qt6/bin/qmllint, não estava no PATH) -E src/qml/*.qml
   0 erros de sintaxe; 468 avisos (466 unqualified access de propriedades injectadas por
   QQmlContext, 1 missing-property, 1 Quick.layout-positioning) — exit 0
qmlcachegen (/usr/lib/qt6/qmlcachegen, via Qt6 QmlTools no CMake)
   cache gerada para Main.qml, Preferences.qml, LaunchEditor.qml, AutomationEditor.qml e
   Plugins.qml nos presets dev e release; build sem erros
appstreamcli validate --no-net ...metainfo.xml  -> "Validação bem sucedida: redundante: 1"
desktop-file-validate ...desktop                 -> sem saída (exit 0)
msgfmt --check --check-header -o /dev/null ...pot -> exit 0, 4 avisos de cabeçalho predefinido
python3 JSON check (CMakePresets.json)          -> OK
```

`qmllint` e `qmlcachegen` não estão no `PATH`, mas existem em `/usr/lib/qt6/bin/qmllint` e
`/usr/lib/qt6/qmlcachegen`; a afirmação antiga de que `qmllint` não estava instalado estava
desactualizada. `qmllint -E` não conhece as propriedades injectadas em C++, daí o volume de
avisos `unqualified`; a validação definitiva é a compilação de cache e a execução real.
`flatpak-builder`, GitHub Actions e assinatura de artefactos continuam fora do âmbito local.

### Evidência visual em Plasma Wayland real

Sessão nativa `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3. O executável usado foi `build/dev/bin/linux-context`.
`grim` falha nesta sessão (`compositor doesn't support the screen capture protocol`); as capturas
foram obtidas com o backend `screenshot2` do MCP `kwin-mcp`, com cobertura completa.

| Captura | O que mostra |
|---|---|
| `docs/screenshots/p3-dark-main.png` | Tema escuro, janela principal com contexto de nome longo elidido, barra «Capacidades do compositor: Backend kwin-wayland pronto» e botões de acções/captura/reposição. Estado real do backend, não sucesso simulado. |
| `docs/screenshots/p3-light-preferences.png` | Tema Light seleccionado em Preferências e aplicado à janela (fundo claro, texto escuro sem sobreposição), com densidade `Comfortable` e apresentação `List`. Após a captura, o tema foi reposto para `System`. |
| `docs/screenshots/p3-light-150-scale.png` | `QT_SCALE_FACTOR=1.5`, tema claro, layout legível e sem clipping. A barra diz «Backend indisponível»: esta janela era uma **segunda instância simultânea** capturada **antes** da política de instância única da Fase 3.2. Hoje a segunda instância levanta a primeira via `Raise()` e termina com código 0 (ADR-0007). A imagem é histórica — não é prova de restauro nem do comportamento actual. |

Verificação adicional repetida nesta task: com nenhuma instância a correr, o arranque de
`build/dev/bin/linux-context` registou `org.linuxcontext.Agent` no barramento de sessão (confirmado
por `org.freedesktop.DBus.ListNames`) e o script v2 instalado em
`$XDG_DATA_HOME/kwin/scripts/linux-context/contents/code/main.js` contém
`const PROTOCOL = "org.linuxcontext.kwin.v2"` / `const VERSION = 2`. O processo foi terminado no fim.

### Limitações não verificadas

- [x] Restauro real com aplicação fechada e relançada **no compositor** — ver secção
      «Integração real fechar→reabrir→restaurar» abaixo (ciclo C: sucesso com evidência em
      `docs/screenshots/p32c-08-restore-success.png`).
- [x] Resolução com dois ecrãs num **KWin virtual real** — ver secção abaixo e `docs/evidence/`.
- [ ] Dois monitores **físicos**, escala mista, mudança/desconexão de ecrã e várias áreas de
      trabalho virtuais: não exercitados. `outputSerial` está vazio nos ecrãs virtuais e só tem
      cobertura unitária; `outputName` tem cobertura real no KWin virtual.
- [ ] Janelas GTK, XWayland, transitórias e maximizadas/minimizadas/fullscreen em sessão real.
- [ ] Leitor de ecrã completo (apenas nomes/estados AT-SPI inspeccionados).
- [x] Instância única com `org.linuxcontext.App.Raise()`: a segunda instância levanta a primeira e sai com código 0, sem «Backend indisponível» (Fase 3.2; ver secção final e ADR-0007).
- [ ] Mudança de janela activa por `Raise()` em Wayland: o KWin pode recusar a transferência de foco; o garantido é sinal + `show`/`raise`.
- [ ] Artefactos assinados, Flatpak, GitHub Actions e revisão formal de licenças de terceiros.

## Integração real fechar→reabrir→restaurar (2026-11-27, Fase 3.2)

Procedimento reproduzível: `docs/INTEGRATION_PROCEDURE.md`. Sessão **live** Plasma Wayland,
KWin 6.8.3, ecrã 1920x1080. O binário `build/dev/bin/linux-context` já estava actualizado:
`cmake --build --preset dev` devolveu `ninja: no work to do` (sem recompilação).
Dados da aplicação isolados em `/tmp/opencode/lc-integration-{data,config}`; janelas
pré-existentes do utilizador (Chromium `{8129af29-d1b2-48e5-9a3f-15621d79a7be}` e OpenCode
`{a9e42604-82a8-40d8-929b-e35863f54991}`, ambas `0,0 1920x1034`) **não foram fechadas,
movidas ou redimensionadas** — verificadas antes e depois. `grim` continua sem protocolo de
captura; as imagens vieram do backend `screenshot2` do `kwin-mcp`.

Eventos reais do compositor foram observados com
`dbus-monitor --session` (filtro `interface=org.linuxcontext.Agent1; member=PushState`):
os `windowAdded`/`windowRemoved` contêm `id`, `desktopFileName`, `title`, `pid` e geometria
da janela. Os registos filtrados estão em `docs/screenshots/p32-cycleA-windowevents.log` e
`docs/screenshots/p32-cycleC-windowevents.log`. Verificou-se que o script emite **três**
eventos por janela (instâncias/ligações anteriores do script KWin); o protocolo faz `upsert`
por ID, pelo que o efeito é idempotente.

| Ciclo | Configuração | Resultado observado | Evidência |
|---|---|---|---|
| A | Contexto criado pela UI com duas entradas `.desktop`; Konsole `{195acdf4…}` e Dolphin `{b4eb7a5c…}` movidos para `(80,80 740x560)` e `(1000,420 760x520)`; disposição de 5 janelas capturada; apenas PIDs 36715/36716 fechados | Apps relançados com novos IDs `{605a32cd…}`/`{0661644b…}`; Konsole manteve o título, Dolphin passou de `linux-context-starter — Dolphin` para `Pasta Pessoal — Dolphin`. Estado: `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.dolphin (linux-context-starter — dolphin)`. Nenhuma janela movida. | `p32a-01…` a `p32a-04…`, log A |
| B | Contexto importado com `workingDirectory` no Dolphin | Dolphin ignorou a pasta de trabalho (usa `PWD=/home/puma`) e abriu `Pasta Pessoal`; mesma falha explícita do ciclo A. | `p32b-05-import-dialog.png` |
| C | Contexto importado com argumento `/tmp/opencode/linux-context-starter` no Dolphin; títulos estáveis | **Sucesso real**: novos IDs `{8597db2a…}` (Konsole, PID 38252) e `{c4f5f77b…}` (Dolphin, PID 38254); `windowAdded` observado no D-Bus; estado `Disposição reposta: 5 janela(s) [backend: supported]`; geometria final exactamente `(80,80 740x560)` e `(1000,420 760x520)`. A geometria capturada/final e a inalterabilidade das janelas pré-existentes foram revalidadas num replay do ciclo a 2026-11-27 16:03–16:07 UTC. | `p32c-06…`, `p32c-07…`, `p32c-08…`, log C, `p32c-final-geometry.log` (replay com `window_geometry` baseline/final e timestamps) |
| D | Contexto importado com `org.kde.nao-existe.desktop` (sem disposição) | `Aplicação em falta: Aplicação não encontrada: org.kde.nao-existe.desktop` e `Falha ao repor janelas: não existe disposição guardada.` | `p32d-09-missing-application.png` |
| E | Duas janelas Konsole do mesmo app com título idêntico, em `(120,120 600x400)` e `(800,200 600x400)` | Após fecho e relançamento, nova geometria `(660,317 600x400)` / `(700,339 600x400)` — **não restaurada**. Estado: `Falha ao repor janelas: tempo esgotado (20000 ms) … (Correspondência ambígua: org.kde.konsole …)`. Comportamento tudo-ou-nada confirmado no compositor. | `p32e-10-ambiguous-same-app.png` |

Casos de aceitação Fase 3.2 exercitados em sessão real: **janelas fechadas e relançadas (C)**,
**título dinâmico (A/B/C)**, **aplicação em falta (D)**, **múltiplas janelas da mesma
aplicação (E)** e **janelas pré-existentes durante captura/restauro (todos os ciclos)**.
Não exercitado em sessão live com monitor físico: **arranque tardio** (as aplicações apareceram em < 1 s; o
caso continua coberto por `tst_window_startup_tracker.cpp`), múltiplos ecrãs/áreas de trabalho,
GTK/XWayland e leitor de ecrã completo.

Comandos principais executados: `session_connect(enable_accessibility=true)`, `launch_app`,
`window_geometry`, `window_set_geometry`, `find_ui_elements`/`accessibility_tree`,
`invoke_ui_action`, `mouse_click`, `screenshot`, `dbus-monitor --session`,
`kill -TERM <PID do procedimento>`, `session_stop`. Nem toda a saída de terminal da execução
original foi guardada em ficheiro — por exemplo os IDs completos em texto livre e o
`/proc/<pid>/environ` usado para explicar o `workingDirectory` do Dolphin. As capturas e os
logs D-Bus filtrados estão em `docs/screenshots/`; o replay auditável com timestamps e
`window_geometry` baseline/final (assim como o `environ` dos processos relançados) está em
`docs/screenshots/p32c-final-geometry.log`. Limpeza final: apenas os PIDs lançados pelo
procedimento foram terminados; `window_geometry` posterior mostrou exclusivamente as duas
janelas pré-existentes originais.

Limitações operacionais observadas (não presumidas): diálogos Qt Quick reportam rects AT-SPI
deslocados (usar coordenadas da captura para clicar "Fechar"); um diálogo de ficheiro pode
ficar aberto atrás da janela principal e bloquear cliques; `keyboard_type` trocou um `/`
inicial por `-` e foi preciso `keyboard_type_unicode`; a captura inclui todas as janelas
normais, incluindo as do utilizador, embora a restauração lhes atribua a geometria já
existente (sem mudança observada); após `SIGTERM` da aplicação o script KWin permanece
carregado (`isScriptLoaded` = true), pelo que os próximos arranques reutilizam a instância.

## Validação multi-monitor em KWin virtual (2026-11-27, Fase 3.2 Task 5)

Graus de evidência, para não os confundir: **unitário** (backend falso/compositor simulado),
**simulação JS** (`tests/js/kwin-restore-atomicity.cjs`), **KWin virtual real** (compositor e
script reais, ecrãs virtuais) e **monitor físico** (sessão live do utilizador, 1 ecrã). Só os
dois últimos exercitam código de janela real; apenas o último tem monitores físicos.

O MCP `kwin-mcp` instalado não aceita `output_count` em `session_start`: a chamada é aceite mas
silenciosamente ignorada (`wayland_info` mostrou 1 `wl_output`, captura 1920x1080). Para obter
dois ecrãs reais foi iniciado `kwin_wayland --virtual --output-count 2 --width 1280 --height 800`
num `dbus-run-session` isolado e ligado com `session_connect`. Resultados observados:

- `wayland-info -i wl_output`: `Virtual-0` a (0,0) e `Virtual-1` a (1280,0), ambos 1280x800,
  escala 1; `screenshot`: workspace 2560x800, cobertura completa.
- Script KWin temporário de observação (só `console.log`, descarregado no fim): `workspace.screens`
  com `count=2`, `name=Virtual-0|Virtual-1`, `serial=` (vazio), geometrias acima.
- Aplicação lançada com `XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`: `org.linuxcontext.Agent`
  registado, `isScriptLoaded` = true, interface «Backend kwin-wayland pronto» — KWin real, ecrãs
  virtuais (`p32-two-outputs-backend-ready.png`).
- Com o script v2 real e apenas a **fonte de comandos** substituída por um cliente Python
  (`p32-two-outputs-mock-agent.py`), `list` devolveu duas janelas com `screen`/`outputName`
  correctos; `move` com `outputName="Virtual-DOES-NOT-EXIST"` devolveu `unavailable` com
  `unavailableMonitors=["Virtual-DOES-NOT-EXIST"]` e sem mover janelas; `move` com
  `outputName="Virtual-0"` com coordenadas `x=1400,y=100` (dentro de Virtual-1) devolveu `ok`,
  e o `window_geometry` real confirmou a janela em `(120,100 640x420)` no ecrã 0 — o nome,
  não as coordenadas, decidiu o ecrã. Replay auditável com timestamps, geometria dos ecrãs,
  saída integral do `window_geometry` e resultado pós-reordenação em
  `docs/evidence/p32-two-outputs-final-geometry.log`.

Reordenação **espacial** exercitada na sessão isolada com
`kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`:
`wayland-info` confirmou `Virtual-0` em (1280,0) e `Virtual-1` em (0,0), e um novo
`move` por nome continuou a respeitar `outputName="Virtual-0"`. O índice numérico
(`screen`) não trocou, pelo que essa parte da reordenação permanece por verificar.
Não verificado: dois monitores físicos, `outputSerial` não vazio, escala mista,
alteração da ordem numérica dos ecrãs, desconexão/reconexão e ciclo completo de
restauro pela aplicação com layout multi-ecrã. O comando `session_stop` foi chamado
e o KWin isolado removido no fim.

## QA final da Fase 3.2 (Task 6, 2026-11-27)

Comandos executados neste branch (`phase32-real-validation`, HEAD `25ee669`), com saídas reais —
nada abaixo é extrapolado de uma execução anterior. Os quatro graus de evidência usados no
relatório são `unit-tested`, `simulated backend`, `actual compositor verification` e
`unverified`, definidos em `docs/decisions/ADR-0007-instance-and-hardening.md`.

### Build e testes (grafo `unit-tested`)

```text
cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure
  exit 0; 15/15 alvos aprovados; Total Test time (real) = 2.92 sec
  (execuções posteriores reais: 3.76 sec; verificação desta fix wave: 2.94 sec — sempre 15/15)
  1/15 appstreamtest, 2/15 workspace-repository, 3/15 workspace-list-model,
  4/15 workspace-serializer, 5/15 schema-migrations, 6/15 activation-service,
  7/15 window-protocol, 8/15 settings, 9/15 automation-engine, 10/15 plugin-registry,
  11/15 desktop-environment, 12/15 window-identity, 13/15 window-matcher,
  14/15 window-startup-tracker, 15/15 instance-controller
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  exit 0; 15/15 alvos aprovados; Total Test time (real) = 4.79 sec
  (verificação desta fix wave: 2.59 sec — 15/15)
  build completo: [142/142] Linking CXX executable bin/tst_window_startup_tracker
```

Os testes da Fase 3.2 incluem: empate local com atribuição global única, grafos densos e
simétricos com falha rápida, `Raise()` e conflito de nome, descarrego pelo caminho carregado,
limite de 64 KiB, UID de peer (incluindo `NextCommand`), `0600` em SQLite/KConfig, o serviço de
instância única e o desempate `Exact`/`High` com uma janela contestada. Cobertura adicional em sessão real está nas secções anteriores e no relatório da
Task 6 do SDD.

### Análise estática e validadores

```text
git clang-format --diff HEAD        -> exit 0; "no modified files to format"
git diff --check                    -> exit 0
clang-tidy -p /tmp/opencode/p32qa/compile-db --quiet --warnings-as-errors=  (20 ficheiros src/*.cpp)
  exit 0; 174 diagnósticos "warning:", 0 erros
  compile DB filtrada como no CI: removido -mno-direct-extern-access (96 entradas)
clazy-standalone -p /tmp/opencode/p32qa/compile-db  (20 ficheiros src/*.cpp)
  exit 0; 0 erros; 249 linhas de aviso (39 únicos), incluindo ruído conhecido
  -Wunknown-warning-option (-Wlogical-op é flag GCC) e range-loop-detach preexistente
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 erros de sintaxe; 469 avisos (467 unqualified, 1 missing-property,
  1 Quick.layout-positioning). qmllint não está no PATH; o caminho real é /usr/lib/qt6/bin/qmllint
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop
  exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
python3 JSON check (CMakePresets.json) -> OK
clang-format --dry-run -Werror em todo o src  -> 74 violações preexistentes em 8 ficheiros
  (estilo LLVM/Attach configurado vs código Allman antigo). Não reformatei: as linhas alteradas
  estão limpas segundo git clang-format --diff HEAD.
```

`clang-tidy`/`clazy-standalone` analisaram apenas os 20 ficheiros `src/*.cpp` (o âmbito do CI),
não `tests/*.cpp`. As contagens acima são da versão 23.1.5 das ferramentas LLVM instaladas nesta
máquina; versões diferentes podem produzir números diferentes.

### Verificação visual (capturas reais já guardadas)

Sessão actual: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`; `kscreen-doctor -o` reporta um único ecrã físico `eDP-1`,
1920x1080, `Scale: 1`. Reinspeccionei as capturas existentes em `docs/screenshots/` e
`docs/evidence/`; **não** foram criadas capturas novas nesta task.

| Captura | Verificação observada |
|---|---|
| `docs/screenshots/p3-dark-main.png` | Tema escuro: janela principal com «Backend kwin-wayland pronto», nome longo elidido, sem sobreposição; captura de ecrã completa a 100 %. |
| `docs/screenshots/p3-light-preferences.png` | Tema `Light` aplicado em Preferências (fundo claro, texto escuro legível), densidade `Comfortable` e vista `List`; sem clipping. |
| `docs/screenshots/p3-light-150-scale.png` | `QT_SCALE_FACTOR=1.5`: texto e botões legíveis e sem clipping. É uma imagem histórica de segunda instância anterior à política de `Raise()`; não representa o comportamento actual. |
| `docs/screenshots/p32c-08-restore-success.png` | Ciclo real com a caixa «Activação terminada» visível; o rótulo de sucesso fica parcialmente oculto nesta captura. A confirmação textual completa e a geometria final estão em `docs/screenshots/p32c-final-geometry.log`. |
| `docs/screenshots/p32a-04-restore-failed-dynamic-title.png` | Falha segura e explícita por título dinâmico, sem mover janelas. |
| `docs/screenshots/p32e-10-ambiguous-same-app.png` | Falha segura por ambiguidade com duas janelas da mesma aplicação. |
| `docs/evidence/p32-two-outputs-backend-ready.png` e `p32-two-outputs-after-move-by-name.png` | KWin **virtual** com dois ecrãs (workspace 2560x800): backend pronto e duas janelas reais, uma por ecrã, após movimento por `output.name`. |

Escala disponível no ecrã físico: 100 % (observada nas capturas e `kscreen-doctor`); 150 % foi
exercitado via `QT_SCALE_FACTOR=1.5`. 125 % e 200 % **não** foram exercitados. Temas claro e
escuro foram verificados nas capturas reais; leitor de ecrã completo e navegação por teclado
foram verificados apenas em parte (nomes/estados AT-SPI), como nas secções anteriores.

### Evidência real e limitações da Fase 3.2

- `actual compositor verification`: ciclo fechar→reabrir→restaurar em sessão live com janelas
  lançadas apenas pelo procedimento (`docs/INTEGRATION_PROCEDURE.md`, logs e capturas em
  `docs/screenshots/`); `Raise()` chegou ao handler QML via `busctl`, e o `dbus-monitor` capturou
  `unloadScript(<caminho completo>)` no shutdown limpo, sem afectar scripts alheios (relatórios
  das Tasks 2 e 4).
- `actual compositor verification` com fonte de comandos simulada: KWin virtual com dois ecrãs,
  script v2 e janelas reais; o cliente Python apenas substitui a origem dos comandos
  (`docs/evidence/p32-two-outputs-final-geometry.log`). Monitores físicos não foram usados.
- `unverified`: UID estrangeiro real num chamado D-Bus (sem `CAP_SETUID`), janela activa após
  `Raise()` (política de foco do KWin), dois monitores físicos, escala mista, ordem numérica dos
  ecrãs, desconexão/reconexão, GTK/XWayland/transitórias e execução de Flatpak/CI.
- A disposição de cada achado de segurança, incluindo os que permanecem aceites ou não
  verificados, está em `docs/SECURITY_AUDIT.md` (secção «Disposição final dos riscos residuais»).

## Fase 4 — perfis, regras e editor (QA final, 2026-11-27)

Comandos executados neste branch (`phase4-layout-editor`, HEAD `b024551` antes da documentação),
com saídas reais. Nenhuma linha abaixo é extrapolada de execuções anteriores. Os quatro graus de
evidência continuam a ser `unit-tested`, `simulated backend`, `actual compositor verification` e
`unverified`, definidos em ADR-0007 e aplicados sem alteração de significado em ADR-0008 e em
`docs/capability-matrix.md`.

### Configure, build e testes (grafo `unit-tested`)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; -- Configuring done (1.0s); -- Generating done (0.2s)
  build dev: ninja: no work to do. (o "[151/151] Linking CXX executable bin/linux-context"
    aparece no build release, não no dev; ver release.log em /tmp/opencode/phase4qa/)
  100% tests passed out of 16; Total Test time (real) =   3.88 sec
    1/16 appstreamtest, 2/16 workspace-repository, 3/16 workspace-list-model,
    4/16 workspace-serializer, 5/16 schema-migrations, 6/16 activation-service,
    7/16 window-protocol, 8/16 layout-compatibility, 9/16 settings,
    10/16 automation-engine, 11/16 plugin-registry, 12/16 desktop-environment,
    13/16 window-identity, 14/16 window-matcher, 15/16 window-startup-tracker,
    16/16 instance-controller
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; -- Configuring done (3.6s); -- Generating done (0.1s)
  100% tests passed out of 16; Total Test time (real) =   6.30 sec
```

O alvo `layout-compatibility` (15 casos) e os casos de editor/perfis/esquema 3 estão incluídos nos
16 alvos. A cobertura da Fase 4 inclui: migração 5 com rollback, esquema 3 com importação de
esquemas 1/2 e rejeição de versão futura, regras do utilizador no matcher (incluindo o rótulo
`userRuleId` sem promoção de confiança), `listDisplays`/`desktopCount`, razões de compatibilidade,
captura que preserva perfis, auto-selecção com falha fechada, repetição manual por perfil e
validação/gravação de rascunhos com isolamento entre workspaces.

### Formatação, análise estática e validadores

```text
git clang-format --diff HEAD            -> exit 0; "no modified files to format"
git diff --check                        -> exit 0
clang-tidy -p /tmp/opencode/phase4qa/compile-db --quiet --warnings-as-errors=
  (21 ficheiros src/*.cpp; compile DB filtrada como no CI: -mno-direct-extern-access removido)
  exit 0; 204 avisos, 0 erros; maioria de estilo pré-existente (trailing comma,
  complexidade cognitiva, conversões implícitas em loops, parâmetros por valor)
clazy-standalone -p /tmp/opencode/phase4qa/compile-db (mesmos 21 ficheiros)
  exit 0; 0 erros; 304 linhas com "warning:" no total, das quais 118 são ruído de
  -Wunknown-warning-option (-Wlogical-op é flag GCC) e 186 avisos clazy pré-existentes
  (a contagem antiga de 118 era só o ruído, não o total)
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 erros de sintaxe; 587 avisos (585 unqualified, 1 missing-property em
  Main.qml:52, 1 Quick.layout-positioning em Main.qml:230); 115 dos avisos
  unqualified são de LayoutEditor.qml, todos de context properties injectadas por C++
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
python3 JSON check (CMakePresets.json) -> OK
```

`clang-tidy` e `clazy-standalone` analisaram os 21 ficheiros `src/*.cpp` (âmbito do CI), não os
testes. `qmllint` e `qmlcachegen` não estão no `PATH`; os caminhos reais são
`/usr/lib/qt6/bin/qmllint` e `/usr/lib/qt6/qmlcachegen` (este último correu nos builds dev/release
e gerou a cache de `LayoutEditor.qml`). `flatpak-builder` não está instalado nesta máquina e o
módulo Python `yaml` não está disponível (`ModuleNotFoundError`), pelo que os ficheiros YAML não
foram validados por parser. GitHub Actions, build Flatpak, assinatura de artefactos, fuzzing e
revisão de licenças de terceiros não foram executados localmente.

### Evidência visual (capturas já guardadas; nenhuma captura nova nesta task)

Sessão real: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3, ecrã físico `eDP-1` 1920x1080. **Nesta Task 6 não foi
aberta a aplicação nem feita qualquer verificação visual nova**: as imagens abaixo foram
reinspeccionadas e são as capturas obtidas nas fases anteriores. A leitura dos campos e a navegação
na Task 5 foram feitas pela árvore AT-SPI (`pyatspi`), com `ydotool` apenas para movimento do
ponteiro; o teclado sintético não chegava à aplicação e `wtype` não é suportado pelo compositor.

| Captura | O que mostra (e o que não mostra) |
|---|---|
| `docs/screenshots/task5-editor-empty-dark.png` | Editor aberto num contexto sem perfis/regras; estados vazio e botões `Cancelar`/`Validar`/`Guardar`. |
| `docs/screenshots/task5-editor-error-dark.png` | Nome de perfil inválido (`x;rm -rf /tmp`) rejeitado pela validação C++ com «Nome do perfil inválido.»; nada gravado. |
| `docs/screenshots/task5-editor-success-dark.png` | Um perfil e **uma regra do utilizador** (zero regras de janela) carregados do SQLite, com «Rascunho válido. Nada foi guardado.» após `Validar`. **Não** mostra «Disposição guardada.» — nenhuma captura dessa mensagem existe. |
| `docs/screenshots/task5-editor-light.png` | Tema `Light` na página do editor; campos com paleta escura do estilo KDE (limitação pré-existente). Tema reposto para `System` após a captura. |
| `docs/screenshots/p3-dark-main.png`, `p3-light-preferences.png`, `p3-light-150-scale.png` | Interface principal/Preferências em temas claro/escuro e escala `QT_SCALE_FACTOR=1.5`. `p3-light-150-scale.png` é histórica (segunda instância anterior à política `Raise()`). |
| `docs/screenshots/p32c-08-restore-success.png`, `p32a-04-restore-failed-dynamic-title.png`, `p32e-10-ambiguous-same-app.png` | Ciclo real Fase 3.2: sucesso com título estável e falhas explícitas com título dinâmico/ambiguidade; restauro **legado**, não restauro por perfil da Fase 4. |
| `docs/evidence/p32-two-outputs-backend-ready.png`, `p32-two-outputs-after-move-by-name.png` | KWin **virtual** com dois ecrãs: backend pronto e movimento por `output.name` com janelas reais; não são monitores físicos. |

As capturas `task5-*` foram obtidas com `spectacle -b -n -o docs/screenshots/<nome>.png` (exit 0);
`grim` falha nesta sessão com `compositor doesn't support the screen capture protocol`. A execução
real em Wayland prova a interface do editor, **não** o restauro por perfil, o inventário
`listDisplays` no compositor, nem a mensagem «Disposição guardada.» (observada e confirmada no
SQLite na Task 5, mas não capturada).

### Graus de evidência da Fase 4 e por fazer

- `unit-tested`: 16/16 em dev e release; perfis, regras, compatibilidade, `listDisplays`, esquema 3
  e migração 5.
- `simulated backend`: `tests/js/kwin-restore-atomicity.cjs` e backend falso nos testes C++; sem
  compositor.
- `actual compositor verification`: apenas a interface do editor em Wayland real (capturas
  `task5-*`) e, das fases anteriores, o ciclo legado e o KWin virtual de dois ecrãs.
- `unverified`: `listDisplays` em KWin real, restauro por perfil no compositor, dois monitores
  físicos, escala mista, GTK/XWayland/transitórias com perfis, troca real entre desktops, os botões
  novos (restauro/remoção e campo `userRuleId`) revalidados por AT-SPI em Wayland real e o estado
  «Disposição guardada.» em captura.

> Actualização (2026-11-29, Task 7, secção no fim deste ficheiro): `listDisplays`, o restauro por
> perfil, o botão **Restaurar este perfil** e o estado «Disposição guardada.» passaram a ter
> evidência em KWin real com um ecrã físico. Os restantes itens desta lista permanecem como
> descritos para a Fase 4; dois monitores físicos continuam `unverified`.

Limitações funcionais registadas no fecho da Fase 4 (ADR-0008): os botões de remoção e o restauro
por perfil estavam ligados em C++/QML com cobertura `unit-tested`, sem revalidação por AT-SPI em
Wayland real; `saveLayoutDraft` não era transaccional e podia deixar escrita parcial; uma recaptura
substitui as regras do perfil corrente e reporta isso em `layoutStatus`; no tema `Light` os campos
mantinham a paleta escura do estilo KDE. Desfecho na Fase 9: `saveLayoutDraft` passou a ser atómico
(Task 1), o restauro por perfil e `listDisplays` tiveram evidência em KWin real num ecrã (Task 7), e
o sintoma `Light` não se reproduziu nesta sessão (Task 6). Os botões de remoção e o campo
`userRuleId` continuam sem revalidação por AT-SPI. Ver secções da Fase 9 e ADR-0012.

## Fase 5 — conclusão da automatização (QA final, 2026-11-28)

Comandos executados neste branch (`phase5-automation`, HEAD `5afdaf8`; QA inicial da Fase 5 em
`ee21b49`, ronda final de correcções, tempos e contagens abaixo em `5afdaf8`; código da Fase 5 em
`64da716..bbdb209`), com saídas reais — nada abaixo é extrapolado de execuções anteriores. Os quatro graus de evidência mantêm o significado
definido em ADR-0007 e aplicado sem alteração em ADR-0008 e ADR-0009.

### Configure, build e testes (grafo `unit-tested`)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; -- Configuring done; -- Generating done
  100% tests passed out of 17; Total Test time (real) =   6.90 sec
    1/17 appstreamtest,  2/17 workspace-repository, 3/17 workspace-list-model,
    4/17 workspace-serializer, 5/17 schema-migrations, 6/17 activation-service,
    7/17 window-protocol, 8/17 layout-compatibility, 9/17 settings,
   10/17 automation-engine, 11/17 plugin-registry, 12/17 desktop-environment,
   13/17 window-identity, 14/17 window-matcher, 15/17 window-startup-tracker,
   16/17 instance-controller, 17/17 automation-triggers
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; 100% tests passed out of 17; Total Test time (real) =   6.54 sec
```

Contagens directas dos binários em `build/dev/bin` (saída `Totals:`): `tst_automation_engine`
**32 passed, 0 failed**, `tst_automation_triggers` **12 passed, 0 failed**,
`tst_workspace_serializer` **30 passed, 0 failed** e `tst_schema_migrations` **20 passed, 0 failed**.
As saídas completas das quatro contagens ficaram guardadas em
`docs/evidence/p5-final-binary-totals.log`.
A cobertura nova inclui substituição válida/desconhecida/malformada, revalidação após substituição,
os quatro operadores de condição e reservados `lc.*`, permissões v0/v1, confirmação, repetição de
`Completed` com novo UUID, cooldown/reentrância, recusa de rascunho, revogação de consentimento,
validação e isolamento do editor, migração 6 com rollback, esquema 4 com importação de 1–4 e
rejeição de referências órfãs, e observadores de ficheiro/temporizador com consentimento revogado.

### Formatação, análise estática e validadores

```text
git clang-format --diff HEAD            -> exit 0; "no modified files to format"
git diff --check                        -> exit 0
clang-tidy -p /tmp/opencode/phase5qa/compile-db --quiet --warnings-as-errors=
  (22 ficheiros src/*.cpp; compile DB filtrada como no CI: -mno-direct-extern-access removido)
  exit 0; 260 linhas "warning:", 0 erros (101 mensagens únicas, maioria estilo/complexidade
  pré-existente: trailing comma, parâmetros por valor, complexidade cognitiva)
clazy-standalone -p /tmp/opencode/phase5qa/compile-db (mesmos 22 ficheiros src/*.cpp)
  exit 0; 373 linhas "warning:", 0 erros (14 mensagens únicas; 130 linhas são ruído
  -Wunknown-warning-option / -Wlogical-op de flag GCC)
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 linhas "Error:"; 736 avisos (734 `unqualified` de context properties injectadas
  por C++, 1 `missing-property`, 1 `Quick.layout-positioning`); a contagem de 22 linhas com
  a palavra "error" é apenas código como `clearError`/`errorMessage`, não diagnósticos
  (`qmllint` não está no PATH; o caminho real é /usr/lib/qt6/bin/qmllint)
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
python3 JSON check (CMakePresets.json) -> OK

# Verificação da causa do código de saída 1 com a compile DB original:
clang-tidy -p build/dev --quiet --warnings-as-errors= src/main.cpp
  exit 1; único "error:" é "unknown argument: '-mno-direct-extern-access'
  [clang-diagnostic-error]" (flag exclusiva do GCC). Com a DB filtrada, este ficheiro
  e os restantes 21 terminam sem erros.
```

### Evidência visual (capturas da Task 4; nenhuma captura nova nesta task)

Sessão da Task 4: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3, acessibilidade ligada, com `XDG_DATA_HOME`/`XDG_CONFIG_HOME`
isolados. **Nesta Task 5 não foi aberta a aplicação nem feita qualquer verificação visual nova**;
as quatro imagens abaixo são cópias das capturas reais obtidas na Task 4 e guardadas agora em
`docs/screenshots/` para não dependerem de directórios temporários.

| Captura (origem em `/tmp/kwin-mcp-screenshots-*`) | O que mostra |
|---|---|
| `docs/screenshots/p5-automation-editor-fixwave.png` (`ipfun3m2/screenshot_20261128_134317.png`) | Página **Automatizações** com secções de variáveis, condições, gatilho/consentimento, permissões concedidas e por acção, estados vazios e botões desactivados até haver uma acção. |
| `docs/screenshots/p5-automation-condition-ids.png` (`ipfun3m2/screenshot_20261128_134741.png`) | Variável `alvo`, duas condições com UUIDs completos e campo de IDs de condição na acção, vindos do SQLite. |
| `docs/screenshots/p5-automation-trigger-selection.png` (`ipfun3m2/screenshot_20261128_135535.png`) | Selecção do gatilho (`Manual`, `Início de sessão`, `Ficheiro criado`, `Temporizador`) com variável e condição carregadas. |
| `docs/screenshots/p5-automation-saved-run-history.png` (`b8v4v372/screenshot_20261128_130334.png`) | «Automatização guardada.», revisão de consentimento, item na lista e histórico com um run `Completed` e botão **Repetir**. |

A Task 4 também verificou em Wayland real (via AT-SPI, com `ydotool` apenas para o ponteiro) a
alternância Light/Dark na página do editor e o fluxo completo: criar contexto, abrir
automatizações, adicionar variável/acção, guardar, executar rascunho e gravada, e carregar o
histórico; «Repetir» criou um novo run (`13:06:10.634Z`) a partir de um run gravado concluído.
A alteração de gatilho seguida de consentimento no mesmo guardar revogou o consentimento
(mensagem de aviso e caixa reposta); um segundo guardar voltou a gravar
`consentRevisionAtGrant`. Nenhum erro ficou no log da aplicação nesses fluxos. Capturas adicionais
da Task 4: `/tmp/kwin-mcp-screenshots-b8v4v372/screenshot_20261128_125155_000_700ms.png` (editor,
tema claro/estados vazios) e `.../screenshot_20261128_131054.png` (tema escuro). Estes caminhos
temporários não são cópias versionadas; as quatro imagens copiadas para `docs/screenshots/` são a
referência estável.

### Graus de evidência da Fase 5 e por fazer

- `unit-tested`: 17/17 alvos em dev e release; motor, gatilhos, migração 6, esquema 4, permissões,
  consentimento por revisão e repetição.
- `simulated backend`: launcher/repositório falsos nos testes C++ do motor e do dispatcher, com
  bases SQLite temporárias, pasteiras reais e `QTimer`.
- `actual compositor verification`: apenas a interface do editor de automatizações e o fluxo de
  gravação/repetição em Plasma Wayland real (capturas acima, obtidas na Task 4). Nenhum gatilho
  automático foi disparado no compositor nesta fase.
- `unverified`: disparo automático de `SessionStart`/`FileAppeared`/`Timer` em Plasma Wayland,
  repetição após reinício do motor, dois monitores físicos, escala mista, GTK/XWayland/transitórias,
  plugins executados. Nada disto é anunciado como suporte validado.

Limitações documentadas em ADR-0009 e na disposição final de `docs/SECURITY_AUDIT.md`: ids de
condição órfãos em registos legados são recusados ao regravar (sem migração de saneamento), o aviso
de consentimento é impreciso para automatização nova, `consentValid()` faz leitura SQLite na thread
da interface, `repeat()` não funciona para runs de sessões anteriores do motor e recusa rascunhos
por decisão de segurança, `setDesktop` continua sem backend, e `clang-tidy` com a compile DB
original falha apenas pela flag GCC-only `-mno-direct-extern-access` (0 erros de código).

> Actualização (2026-11-29, Fase 9): o texto acima regista o estado na Fase 5. A limitação sobre
> `repeat()` após reinício foi superada pela migração 7, que persiste a origem do run e relê a
> automatização e o consentimento correntes da BD; rascunhos e histórico legado sem origem
> permanecem não repetíveis. Ver a secção da Fase 9 neste ficheiro e ADR-0012. Os restantes itens
> históricos mantêm-se como registo dessa fase.

## Fase 6 — conclusão da extensibilidade (QA final, 2026-11-28)

Comandos executados neste worktree (`phase6-extensibility`, HEAD `c5dda0a` mais as correcções de
QA abaixo), com saídas reais — nada é extrapolado de execuções anteriores. A ronda de QA corrigiu
dois carry-forwards: o comentário de `unregisterAll()` (limpa sequências, mantém `QAction`; só é
usado nos testes) e a divergência da CLI (o limite de 256 KiB passou a ser a constante partilhada
`PluginManifest::maxManifestBytes`, aplicada antes de `readAll()`, com novo teste).

### Configure, build e testes (grafo `unit-tested`)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed out of 19; Total Test time (real) =   7.06 sec
   1/19 appstreamtest,  2/19 workspace-repository, 3/19 workspace-list-model,
   4/19 workspace-serializer, 5/19 schema-migrations, 6/19 activation-service,
   7/19 window-protocol, 8/19 layout-compatibility, 9/19 settings,
  10/19 automation-engine, 11/19 plugin-registry, 12/19 desktop-environment,
  13/19 window-identity, 14/19 window-matcher, 15/19 window-startup-tracker,
  16/19 instance-controller, 17/19 automation-triggers,
  18/19 global-shortcuts (10 casos), 19/19 plugin-tool
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; build completo [176/176]; 100% tests passed out of 19; Total Test time (real) =   6.76 sec
```

A adição de `validateRejectsOversizedManifest` aumenta os casos de `plugin-tool` para 6; o número
de alvos CTest continua 19. `global-shortcuts` cobre registo/leitura/remoção, conflito interno e
por seam, idempotência, read-back vazio, persistência após destruir o manager, despacho D-Bus via
`getComponent`/`invokeShortcut` e remoção por `sync()`. Os casos de conflito, idempotência,
validação e remoção usam agora uma costura de registo/leitura em memória (`storedShortcut`,
`autoloadShortcut` e `removeStoredShortcuts` são virtuais protegidos) e correm mesmo sem daemon;
os dois casos que exigem o serviço real (`dbusDispatchRequestsActivation` e
`restoredShortcutPersistsWithoutConflict`) detectam `org.kde.kglobalaccel` em
`ListNames` e terminam com `QSKIP` quando o serviço não existe. O alvo tem 10 slots: sem daemon,
8 passam e 2 saltam (`dbus-run-session -- build/dev/bin/tst_global_shortcuts`:
`Totals: 10 passed, 0 failed, 2 skipped` — os `10 passed` incluem `initTestCase` e
`cleanupTestCase`); com daemon, `Totals: 12 passed, 0 failed, 0 skipped` (10 slots + as duas
entradas do harness).

### Formatação, análise estática e validadores

```text
clang-format --dry-run --Werror src/application/global_shortcut_manager.h src/domain/plugin_manifest.h \
  src/infrastructure/plugin_registry.cpp tests/tst_plugin_tool.cpp tools/plugin_tool.cpp   -> exit 0
git clang-format --diff HEAD   -> exit 0; "clang-format did not modify any files"
git diff --check               -> exit 0
compile DB filtrada (/tmp/opencode/phase6qa/compile-db/compile_commands.json, 119 entradas):
  removido -mno-direct-extern-access (flag exclusiva do GCC), como no CI
clang-tidy -p <db> --quiet --warnings-as-errors= src/*.cpp
  exit 0; 4 linhas "warning:" (todas de src/main.cpp), 0 erros
clang-tidy -p <db> --quiet --warnings-as-errors= tools/plugin_tool.cpp tests/tst_plugin_tool.cpp
  exit 0; 19 linhas "warning:", 0 erros
clazy-standalone -p <db> src/*.cpp                    -> exit 0; 4 "warning:", 0 erros
clazy-standalone -p <db> tools/plugin_tool.cpp tests/tst_plugin_tool.cpp
  exit 0; 7 "warning:", 0 erros
verificação por ficheiro (para não depender do comportamento multi-ficheiro das ferramentas):
  instance_controller.cpp 1 warning, automation_trigger_dispatcher.cpp 13,
  layout_compatibility.cpp 3, window_startup_tracker.cpp 2 — todos exit 0, 0 erros;
  automation_engine.cpp 34 warnings, 0 erros numa execução isolada.
/usr/lib/qt6/bin/qmllint -E src/qml/Main.qml src/qml/Preferences.qml src/qml/LaunchEditor.qml \
  src/qml/AutomationEditor.qml src/qml/Plugins.qml
  exit 0; 0 erros; 645 avisos (principalmente `unqualified access` de context properties
  injectadas por C++ e `i18n`); qmllint não está no PATH, o caminho real é /usr/lib/qt6/bin/qmllint
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop   -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
build/dev/bin/plugin_tool --validate examples/plugins/automation.json
  exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.automacao)"
build/dev/bin/plugin_tool --validate examples/plugins/read-only.json
  exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.leitura)"
```

`clang-tidy` e `clazy-standalone` com a compile DB **original** continuam a falhar apenas por
`unknown argument: '-mno-direct-extern-access'` (flag do GCC); com a DB filtrada terminam sem erros
de código. As contagens acima são da versão 23.1.5 das ferramentas LLVM instaladas. **Limitação
metodológica observada:** a execução com vários ficheiros de uma só vez reportou apenas os avisos do
primeiro ficheiro, e o glob `src/*.cpp` só apanha `src/main.cpp` (os fontes estão em subdirectórios).
Foram por isso feitas execuções isoladas por ficheiro; o total exaustivo **não** foi concluído porque
cada translação demora dezenas de segundos nesta máquina de 4 núcleos, e não é apresentado como
medição completa. Os códigos de saída, avisos e erros reais estão em
`/tmp/opencode/phase6qa/` (logs locais, não artefactos versionados); um extracto das saídas de
ctest, validadores e CLI foi cometido em `docs/evidence/phase6-final-qa.log`.

### Evidência visual (capturas das Tasks 1 e 2; nenhuma captura nova)

Sessão real: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`,
KWin 6.8.3. Foi feito apenas um **smoke de arranque** com diretórios XDG isolados
(`timeout -s TERM 8s env XDG_DATA_HOME=/tmp/opencode/phase6qa/smoke-data
XDG_CONFIG_HOME=/tmp/opencode/phase6qa/smoke-config build/dev/bin/linux-context`): saída vazia em
stdout/stderr, terminado por timeout ao fim de 8 s (exit 124), sem erros de runtime. **Não foi
feita verificação visual nova nem interação com a interface**: as capturas abaixo são as da Task 2,
reutilizadas como evidência (índice em `docs/screenshots/README.md`).

| Captura | O que mostra (e o que não mostra) |
|---|---|
| `docs/screenshots/task2-context-menu.png` | Menu «Acções rápidas» aberto pelo botão: sete itens na ordem prevista, ícones e nome longo elidido no cartão. |
| `docs/screenshots/task2-context-menu-right-click.png` | O mesmo menu por clique direito no cartão. |
| `docs/screenshots/task2-activate-confirmation.png` | «Activar» pelo menu abriu o diálogo «Confirmar acções»; cartão com ★ após favorito. |
| `docs/screenshots/task2-remove-confirmation.png` | «Remover» pelo menu abriu o diálogo de confirmação com o nome do contexto; remoção não confirmada. |

A Task 1 não conseguiu capturar a página de Preferências com os atalhos globais: `grim` falha nesta
sessão (`compositor doesn't support the screen capture protocol`). As capturas `task2-*` vieram do
backend `screenshot2` do `kwin-mcp`, com `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolados. **Não** há
capturas de tema escuro, escala 150 % ou navegação por setas/Enter dentro do menu; nomes acessíveis,
`activeFocusOnTab` e a ordem de `Tab` até ao botão seguinte foram observados na árvore AT-SPI, mas
algumas dessas observações não têm artefacto cometido (detalhes no relatório da Task 2 no SDD).

### Graus de evidência da Fase 6 (sem alteração de significado)

- `unit-tested`: 19/19 alvos em dev e release; manager (persistência, conflito por seam, despacho
  D-Bus), CLI (inválido/válido/template/oversizado), migrações, motor e restante núcleo.
- `simulated backend`: substituição do virtual `isGlobalShortcutAvailable` no teste de conflito;
  nenhum roubo de tecla entre processos reais.
- `actual compositor verification`: apenas o menu e as confirmações em Plasma Wayland real
  (`task2-*.png`); a ordem de `Tab` ficou observada na árvore AT-SPI, sem artefacto cometido.
- `smoke / sem erros de runtime`: arranque com XDG isolado sob `timeout -s TERM 8s` (saída vazia,
  exit 124) — não é verificação visual nem prova de comportamento do compositor.
- `unit-tested` com daemon vivo: persistência e despacho D-Bus de atalhos usam o `kglobalacceld`
  da sessão, sem Plasma Wayland. Sem o serviço `org.kde.kglobalaccel`, os dois casos reais são
  `QSKIP` e os outros oito casos correm com a costura de registo em memória (incluindo conflito,
  idempotência e validação).
- `unverified`: conflito real com outra aplicação, alteração no kcm enquanto a app corre (em
  Fase 11 a app passou a espelhar os sinais D-Bus do `KGlobalAccel` — ver secção da Fase 11;
  a observação dentro do processo GUI continua `unverified`), tema escuro/escala 150 % e
  setas/Enter no menu, plugins executados, Fase 7 (outros compositores) e todas as limitações
  anteriores já registadas nas secções das fases 3–5.

Limitações e disposição em `docs/decisions/ADR-0010-extensibility.md`, `docs/SECURITY_AUDIT.md`
(§5.2 e tabela da Fase 6), `docs/capability-matrix.md` e no relatório final da Task 4.

## Fase 7 — conclusão da portabilidade investigatória (QA final, 2026-11-28)

Comandos executados neste worktree (`phase7-portability`, HEAD `2876ab4` antes da documentação),
com saídas reais — nada abaixo é extrapolado de fases anteriores. As cópias integralmente
redireccionadas estão em `docs/evidence/phase7-final-qa.log`. Os quatro graus de evidência mantêm
o significado definido em ADR-0007; **servidor IPC falso é `unit-tested`, não evidência de
compositor**. Decisão completa em `docs/decisions/ADR-0011-portability.md`.

### Configure, build e testes (grafo `unit-tested`)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; -- Configuring done (0.9s); -- Generating done (0.2s)
  aviso do configure: pacote OPCIONAL Qt6QmlCompilerPlusPrivateTools (>= 6.12.1) não encontrado
  build dev: "ninja: no work to do." (directório já compilado; sem recompilação nesta execução)
  100% tests passed out of 21; Total Test time (real) =  15.34 sec
    1/21 appstreamtest,  2/21 workspace-repository, 3/21 workspace-list-model,
    4/21 workspace-serializer, 5/21 schema-migrations, 6/21 activation-service,
    7/21 window-protocol, 8/21 layout-compatibility, 9/21 settings,
   10/21 automation-engine, 11/21 plugin-registry, 12/21 desktop-environment,
   13/21 window-identity, 14/21 window-matcher, 15/21 window-startup-tracker,
   16/21 instance-controller, 17/21 automation-triggers,
   18/21 global-shortcuts, 19/21 plugin-tool,
   20/21 sway-backend (3.93 sec), 21/21 hyprland-backend (4.29 sec)
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; -- Configuring done (0.9s); -- Generating done (0.2s)
  build release: "ninja: no work to do." (ctest executado sem recompilação)
  100% tests passed out of 21; Total Test time (real) =  15.15 sec
    sway-backend 4.13 sec; hyprland-backend 4.29 sec
```

Os dois alvos novos usam `QLocalServer`/`QLocalSocket` com o framing documentado: `sway-backend`
cobre versão/capacidades, árvore, outputs/workspaces, JSON inválido, versão fora do intervalo,
ID inseguro, timeout, payload excessivo e `Unsupported` em captura/restauro; `hyprland-backend`
cobre versão, `clients`, `monitors`, workspaces inválidos, limite de payload, falha de ligação e
`Unsupported`. `desktop-environment` inclui `gnomeBackendIsExplicitlyUnsupported` (id, versão
vazia, capacidades vazias e cinco entradas de API com `Unsupported` síncrono) e
`unprovenCompositorsHaveNoCapabilities`. Nenhum destes testes usa compositor real.

### Formatação, análise estática e validadores

```text
git clang-format --diff HEAD   -> exit 0; "no modified files to format"
git diff --check               -> exit 0
compile DB filtrada (/tmp/opencode/p7qa/compile-db/compile_commands.json):
  127 entradas; -mno-direct-extern-access removido em 127 (flag exclusiva do GCC, como no CI)
clang-tidy -p <db> --quiet --warnings-as-errors= $(find src -name '*.cpp' | sort)
  (26 ficheiros src/**/*.cpp)   -> exit 0; 282 linhas "warning:"; 0 erros
clazy-standalone -p <db> $(find src -name '*.cpp' | sort)
  (mesmos 26 ficheiros)         -> exit 0; 426 linhas "warning:"; 0 erros
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 linhas "Error:"; 774 linhas "Warning:" (principalmente `unqualified access` de
  context properties injectadas por C++); qmllint não está no PATH
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
```

Ferramentas LLVM/Clang 23.1.5, CMake 4.5.1, Qt 6.12.1. `clang-tidy`/`clazy-standalone`
analisaram os 26 ficheiros `src/**/*.cpp` com a compile DB do preset `dev` filtrada; os avisos são
principalmente de estilo/complexidade pré-existentes e nenhum é erro. Com a compile DB **original**
o clang rejeita `-mno-direct-extern-access` (limitação de ferramenta, não do código). A Task 3 não
tinha executado `clang-tidy` nem build release; ambos foram feitos nesta Task 4. QML não mudou nesta
fase, mas `qmllint -E` foi executado na mesma ronda.

### Fontes IPC confirmadas e limitação de evidência

Consultadas nesta sessão (2026-11-28): <https://i3wm.org/docs/ipc.html> (HTTP 200) e, no
repositório oficial `hyprwm/Hyprland`, `hyprctl/src/main.cpp` e `docs/hyprctl.1.rst`. As fontes
confirmam framing `i3-ipc`, `GET_TREE`/`GET_OUTPUTS`/`GET_WORKSPACES`/`GET_VERSION`, o socket
`AF_UNIX` do `hyprctl`, o prefixo `j/` e a sintaxe Lua de `dispatch`. Isto é documentação de
protocolo, **não** execução em compositor.

- `unit-tested`: contratos e validação dos três adaptadores contra servidor IPC falso (21/21
  alvos); matriz vazia para não-Plasma.
- `simulated backend`: nenhum simulador novo — os únicos simuladores são os já existentes; o
  servidor IPC local dos testes pertence a `unit-tested`.
- `actual compositor verification`: apenas Plasma Wayland em fases anteriores; **nenhuma**
  captura ou execução de Sway, Hyprland ou GNOME nesta fase.
- `unverified`: sessões reais de Sway, Hyprland e GNOME; a ausência de D-Bus no GNOME foi
  verificada por código e teste de callbacks síncronos, **sem** barramento espião.

Não foi aberta qualquer aplicação nem feita captura nova nesta task: os adaptadores não têm UI nem
wiring em produção. Carry-forwards dispostos em ADR-0011 e `docs/SECURITY_AUDIT.md` (secção da
Fase 7): truncamento do `boundedInt()` e rejeição tudo-ou-nada de IDs no Sway,
`resourceName == resourceClass` e parsing fail-closed de workspaces no Hyprland, GNOME sem spy
D-Bus, nenhuma sessão real e QA estático/release feito na Task 4.

## Fase 8 — conclusão do processo de release (QA final, 2026-11-28)

Comandos executados neste worktree (`phase8-release`), com saídas reais — nada abaixo é
extrapolado de fases anteriores. Ambiente: CachyOS/Arch, GCC 16.2.1, LLVM/Clang 23.1.5,
CMake 4.5.1, Qt 6.12.1, KF6 6.32.0, Plasma Wayland com KWin 6.8.3. Os logs completos destas
execuções ficaram em `/tmp/opencode/phase8qa/` (ficheiros locais, não artefactos versionados);
uma transcrição versionada das saídas está em `docs/evidence/phase8-final-qa.log`.
O comportamento a seguir na publicação está em `docs/RELEASE_PROCESS.md`. Nesta task não houve
alteração de código C++/QML, apenas documentação — não foi aberta a aplicação nem feita qualquer
captura nova.

### Configure, build e testes (grafo `unit-tested`)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed out of 21; Total Test time (real) =  16.87 sec
   1/21 appstreamtest,  2/21 workspace-repository, 3/21 workspace-list-model,
   4/21 workspace-serializer, 5/21 schema-migrations, 6/21 activation-service,
   7/21 window-protocol, 8/21 layout-compatibility, 9/21 settings,
  10/21 automation-engine, 11/21 plugin-registry, 12/21 desktop-environment,
  13/21 window-identity, 14/21 window-matcher, 15/21 window-startup-tracker,
  16/21 instance-controller, 17/21 automation-triggers, 18/21 global-shortcuts,
  19/21 plugin-tool, 20/21 sway-backend (4.82 sec), 21/21 hyprland-backend (4.32 sec)
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; 100% tests passed out of 21; Total Test time (real) =  18.91 sec
    (sway-backend 5.00 sec; hyprland-backend 4.42 sec)
```

Os slots de upgrade v1→v6 e rollback da Task 1 continuam no alvo `schema-migrations`; o número
de alvos CTest não mudou (21). Nenhuma suíte QML automatizada existe: a interface foi
verificada em Wayland real nas fases anteriores.

### Formatação, análise estática e validadores

```text
clang-format --dry-run --Werror tests/tst_schema_migrations.cpp -> exit 0
git clang-format --diff HEAD  -> exit 0; "no modified files to format"
git diff --check              -> exit 0
compile DB filtrada (/tmp/opencode/phase8qa/compile-db/compile_commands.json):
   126 entradas; -mno-direct-extern-access removido em 126 (flag exclusiva do GCC, como no CI)
clang-tidy -p <db> --quiet --warnings-as-errors= $(find src -name '*.cpp' | sort)
   (26 ficheiros src/**/*.cpp)   -> exit 0; 283 linhas "warning:"; 0 erros
   (execução em 4 grupos paralelos, por ficheiro; 4 ficheiros interrompidos por sinal foram
   repetidos isoladamente — todos terminaram exit 0)
clazy-standalone -p <db> $(find src -name '*.cpp' | sort)
   (mesmos 26 ficheiros)         -> exit 0; 418 linhas "warning:"; 0 erros
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
   exit 0; 0 linhas "Error:"; 774 linhas "Warning:" (principalmente `unqualified access` de
   context properties injectadas por C++); qmllint não está no PATH
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
   exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
   exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
python3 JSON check (CMakePresets.json) -> OK
build/dev/bin/plugin_tool --validate examples/plugins/automation.json
   exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.automacao)"
build/dev/bin/plugin_tool --validate examples/plugins/read-only.json
   exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.leitura)"
LC_ALL=C pacman --version -> "Pacman v7.1.0 - libalpm v16.0.1" (transcrita no relatório Task 2)
kwin_wayland --version    -> "kwin 6.8.3" (kwin_x11 não está disponível nesta máquina)
```

Com a compile DB **original**, o clang rejeita apenas `-mno-direct-extern-access`
(limitação de ferramenta, não do código). O wrapper `clazy` 1.17 não aceita `-p`/`--quiet`,
pelo que se usou `clazy-standalone`. Para não repetir a limitação metodológica da Fase 6 (a
execução com vários ficheiros de uma só vez pode reportar apenas os avisos do primeiro), o
`clang-tidy` foi corrido **por ficheiro**, em quatro grupos paralelos, cobrindo os 26 fontes.
As duas linhas com a palavra `error:` no log agregado são código (`QJsonParseError::NoError`),
não diagnósticos. Nenhum erro de código foi reportado pelas duas ferramentas.

### O que não foi executado

`git tag -s`/assinatura de artefactos (sem chave/identidade decidida e sem artefactos
publicados), `sha256sum` de artefactos publicados (não existem), build Flatpak
(`flatpak-builder` ausente; manifesto é esqueleto), GitHub Actions (só corre no GitHub),
validação YAML local (módulo Python `yaml` ausente), outras distribuições e compositores
(não disponíveis nesta máquina), revisão jurídica formal das licenças e redistribuição de
dependências. A identidade/reverse-DNS/domínio permanece **bloqueada**; ver
`docs/RELEASE_PROCESS.md` e `docs/RELEASE_CHECKLIST.md`. Nenhum resultado de servidor IPC falso
é apresentado como prova de compositor.

## Fase 9 — release candidate (persistência, permissões, repetição e gatilhos)

As quatro primeiras tasks da Fase 9 foram alterações de código C++ com testes, executadas neste
worktree até `2aa223e` (as Tasks 5–8 seguiram em commits posteriores). Os quatro graus de
evidência mantêm o significado de ADR-0007. Nenhuma
captura nova foi feita nestas tasks: não há alteração de interface. Comandos e saídas completos
nos relatórios `.superpowers/sdd/2026-11-29-release-candidate/task-{1,2,3,4}-report.md`.

### Task 1 — rascunho de layout atómico

`WorkspaceRepository::saveLayoutDraft()` passou a gravar todos os perfis/regras do rascunho numa
única transacção SQLite (`transaction()`/`commit()`/`rollback()`), com o `workspaceId` da chamada
sempre autoritativo e rollback em qualquer falha, incluindo `commit()`. O modelo resolve os IDs
antes da chamada (UUID novo para id inválido ou de outro workspace). **Perfis/regras ausentes do
rascunho não são apagados** — a remoção é explícita e já existia na interface (`removeProfile`/
`removeUserRule`).

Prova RED/GREEN: `tst_workspace_repository.cpp::saveLayoutDraftRollsBackWholeDraftOnFailure()`
cria, noutra ligação, um gatilho `BEFORE INSERT ON match_rules ... RAISE(ABORT, 'inject')`, envia
dois perfis e duas regras e verifica que a leitura devolve apenas os registos semeados; sem o
método, o build falhava. `tst_workspace_list_model.cpp::saveLayoutDraftKeepsOtherWorkspaceRecords()`
verifica que um rascunho submetido com IDs de outro workspace não apaga nem altera os registos
desse workspace. Suíte completa: `cmake --build --preset dev && ctest --preset dev
--output-on-failure` → **21/21** (18,04 s). Grau: `unit-tested`.

### Task 2 — diretório e ficheiros privados

`ensurePrivateDirectory()` aplica `0700` **apenas** à pasta de dados da aplicação, rejeita symlink
nessa pasta e devolve erro em português quando `setPermissions` falha. `Database::open()` pré-cria
`-wal`/`-shm` com `0600` antes de abrir em WAL e mantém a reaplicação a `0600` no fim das migrações;
`Settings` aplica `0600` após `sync()`. A umask do processo **não** é alterada.

Evidência: `tst_schema_migrations.cpp::symlinkedDataDirectoryIsRejected()` falhava antes da
implementação; `databaseFilesAreOwnerOnly()` passou a sujar deliberadamente a permissiva da pasta
antes de `initialize()` e a verificar `0700` (sem isso a asserção era trivial — experimento local
com a chamada removida produziu `FAIL!`). Traço real com `strace -f -e trace=chmod,fchmod,fchmodat,openat`:
`chmod("<pasta da app>", 0700)` e `chmod(<bd>, 0600)`/sidecars `0600`, sem `chmod` em `/tmp` nem
nos pais. Suíte completa **21/21** (19,09 s). Limitação documentada: sidecars que o SQLite
recrie **depois** da última reaplicação voltam a depender da umask corrente; decisão A2 em ADR-0012.
Grau: `unit-tested` + traço de sistema, não evidência de compositor.

### Task 3 — repetição após reinício e semântica de sessão

Migração 7 acrescenta `source_workspace_id` e `source_automation_id` a `automation_history`
(`TEXT NOT NULL DEFAULT ''`), preservando as linhas existentes. `saveRun()` persiste a origem;
`repeat(runId)` exige `Completed`, origem gravada, automatização existente e `enabled`,
consentimento **actual**, permissões/acções válidos — falha fechada e novo UUID.

`repeatWorksAfterEngineRestart()` grava uma automatização manual, executa-a, destrói o motor,
reabre a BD, constrói um motor novo e repete com sucesso. `legacyHistoryWithoutSourceIsNotRepeatable()`
insere uma linha antiga directamente e verifica erro com a palavra `origem` e `repeatable: false`.
`repeatReevaluatesPermissionsAndConsent()` passou a exigir o consentimento da entidade corrente:
revogar → recusar; voltar a consentir → repetir com sucesso. **O booleano da execução original é
ignorado** (decisão do builder-check). `SessionStart` regista as automações no **arranque da
aplicação Linux Context** (`main.cpp` chama `registerTriggers(true)`), nunca no login do sistema;
o editor chama `registerTriggers(false)` ao guardar, sem relançar sessões.

**Dados guardados vs. rascunhos:** uma automatização guardada na BD é a fonte de verdade para
`repeat()`, incluindo o consentimento corrente; um rascunho é uma proposta de edição, com origem
vazia e sem registo para releitura, pelo que as suas execuções não são repetíveis. O mesmo vale
para histórico legado sem origem. Após reinício, `runHistory()` continua a reportar esses runs como
`repeatable: false`. Suíte completa **21/21** (17,36 s). Grau: `unit-tested`.

### Task 4 — ciclo de vida dos gatilhos

`registerFileAppeared()` canonicaliza a pasta-mãe e reaplica `safeTriggerPath()` ao caminho e à
pasta antes de `addPath()`; falha de `addPath()` é avisada por `qCWarning`. `onDirectoryChanged()`
revalida caminho e canonicalização antes de disparar: uma troca da pasta por symlink para fora das
raízes permitidas bloqueia a execução e passa o registo a `trigger path invalid`. Eventos repetidos
são deduplicados (`m_seenPaths`) e `registerTimer()` substitui timers antigos com o mesmo id.

Prova RED: `fileTriggerRejectsParentSymlinkSwap()` registava 1 execução onde devia haver 0; após a
alteração, 0 execuções, nenhum lançamento e estatuto inválido. `timerRebuildReplacesOldTimers()`
usa a janela de 700 ms e no máximo duas execuções; os intervalos gravados na BD permanecem nos
limites válidos (60 000–86 400 000 ms) e os `QTimer` reais são acelerados no teste. Três execuções
seguidas do alvo: 1,87 s / 1,82 s / 1,81 s, sempre verdes; suíte completa **21/21** (17,30 s).
Consentimento revogado continua a bloquear disparos (`consentRevocationBlocksAutomaticTriggers`).
Grau: `unit-tested`; **nenhum** disparo automático foi provocado no compositor nesta task.

### Graus de evidência das Tasks 1–4

- `unit-tested`: 21/21 em dev em cada task; transacção, permissões/symlink, migração 7, repetição
  com consentimento corrente, gatilhos endurecidos e medição de consentimento (secção seguinte).
- `simulated backend`: repositórios/pasteiras e timers reais em SQLite temporário, sem compositor;
  nenhum resultado é promovido a verificação de compositor.
- `actual compositor verification`: apenas o que a Task 7 registou em Plasma Wayland real, num
  ecrã físico (secção no fim deste ficheiro).
- `unverified`: disparo automático no compositor, dois monitores físicos, escala mista e casos
  `Weak`/`Probable`/ambiguidade em sessão real.

## Fase 9 — release candidate (medição de consentimento)

### Custo das leituras síncronas de consentimento

O teste `AutomationTriggersTest::synchronousConsentChecksStayCheap()` em
`tests/tst_automation_triggers.cpp` mede, com `QElapsedTimer`, o trabalho síncrono que o
dispatcher faz na thread da interface ao validar o consentimento de um gatilho automático.
O método `AutomationTriggerDispatcher::allowedNow()` é privado e **não** foi exposto para o
teste: em vez disso medem-se as duas operações públicas que ele executa — 50 chamadas a
`AutomationEngine::consentValid()` e 50 leituras `WorkspaceRepository::automations()` ao
SQLite, com uma automatização consentida gravada numa base temporária.

Medição real (comando executado: `ctest --preset dev -R automation-triggers -V`; Qt 6.12.1,
SQLite temporário):

```text
QDEBUG : AutomationTriggersTest::synchronousConsentChecksStayCheap() consent lookup: 11 ms total, 0.115323 ms/leitura ( 50 consentValid + 50 automations)
Totals: 15 passed, 0 failed
```

Repetições isoladas do slot: 10–13 ms no total, ou 0,10–0,13 ms por leitura — estável e
muito abaixo de 1 ms por chamada. O limite do teste é apenas uma protecção contra regressão
patológica (`< 100 ms` no total), não um objectivo de desempenho.

**Decisão:** manter as leituras síncronas. O custo medido (~0,11 ms/leitura) não justifica
tornar a validação de consentimento assíncrona; a leitura síncrona preserva a revogação
imediata de consentimento. Não houve alteração de comportamento em produção.

### Fase 9, Task 6 — paleta do editor e verificação QML (2026-11-29)

Alteração: `src/qml/Main.qml` passa a declarar explicitamente `palette` na
`ApplicationWindow`, com `window`/`base`/`text`/`windowText`/`button`/`buttonText` ligados a
`settingsModel.backgroundColor`/`textColor`, `highlight`/`highlightedText` ligados a
`highlightColor`/`highlightedTextColor` e `disabled.text`/`disabled.windowText` ligados a
`disabledTextColor`. `LayoutEditor.qml` não foi alterado: é uma única ligação global, não uma
repetição por campo.

Estado da verificação, dito sem exagero: com o binário de `b93867e` **nesta sessão**, o
sintoma histórico («campos escuros no tema `Light`») **não se reproduziu** — os campos já
apareciam claros e legíveis antes da alteração. A declaração QML é, por isso, apenas uma
**protecção declarativa** da paleta da janela. A documentação oficial do Qt 6.12
(`Window::palette`, `Item::palette`, `Palette`, `ColorGroup`) descreve como *expectativa*
que as propriedades explícitas da paleta da janela se propagam aos controlos filhos e
substituem os valores por omissão do sistema, inclusive após uma mudança de tema em
execução; a **observação real** nesta máquina foi diferente (ver «Limitação honesta» abaixo).
Não foi observada qualquer mudança nos fundos dos campos atribuível a esta ligação. As
capturas abaixo mostram campos legíveis nos dois temas, mas **não podem ser atribuídas a
esta alteração** como causa dessa legibilidade.

Comandos executados neste worktree (HEAD `b93867e` antes da alteração):

```text
cmake --build --preset dev              -> exit 0; cache QML regenerada (Main.qml e LayoutEditor.qml)
ctest --preset dev --output-on-failure  -> exit 0; 100% tests passed out of 21; Total Test time (real) = 17.23 sec
/usr/lib/qt6/bin/qmllint src/qml/*.qml  -> exit 0; 0 erros; 784 avisos (781 unqualified,
                                           1 missing-property, 1 Quick.attached-property-type,
                                           1 Quick.layout-positioning)
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml -> exit 0; 0 erros; as mesmas 784 linhas de aviso
Comparação executada depois: o mesmo qmllint sobre `git archive b93867e src/qml`
                                          -> exit 0; 774 avisos (771 unqualified e os mesmos
                                             3 avisos não-unqualified). Diferença: +10 avisos
                                             unqualified, um por cada nova ligação a
                                             settingsModel; nenhum erro novo.
git diff --check                         -> exit 0
```

**Evidência visual em Plasma Wayland real.** Sessão live: `XDG_SESSION_TYPE=wayland`,
`WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3, ecrã físico 1920x1080,
escala 100 %. `grim` continua sem protocolo de captura; as imagens foram obtidas com o
backend `screenshot2` do MCP `kwin-mcp` (`session_connect(enable_accessibility=true)` →
`launch_app` → `screenshot`), sempre com `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolados em
`/tmp/opencode/task6-*`. Apenas a janela lançada pelo procedimento foi usada; as janelas
pré-existentes (OpenCode e Chromium) não foram fechadas, movidas ou redimensionadas. A sessão
foi terminada com `session_stop`.

Esquemas usados: as capturas históricas `light-main.png` e `p3-light-preferences.png`
usaram `BreezeLight` no `kdeglobals` isolado, como descrito em
`docs/screenshots/README.md`. As seis capturas `p9-*` desta task usaram todas
`ColorScheme=BreezeDark` no `kdeglobals` isolado; o tema da aplicação foi `Light` em
`p9-light-editor-before.png`, `p9-light-editor-empty-after.png` e
`p9-light-editor-after.png`, `Dark` desde o arranque em `p9-dark-editor-after.png`, e
mudou em execução de `Light` para `Dark` em `p9-dark-editor-before.png` e
`p9-dark-editor-runtime-switch-after.png`.

| Captura | O que mostra |
|---|---|
| `docs/screenshots/p9-light-editor-before.png` | Código anterior à alteração, tema da aplicação `Light` com `kdeglobals` isolado em `BreezeDark` (não `BreezeLight`, esquema das capturas históricas): editor com um perfil, campos claros e texto escuro legível. O sintoma histórico («campos escuros no tema Light», `task5-editor-light.png`) **não se reproduziu** nesta sessão. |
| `docs/screenshots/p9-dark-editor-before.png` | Código anterior, mudança em execução de `Light` para `Dark` com o editor aberto: fundo da página escuro e campos claros; texto legível, mas paleta dos campos inconsistente com o tema. |
| `docs/screenshots/p9-light-editor-empty-after.png` | Depois da alteração: estado vazio sem perfis nem regras, mensagens e botões `Adicionar perfil`/`Adicionar regra`/`Cancelar`/`Validar`/`Guardar` visíveis. |
| `docs/screenshots/p9-light-editor-after.png` | Depois da alteração, tema da aplicação `Light` com `kdeglobals` em `BreezeDark`: um perfil com nome longo (75 caracteres) inteiramente lido no campo, sem sobreposição nem clipping; `SpinBox` com `0`/`100` legíveis; nomes acessíveis preservados na árvore AT-SPI. |
| `docs/screenshots/p9-dark-editor-after.png` | Depois da alteração, tema da aplicação `Dark` desde o arranque com `kdeglobals` em `BreezeDark`: página escura, campos claros com texto escuro — contraste suficiente em todos os campos e botões. |
| `docs/screenshots/p9-dark-editor-runtime-switch-after.png` | Depois da alteração, mudança `Light`→`Dark` em execução com o editor aberto: continua legível; o estilo `org.kde.desktop` mantém o fundo dos campos claro nesta sessão. |

Navegação por teclado observada na árvore AT-SPI após `keyboard_type` no campo `Nome do
perfil`: **1** `keyboard_key(Tab)` → `Nome da saída do perfil`; **mais 2** `Tab` →
`Largura da saída` (o nome acessível apareceu num `spin button` e no `text` interno);
**mais 8** `Tab` → botão `Cancelar`; **mais 1** `Tab` → botão `Validar`. Os nomes acessíveis
desses campos e botões estavam presentes na árvore. Não foi percorrida a lista completa de
controlos, não foi medido o indicador visual de foco em cada passo e não foi usado leitor
de ecrã. Conteúdo longo, estado vazio, temas claro/escuro e mudança de tema em execução
foram exercitados; escala 150 %, dois monitores físicos e traduções alternativas não foram
revalidados nesta task.

**Limitação honesta:** nesta máquina o estilo `org.kde.desktop` desenha o fundo dos
`TextField`/`SpinBox` com a sua própria paleta QStyle e ignorou tanto
`QApplication::setPalette()` (já presente em `main.cpp`) como as ligações QML testadas ao
nível da janela, da página e do próprio controlo. Por isso **não foi observada uma mudança
visual atribuível a esta alteração**: antes e depois, os campos ficaram legíveis, e o
sintoma histórico de fundo escuro no tema `Light` não pôde ser reproduzido com o binário
actual. A ligação explícita fica como protecção declarativa da paleta da janela (cobre os
controlos que respeitam `Window::palette`); não se afirma que os fundos dos campos mudaram.

### Fase 9, Task 7 — restauro e perfis em KWin real (2026-11-29)

Reprodução do ciclo de `docs/INTEGRATION_PROCEDURE.md` com **sessão live** Plasma Wayland
(`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3,
um ecrã físico `eDP-1` 1920x1080, escala 100 %). HEAD `6f6a558`; **nenhuma alteração de código**
nesta task — `cmake --build --preset dev` devolveu `ninja: no work to do.`. As janelas
pré-existentes (OpenCode `{6bcd11b0-…}` e Chromium `{32729185-…}`, ambas `0,0 1920x1034`) foram
registadas antes de lançar qualquer coisa e **não** foram fechadas, movidas ou redimensionadas;
`window_geometry` final mostrou apenas essas duas janelas, com os mesmos IDs/captions/geometria.

Comandos/IDs: `session_connect(enable_accessibility=true, keep_screenshots=true)` →
`window_geometry({})` → `launch_app(build/dev/bin/linux-context, XDG_DATA_HOME=/tmp/opencode/task7/data,
XDG_CONFIG_HOME=/tmp/opencode/task7/config)` (PID 21090) → importação via botão **Importar** de
`task7-context.json` (esquema 2, duas entradas `application`: `org.kde.konsole.desktop` com
`workingDirectory=/tmp/opencode/task7/starter`, `org.kde.dolphin.desktop` com esse caminho como
argumento) → pré-visualização com `Executável: konsole` e `Executável: dolphin` → `launch_app`
de Konsole (PID 21512) e Dolphin (PID 21409) → `window_set_geometry` → **Capturar janelas** →
`dbus-monitor --session` → `kill -TERM 21512 21409` → **Activar contexto** + **Executar acções** →
`window_geometry` + AT-SPI + `screenshot` → limpeza (`kill -TERM` dos PIDs lançados/relançados,
`session_stop`, fim do monitor).

| Grau | Resultado observado | Evidência |
|---|---|---|
| `actual compositor verification` — **real, 1 ecrã físico** | Backend `kwin-wayland pronto`; captura `Disposição guardada: 5 janela(s) [backend: supported] Perfil guardado: eDP-1.`; após fechar só os PIDs do procedimento, restauro com **novos IDs** Konsole `{6111fa0a-…}` (PID 21697) e Dolphin `{ec28fc1f-…}` (PID 21700), geometria exacta `(80,80 740x560)` e `(1000,420 760x520)`, rótulo `Disposição reposta: 5 janela(s) [backend: supported]` e `windowAdded` real no D-Bus com PIDs/IDs novos | `docs/evidence/p7-real-kwin-dbus.log`, `docs/evidence/p7-real-kwin-geometry.log`, `docs/screenshots/p7-01…p7-04` |
| `actual compositor verification` — **`listDisplays` em KWin real** | Comando `listDisplays` (id `ad0edb0a-7504-4ac9-a775-166d4f507898`) devolveu `status:ok`, `displays:[{name:"eDP-1", serialNumber:"", width:1920, height:1080, scale:1, desktopCount:1}]`; o perfil gravado no SQLite isolado tem id `5f0d1615-d40c-4f2f-9955-23b7b9afd40a`, `output_key=eDP-1`, `serial=""`, `1920x1080`, `scale_percent=100`, 5 regras | `docs/evidence/p7-real-kwin-dbus.log`, `docs/evidence/p7-real-kwin-geometry.log`, `p7-01-capture-success-real.png` |
| `actual compositor verification` — **restauro por perfil em KWin real, 1 ecrã** | (a) botão **Repor janelas**: de `(300,300 600x400)`/`(720,300 600x400)` para `(80,80 740x560)`/`(1000,420 760x520)`; (b) botão **Restaurar este perfil** no editor (`restoreWorkspaceLayoutForProfile`, perfil por ID): de `(400,250 600x400)`/`(800,250 600x400)` para a mesma geometria; ambos com `Disposição reposta: 5 janela(s) [backend: supported]` | `docs/evidence/p7-real-kwin-geometry.log`, `p7-04-profile-restore-status-real.png`, `p7-05-profile-editor-real.png` |
| `unit-tested` (inalterado) | `Weak`/`Probable`/ambiguidade continuam sem mover janelas (`tst_activation_service.cpp`, `tst_window_matcher.cpp`, `tst_window_startup_tracker.cpp`); nenhum desses casos foi exercitado em KWin real nesta task e **nenhum foi promovido** | secção «Fase 3.1» acima; `ctest --preset dev` 21/21 em fases anteriores |
| `virtual` | **Nenhum artefacto virtual novo nesta task.** O KWin virtual de dois ecrãs da Fase 3.2 Task 5 continua com o rótulo `virtual` que já tinha e não é reivindicado aqui. O `session_start` deste `kwin-mcp` não expõe `output_count`, pelo que não foi criada sessão virtual de dois ecrãs | `docs/evidence/p32-two-output-kwin-virtual.md` (histórico) |
| `unverified` | Dois monitores **físicos**, escala mista, `outputSerial` não vazio, reordenação numérica/desconexão de ecrãs, restauro por perfil com layout multi-ecrã, `Weak`/`Probable`/ambiguidade em sessão real, GTK/XWayland/transitórias com perfis e leitor de ecrã completo | — |

Nota operacional: `launch_app` de Konsole/Dolphin colocou essas janelas à frente da aplicação; um
clique nas coordenadas da aplicação foi para Dolphin até `focus_window` da janela
`org.linuxcontext.LinuxContext`. O script KWin voltou a emitir **três** `windowAdded` por janela
(ligações duplicadas de instâncias anteriores), com `upsert` por ID — idempotente. A importação
exige `type:"application"` (não `"desktop"`) e IDs de entrada únicos; um primeiro import com
valores errados produziu `Acção desconhecida: desktop` e `UNIQUE constraint failed:
launch_entries.id`, sem tocar na base real (dados isolados). Ambos os casos estão agora
registados em `docs/INTEGRATION_PROCEDURE.md`.

## Fase 10 — inventário real com duas saídas em KWin virtual (Task 5, 2026-11-29)

**Rótulo: `virtual`** (compositor/script reais, ecrãs virtuais). Não é `actual
compositor verification` e não prova dois monitores físicos. Procedimento reproduzível em
`docs/INTEGRATION_PROCEDURE.md`, §6; evidência integral em
`docs/evidence/p10-two-output-kwin-virtual.md` e
`docs/evidence/p10-two-output-list-displays.log`.

Comandos executados (HEAD `4ff8949`, sem alterações de código):

```text
dbus-run-session -- bash -c '<dbus> > /tmp/opencode/p10-dbus; echo $$ > /tmp/opencode/p10-kwin.pid;
  XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime XDG_CONFIG_HOME=/tmp/opencode/p10-config
  XDG_DATA_HOME=/tmp/opencode/p10-data
  exec kwin_wayland --virtual --output-count 2 --width 1280 --height 800
       --socket p10-kwin --no-lockscreen > /tmp/opencode/p10-kwin.log 2>&1'
```

KWin PID 37404, D-Bus `unix:path=/tmp/dbus-oADVQcOtAE,guid=<omitido>`, socket
`/tmp/opencode/p10-runtime/p10-kwin`. O MCP foi ligado com `session_connect` e o caminho
absoluto do socket (o nome `p10-kwin` não é encontrado fora de `/run/user/1000`).

- `wayland-info -i wl_output`: duas saídas, `Virtual-0` a (0,0) e `Virtual-1` a (1280,0),
  1280x800, escala 1.
- `build/dev/bin/tst_window_protocol liveListDisplaysReturnsNonInventedInventory -vs` com
  `LINUXCONTEXT_LIVE_KWIN=1`, `LINUXCONTEXT_LIVE_DISPLAY_COUNT=2` e XDG dirs isolados:
  **3 execuções, todas `PASS`, `Totals: 3 passed, 0 failed`**. Inventário:
  `Virtual-0`/`Virtual-1`, 1280×800, `scale:1`, `desktopCount:1`, `serialNumber:""` em ambos.
  O teste rejeita nomes duplicados/inventados, valores não positivos, contagem diferente
  da fornecida pelo harness e `outputName` de janela ausente do inventário.
- `dbus-monitor --session` capturou o `PushResult` bruto do protocolo v2:
  `{"status":"ok",...,"displays":[{"name":"Virtual-0","serialNumber":"","width":1280,"height":800,"scale":1,"desktopCount":1},{"name":"Virtual-1", ...}]}`.
  Um `list` logo a seguir devolveu `"displays":[]` — nenhum inventário inventado.
- Aplicação real `build/dev/bin/linux-context` (PID 37567, XDG dirs isolados): captura
  `p10-two-output-backend-ready.png` mostra `Backend kwin-wayland pronto` num workspace
  2560x800. O AT-SPI da aplicação não foi inspeccionado nesta sessão.
- Estabilidade/identidade: os mesmos nomes em três execuções, incluindo depois de
  `kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`
  trocar as posições no compositor isolado. A precedência do nome sobre o índice está
  coberta por `outputResolutionPrefersIdentityThenIndex` (`unit-tested`) e pela evidência
  real anterior de `move` por `outputName` (`p32-two-outputs-final-geometry.log`); a
  ordem numérica dos ecrãs não mudou nesta observação.

Limpeza: `session_stop`, PIDs da aplicação/KWin isolado terminados por PID, socket removido;
a sessão Wayland do utilizador não foi alterada. Não verificado: dois monitores físicos,
serial não vazio, escala mista, ordem numérica dos ecrãs, desconexão/reconexão e restauro
por perfil com duas saídas.

## Fase 10, Task 6 — restauro de perfil multi-saída (2026-11-29, rótulo `virtual`)

HEAD `2fc8f92`, **sem alterações de código**. Sessão isolada
`kwin_wayland --virtual --output-count 2` (PID 38561, socket absoluto
`/tmp/opencode/p10t6-runtime/p10t6-kwin`) com `Virtual-0` a (0,0) e `Virtual-1` a
(1280,0), 1280×800, escala 1. Aplicação real PID 39077 com XDG dirs isolados; a árvore
AT-SPI exigiu `at-spi2-registryd` no barramento isolado (PID 39046) e
`QT_ACCESSIBILITY=1`/`QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1` na app. `session_connect`
com o barramento próprio; **não** foi usado `session_start`. Antes de lançar qualquer
app, `window_geometry({})` devolveu `windows: []` (baseline vazia); só os PIDs das
aplicações lançadas foram terminados com `kill -TERM`.

Ciclo executado (details em `docs/evidence/p10-two-output-kwin-virtual.md` §7 e
`docs/evidence/p10t6-two-output-restore-virtual.log`):

1. Konsole PID 39129 `{ea0b059d-…}` em (80,80) 740×560 em `Virtual-0`; Dolphin PID 39130
   `{7942c5e0-…}` em (1360,180) 760×520 em `Virtual-1` — `outputName` confirmado no
   `PushResult` bruto da captura. App: `Disposição guardada: 3 janela(s) [backend:
   supported] Perfil guardado: Virtual-0.`
2. Perfil `90e19ffa-2e1d-4364-bfbb-176ad9c1ca32` (`output_key=Virtual-0`, 1280×800, 100%,
   default) com três regras: Konsole `Virtual-0`, Dolphin `Virtual-1`, app `Virtual-0`.
3. Fechados apenas 39129/39130; `window_geometry` mostrou só a app. Relançados Konsole
   PID 39306 `{f651671f-…}` e Dolphin PID 39307 `{f2e36c49-…}` (IDs/PIDs novos), postos
   nas saídas erradas. **Repor janelas** (auto): `Disposição reposta: 3 janela(s)
   [backend: supported]`, Konsole (80,80)/`Virtual-0`, Dolphin (1360,180)/`Virtual-1`.
   Comando v2 `fce9b6e1-…` com `outputName` por alvo.
4. **Restaurar este perfil** no editor (por ID, mesmo perfil): depois de nova troca de
   posições, mesmo rótulo e geometria; comando `2ba7e0b3-…`.
5. `kscreen-doctor` trocou as posições (`Virtual-0` → (1280,0), `Virtual-1` → (0,0));
   `Repor janelas` voltou a ter sucesso com Konsole em (1360,80) e Dolphin em (80,180),
   isto é, nas saídas nomeadas correctas — identidade por nome, não por índice. Comando
   `9c3b7a0a-…`. Posições repostas no fim.

Negativos **live**: selector em falta (Dolphin 39307 fechado) e selector ambíguo (segundo
Konsole PID 39741 com o mesmo título) falharam após 20 s com mensagem explícita e
**nenhuma janela moveu** (tudo-ou-nada); `output_key=Virtual9`, `width=1000` e
`scale_percent=125` no perfil isolado falharam fechados com `nenhum perfil compatível`
e geometria inalterada. O perfil foi reposto aos valores originais e um último `Repor
janelas` voltou a ter sucesso.

Negativos **unit-tested** (não repetidos no compositor nesta task): cancelamento
(`cancelWhileWaitingClearsReasonAndProgress`, `cancelStopsSequence`,
`reentrantRestoreDoesNotReportPreviousCancellation`), monitor ausente numa regra
(`ruleWithMissingMonitorRefusesRestore`, `ruleWithMissingMonitorIsExplicit`),
`Weak`/`Probable` nunca promovidos nem movidos
(`weakAndProbableMatchesDoNotMoveWindows`, `weakAndProbableEdgesAreNeverPromoted`,
`weakAndProbableAreNeverPromotedByUserRules`) e ambiguidade estrutural
(`ambiguousMatchIsRejectedWithoutMovingWindows`). `ctest --preset dev`: **22/22
passaram** (`docs/evidence/p10t6-ctest.log`); como não houve alterações de código, não
foi necessário rebuild, clang-format ou qmllint novos.

Defecto suspeito em `activation_service.cpp` (perfil com a identidade da primeira regra):
a atribuição foi observada (`Perfil guardado: Virtual-0.` com regras das duas saídas),
mas **não impediu o restauro** — os comandos v2 usam a identidade de cada regra. Segundo a
decisão 5 do desenho, não foi alterado código nem acrescentado teste. Capturas:
`p10t6-virtual-*.png`. Grau de evidência: **`virtual`**, nunca `actual compositor
verification`; dois monitores físicos, escala mista, serial não vazio e restauro por
perfil em dois ecrãs físicos permanecem `unverified`.

**Fix round 1 (2026-11-29):** repetição em sessão limpa (`p10t6r2-*`, KWin PID 40667)
com observação bruta após cada restauro. O log
`docs/evidence/p10t6-two-output-restore-virtual.log` passou a conter, para o restauro
automático e para o por ID, o comando v2 (`7c7a86d1-…`, `d5f133db-…`), o rótulo AT-SPI
exacto `Disposição reposta: 3 janela(s) [backend: supported]`, o `window_geometry` e o
`PushResult` de um `capture` imediatamente posterior com IDs, PIDs, x/y/w/h e
`outputName`. A troca de ordem das saídas também tem observação bruta (`e22a6e4f-…`).
Os negativos live têm agora as strings exactas capturadas: selector em falta,
ambiguidade (reproduzida com dois Konsoles sem ID legado), `output_key=Virtual9`,
`width=1000` e `scale_percent=125`; em todos a geometria não mudou e nenhum comando
`restore` novo foi emitido. O caso `output_key` é de identidade a nível de **perfil**,
não das regras, e **não** fundamenta a decisão de não alterar código. As discrepâncias
de coordenadas/IDs do log antigo estão explicadas no mesmo log (posições iniciais do
KWin vs. moves explícitos; edição temporária do perfil; IDs dos Konsoles adicionais).
Captura final: `p10t6r2-final-virtual.png`. Tudo rotulado **`virtual`**.

## Fase 10, Task 7 — gatilhos automáticos em aplicação real (2026-11-29)

HEAD `5b148e6`, **sem alterações de código**. Sessão KDE Plasma Wayland **live**
(`session_connect`, `enable_accessibility: true`) e perfil isolado em
`/tmp/opencode/p10t7/{home,data,config}` passado por `HOME`, `XDG_DATA_HOME` e
`XDG_CONFIG_HOME` ao `launch_app`. A base
`$XDG_DATA_HOME/Linux Context/Linux Context/linux-context.sqlite3` foi semeada com
workspace, consentimento válido e acções `delay` inofensivas; o observable é
`automation_history`. Evidência completa, com comandos, horas UTC, IDs de runs e estados:
`docs/evidence/p10-automation-triggers.md`.

Resultados **`actual compositor verification`**: `SessionStart` disparou exactamente um run
`Completed` por arranque (`4ad9cfc1…`, `24b68e95…`), nenhum na segunda instância nem ao gravar
pela interface (`registerTriggers(false)`); `FileAppeared` disparou uma vez por criação, não
duplicou com notificações repetidas, voltou a disparar após apagar/recriar (`a4a24bc9…`) e
recusou a repetição imediata por cooldown (`ee4cca1e…`, `Refused`); ficheiro pré-existente,
pasta mãe ausente e symlink para fora das raízes não dispararam; revogação de consentimento
durante a execução de `delay: 3000 ms` não abortou o run (`643add86…`) mas bloqueou o seguinte;
`Timer` executou a cada 60 s (5 runs), re-registou sem acumulação (um run às 18:37:01Z e outro
às 18:38:43Z) e parou após revogação. Fecho com watcher activo e relaunch não geraram runs
de ficheiro nem erros no log.

Não foi reproduzido qualquer defeito de execução: motor, limites de produção e testes não
mudaram. `cmake --build --preset dev` (sem trabalho) e `ctest --preset dev` (**22/22**,
17.40 s) passaram depois da execução. **`unverified`**: rótulos de estado em **Gatilhos
registados** e árvore AT-SPI (o worker do kwin-mcp falhou na sessão live) e reentrância
do temporizador com intervalo inferior a 60 s — esta última é `unit-tested` e o cooldown de
5 s foi observado na app real com `FileAppeared`.

## Fase 10, Task 8 — atalhos globais reais e activação segura (2026-11-29)

HEAD `89dfd03`, **sem alterações de código**. `cmake --build --preset dev` (sem trabalho) e
`ctest --preset dev --output-on-failure` (**22/22**, 17.50 s) passaram antes das sessões.
Evidência integral, com comandos, PIDs, buses, sequências e capturas:
`docs/evidence/p10t8-global-shortcuts.md`.

- `unit-tested` com daemon real: `build/dev/bin/tst_global_shortcuts -v2` dentro de
  `dbus-run-session` + `kwin_wayland --virtual` (KWin PID 46378, componente
  `tst_global_shortcuts`) → **`Totals: 13 passed, 0 failed, 0 skipped`**. Registo/read-back,
  idempotência, persistência e `invokeShortcut` D-Bus com `Ctrl+Alt+Shift+F31` para o ID
  `tst-4f1ab00e-…`; o `dbus-monitor` capturou a chamada ao path
  `/component/tst_global_shortcuts` com esse ID exacto.
- `virtual` (daemon real, ecrãs virtuais): conflito entre processos independentes com
  `Ctrl+Alt+Shift+F35` (PIDs 46450 e 46478). A API crua `KGlobalAccel` **aceitou** a mesma tecla
  nos dois componentes, embora `isGlobalShortcutAvailable()` devolvesse `false` para o segundo;
  no limite do produto, com a sonda PID 46728 a deter F35,
  `manager_probe set ws-p10t8-conflict F35` devolveu `false` e
  `Essa sequência está ocupada por outra aplicação.`. Não é defeito do produto: a app valida
  disponibilidade antes de registar.
- `virtual` + `unit-tested`: duplicado entre workspaces (F33 recusado com
  `Essa sequência já está atribuída a outro contexto.`, F29 livre aceite), limpeza por
  `clearShortcut`/`sync({})` e **persistência após reinício do daemon** (KWin 46676 → 46761,
  com o mesmo `XDG_CONFIG_HOME`: F30 voltou em `manager_probe read`).
- **`virtual`**: aplicação real PID 47314 no KWin isolado 46921, com
  `confirmBeforeActivate=true`, atalho F28 registado e AT-SPI disponível depois de iniciar
  `at-spi2-registryd` (PID 47246). O `invokeShortcut` abriu «Confirmar acções»; **Cancelar** não
  activou nada; uma acção sem entradas mostrou pré-visualização vazia com «Executar acções»
  desactivado; a confirmação do ID correcto produziu «Iniciado: Aplicação iniciada.» e uma janela
  real do Konsole (PID 47436). Comandos/saídas em
  `docs/evidence/p10t8-gui-transcript.log` (transcrição literal, não log redireccionado) e
  capturas `p10t8-{confirm-dialog,stale-id-preview,activation-result}.png`. O workspace usado no
  negativo estava vivo e sem entradas — IDs removidos são cobertos por
  `syncRemovesMissingAndArchived()` (`unit-tested`), não por este disparo.
- `unverified`: alteração feita por kcm enquanto a app corre. O código não subscreve
  `yourShortcutGotChanged`/`yourShortcutsChanged` nem faz polling; é necessário reinício ou
  actualização explícita. A afirmação de que nenhum atalho real do utilizador foi modificado
  também é `unverified`: a sonda acidental no barramento real foi desfeita, mas só existe o
  estado depois em `docs/evidence/p10t8-real-bus-after.txt` (sem dump «antes»).
- Limite honesto: nada disto é validação em monitor físico; o KWin virtual é compositor e
  daemon reais para semântica de atalho, mas permanece rotulado `virtual`.

## Fase 10, Task 9 — temas, AT-SPI e QuickTest (2026-11-29)

HEAD de entrada `9a832bf`. Única alteração de produto: `Accessible.description` nos botões
«Remover perfil» e «Remover regra do utilizador» de `src/qml/LayoutEditor.qml` (a11y-only).
Evidência integral em `docs/evidence/p10-theme-a11y.md`, transcrição AT-SPI em
`docs/evidence/p10t9-a11y-transcript.log` e capturas `docs/screenshots/p10t9-*.png`.

- `actual compositor verification` para a **observação visual** em Plasma Wayland live, um
  ecrã físico `eDP-1`, `XDG_CONFIG_HOME`/`XDG_DATA_HOME` isolados, estilo `org.kde.desktop`
  (Fusion apenas como comparação opcional). Cobertura exigida: `BreezeLight`+`System`,
  `BreezeDark`+`System`, preferência explícita `Light` com esquema global escuro e mudança em
  runtime `System`→`Dark` com a aplicação aberta. `TextField`, `SpinBox`, `ComboBox`, botões e
  diálogos foram capturados em estados vazio e povoado. O fundo dos campos **não mudou** em
  nenhuma combinação; o sintoma histórico do tema `Light` não se reproduziu e **não é afirmado
  como corrigido**. Sem pixel-diff e sem leitor de ecrã real.
- `virtual` para AT-SPI: a árvore falhou na sessão live (`AT-SPI2 worker exited (status -6)`);
  usou-se um KWin isolado com `at-spi2-registryd` no mesmo bus (padrão da Task 8). Nomes e
  descrições presentes nos botões de remoção (antes: `description:""`), estados
  `enabled`/`disabled` coerentes, 36 passos de `Tab` com nomes acessíveis, diálogo modal
  «Remover contexto» com `Close`→`Cancelar`→`Remover`, cancelamento com foco devolvido ao
  botão de origem. As remoções gravadas **não** pedem confirmação (comportamento existente) e
  o foco depois da remoção cai num painel sem nome — não há reposição explícita.
- `unverified`: QuickTest. `Qt6::QuickTest` compila e um teste mínimo passa
  (`docs/evidence/p10t9-quicktest/`), mas instanciar `LayoutEditor.qml` sem o wiring de
  `src/main.cpp` produz `ReferenceError` para `i18n`, `workspaceModel` e `settingsModel`; o
  módulo `org.linuxcontext.app` está compilado no executável. Um teste estável exigiria
  reproduzir nove context properties + KLocalization no alvo de teste — sem mudanças de
  produção isso não é pequeno nem estável. Nenhuma suíte QML foi adicionada e nenhum teste
  foi enfraquecido.
  > **Actualização (Fase 11, Task 3):** o texto acima é o estado histórico da Fase 10. O
  > harness passou a fornecer os context properties antes de `create()` e o alvo
  > `qml-layout-editor` corre no CTest (3 casos de teste, suíte 23/23 em dev e release);
  > ver a secção da Fase 11 abaixo. Não foi feito pixel-diff.
- Verificação: `/usr/lib/qt6/bin/qmllint src/qml/*.qml` → 0 erros, 786 avisos (784 antes,
  +2 `unqualified` das novas chamadas `i18n`). Duas execuções locais distintas em 2026-11-29,
  ambas **22/22**, não confundidas entre si:
  - **Execução A** (imediatamente após a alteração QML): `cmake --build --preset dev` regenerou a
    cache e `ctest --preset dev` → 22/22 em **17,27 s**; `cmake --build --preset release` e
    `ctest --preset release` → 22/22 em **20,42 s**.
  - **Execução B** (verificação final do branch, com os binários já compilados):
    `cmake --build --preset dev`/`release` → `ninja: no work to do.`; `ctest --preset dev` →
    22/22 em **19,85 s**; `ctest --preset release` → 22/22 em **17,12 s**.
  CI remoto: `https://github.com/NyaPuma/linux-context/actions/runs/46283717225`
  (`success`, 19/19 passos, `headSha=e8e2268`) — baseline anterior a esta fase, não reexecutado.
  > **Actualização (Fase 11):** existe também a run
  > `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (`success`, 19/19
  > passos). Ambas precedem os commits da Fase 11; o CI do código actual deste branch
  > (`phase11-hardware-api`) **não correu** — ver a secção final da Fase 11.

## Fase 11, Task 2 — espelho de alteração externa do KGlobalAccel (2026-11-30)

HEAD `3faa3be`, **sem alterações de código de produto**. Evidência manual integral, com
comandos crus, PIDs, buses, action ids e teclas: `docs/evidence/p11-shortcut-external-change.md`.
Não é alvo de CTest (decisão 4 do builder-check); o teste de seam da Task 1 continua no CTest.

- **`virtual`**: `dbus-run-session` isolado com `kwin_wayland --virtual --output-count 2`
  (KWin PID **8482**, bus `unix:path=/tmp/dbus-NOz3CpTFXT,...`), socket `p11-kwin`, XDG dirs e
  config próprios. `allComponents` cru registado antes de qualquer acção da app; nenhum atalho
  real do utilizador foi tocado.
- **`virtual`**: o `GlobalShortcutManager` de produto (compilado no helper
  `docs/evidence/p11-shortcut-probe.cpp`, mesmo componente `Linux Context`) registou
  `Ctrl+Alt+Shift+F33` (`251658320`) para `ws-p11t2-r3`; read-back D-Bus `[251658320]` e
  `allShortcutInfos` com o action id de 4 campos. `Ctrl+Alt+Shift+F40` não é tecla Qt válida
  (`Key_unknown`), pelo que F33/F35 foram usadas.
- **`virtual`**: `org.kde.KGlobalAccel.setForeignShortcut` chamado por ligação D-Bus independente
  (`gdbus`, unique name `:1.53`) mudou a tecla para F35 (`251658322`); o `dbus-monitor` capturou
  `yourShortcutsChanged` e o helper emitiu `shortcutChanged(id, 'Ctrl+Alt+Shift+F35')` e
  `contextsChanged` sem polling e sem escrever no daemon. Repetido com lista de keys vazia:
  daemon `(@ai [],)` e `shortcutChanged(id, '')` + `contextsChanged`.
- **`unverified`**: o mesmo espelho por `org.kde.KGlobalAccel.setShortcut`. Com `flags=0`
  (`Autoloading`) o daemon devolveu a tecla antiga; com `flags=4` (`NoAutoloading`) o valor no
  daemon mudou mas nenhum sinal foi emitido e o helper não reagiu. Não se afirma que este método
  espelha — apenas o valor no daemon foi observado (`virtual`).
- **`unverified`**: estado interno do processo GUI real (PID **9434**), lançado com os mesmos
  XDG dirs isolados e sem erros de runtime (`timeout`, exit 124). O canal observável foi o código
  de produto compilado no helper, não a heap da GUI; sem `gdb`, AT-SPI fiável ou D-Bus de estado
  da app nesta sessão.
- Verificação: `cmake --build --preset dev` → `ninja: no work to do.`;
  `ctest --preset dev --output-on-failure` → **22/22** em 20,21 s. O helper passou em
  `clang-format --dry-run --Werror` e recompilou após a formatação.
- Limite inalterado: `virtual` não é monitor físico nem `actual compositor verification`; dois
  monitores físicos, escala mista, serial e topologia dinâmica continuam `unverified`.

## Fase 11, Task 4 — árvore AT-SPI com `pyatspi` em KWin isolado (2026-11-30)

HEAD de entrada `dbf2ad2`, sem alterações de código de produto. Evidência integral:
`docs/evidence/p11-atspi.md`; saída bruta: `docs/evidence/p11-atspi-tree.log`;
script versionado: `tests/qml/p11_atspi_probe.py` (manual, não registado no CTest — decisão 5
do builder-check).

- **`virtual`**: `dbus-run-session` + `kwin_wayland --virtual --output-count 2 --socket
  p11-atspi-kwin`, com `at-spi-bus-launcher --launch-immediately` e `at-spi2-registryd` no mesmo
  bus e XDG dirs/runtime isolados. `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime` produziu
  `unix:path=/tmp/opencode/p11-atspi-runtime/at-spi/bus_0`, distinto do socket da sessão do
  utilizador (`/run/user/1000/at-spi/bus_0`). O `org.a11y.Bus` real não foi alterado.
- **`virtual`**: `timeout 60s python3 tests/qml/p11_atspi_probe.py` → **exit 0** na primeira e
  única tentativa (sem `-6`, sem bus inacessível; sem repetição). O probe ligou via `pyatspi`
  1.9.0, encontrou `Linux Context`, imprimiu `# SUMMARY nodes=193 targets=2` — **193 é a soma
  de dois snapshots** (árvore inicial + árvore após abrir o editor), não nós simultâneos —,
  com `role`/`name`/`description`/`states`/`actions`, e leu os botões «Remover perfil» e
  «Remover regra do utilizador» com as descrições acrescentadas na Fase 10 e estados
  `enabled`,`focusable`,`sensitive`,`showing`,`visible`. O único accionamento foi `Press` em
  «Editar disposição» da própria app; nenhuma janela alheia foi clicada. **Diálogo de
  confirmação: não exercitado** (nenhum botão de remoção foi premido); o botão «Remover regra»
  de regra de janela **não foi alcançado** (perfil semeado com `Regras de janela (0)`,
  `rules=[]`). Nada nestes dois pontos é afirmado como comportamento da aplicação.
- **`unverified` (inalterado)**: AT-SPI na sessão live do utilizador, onde o worker falhou com
  `-6` na Fase 10; o rótulo `virtual` não a revalida. Também permanecem `unverified` leitor de
  ecrã real, indicador visual de foco e traduções/escala nesta sonda.

## Fase 11, Task 3 — QuickTest registado no CTest (2026-11-30)

HEAD `dbf2ad2`, sem alterações de produto: `tests/qml/tst_layout_editor.cpp` e
`tests/qml/CMakeLists.txt` registam o alvo `tst_layout_editor` e o teste CTest
**`qml-layout-editor`**. O harness fornece `settingsModel`, `workspaceModel`, `activationService`
e `i18n` como context properties **antes** de `create()`, usa `WorkspaceListModel` real sobre
base SQLite temporária e stubs mínimos apenas para o serviço de activação/tradução; nenhuma
regra de negócio foi duplicada no QML de teste e não há pixel-diff.

- **`unit-tested` / `virtual`**: o QML é carregado com `QT_QPA_PLATFORM=offscreen`; não é
  `actual compositor verification` nem prova de renderização em ecrã físico.
- Casos do alvo (3): `editorLoadsEmptyState`, `removeProfileButtonUsesAccessibleName` e
  `danglingUserRuleIdShowsError`. A contagem do Qt Test é `Totals: 5 passed` porque inclui
  `initTestCase`/`cleanupTestCase`. Minor: não há teste dedicado de `removeUserRule`; attached
  properties são lidos via `QQmlExpression`; `P11_QML_DIR` é valor absoluto gerado em configure.
- Suíte: **23/23** em `ctest --preset dev` e `ctest --preset release` (alvo 23, antes 22),
  com 5 repetições estáveis na Task 3.

## Fase 11, Task 5 — hardware real e verificação final (2026-11-30)

- **`actual compositor verification` (limitado a uma saída)**: `kscreen-doctor -o` e
  `wayland-info` na sessão do utilizador mostram **uma** saída física `eDP-1`
  (`1920x1080@60.05`, ≈60 Hz, `Geometry: 0,0 1920x1080`, `Scale: 1`), descrita por
  `wayland-info` como `Built-in Screen`. Saída bruta e blocos legíveis em
  `docs/evidence/p11-hardware.md`; ficheiros integrais em `docs/evidence/p11-kscreen-doctor-raw.txt`
  e `docs/evidence/p11-wayland-info-raw.txt`. **Nenhuma saída virtual foi criada nesta task.**
- **`unverified` / `blocked` (inalterado)**: dois monitores físicos, escala mista, `outputSerial`
  não vazio e topologia dinâmica. O rótulo `virtual` das Tasks 2 e 4 não é promovido e os quatro
  graus de ADR-0007 mantêm-se.
- Verificação final deste branch, com contagens exactas: `git diff --check` limpo;
  `cmake --build --preset dev` e `cmake --build --preset release` → `ninja: no work to do.`;
  `ctest --preset dev` → **23/23** em **18,06 s**; `ctest --preset release` → **23/23** em
  **17,55 s**; `/usr/lib/qt6/bin/qmllint src/qml/*.qml` → **0 erros, 786 avisos** (exit 0);
  `git clang-format --diff 7cb38d5 -- src/application/global_shortcut_manager.cpp
  src/application/global_shortcut_manager.h` → `clang-format did not modify any files`.
  Não houve alteração de C++ nesta task, pelo que `clang-tidy`/`clazy` não foram reexecutados
  face à Fase 10.
- CI remoto: `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` (Fase 9,
  `success`, 19/19) e `https://github.com/NyaPuma/linux-context/actions/runs/46306674576`
  (Fase 10, `success`, 19/19). **Ambas precedem a Fase 11**; o CI do código actual deste branch
  não correu. Nenhuma tag, assinatura, publicação, identidade/versão nova ou suporte a outro
  compositor é reivindicado.

## Fase 12 — redesign da interface e validação (2026-11-30)

- **`unit-tested`**: `qml-navigation` acrescentado ao CTest (NavButton/AppSidebar/EmptyState com
  fixture de `settingsModel`/`i18n` e módulo QML temporário); `qml-layout-editor` preservado.
  `ctest --preset dev` e `ctest --preset release` → **24/24**.
- **`qmllint`**: `find src/qml -name '*.qml' -print0 | xargs -0 /usr/lib/qt6/bin/qmllint` → 0
  erros (avisos conhecidos de binding não qualificado em `AppTheme`/context properties C++).
  CI atualizado para lint recursivo.
- **`actual compositor verification` (limitado)**: app lançado em Plasma Wayland real; após
  correção de sinais QML conflituosos (`contextId`, `navigateBackRequested`), o processo permaneceu
  activo até timeout (exit 124). Captura `docs/screenshots/phase12-overview-dark.png` obtida por
  `spectacle -f -b -n`.
- **`unverified`**: matriz visual completa pedida (temas System/Light/Dark, densidades,
  1600x900 e 600x700, estados vazios/erro, foco/teclado, todas as páginas) não verificada
  visualmente por este agente (modelo sem entrada de imagem; AT-SPI não expôs árvore).
  Evidência visual completa deve ser confirmada por um humano na sessão Wayland.

## Fase 13 — consolidação da experiência de utilização (validação, 2026-11-30)

Worktree: `phase13-ux-consolidation`, HEAD da validação: `2916068` (Tasks 1-6) + docs/correções desta task.
Ambiente: CachyOS, Plasma Wayland (`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`), ecrã `eDP-1` 1920x1080 escala 1.

### Correcção encontrada durante validação

- `src/qml/pages/ContextOverviewPage.qml`: `EmptyState` usava `icon.name` e `description`,
  propriedades inexistentes na API do componente (`message` é a propriedade correcta). O erro
  QML impedia o arranque da aplicação (`QQmlApplicationEngine failed to load component`,
  `Type ContextOverviewPage unavailable`, `Cannot assign to non-existent property "icon"`).
  Corrigido para `message`; dev/release reconstruídos e ctests verdes.

### Comandos executados

```text
cmake --preset dev && cmake --build --preset dev -j4 && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 23.74 sec (antes da correcção QML)
  após correcção QML: rebuild dev + ctest --preset dev --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 24.14 sec

cmake --preset release && cmake --build --preset release -j4 && ctest --preset release --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 23.46 sec (antes da correcção QML)
  após correcção QML: rebuild release + ctest --preset release --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 23.34 sec

find src/qml -name '*.qml' -print0 | xargs -0 /usr/lib/qt6/bin/qmllint
  exit 0; 0 erros reportados ("Error:" count = 0); avisos existentes, sem regressão de erro

git diff --check
  exit 0
```

### Evidência visual (Plasma Wayland real)

`grim` falha nesta sessão (`compositor doesn't support the screen capture protocol`).
Capturas com `spectacle -a -b -n -o` (janela activa). Navegação por AT-SPI
(`gi.repository.Atspi`, `QT_ACCESSIBILITY=1`) para botões/menu; ydotool usado apenas para
foco da janela. App lançado com `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolados.

| Captura | O que mostra | Grau |
|---|---|---|
| `phase13-overview-dark.png` | Visão geral, Dark/Comfortable, vazio | `actual compositor verification` (limitado) |
| `phase13-overview-light.png` | Visão geral, Light/Comfortable, semeado | `actual compositor verification` (limitado) |
| `phase13-overview-compact-dark.png` | Visão geral, Dark/Compact, semeado | `actual compositor verification` (limitado) |
| `phase13-overview-populated-dark.png` | Visão geral, Dark/Comfortable, semeado | `actual compositor verification` (limitado) |
| `phase13-overview-system.png` | Visão geral, System/Comfortable, vazio | `actual compositor verification` (limitado) |
| `phase13-overview-150-scale-dark.png` | Visão geral, Dark, `QT_SCALE_FACTOR=1.5` | `actual compositor verification` (limitado) |
| `phase13-contexts-populated-dark.png` | Contextos, Dark, lista semeada | `actual compositor verification` (limitado) |
| `phase13-contexts-empty-dark.png` | Contextos, Dark, vazio | `actual compositor verification` (limitado) |
| `phase13-contexts-filter-empty-dark.png` | Contextos, pesquisa sem resultados | `actual compositor verification` (limitado) |
| `phase13-contexts-light.png` | Contextos, Light | `actual compositor verification` (limitado) |
| `phase13-contexts-compact-dark.png` | Contextos, Dark/Compact | `actual compositor verification` (limitado) |
| `phase13-plugins-dark.png` | Plugins, Dark | `actual compositor verification` (limitado) |
| `phase13-plugins-light.png` | Plugins, Light | `actual compositor verification` (limitado) |
| `phase13-preferences-dark.png` | Preferências, Dark | `actual compositor verification` (limitado) |
| `phase13-preferences-light.png` | Preferências, Light | `actual compositor verification` (limitado) |
| `phase13-context-overview-dark.png` | Resumo do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-overview-light.png` | Resumo do contexto, Light | `actual compositor verification` (limitado) |
| `phase13-context-apps-dark.png` | Aplicações do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-layout-dark.png` | Disposição do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-automation-dark.png` | Automatizações do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-quick-actions.png` | Menu acções rápidas do contexto | `actual compositor verification` (limitado) |
| `phase13-dialog-new-context-dark.png` | Diálogo Novo contexto | `actual compositor verification` (limitado) |
| `phase13-dialog-remove-dark.png` | Diálogo confirmação remoção | `actual compositor verification` (limitado) |
| `phase13-dialog-activate-dark.png` | Diálogo confirmação activação | `actual compositor verification` (limitado) |

### Não verificado (`unverified`) — motivos específicos

| Item | Motivo específico |
|---|---|
| Matriz responsividade 1280x800/900x700/620x600/560x480 | Sem ferramenta determinística de resize Wayland nesta sessão automatizada; KWin scripting `org.kde.kwin.Scripting.loadScript/run` falhou com `UnknownObject /Scripting/Script/...`; arrastar borda por ydotool não fiável. |
| Runtime theme switching (antes/depois na mesma execução) | ComboBox de tema por AT-SPI não exercitado de forma fiável; evidência obtida por relançamento com `theme=System/Light/Dark`. |
| Navegação por teclado completa / foco visível / ordem de tabulação | `wtype` indisponível (Compositor does not support the virtual keyboard protocol); ydotoold não validado para traversal visual de foco; AT-SPI confirmou roles/nomes pontuais mas não foco visível. |
| Inspeção AT-SPI exaustiva (nomes/estados/descrições em todas as páginas) | AT-SPI usado para navegação pontual; sem auditoria exaustiva de todos os nós/estados/descrições. |
| Erros forçados em editores (layout/automatização/lançamento) | Requerem interacção específica em campos; não automatizados nesta ronda. |
| Diálogos de import/export e erro de importação | Não exercitados (requerem diálogo de ficheiro e selecção). |
| Estados vazios/filtros adicionais (favoritos, etiquetas, arquivados em todas as combinações) | Apenas pesquisa sem resultados capturada; outros estados não todos capturados individualmente. |

## Revisão complementar da Fase 13 (2026-12-01)

Esta revisão acrescenta ao worktree os estados de Contextos/Overview, navegação com páginas
preservadas, tema herdado pelo shell, controlos de reordenação da sequência e testes. A execução
abaixo distingue o CI do commit de base da árvore modificada nesta sessão.

### Verificações locais desta revisão

- O host é Windows; a validação Linux foi executada num container Docker `archlinux:base`, com
  Qt 6.12.1 e KDE Frameworks 6.32.0. O container não fornece uma sessão Plasma/KWin.
- `cmake --preset dev` e `cmake --build --preset dev --parallel 4` passaram. O CTest desta revisão
  passou **24/24** (`Total Test time = 44.93 sec`), incluindo `qml-navigation` e `qml-contexts-page`.
- `clang-format --dry-run --Werror` nos ficheiros C++ alterados e `git diff --check` passaram.
- `clang-tidy` focado nos seis ficheiros C++ alterados terminou com exit 0, 0 erros e 378 ocorrências
  de avisos; o `compile_commands.json` repete alguns ficheiros para diferentes alvos de teste. A
  varredura global do CI foi interrompida por lentidão no bind mount Windows. `clazy` não está
  instalado no container.
- `qmllint` recursivo terminou com exit 0, 0 erros e 1.069 avisos usando o módulo gerado no caminho
  de importação (`-I build/dev/bin`). O workflow CI foi actualizado para resolver esse módulo; os
  avisos restantes incluem acessos não qualificados a context properties injectadas pela aplicação.
- `linux-context` arrancou durante 10 s com `QT_QPA_PLATFORM=offscreen` e backend software; o timeout
  foi o esperado e o log não conteve erros de carregamento QML, `TypeError` ou `ReferenceError`.
  Esta sonda headless não substitui uma sessão gráfica.
- AppStream, desktop-file (cópia temporária com CRLF normalizado), JSON/YAML, `msgfmt` e manifests
  de plugins foram validados. `msgfmt` reportou quatro avisos de cabeçalho predefinido do `.pot`.
- `cmake --preset release` e `cmake --build --preset release --parallel 4` passaram; CTest passou
  **24/24** (`Total Test time = 43.67 sec`).
- Plasma Wayland/KWin real, matriz visual completa, foco/teclado em runtime e capturas pós-correcção
  continuam **`unverified`**: o container de build não tem compositor nem display KDE. As capturas
  existentes são históricas e não demonstram o tema pós-correcção.

### CI do commit de base

Run [46533599275](https://github.com/NyaPuma/linux-context/actions/runs/46533599275), no HEAD antes
das alterações desta revisão: configuração e build `dev` passaram; CTest teve **22/23** casos
aprovados. Falhou `automation-triggers`, caso `timerRebuildReplacesOldTimers`, em
`tests/tst_automation_triggers.cpp:561`: o limite de eventos esperava no máximo 2 e observou 3 sob
carga. O resto da matriz (incluindo Release) foi ignorado pelo workflow após a falha. O teste foi
alterado nesta revisão para verificar a destruição do timer substituído e um único timer activo,
sem depender da janela temporal de emissão.

### CI da árvore final (2026-12-01)

A revisão foi integrada em `a323c46` («feat: consolidate phase 13 UX»). A run
[46671772337](https://github.com/NyaPuma/linux-context/actions/runs/46671772337) nesse commit
terminou `success` com **19/19** passos: configure/build/test `dev` (**100% tests passed out of 24**,
`Total Test time (real) = 23.47 sec`), configure/build/test `release` (**24/24**, `23.18 sec`),
format check, clang-tidy, metadados de empacotamento, QML lint e manifests de plugins
(2026-12-01T14:49Z → 15:19Z). A run `46533599275` descrita acima é a do merge `0badec1`, anterior
às alterações desta revisão.

### Testes acrescentados nesta revisão

- `tst_workspace_list_model`: contagem que inclui arquivados/ignora filtros e favoritos
  independentes da pesquisa, respeitando a visibilidade de arquivados; identidade/metadados continuam
  disponíveis mesmo quando pesquisa e arquivo removem uma linha da lista filtrada.
- `qml-contexts-page`: contexto só arquivado, limpar filtros, favoritos no Overview sob pesquisa
  sem resultados, estados vazios exclusivos, largura estreita e erro real do modelo.
- `qml-navigation`: `NavigationStackController` partilhado com a aplicação; testa voltar ao mesmo
  editor com rascunho não guardado, saltar rota de contexto removida, preservar a selecção durante
  pesquisa/arquivo e reiniciar a pilha quando o contexto é removido; verifica os tokens de tema em
  `System`, `Light` e `Dark` e a sincronização em runtime do controlo de tema das Preferências.
  Estes casos QuickTest validam o modelo e as ligações QML em modo offscreen; não substituem a
  inspecção visual em Plasma Wayland.
- `qml-layout-editor`: caso novo para instanciar o cartão extraído de regra do utilizador, verificar
  o nome acessível do controlo e remover a regra pela acção do componente.
- `timerRebuildReplacesOldTimers`: troca a asserção de contagem temporizada por verificações
  determinísticas de ciclo de vida do `QTimer`.

Os resultados acima foram recolhidos depois de compilar e executar esta árvore modificada no container.
Continuam sem evidência de sessão Plasma Wayland real, conforme a classificação `unverified` acima.

### Ajuste final de responsividade e diálogo (2026-12-01)

A barra de pesquisa e o filtro de etiquetas da página **Contextos** passaram a usar larguras
proporcionais ao conteúdo disponível quando há espaço suficiente e larguras integrais em janelas
estreitas. O teste QuickTest `qml-navigation` passou após validar os itens injectados no menu de
acções rápidas e abrir/remover o contexto por invocações reais do diálogo. O teste foi executado
no container Arch com Qt 6.12.1: **1/1**, `100% tests passed`.

## Phase 14 — Sway backend (POC-gated, A1/B1/C1, 2026-12-02)

Alterações de código C++/testes nas Tasks 1-6; Task 7 é documentação/evidência. Graus de evidência
ADR-0007 mantidos: servidor IPC falso é `unit-tested`, **não** prova de compositor real.

### Comandos executados (Task 7, docs-only)

```bash
git diff --check
ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure
```

Resultados reais nesta árvore:

```text
ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure
Test project /home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend/build/dev
    Start  6: activation-service
1/4 Test  #6: activation-service ...............   Passed    0.79 sec
    Start  7: window-protocol
2/4 Test  #7: window-protocol ..................   Passed    0.73 sec
    Start 13: compositor-backends
3/4 Test #13: compositor-backends ..............   Passed    0.01 sec
    Start 21: sway-backend
4/4 Test #21: sway-backend .....................   Passed    9.34 sec

100% tests passed out of 4
Total Test time (real) =  10.87 sec
```

`git diff --check`: limpo após as edições de documentação (verificado antes do commit desta task).

### Cobertura Phase 14 (unit-tested, IPC falso)

- Parsing Sway fail-closed: geometria/numéricos finitos, `qRound`, limites, sem truncamento
  silencioso; outputs/workspaces/workspace num validados.
- Identidade B1: `app_id` primário; XWayland via `window_properties.class/instance`; transientes/
  sinais insuficientes excluídos; `con_id`/PID apenas sessão.
- `SwayCommandBuilder`: `RUN_COMMAND` tipado, allowlist de nomes, limites de geometria, sem shell/
  payload arbitrário; overloads com inventário pré-validado.
- C1 POC-gated: captura/restauro `Unsupported` sem POC; com seam de teste, preflight tudo-ou-nada
  antes do primeiro `RUN_COMMAND`; falha após envio reportada como parcial, sem rollback.
- A1 policy: `CompositorBackends` mantém Sway sem capacidades anunciadas; `ActivationService`
  intersecciona com policy; `main.cpp` selecciona `SwayBackend` para `Compositor::Sway`.

### Limitações / não verificado

- **Sem sessão Sway real nesta máquina**: `SWAYSOCK` ausente, `sway`/`swaymsg` não instalados
  (`docs/evidence/phase14-sway-environment.md`). Comportamento de compositor Sway real, versão
  Sway, semântica real de `RUN_COMMAND`, XWayland/Wayland real, topologia dinâmica e escala mista
  permanecem `unverified`.
- **Produção não anunciada**: A1 mantém capacidades Sway vazias; nenhum suporte Sway completo é
  reivindicado.
- Fake IPC valida protocolo/contratos implementados; não substitui POC em sessão real.

## Phase 15 — Hyprland backend (POC-gated, A1/B1/C1, 2026-12-03)

Alterações de código C++/testes nas Tasks 1-7; Task 8 é documentação/evidência e follow-up
explícito da persistência de identidade de sessão. Graus de evidência ADR-0007 mantidos: servidor
IPC falso é `unit-tested`, **não** prova de compositor real.

### Comandos executados (Task 8)

```bash
ctest --preset dev -R "activation-service|hyprland-backend|compositor-backends" --output-on-failure
ctest --preset dev --output-on-failure
git diff --check
```

Resultados reais nesta árvore:

```text
ctest --preset dev -R "activation-service|hyprland-backend|compositor-backends" --output-on-failure
Test project /home/puma/.local/share/opencode/worktree/c6eb2c/phase15-hyprland-backend/build/dev
    Start  6: activation-service
1/3 Test  #6: activation-service ...............   Passed    0.68 sec
    Start 13: compositor-backends
2/3 Test #13: compositor-backends ..............   Passed    0.06 sec
    Start 22: hyprland-backend
3/3 Test #22: hyprland-backend .................   Passed   14.13 sec

100% tests passed out of 3

Total Test time (real) =  14.88 sec
```

```text
ctest --preset dev --output-on-failure
...
100% tests passed out of 26

Total Test time (real) =  48.90 sec
```

### Cobertura Phase 15 (unit-tested, IPC falso)

- Transporte seguro: `.socket.sock` apenas (nunca `.socket2.sock`), um comando por ligação, timeout 1500 ms, payload 4 MiB, 2000 itens, texto 4096, path 4096, assinatura 1..128 `[A-Za-z0-9_.-]`.
- Parsing fail-closed e identidade B1: validação de campos/numéricos/geométricos; `address`, PID, índice de monitor e outros ids temporários nunca persistidos como identidade estável.
- `HyprlandCommandBuilder` tipado: apenas `dispatch hl.dsp.window.move/resize` com `address:0x...`, `relative=false`, e movimentos para monitor/workspace nomeado; allowlist de nomes `[A-Za-z0-9_.:-]`; sem shell/`exec_cmd`/`exec_raw`/`keyword`/Lua arbitrário.
- Dispatch com resposta `ok`/erro validada; versão mínima documentada >= 0.57.0 para escrita, abaixo disso `Unsupported`.
- Captura POC-gated com `setWritePocEnabledForTests(bool)`; produção `Unsupported`.
- Restauro C1: preflight completo, zero comandos na falha, falha parcial honesta sem rollback.
- A1 policy: `CompositorBackends::capabilities(Hyprland)` vazio; `main.cpp` selecciona `HyprlandBackend` sem promover capacidades; KWin/Sway intactos.

### Follow-up Task 5 (persistência de identidade de sessão)

- `ActivationService::captureWorkspaceLayout()` deixou de persistir `windowId`/`legacyWindowId` de sessão quando existem sinais estáveis, ou quando o id é volátil (`0x...`).
- Regras legacy-only sem sinais estáveis e com id de sessão não volátil mantêm o comportamento anterior.
- Dados legados já persistidos podem ainda conter ids de sessão; são tratados como pistas de sessão, não identidade estável. O backfill de leitura (`legacyWindowId` a partir de `windowId`) mantém-se por compatibilidade.
- Teste ajustado: `tst_activation_service` (`restoreAfterOriginalWindowClosed`) verifica que ids de sessão não são persistidos quando há sinais estáveis.

### Limitações / não verificado

- **Sem sessão Hyprland real nesta máquina**: `HYPRLAND_INSTANCE_SIGNATURE` ausente, `hyprland`/`hyprctl` não instalados (`docs/evidence/phase15-hyprland-backend.md`). Comportamento de compositor Hyprland real, versão/protocolo real, `hl.dsp.*` real, outputs/workspaces reais, XWayland/Wayland real, topologia dinâmica e escala mista permanecem `unverified`.
- **Produção não anunciada**: A1 mantém capacidades Hyprland vazias; nenhum suporte Hyprland completo é reivindicado.
- Sem serial de monitor fiável; `serialNumber` vazio. Nomes de monitor/workspace com espaços rejeitados pela allowlist.
- Fake IPC valida protocolo/contratos implementados; não substitui POC em sessão real.

Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`.

## Fase 16 — Topologia multi-monitor completa (2026-12-03)

### Ambiente observado

- Host: CachyOS, KDE Plasma Wayland, `XDG_SESSION_TYPE=wayland`.
- Inventário de ecrãs observado por `kscreen-doctor -o`: 1 saída física `eDP-1` (f48497ae-eb34-487f-90cf-8dfc89b38f43), `1920x1080@60.05`, escala 1, prioridade 1. **Sem segundo monitor físico** neste host.

### Verificação automatizada (unit-tested)

- `cmake --build --preset dev && ctest --preset dev --output-on-failure` → **26/26 PASS**.
- `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure` → **26/26 PASS**.
- `clang-format --dry-run --Werror` nos C++ alterados na branch → limpo.
- `git diff --check` → limpo.
- `node --check src/infrastructure/kwin/script/contents/code/main.js` → OK.
- `qmllint` (`/usr/lib/qt6/bin/qmllint -I build/dev/bin src/qml/components/LayoutProfileCard.qml src/qml/pages/LayoutEditor.qml`) → sem erros; avisos pré-existentes de acesso não qualificado/sugestão `i18n`.

### Cobertura Phase 16 (unit-tested)

- Protocolo KWin v3 atómico (`org.linuxcontext.kwin.v3`), `DisplayInfo` com origem lógica, rejeição de versões anteriores.
- `DisplaySnapshot`/`LayoutProfile.displays`, normalização legada sem origem inventada.
- Migração SQLite 8 (`layout_profiles.displays`), conversão transaccional de linhas legadas, round-trip repo, persistência transaccional de captura.
- Schema JSON 5 (import 1–5, rejeita 6+), exact keys, fail-closed, normalização legado sem `displays`.
- `LayoutCompatibility`: topologia exacta, serial autoritário sem fallback por nome quando há serial, 1-para-1, ambiguidade/duplicados, resolução/escala por monitor, razões accionáveis, zero-movimentos por contrato dos chamadores.
- Captura: inventário A/B consistente, todos os monitores activos, monitor sem janelas incluído, falha sem persistência parcial, recaptura por chave de topologia determinística.
- Restauro: delta de origem lógica só com origem conhecida em ambos os lados; legado sem delta; extra/missing/resolução/escala/ambíguo => zero movimentos; selecção automática segura; revalidação manual; fallback legado `window_layouts`.
- UI: todos os monitores, legado, identity-by-name-only, compatibilidade com razões, restauro desactivado quando incompatível/desconhecido, refresh assíncrono com guarda de stale request.

### Limitações / não verificado

- **Multi-monitor físico `unverified`**: só 1 saída física (`eDP-1`) neste host. Cenários de 2+ monitores físicos, escala mista, `outputSerial` não vazio em hardware real e topologia dinâmica/desconexão real não foram exercitados.
- **KWin virtual** não usado como prova de hardware físico.
- Sway/Hyprland permanecem POC-gated sem capacidades anunciadas (A1) — nenhuma promoção.

## Fase 17 / 17.1 — Identidade alternativa de janelas (2026-12-03 / 2026-12-04)

### Verificação automatizada (unit-tested)

- `cmake --build --preset dev && ctest --preset dev --output-on-failure` → **26/26 PASS**.
- `cmake --preset release && ctest --preset release --output-on-failure` → **26/26 PASS**.
- `clang-format -i` nos C++ alterados; `git diff --check` limpo.
- `clang-tidy -p build/dev` nos src alterados: **inconclusivo por tooling** (`-mno-direct-extern-access` no compile_commands; GCC flag desconhecida pelo clang-tidy neste ambiente). Sem erro de compilação.

### Cobertura

- `tst_window_matcher`: fallback `resourceClass` nos dois sentidos (selector/janela sem `desktopFileName`), ambos sem `desktopFileName`, mesmo `desktopFileName`, conflito com `desktopFileName` diferentes, `resourceClass` vazia/diferente, classe isolada nunca `High`, `appPresent` sem falso `missing-application`, ambiguidade fail-closed. Regras do utilizador: promoção com identidade válida, bloqueio por conflito `desktopFileName`, identidade contraditória, dois candidatos, desactivada/incompleta, não referenciada, precedência `legacyWindowId`. Grafo global: candidato conflitante não entra no grafo Exact/High.
- `tst_activation_service`: restauro com selector sem `desktopFileName` e janela nova com `resourceClass`+sinal forte (ID/PID diferentes, `desktopFileName` vazio) restaura após atribuição forte e inequívoca; conflito `desktopFileName` nunca move, mesmo com `UserMatchRule` coincidente; diagnóstico `Aplicação em falta` por `resourceClass`.
- `tst_window_startup_tracker`: janela tardia sem `desktopFileName` resolvida por `resourceClass`, ambiguidade de identidade alternativa fail-closed, conflito `desktopFileName` não resolve, cancelamento/timeout preservados.

### Não verificado

- **KWin Wayland real com janela GTK/XWayland sem `desktopFileName` utilizável**: `unverified`. Nesta sessão não foi identificada/automatizada janela adequada sem instalar aplicações ou alterar o sistema. O script KWin já expõe `desktopFileName/resourceClass/resourceName/windowRole`.
- CI remota não executada nesta iteração (validação local dev+release verde).
