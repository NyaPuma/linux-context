# Desktop Integration 0.1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

> Sincronização 2026-11-29: os 45 passos abaixo foram marcados `[x]` com base nos commits
> `e8e2268..e784944` (trabalho concluído); o conteúdo histórico não foi alterado.

**Goal:** Validar e endurecer as integrações reais da Fase 10 — multi-saída KWin, gatilhos automáticos, atalhos globais, QML/a11y, CI e evidência — sem expandir funcionalidades.

**Architecture:** As correções ficam nas camadas existentes (motor/gatilhos, `GlobalShortcutManager`, repositórios, modelo QML); a validação real usa sessões KWin isoladas (virtual de duas saídas e live de um ecrã) com dados/config isolados e marcadores determinísticos. Nenhuma lógica de negócio passa para QML e nenhum adaptador de outro compositor é activado.

**Tech Stack:** C++20, Qt 6.12, KF6, Kirigami, SQLite, KWin Script/D-Bus, CMake/Ninja presets `dev`/`release`, CTest/Qt Test, Qt Quick Test, qmllint, clang-format/tidy, `kwin_wayland --virtual --output-count 2`, `kwin-mcp` em sessão live/virtual.

**Spec:** `docs/superpowers/specs/2026-11-29-desktop-integration-design.md`

## Global Constraints

- Não publicar, taggear, assinar, mudar identidade (`Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org`) ou versão (`0.1.0` technical preview).
- Não activar GNOME/Sway/Hyprland em produção; não adicionar plugins nativos, root, rede, telemetria, contas ou shell arbitrário.
- Não promover `Weak`/`Probable`; restauro permanece tudo-ou-nada e fail-closed; não inventar informação de ecrã.
- Preservar os quatro níveis de evidência: `unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`. KWin virtual nunca é prova de monitor físico.
- `SessionStart` = arranque da aplicação Linux Context, nunca login do sistema; não mudar esta semântica.
- Não alterar janelas, atalhos ou configuração reais do utilizador; usar XDG_DATA_HOME/XDG_CONFIG_HOME isolados e PIDs próprios.
- Depois de cada tarefa: `cmake --build --preset dev`, `ctest --preset dev`, clang-format nos C++ alterados, qmllint no QML alterado; commit independente.
- Baseline local: `e8e2268`, Debug 21/21, Release 21/21; CI `46283717225` 19/19 sucesso.

## Review Focus

1. **Recusa consome cooldown:** uma execução recusada por consentimento/desactivada não pode bloquear uma nova tentativa legítima por 5 s — teste com cooldown não nulo na Task 1.
2. **Atalho alterado externamente:** sequência igual à cache mas removida no KGlobalAccel não pode ser aceite — teste com seam na Task 2.
3. **ID de outro workspace:** `saveProfile`/`saveUserRule`/`saveAutomation` não podem apagar registos de outro contexto — teste de isolamento na Task 3.
4. **Referência `userRuleId` partida:** um ID inexistente não pode ser gravado silenciosamente — teste de rejeição na Task 3.
5. **Inventário multi-saída:** ordem não pode tornar-se identidade quando há nomes/seriais; output em falta/incompleto não pode gerar informação inventada — teste C++ e sessão virtual na Tasks 4 e 6.
6. **Temas:** fundo escuro com texto escuro no tema `Light` não pode ser dado como corrigido sem reprodução — matriz e capturas na Task 9.

---

### Task 1: Cooldown de execuções recusadas

**Files:**
- Modify: `src/application/automation_engine.cpp` (`run`, `refuseRun`, `createPending` chamadas)
- Test: `tests/tst_automation_engine.cpp`

**Interfaces:**
- Consumes: `AutomationEngine::createPending(..., bool countAsStart)`, `canStart()`, `m_lastStartByKey`.
- Produces: recusas por `enabled == false` ou consentimento ausente não registam `m_lastStartByKey`; execuções iniciadas continuam a registar.

- [x] **Step 1: Teste falhante** — slot `refusedRunDoesNotConsumeCooldown()`: com `engine.setCooldownMs(5000)` (default), gravar automatização manual consentida, correr uma vez e esperar `Completed`; depois gravar uma versão desactivada e correr, esperar `Refused`; reactivar e correr de novo **sem esperar 5 s**; verificar que a terceira execução não é recusada por cooldown (`status != Refused`, log não contém «cooldown») e que `launcher.targets` tem a nova acção.
- [x] **Step 2: Verificar RED** — `cmake --build --preset dev && ctest --preset dev -R automation-engine --output-on-failure`; esperado: terceira execução recusada.
- [x] **Step 3: Corrigir** — em `run()`, só passar `countAsStart=true` a `createPending()` depois de passes `canStart()` e das verificações de `enabled`/consentimento; `refuseRun()` continua a criar um run `Refused` mas sem marcar início. Manter mensagens em português.
- [x] **Step 4: Verificar GREEN** — `cmake --build --preset dev && ctest --preset dev -R automation-engine --output-on-failure`, depois `ctest --preset dev`.
- [x] **Step 5: Commit** — `git add src/application/automation_engine.cpp tests/tst_automation_engine.cpp && git commit -m "fix: do not consume cooldown on refused runs"`.

### Task 2: Cache de atalho global obsoleto

**Files:**
- Modify: `src/application/global_shortcut_manager.cpp:90-94` (`setShortcut`)
- Test: `tests/tst_global_shortcuts.cpp`

**Interfaces:**
- Consumes: `isGlobalShortcutAvailable()`, `registerShortcut()`, `storedShortcut()`, `m_sequences`, seam de teste para conflito externo existente.
- Produces: `setShortcut()` nunca aceita apenas por igualdade com `m_sequences`; voltar a validar disponibilidade e read-back.

- [x] **Step 1: Teste falhante** — slot `cachedSequenceStillRequiresKGlobalAccelValidation()`: usar a seam existente de conflito externo para fazer `isGlobalShortcutAvailable()`/devolução de `storedShortcut()` falhar **depois** de a sequência já estar em `m_sequences`; chamar `setShortcut(workspaceId, sequênciaIdêntica)`; verificar `false` e mensagem de erro em português.
- [x] **Step 2: Verificar RED** — `cmake --build --preset dev && ctest --preset dev -R global-shortcuts --output-on-failure`.
- [x] **Step 3: Corrigir** — remover o early-return de `m_sequences.value(workspaceId) == normalized`; manter a verificação de duplicado interno, mas reaplicar `isGlobalShortcutAvailable()` e o read-back antes de actualizar `m_sequences` e emitir sinais.
- [x] **Step 4: Verificar GREEN e idempotência** — o teste existente de mesma sequência continua a passar quando o KGlobalAccel confirma a posse; correr `ctest --preset dev -R global-shortcuts`, depois a suíte completa.
- [x] **Step 5: Commit** — `git add src/application/global_shortcut_manager.cpp tests/tst_global_shortcuts.cpp && git commit -m "fix: revalidate cached global shortcut with KGlobalAccel"`.

### Task 3: Escopo de workspace e validação de `userRuleId`

**Files:**
- Modify: `src/infrastructure/workspace_repository.cpp` (`saveProfile`, `saveUserRule`, `saveAutomation`)
- Modify: `src/presentation/workspace_list_model.cpp` (`saveLayoutDraft`)
- Test: `tests/tst_workspace_repository.cpp`, `tests/tst_workspace_list_model.cpp`

**Interfaces:**
- Consumes: `resolvedRecordId()`, `LayoutProfile::rules[].selector.userRuleId`, `UserMatchRule::id`, `WorkspaceRepository::userRules()`.
- Produces: `DELETE` por `id AND workspace_id` nos três métodos de escrita; `saveLayoutDraft()` rejeita ID de regra de utilizador que não exista no workspace.

- [x] **Step 1: Testes falhantes** — (a) em `tst_workspace_repository.cpp`, slot `saveMethodsDoNotOverwriteAnotherWorkspace()`: criar dois workspaces, gravar perfis/regras/automatizações no primeiro, chamar `saveProfile`/`saveUserRule`/`saveAutomation` com os IDs do primeiro e `workspaceId` do segundo; verificar que o primeiro mantém os registos; (b) em `tst_workspace_list_model.cpp`, slot `saveLayoutDraftRejectsDanglingUserRuleId()`: gravar rascunho com selector `userRuleId` inexistente; verificar `false` e erro em português, e que nenhum perfil foi gravado.
- [x] **Step 2: Verificar RED** — `cmake --build --preset dev && ctest --preset dev -R 'workspace-repository|workspace-list-model' --output-on-failure`.
- [x] **Step 3: Implementar** — limitar os `DELETE` por `id` e `workspace_id` (o workspace é o da entidade); em `saveLayoutDraft()`, depois de resolver IDs e antes da escrita, reunir os IDs de `draftRules` e rejeitar qualquer `selector.userRuleId` não vazio que não pertença a esse conjunto. Não alterar `validateLayoutDraft()` (forma apenas).
- [x] **Step 4: Verificar GREEN** — `cmake --build --preset dev && ctest --preset dev -R 'workspace-repository|workspace-list-model' --output-on-failure`, depois suíte completa.
- [x] **Step 5: Commit** — `git add src/infrastructure/workspace_repository.cpp src/presentation/workspace_list_model.cpp tests/tst_workspace_repository.cpp tests/tst_workspace_list_model.cpp && git commit -m "fix: scope repository writes and validate user rule ids"`.

### Task 4: Cobertura de teste multi-saída e harness JS

**Files:**
- Modify: `tests/CMakeLists.txt`
- Modify: `tests/tst_window_protocol.cpp`
- Create (se necessário): test helper C++ para invocar `KWinWindowBackend::listDisplays()` em sessão real
- Test: `ctest`, harness `tests/js/kwin-restore-atomicity.cjs`

**Interfaces:**
- Consumes: `KWinWindowBackend::listDisplays()`, protocolo `org.linuxcontext.kwin.v2`, `DisplayInfo`.
- Produces: teste CTest para `listDisplays()` real (com skip se não houver compositor) e registo do harness JS de atomicidade.

- [x] **Step 1: Adicionar slots** em `tests/tst_window_protocol.cpp`: (a) `liveListDisplaysReturnsNonInventedInventory()` — se `KWinWindowBackend` estiver `Supported`, chamar `listDisplays()` e verificar que cada item tem nome não vazio, `width > 0`, `height > 0`, `scale > 0` e `desktopCount > 0`, e que o número de itens corresponde ao inventário do compositor quando disponível; caso contrário `QSKIP` com motivo; (b) `displayInventoryRejectsPartialEntries()` — JSON com uma saída inválida no meio de duas válidas deve devolver inventário vazio/falha, nunca inventar a saída missing.
- [x] **Step 2: Verificar** — `cmake --build --preset dev && ctest --preset dev -R window-protocol --output-on-failure`; o teste live deve omitir-se em CI sem compositor e passar em sessão KWin.
- [x] **Step 3: Registar harness JS** — com `find_program(NODE_EXECUTABLE node)` em `tests/CMakeLists.txt`, adicionar `add_test(NAME kwin-js-restore-atomicity COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/js/kwin-restore-atomicity.cjs)` apenas se encontrado; verificar `ctest -N | grep kwin-js`. Em CI sem Node, o teste não é registado e isso é documentado.
- [x] **Step 4: Verificar suíte** — `ctest --preset dev` com nova contagem; registrar o número exacto de testes.
- [x] **Step 5: Commit** — `git add tests/CMakeLists.txt tests/tst_window_protocol.cpp && git commit -m "test: cover real display inventory and JS restore atomicity"`.

### Task 5: Ambiente KWin virtual de duas saídas e `listDisplays`

**Files:**
- Create: `docs/evidence/p10-two-output-kwin-virtual.md`
- Modify: `docs/INTEGRATION_PROCEDURE.md`, `docs/TESTING.md`, `docs/capability-matrix.md`

**Interfaces:**
- Consumes: `kwin_wayland --virtual --output-count 2`, `dbus-run-session`, `wayland-info`, protocolo v2.
- Produces: procedimento reproduzível e evidência `virtual` de `listDisplays()` com duas saídas; nunca `actual compositor verification`.

- [x] **Step 1: Construir ambiente** — criar script/comandos documentados: `dbus-run-session -- env XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime XDG_CONFIG_HOME=/tmp/opencode/p10-config kwin_wayland --virtual --output-count 2 --socket p10-kwin`; confirmar com `wayland-info` que existem duas saídas e registar nomes/resoluções/scales. Não matar nem mover janelas do utilizador.
- [x] **Step 2: Executar `listDisplays()`** — ligar a app ao compositor virtual com dados isolados, invocar `listDisplays()` e gravar a resposta crua; verificar duas entradas, nomes estáveis na sessão, valores numéricos válidos, nenhuma informação inventada e que a ordem do array não é usada como identidade quando os nomes existem.
- [x] **Step 3: Classificar evidência** — escrever `docs/evidence/p10-two-output-kwin-virtual.md` com data, comandos, saídas, PIDs e rótulo `virtual`; atualizar `INTEGRATION_PROCEDURE.md`, `TESTING.md` e `capability-matrix.md` sem promover a `actual compositor verification`.
- [x] **Step 4: Commit** — `git add docs/evidence docs/INTEGRATION_PROCEDURE.md docs/TESTING.md docs/capability-matrix.md && git commit -m "docs: reproduce two-output virtual KWin display inventory"`.

### Task 6: Restauro de perfil multi-saída e negativos

**Files:**
- Modify: `docs/evidence/p10-two-output-kwin-virtual.md`, `docs/TESTING.md`, `docs/capability-matrix.md`
- Possibly modify: `src/application/activation_service.cpp`, `src/application/layout_compatibility.cpp`, `src/infrastructure/kwin/script/contents/code/main.js` + testes correspondentes, **apenas se** a execução real mostrar defeito.

**Interfaces:**
- Consumes: perfis gravados no workspace, `restoreWorkspaceLayout()` e `restoreWorkspaceLayoutForProfile()`, `LayoutCompatibility::check()`.
- Produces: evidência real (virtual) de restauro multi-saída auto e por ID; correcção mínima se a identidade do perfil multi-saída estiver errada.

- [x] **Step 1: Cenário real** — no compositor virtual de duas saídas, criar contexto com duas janelas de teste, uma em cada saída; capturar e gravar perfil; fechar **apenas** essas janelas; relançar, obter novos IDs/PIDs; restaurar por selecção automática e depois por ID; registar geometria e saída antes/depois.
- [x] **Step 2: Negativos** — exercir output em falta, resolução/escala incompatíveis, ordem trocada, selector ausente e ambíguo; verificar falha fechada e tudo-ou-nada; confirmar que `Weak`/`Probable` nunca movem janelas.
- [x] **Step 3: Decidir correcção** — se o perfil multi-saída for atribuído a uma única saída (identidade do primeiro `rule`) e isso impedir restauro correcto, aplicar a correcção mínima em `LayoutCompatibility`/`activation_service` para considerar todas as identidades presentes nas regras, com teste de regressão; se não se reproduzir, não alterar código.
- [x] **Step 4: Classificar e documentar** — actualizar `TESTING.md`, `capability-matrix.md` e `ROADMAP.md` com `virtual` para duas saídas; ecrã físico continua `unverified` para multi-saída; capturas e logs em `docs/evidence/`.
- [x] **Step 5: Commit** — `git add docs && git commit -m "docs: validate virtual multi-output profile restore"`.

### Task 7: Gatilhos automáticos em execução real

**Files:**
- Create: `docs/evidence/p10-automation-triggers.md`
- Modify: `docs/TESTING.md`, `docs/USER_GUIDE.md`
- Possibly modify: `src/application/automation_trigger_dispatcher.cpp` + `tests/tst_automation_triggers.cpp` **apenas se** um defeito real for reproduzido.

**Interfaces:**
- Consumes: `registerTriggers(true/false)`, `AutomationEngine::history()`, base SQLite isolada.
- Produces: evidência real de SessionStart/FileAppeared/Timer e comportamento de consentimento/dedupe/cooldown.

- [x] **Step 1: SessionStart** — com perfil isolado, gravar automatização activada com consentimento e acção `delay`, fechar a app normalmente, relançar e verificar no histórico SQLite exactamente uma execução `Completed`; abrir uma segunda instância e verificar que não dispara de novo; editar e salvar outra automatização (`registerTriggers(false)`) e confirmar ausência de novo disparo.
- [x] **Step 2: FileAppeared** — criar ficheiro vigiado, verificar uma execução; gerar notificações repetidas e verificar ausência de duplicados; apagar e recriar e verificar novo disparo; pré-criar ficheiro antes de registar e verificar que não dispara; testar pasta-mãe em falta, symlink e revogação de consentimento em execução; desligar dispatcher com watcher activo.
- [x] **Step 3: Timer** — com intervalo mínimo real (60 s), verificar execução periódica, re-registo sem acumulação, cooldown/reentrância e revogação; desligar limpamente.
- [x] **Step 4: Classificar** — escrever `docs/evidence/p10-automation-triggers.md` com comandos, horários, IDs de runs e resultados; marcar cada gatilho como `actual compositor verification` ou `unit-tested`; corrigir qualquer defeito real com teste de regressão e commit separado dentro desta tarefa.
- [x] **Step 5: Commit** — `git add docs && git commit -m "docs: record real automation trigger execution"`.

### Task 8: Atalhos globais reais e activação segura

**Files:**
- Create: `docs/evidence/p10t8-global-shortcuts.md`
- Modify: `docs/TESTING.md`, `docs/capability-matrix.md`
- Possibly modify: `src/application/global_shortcut_manager.cpp` if a real defect is observed.

**Interfaces:**
- Consumes: `GlobalShortcutManager::setShortcut()`, `KGlobalAccel`, D-Bus `invokeShortcut`, `settingsModel.confirmBeforeActivate`.
- Produces: evidência real de registo/conflito/idempotência/limpeza e confirmação na activação por atalho.

- [x] **Step 1: Registo e conflito** — em `dbus-run-session` com `kglobalacceld` isolado e sequência descartável, registar atalho de um workspace; tentar o mesmo atalho num segundo processo independente e verificar que não é silenciosamente roubado; verificar erro na app; repetir registo idêntico (idempotência) e duplicado entre workspaces; remover workspace e verificar limpeza.
- [x] **Step 2: Persistência e activação** — reiniciar a app com o mesmo config isolado e verificar que o atalho volta; disparar via D-Bus com `confirmBeforeActivate=true` e observar o diálogo de confirmação e o workspace correcto; verificar que um ID de workspace antigo não activa outro contexto.
- [x] **Step 3: Mudança externa** — tentar observar uma alteração feita por kcm enquanto a app corre; se não houver API fiável, documentar `unverified`/requer refresh ou restart. Não alterar atalhos reais do utilizador.
- [x] **Step 4: Documentar** — escrever `docs/evidence/p10t8-global-shortcuts.md` e actualizar `TESTING.md`/`capability-matrix.md`; nenhuma mudança de comportamento de confirmação.
- [x] **Step 5: Commit** — `git add docs && git commit -m "docs: record real KGlobalAccel integration"`.

### Task 9: Temas, AT-SPI e reconciliação documental final

**Files:**
- Modify: `src/qml/LayoutEditor.qml` (apenas `Accessible.description` nos botões de remoção, se ausente)
- Modify/README/docs: `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md`, `docs/INTEGRATION_PROCEDURE.md`, `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`, `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`, `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/superpowers/plans/2026-11-29-release-candidate.md`
- Test/evidence: `docs/evidence/p10-theme-a11y.md`, capturas em `docs/screenshots/`

**Interfaces:**
- Consumes: evidências das Tasks 1–8 e auditoria documental em `/tmp/opencode/p10-docs-audit.md`.
- Produces: matriz de temas honesta, cobertura AT-SPI das remoções, rastreio Fase 9 sincronizado, documentação coerente.

- [x] **Step 1: Matriz de temas** — em sessão live com `XDG_CONFIG_HOME` isolado, testar e capturar: BreezeLight + `System`, BreezeDark + `System`, uma preferência explícita clara/escura, e uma mudança em runtime; registar estilo `org.kde.desktop` (e `Fusion` só se disponível). Verificar TextField/SpinBox/ComboBox/botões/diálogos e estados vazio/povoado; não afirmar correcção do `Light` sem reprodução.
- [x] **Step 2: AT-SPI** — verificar nomes/descrições/estados/foco dos botões de remoção de perfil e regra, da confirmação/cancelamento e do foco após remoção; acrescentar `Accessible.description` aos botões de remoção se ausente; `qmllint src/qml/*.qml`.
- [x] **Step 3: QuickTest** — verificar se `Qt6::QuickTest` integra sem mudanças de produção; se integrar, adicionar um teste pequeno e estável de validação/remoção e registá-lo no CTest; se não integrar em tempo razoável, documentar o bloqueio com o comando tentado. Não usar pixel-diff.
- [x] **Step 4: Reconciliação** — marcar os 47 checkbox do plano Fase 9 com base nos commits existentes e acrescentar nota de sincronização; adicionar secção Task 8 ao `TESTING.md`; corrigir cabeçalho/afirmações `qmllint`, `README.md:191-193`, data do `INTEGRATION_PROCEDURE.md`, data do `RELEASE_NOTES.md`, «próxima fase Fase 6», contagens de casos e notas «superseded by ADR-0012» nos ADR antigos. Preservar a evidência histórica.
- [x] **Step 5: Verificar** — `cmake --build --preset dev`, `ctest --preset dev`, `cmake --build --preset release`, `ctest --preset release`, `git diff --check`, `qmllint`; confirmar CI remoto actualizado (`gh run view`), URL e contagens no relatório final.
- [x] **Step 6: Commit** — `git add README.md docs src/qml && git commit -m "docs: reconcile phase 10 evidence and tracking"`.

## Verificação final

1. Debug e Release: configure/build/ctest com contagens exactas.
2. clang-format nas linhas alteradas (`git clang-format --diff 87ead69 -- <ficheiros>`); `qmllint`; `clang-tidy` quando aplicável.
3. Revisão global do branch por subagente independente antes de qualquer merge.
4. Merge em `main` e push apenas após revisão limpa; sem tag, assinatura ou Release. Relatório final A–I com URL do GitHub Actions e classificações explícitas.
