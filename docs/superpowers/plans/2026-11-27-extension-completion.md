# Fase 6 — Conclusão da extensibilidade — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Completar atalhos globais configuráveis, acções rápidas e ferramentas/exemplos de plugins sem executar código de plugin.

**Architecture:** Application (`GlobalShortcutManager`) → QML (confirmação/menu) → Infrastructure (KF6 GlobalAccel, CLI de plugins). API de plugins permanece declarativa.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6 (`KF6::GlobalAccel`), CMake/Ninja, Qt Test/CTest.

**Spec:** `docs/superpowers/specs/2026-11-27-extension-completion-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; QML sem lógica de negócio; sem novas dependências.
- `KGlobalAccel` com objectName estável por contexto; `isGlobalShortcutAvailable` antes de gravar; sem conflitos silenciosos nem "roubo" de atalho.
- Atalho global passa pelo mesmo fluxo de pré-visualização/confirmação da activação normal.
- Nenhum atalho global por omissão; `sync()` remove registos de contextos apagados/arquivados.
- Plugin API `apiVersion: 1` declarativa; **nenhum código de plugin é carregado/executado**.
- 17 alvos CTest existentes continuam verdes em dev/release; clang-format/tidy/clazy/qmllint/validadores.
- Sem Fase 7, sem plugin execution, sem root/rede/shell/telemetria.

## Review Focus

- Global shortcut contorna confirmação → sinal para QML, nunca `activateWorkspace()` directo (Task 1).
- Conflito de atalho com outra app → `isGlobalShortcutAvailable`, recusa sem roubo (Task 1).
- Contexto removido deixa atalho órfão → `sync(workspaceIds)` (Task 1).
- Menu contextual com acção destrutiva sem confirmação → reutilizar diálogos existentes (Task 2).
- `--template` gera manifesto inválido → usar `PluginManifest::parse` no teste da CLI (Task 3).

---

### Task 1: Atalhos globais

**Files:** Create `src/application/global_shortcut_manager.h/.cpp`; Modify `src/main.cpp`, `src/CMakeLists.txt`, `src/presentation/settings_model.*`, `src/qml/Preferences.qml`, `src/qml/Main.qml`; Test `tests/tst_global_shortcuts.cpp`.

- [ ] **Step 1:** Testes com objectName único: registar/ler/alterar/remover sequência; duplicado interno recusado; `isGlobalShortcutAvailable` falso → recusa sem registo; `globalActivationRequested(workspaceId)` emitido; `sync()` remove contextos ausentes/arquivados; confirmação não é chamada em C++. Confirmar falha.
- [ ] **Step 2:** Implementar manager com `QAction` por contexto, ligação ao sinal e integração no main/configuração; QML liga o sinal ao mesmo fluxo de pré-visualização.
- [ ] **Step 3:** build + ctest até 18 alvos verdes; clang-format limpo.
- [ ] **Step 4:** Commit `feat: configurable global shortcuts with confirmation`.

### Task 2: Acções rápidas e menu contextual

**Files:** Modify `src/qml/Main.qml`, `src/presentation/workspace_list_model.*` (se necessário); Test via qmlcachegen + sessão Wayland com capturas.

- [ ] **Step 1:** Definir ordem das acções rápidas e reutilizar invokables existentes; nenhuma lógica nova em QML; acções destrutivas apontam para os diálogos já existentes.
- [ ] **Step 2:** Menu contextual na delegação com activar/capturar/repor/favorito/duplicar/arquivar/remover; `Accessible.name`, foco, temas, texto longo.
- [ ] **Step 3:** qmllint/qmlcachegen + sessão Plasma Wayland real com capturas em `docs/screenshots/`; commit `feat: quick actions and context menu`.

### Task 3: Ferramentas e exemplos de plugins

**Files:** Create `tools/plugin_tool.cpp`, `examples/plugins/*.json`, `docs/PLUGIN_DEVELOPMENT.md`; Modify `CMakeLists.txt`, `tests/CMakeLists.txt`; Test `tests/tst_plugin_tool.cpp`.

- [ ] **Step 1:** Testes da CLI: `--validate` com manifesto válido (exit 0) e inválido (exit 1 + mensagem); `--template org.exemplo.exemplo "Exemplo"` produz JSON que `PluginManifest::parse` aceita; ID inválido falha. Confirmar falha.
- [ ] **Step 2:** Implementar CLI reutilizando `PluginManifest::parse`, exemplos e documentação. Nenhum carregamento de código.
- [ ] **Step 3:** build + ctest verde + validação dos exemplos pela CLI; commit `feat: plugin development tools and examples`.

### Task 4: Documentação e QA final

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/CUSTOMIZATION.md`, `docs/PLATFORM_SUPPORT.md`; Create `docs/decisions/ADR-0010-extensibility.md`.

- [ ] **Step 1:** Documentar atalhos globais, acções rápidas, ferramentas/exemplos e decisão de não executar plugins; marcar Fase 6 apenas com evidência.
- [ ] **Step 2:** Rodar dev/release, clang-format/tidy/clazy/qmllint/validadores; verificação visual real; registar limitações.
- [ ] **Step 3:** Revisão final de todo o branch e relatório com decisões, ficheiros, comandos, capturas, limitações e próxima fase (Fase 7 — outros ambientes, mediante POCs).
