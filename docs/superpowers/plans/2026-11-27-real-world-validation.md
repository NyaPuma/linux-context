# Fase 3.2 — Validação real e endurecimento — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Validar a Fase 3.1 em uso Plasma Wayland real e corrigir os riscos de matching, instância única e segurança antes da Fase 4.

**Architecture:** Domínio (`WindowMatcher`) → Application (`InstanceController`, `ActivationService`) → Ports → Infrastructure (KWin v2, SQLite/KConfig, D-Bus). QML apenas apresenta e liga `raiseRequested`.

**Tech Stack:** C++20, Qt 6.12, KF6, SQLite, Qt Test/CTest, KWin Scripting API 6, MCP `kwin-mcp`, Node harness.

**Spec:** `docs/superpowers/specs/2026-11-27-real-world-validation-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; QML sem lógica de negócio; sem novas dependências.
- Só `Exact`/`High` autorizam movimento; `Weak`/`Probable`/ambíguo falham sem mover nada.
- Um `WindowMatch` por selector; nada é descartado; legado `legacyWindowId` preservado.
- D-Bus local ao utilizador; payloads limitados; verificação de peer via `QDBusContext`.
- `0600` para SQLite/KConfig; script KWin `0644` documentado; sem shell/root/rede/plugins executados.
- 14 alvos CTest existentes continuam verdes em dev e release; clang-format/tidy/clazy/qmllint/validadores.
- Sessão real apenas com janelas abertas pelo procedimento; nunca fechar janelas do utilizador.
- Sem Fase 4, GNOME/Sway/Hyprland ou execução de plugins.

## Review Focus

- Empate local com solução global única → matching global com perfil lexicográfico e rejeição de alternativas óptimas (Task 1).
- Segunda instância mostra «Backend indisponível» → guard D-Bus com `Raise()` observável (Task 2).
- `PushResult` falsificado por outro processo ou payload gigante → verificação de UID + limite antes do parse (Task 3).
- Ficheiros locais legíveis por outros → `0600` explícito em SQLite/KConfig (Task 3).
- Dois ecrãs/monitor ausente → sessão KWin virtual com 2 outputs, nunca mock (Task 5).

---

### Task 1: Atribuição global no matcher

**Files:** Modify `src/application/window_matcher.h/.cpp`; Test `tests/tst_window_matcher.cpp`, `tests/tst_activation_service.cpp`.

**Interfaces:**
- Consumes `WindowSelector`, `MatchConfidence`, `WindowMatch` (ADR-0006).
- Produces `WindowMatcher::match()` com o mesmo contrato (uma entrada por selector), mas usando atribuição global sobre arestas `Exact`/`High`.

- [ ] **Step 1:** Escrever testes adversariais: (a) dois selectores, dois windows, empate local `High` no primeiro mas atribuição global única; (b) overlap de selectores com três janelas da mesma app; (c) duas atribuições óptimas distintas → `Ambiguous` para os selectores envolvidos; (d) `Weak`/`Probable` nunca promovidos; (e) legado Exact preservado. Confirmar falha dos testes actuais.
- [ ] **Step 2:** Implementar grafo bipartido com arestas `Exact`/`High`, pesquisa determinística com poda (≤256), melhor perfil lexicográfico, e verificação de unicidade. Sem alterar a API pública.
- [ ] **Step 3:** build + ctest: 14 alvos verdes; `git clang-format --diff HEAD` limpo.
- [ ] **Step 4:** Commit `feat: global one-to-one window assignment`.

### Task 2: Instância única e Raise

**Files:** Create `src/application/instance_controller.h/.cpp`; Modify `src/main.cpp`, `src/CMakeLists.txt`, `src/qml/Main.qml`, `tests/CMakeLists.txt`; Test `tests/tst_instance_controller.cpp`.

**Interfaces:**
- Produces `InstanceController` com `tryAcquire()` (bool), `requestRaise()` e sinal `raiseRequested()`.
- Serve `org.linuxcontext.App` `/linuxcontext/app` `org.linuxcontext.App1` com método `Raise()`.

- [ ] **Step 1:** Escrever teste com barramento de sessão e nome único por teste: primeira instância adquire; segunda detecta, chama `Raise()` e recebe sinal; depois de a primeira libertar, nova instância adquire. Confirmar falha.
- [ ] **Step 2:** Implementar guard e ligar `raiseRequested` no QML a `root.requestActivate()`; segunda instância sai com código 0 sem registar `org.linuxcontext.Agent`.
- [ ] **Step 3:** Desregisto limpo no shutdown e tentativa de `unloadScript("linux-context")` sem afectar outros scripts.
- [ ] **Step 4:** build + ctest + verificação real de segunda instância; commit `feat: single-instance policy with raise`.

### Task 3: Endurecimento de segurança

**Files:** Modify `src/infrastructure/kwin/kwin_window_backend.h/.cpp`, `src/infrastructure/database.cpp`, `src/infrastructure/settings.*`, `src/presentation/settings_model.*`; Test `tests/tst_window_protocol.cpp`, `tests/tst_workspace_repository.cpp`, `tests/tst_settings.cpp`.

- [ ] **Step 1:** Escrever testes: payload D-Bus >64 KiB rejeitado antes do parse; chamador com UID diferente recusado (quando possível simular); permissões `0600` do SQLite e KConfig; evento malformado continuado rejeitado.
- [ ] **Step 2:** Implementar limite e verificação de peer com `QDBusContext::calledFromDBus()`; aplicar `0600` após criação/abertura e `sync()`; documentar exclusão do script KWin.
- [ ] **Step 3:** build + ctest: verdes; commit `fix: harden D-Bus and local file permissions`.

### Task 4: Integração real fechar→reabrir→restaurar

**Files:** Create `docs/INTEGRATION_PROCEDURE.md`; Modify `docs/TESTING.md`; evidence in `docs/screenshots/`.

- [ ] **Step 1:** Escrever procedimento reproduzível com kwin-mcp: lançar apenas Konsole/Dolphin do procedimento, criar contexto, capturar, fechar essas janelas, activar, observar `windowAdded` e geometria final; critérios de sucesso e de falha explícitos.
- [ ] **Step 2:** Executar na sessão Plasma Wayland real, guardar saídas/capturas e registar resultados honestos (incluindo falhas).
- [ ] **Step 3:** Actualizar TESTING.md com o que foi realmente observado; commit `test: real close-reopen-restore cycle`.

### Task 5: Multi-monitor com KWin virtual

**Files:** Modify `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`, `docs/TESTING.md`; evidence if available.

- [ ] **Step 1:** Tentar sessão KWin virtual com `output_count=2` via `kwin-mcp session_start`, executando o app com `XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`.
- [ ] **Step 2:** Verificar `output.name`/`serialNumber`, remoção de monitor alvo e mudança de ordem; guardar saídas reais. Se a sessão não suportar o script/agente, documentar como não validado — nunca simular sucesso.
- [ ] **Step 3:** Actualizar matriz e docs com a distinção entre KWin virtual real e monitores físicos; commit `test: two-output KWin validation or documented limitation`.

### Task 6: Documentação, QA e relatório final

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`; Create `docs/decisions/ADR-0007-instance-and-hardening.md`.

- [ ] **Step 1:** Documentar disposição de cada achado da auditoria, política de instância única, matching global e resultados reais/virtualizados/simulados/não verificados.
- [ ] **Step 2:** Rodar dev+release, clang-format/tidy/clazy/qmllint, validadores; verificar temas claro/escuro e escalas disponíveis.
- [ ] **Step 3:** Revisão final de todo o branch; relatório com ficheiros, comandos, evidência, limitações e próxima fase recomendada (Fase 4 — editor visual de layouts).
