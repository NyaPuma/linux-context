# Fase 3.1 — Restauro fiável de janelas — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Substituir a identidade volátil `windowId` por selectores persistentes com matching determinístico e espera limitada por janelas após arranque, sem sucesso simulado.

**Architecture:** Domínio puro (`WindowSelector`, `WindowMatcher`) → Application (`WindowStartupTracker`, `ActivationService`) → Ports (`WindowManagerBackend`) → Infrastructure (KWin v2 script + SQLite migração 4). QML apenas apresenta estado.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, SQLite, CMake/Ninja, Qt Test/CTest, KWin Scripting API 6.

**Spec:** `docs/superpowers/specs/2026-11-27-persistent-window-restoration-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS` (`Q_EMIT`, `Q_SIGNALS`, `Q_SLOTS`); QML sem lógica de negócio.
- Usar apenas propriedades documentadas da API KWin 6: `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`, `normalWindow`, `transient`, `pid`, `output.name`, `output.serialNumber`, `windowAdded`, `windowRemoved`.
- `internalId` e PID **nunca** podem ser a única chave persistida; `windowId` legado é apenas pista Exact na sessão corrente.
- Confiança: `None`/`Weak`/`Probable` não autorizam movimento; ambiguidade bloqueia tudo; restauro é tudo-ou-nada.
- Protocolo `org.linuxcontext.kwin.v2`, `kVersion = 2`; validação estrita nos dois sentidos; `PushState` separado de resultados.
- Export `schemaVersion: 2`; importação aceita 1 e 2 com migração; versões futuras rejeitadas com explicação.
- SQLite: migração 4 transaccional com rollback; preserve todos os dados antigos.
- Sem shell, sudo, root, telemetria, rede, plugins executados; D-Bus apenas na sessão local.
- `cmake --build --preset dev` + `ctest --preset dev`, build/release, clang-format, clang-tidy/clazy, validadores de metadados; sessão Plasma Wayland real para verificação visual.
- Worktree isolado; uma alteração por tarefa; TDD; documentação e roadmap apenas com evidência real.

## Review Focus

- Título dinâmico muda entre captura e restauro → usar `titleKey` como sinal `Probable`, nunca mover sozinho (Task 2).
- Duas janelas da mesma app com o mesmo `resourceClass` → ambiguidade detectada, nenhuma movida (Task 2).
- Janela esperada aparece tarde → tracker espera por eventos com timeout/cancel, sem bloquear GUI (Task 4).
- Monitor alvo desapareceu → `unavailable` com nome/serial, nenhuma janela movida (Tasks 3 e 6).
- Export antigo esquema 1 → migrate para selectores sem perder geometria (Task 5).

---

### Task 1: Modelo de identidade persistente

**Files:**
- Create `src/domain/window_identity.h`
- Modify `src/domain/ports/window_manager_backend.h`
- Test `tests/tst_window_identity.cpp`

**Interfaces:**
- Produces `struct WindowSelector {QString desktopFileName, resourceClass, resourceName, windowRole, normalizedTitle, titleKey, outputName, outputSerial, legacyWindowId, userRuleId; bool normalWindow=true; bool transient=false; int ordinal=-1;}` — `userRuleId` fica reservado para regras definidas pelo utilizador (sem lógica nesta fase).
- Produces `enum class MatchConfidence {None, Weak, Probable, High, Exact}`, `struct WindowMatch {int ruleIndex=-1; int windowIndex=-1; QString matchedWindowId; MatchConfidence confidence=MatchConfidence::None; QString reason;}` — `matchedWindowId` é atribuído após correspondência bem-sucedida (identidade de sessão, não persistida como chave), `QString normalizeTitle(const QString&)`.
- Consumes/extends `WindowInfo` with `desktopFileName, resourceClass, resourceName, windowRole, normalWindow=true, transient=false, pid=-1, outputName, outputSerial` (all with safe defaults).

- [ ] **Step 1:** Escrever `tst_window_identity.cpp`: `normalizeTitle` faz NFKC + casefold + trim + colapso de whitespace; `titleKey` obtém prefixo antes de `" — "` e `" - "`; selectores com `legacyWindowId` vazio não são inválidos.
- [ ] **Step 2:** Rodar o novo target (ainda sem código) e confirmar falha de compilação.
- [ ] **Step 3:** Implementar `window_identity.h` e alargar `WindowInfo` com os campos documentados e defaults.
- [ ] **Step 4:** Ligar o target em `tests/CMakeLists.txt`; build + ctest: todos os testes passam.
- [ ] **Step 5:** clang-format; commit `feat: persistent window identity model`.

### Task 2: Motor de correspondência determinístico

**Files:** Create `src/application/window_matcher.h/.cpp`; Test `tests/tst_window_matcher.cpp`.

**Interfaces:**
- Consumes `WindowSelector`, `WindowInfo`, `MatchConfidence`, `WindowMatch` (Task 1).
- Produces `namespace WindowMatcher { QList<WindowMatch> match(const QList<WindowSelector>& selectors, const QList<WindowInfo>& windows); }`.

- [ ] **Step 1:** Escrever testes cobrindo: (1) `legacyWindowId` igual → Exact; (2) `desktopFileName`+`windowRole`+classe → High; (3) título normalizado igual, par único → High; (4) `titleKey` igual com título diferente → Probable; (5) duas janelas com a mesma melhor pontuação → `None`/`Ambiguous`, nenhuma movida; (6) `transient`/`!normalWindow` excluídas; (7) ordinal em falta/duplicado não promove a High; (8) aplicação em falta → `None` com reason; (9) várias janelas da mesma app com papéis distintos → matches distintos determinísticos.
- [ ] **Step 2:** Rodar o teste e confirmar falha.
- [ ] **Step 3:** Implementar scoring puro com ordem: Exact → High → Probable → Weak; candidatos empatados no melhor nível produzem `None` com reason `ambiguous`; nunca usar PID como chave.
- [ ] **Step 4:** build + ctest: todos passam.
- [ ] **Step 5:** clang-format; commit `feat: deterministic window matching engine`.

### Task 3: Protocolo KWin v2 e eventos de ciclo de vida

**Files:** Modify `src/infrastructure/window_protocol.h/.cpp`, `src/infrastructure/kwin/kwin_window_backend.h/.cpp`, `src/infrastructure/kwin/script/contents/code/main.js`; Test `tests/tst_window_protocol.cpp`.

**Interfaces:**
- Consumes `WindowInfo` alargado; `WindowTarget`.
- Produces `WindowProtocol::kVersion = 2`, `kName = "org.linuxcontext.kwin.v2"`; `WindowTarget` com `outputName`/`outputSerial`; `WindowProtocolSession::windowEvents` signal com `(WindowInfo info, bool added)`; `PushState` roteado para eventos, não para `complete()`.

- [ ] **Step 1:** Escrever testes: serialização v2 de comandos/resultados com novos campos; v1 rejeitado; `PushState` com `windowAdded` emite `windowEvents` e **não** completa pedido pendente; `resultFromJson` com campos novos; limites de tamanho/caracteres mantidos.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar v2 no protocolo e no script: `snapshot()` inclui todas as propriedades documentadas; `windowAdded`/`windowRemoved` publicam `PushState`; `applyTargets` resolve monitor por `outputSerial`/`outputName` antes do índice e devolve `unavailable` quando o alvo não existe; nenhum comando externo.
- [ ] **Step 4:** build + ctest + `node --check` no script: tudo passa.
- [ ] **Step 5:** clang-format; commit `feat: KWin protocol v2 with lifecycle events`.

### Task 4: Acompanhamento de arranque

**Files:** Create `src/application/window_startup_tracker.h/.cpp`; Test `tests/tst_window_startup_tracker.cpp`; Modify `src/domain/ports/window_manager_backend.h`, `src/infrastructure/kwin/kwin_window_backend.cpp`.

**Interfaces:**
- Consumes `WindowManagerBackend` (com `virtual void subscribeWindowEvents(std::function<void(WindowInfo,bool)>) {}` por omissão), `WindowMatcher`.
- Produces `class WindowStartupTracker : QObject` com `start(const QList<WindowSelector>&, int timeoutMs=20000)`, `cancel()`, sinais `progress(int matched,int total)`, `finished(bool success, QString message, QList<WindowMatch> matches)`.

- [ ] **Step 1:** Escrever testes com backend falso: janela existe já (sucesso imediato), janela chega depois de delay (evento), timeout com reason, cancelamento sem callbacks tardios, progresso monotonicamente crescente, tudo-ou-nada quando falta um selector.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar tracker assíncrono com subscrição de eventos + `listWindows` inicial; sem sleeps na GUI; timeout central e cancelamento; expor matches apenas quando todos têm `High`/`Exact`.
- [ ] **Step 4:** build + ctest: todos passam.
- [ ] **Step 5:** clang-format; commit `feat: bounded startup tracking with cancellation`.

### Task 5: Persistência v4 e export esquema 2

**Files:** Modify `src/infrastructure/database.cpp`, `src/infrastructure/workspace_repository.cpp`, `src/application/workspace_serializer.cpp`, `tests/tst_schema_migrations.cpp`, `tests/tst_workspace_serializer.cpp`.

**Interfaces:**
- Consumes `WindowSelector`, `WindowLayout`, migrações v1-v3.
- Produces migração 4 (`identity_version` em `window_layouts`, reescrita segura de JSON antigo), export `schemaVersion: 2` com `selector` por janela, import v1/v2.

- [ ] **Step 1:** Escrever testes: BD v3 com layout antigo migra para v4 sem perda; rollback em falha; export v2 round-trip com selectores; import v1 antigo migrate; `schemaVersion: 3` rejeitado com mensagem accionável; `windowId` legado preservado.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar migração 4 transaccional e validação/serialização v2 simétrica.
- [ ] **Step 4:** build + ctest: todos passam.
- [ ] **Step 5:** clang-format; commit `feat: layout identity migration and export schema 2`.

### Task 6: Integração no ActivationService

**Files:** Modify `src/application/activation_service.h/.cpp`, `src/presentation/workspace_list_model.*` (apenas propriedade de progresso), `src/qml/Main.qml` (rótulo de progresso), `tests/tst_activation_service.cpp`.

**Interfaces:**
- Consumes `WindowStartupTracker`, `WindowMatcher`, migração 4, protocolo v2.
- Produces `layoutProgress` (QString) e restauro que aplica selectores, não apenas `windowId`.

- [ ] **Step 1:** Escrever os 14 casos de aceitação com backend falso/eventos simulados, incluindo: instância original ainda existe, app relançada, várias janelas, título dinâmico, ambiguidade, app/janela em falta, arranque tardio, cancelamento, monitor inexistente, import v1, migração, sucesso só se tudo correspondido.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar captura de selectores e restauro pelo tracker com progresso/cancelamento e resultado tudo-ou-nada; manter fallback legado seguro.
- [ ] **Step 4:** build + ctest; validar QML por qmlcache e sessão Wayland real, capturas claro/escuro e 100%/150%.
- [ ] **Step 5:** clang-format; commit `feat: reliable workspace window restoration`.

### Task 7: Documentação e verificação final

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`; Create `docs/decisions/ADR-0006-window-identity.md`.

- [ ] **Step 1:** Documentar identidade persistente, confiança, protocolo v2, esquema 2, migração 4 e limitações reais (multi-monitor por validar, transient/GTK/XWayland por validar).
- [ ] **Step 2:** Marcar apenas itens da Fase 3/4 com evidência real; não iniciar editor visual de layouts.
- [ ] **Step 3:** Rodar dev + release, ctest, clang-format/tidy/clazy, qmlcachegen, appstreamcli/desktop-file-validate; repetir teste real em Plasma Wayland e guardar capturas.
- [ ] **Step 4:** Revisão final de todo o branch e relatório com decisões, ficheiros, resultados, limitações e próxima fase recomendada.
