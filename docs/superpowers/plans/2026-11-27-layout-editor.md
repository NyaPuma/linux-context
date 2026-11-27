# Fase 4 — Layouts e regras — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Tornar layouts editáveis com perfis por saída/resolução, regras explícitas do utilizador, mapeamento para desktops virtuais e recusa segura de layouts incompatíveis.

**Architecture:** Domain (`LayoutProfile`, `UserMatchRule`) → Application (`WindowMatcher`, `LayoutCompatibility`, services) → Ports (`listDisplays`) → Infrastructure (SQLite migração 5, KWin script, esquema 3). QML apenas formulários e estados.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, SQLite, Qt Test/CTest, KWin Scripting API 6.

**Spec:** `docs/superpowers/specs/2026-11-27-layout-editor-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; QML sem regras de negócio; sem novas dependências.
- Só `Exact`/`High` movem janelas; `Weak`/`Probable`/ambíguo continuam a bloquear.
- Nenhuma aplicação parcial de layout; incompatibilidade = falha explícita com razões.
- Perfis pertencem ao workspace; recaptura nunca apaga outros perfis; nada é descartado silenciosamente.
- Export `schemaVersion: 3` aceitando 1/2; migração SQLite 5 transaccional com rollback.
- Sem shell/root/rede/plugins executados; D-Bus validado; dados do utilizador tratados como não fiáveis.
- 15 alvos CTest existentes continuam verdes em dev/release; clang-format/tidy/clazy/qmllint/validadores.
- Sem backends GNOME/Sway/Hyprland; sem canvas drag-and-drop; sem afirmação de dois monitores físicos.

## Review Focus

- Recaptura apaga perfis existentes → FK ao workspace, não à linha de layout (Task 1).
- Regra do utilizador com múltiplos candidatos → nenhuma aresta `High`, falha segura (Task 2).
- `desktopCount` inventado → vem de `workspace.desktops.length` via `listDisplays` (Task 3).
- Perfil incompatível mas com índice de ecrã válido → não mover janela para monitor errado (Task 3).
- Serial vazio → identidade serial→nome→índice legado, documentada (Tasks 1/3).

---

### Task 1: Modelo, migração 5 e esquema 3

**Files:** Create `src/domain/layout_profile.h`, `src/domain/user_match_rule.h`; Modify `src/infrastructure/database.cpp`, `src/infrastructure/workspace_repository.*`, `src/application/workspace_serializer.cpp`, `tests/tst_schema_migrations.cpp`, `tests/tst_workspace_serializer.cpp`.

**Interfaces:**
- Produces `LayoutProfile {id, workspaceId, name, outputKey, outputSerial, width, height, scalePercent, isDefault, QList<WindowRule> rules}`.
- Produces `UserMatchRule {id, workspaceId, desktopFileName, resourceClass, windowRole, normalizedTitle, outputName, enabled}`.
- Produces repository APIs `profiles(workspaceId)`, `saveProfile(...)`, `removeProfile(id)`, `userRules(workspaceId)`, `saveUserRule(...)`, `removeUserRule(id)`.

- [ ] **Step 1:** Escrever testes: migração 5 cria tabelas com FK `ON DELETE CASCADE`, rollback em falha, nenhum dado v4 perdido; export v3 round-trip com perfis/regras; import v1/v2 migra; versão 4 rejeitada com mensagem; perfis de outros workspaces intactos após recaptura. Confirmar falha.
- [ ] **Step 2:** Implementar structs, migração 5, APIs do repositório e validação/serialização v3 (chaves fechadas, inteiros, strings limitadas, `enabled` booleano).
- [ ] **Step 3:** build + ctest: 15 alvos verdes; clang-format limpo.
- [ ] **Step 4:** Commit `feat: layout profiles, user rules and schema 3`.

### Task 2: Regras do utilizador no matcher

**Files:** Modify `src/application/window_matcher.h/.cpp`; Test `tests/tst_window_matcher.cpp`, `tests/tst_activation_service.cpp`.

**Interfaces:**
- Consumes `UserMatchRule` (Task 1).
- Produces `WindowMatcher::match(selectors, windows, const QList<UserMatchRule>& userRules = {})` com contrato de dois argumentos inalterado.

- [ ] **Step 1:** Testes: regra activa inequívoca produce `High` com reason `user-rule`; regra desactivada/incompleta ignorada; regra com dois candidatos não promove; `userRuleId` ecoado; legado `legacyWindowId` continua `Exact`; nenhum `Weak`/`Probable` move. Confirmar falha.
- [ ] **Step 2:** Implementar integração das regras no grafo existente, apenas arestas `Exact`/`High`, sem alterar a atribuição global nem a guarda de custo.
- [ ] **Step 3:** build + ctest verde; commit `feat: explicit user match rules`.

### Task 3: listDisplays e compatibilidade

**Files:** Modify `src/domain/ports/window_manager_backend.h`, `src/infrastructure/window_protocol.h/.cpp`, `src/infrastructure/kwin/script/contents/code/main.js`, `src/infrastructure/kwin/kwin_window_backend.*`; Create `src/application/layout_compatibility.h/.cpp`; Test `tests/tst_window_protocol.cpp`, `tests/tst_layout_compatibility.cpp`.

- [ ] **Step 1:** Testes: comando `listDisplays` serializa `{name, serialNumber, width, height, scale, desktopCount}`; versão/comando inválido recusado; script desactualizado → `unsupported`; compatibilidade com saída ausente, resolução diferente, desktop fora do intervalo, regras sem aplicação, serial vazio usa nome; nada move em caso de incompatibilidade. Confirmar falha.
- [ ] **Step 2:** Implementar comando no protocolo/script com API documentada (`workspace.screens`, `devicePixelRatio`, `workspace.desktops.length`), port `listDisplays`, e `LayoutCompatibility::check()` puro.
- [ ] **Step 3:** build + ctest + `node --check`; commit `feat: display inventory and layout compatibility`.

### Task 4: Serviços e modelo de apresentação

**Files:** Modify `src/application/activation_service.h/.cpp`, `src/presentation/workspace_list_model.h/.cpp`; Test `tests/tst_activation_service.cpp`, `tests/tst_workspace_list_model.cpp`.

- [ ] **Step 1:** Testes: captura cria/atualiza perfil da saída corrente sem apagar outros; restauro auto-selecciona perfil compatível; perfil incompatível falha com razões e `restoreCount == 0`; `restoreWorkspaceLayoutForProfile()` funciona após edição; mapping de desktop é aplicado; activação automática não bloqueia. Confirmar falha.
- [ ] **Step 2:** Implementar invokables e progresso/estado, reutilizando tracker e backend; user rules passadas ao matcher.
- [ ] **Step 3:** build + ctest verde; commit `feat: profile-aware restore services`.

### Task 5: Editor visual

**Files:** Create `src/qml/LayoutEditor.qml`; Modify `src/qml/Main.qml`, `src/CMakeLists.txt`; Test via qmlcachegen + sessão Wayland real + capturas em `docs/screenshots/`.

- [ ] **Step 1:** Escrever validação C++ dos campos do editor (app/classe/papel/título/output/desktop/geometria) antes de qualquer save; testes unitários de rejeição.
- [ ] **Step 2:** Implementar diálogo com listas de regras, perfis e regras do utilizador; edição, validação, guardar/cancelar, estados vazio/erro/sucesso, nomes acessíveis, teclado, temas claro/escuro; QML apenas apresentação.
- [ ] **Step 3:** build + ctest + qmllint/qmlcachegen + sessão real com capturas; commit `feat: visual layout editor`.

### Task 6: Documentação e QA final

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`; Create `docs/decisions/ADR-0008-layout-rules.md`.

- [ ] **Step 1:** Documentar perfis, regras, compatibilidade, esquema 3, migração 5 e limitações (dois monitores físicos, escala mista, GTK/XWayland por validar).
- [ ] **Step 2:** Marcar Fase 4 apenas com evidência real; rodar dev/release, estática, validadores e verificação visual.
- [ ] **Step 3:** Revisão final de todo o branch e relatório com decisões, ficheiros, comandos, capturas, limitações e próxima fase.
