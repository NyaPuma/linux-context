# Fase 5 — Conclusão da automatização — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Completar o motor de automatização com variáveis, condições, gatilhos reais com consentimento, permissões por acção e repetição segura, sem executar código arbitrário.

**Architecture:** Domain (`AutomationVariable`, `AutomationCondition`, `EngineState`) → Application (`AutomationEngine`, `AutomationTriggerDispatcher`) → Infrastructure (SQLite migração 6, esquema 4) → QML editor/histórico.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, SQLite, Qt Test/CTest, QFileSystemWatcher/QTimer.

**Spec:** `docs/superpowers/specs/2026-11-27-automation-completion-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; QML sem lógica de negócio; sem novas dependências.
- Sem shell, regex, JavaScript, root, rede, plugin executado ou expressões arbitrárias.
- Substituição apenas `${nome}`; toda a string resolvida é revalidada (caracteres, `..`, raiz de path).
- Só runs com permissão e consentimento válidos disparam; `Weak`/confiança baixa aplica-se apenas a janelas, não a automações.
- Repetição apenas de `Completed`; reavalia consentimento/permissões/cooldown; novo UUID.
- Migração 6 transaccional com rollback; export `schemaVersion: 4` aceitando 1–4; nada descartado.
- 16 alvos CTest existentes continuam verdes em dev/release; clang-format/tidy/clazy/qmllint/validadores.
- Sem Fase 6 (atalhos globais/plugins executados); sem backends GNOME/Sway/Hyprland.

## Review Focus

- Permissões migradas vazias não podem quebrar automações antigas → `permissionsVersion=0` legacy documentado (Task 1).
- Consentimento revogado por alteração → `consentRevisionAtGrant=-1` e recusa (Tasks 1/3).
- `FileAppeared` em ficheiro inexistente → vigiar pasta-mãe, estado explícito (Task 3).
- Repetição de run recusado → bloqueio (Task 2).
- Substituição reintroduzindo `..` ou shell → revalidação da string resolvida (Task 2).

---

### Task 1: Modelo, migração 6 e esquema 4

**Files:** Modify `src/domain/automation_action.h`, `src/domain/automation.h`; Create `src/domain/automation_variable.h`, `src/domain/automation_condition.h`; Modify `src/infrastructure/database.cpp`, `src/infrastructure/workspace_repository.*`, `src/application/workspace_serializer.cpp`, tests.

**Interfaces:**
- Produces `AutomationVariable {id,name,kind:Text|Number|Path,value}`, `AutomationCondition {id,automationId,variableName,op:Equals|NotEquals|IsSet|IsUnset,value}`.
- Produces `Automation` fields `variables`, `conditions`, `grantedPermissions`, `permissionsVersion`, `triggerPath`, `triggerIntervalMs`, `consentGiven`, `consentRevision`, `consentRevisionAtGrant`.
- Repository APIs for variables/conditions; `automations` columns updated by migration 6.

- [ ] **Step 1:** Testes: migração 6 cria tabelas/colunas com FK e rollback; automações v4 mantidas e marcadas `permissionsVersion=0`; export v4 round-trip; import v1–3 migra ausências; v5 rejeitado; ids de condições únicos; validação de nomes/valores (Number numérico, Path absoluto e dentro de raiz). Confirmar falha.
- [ ] **Step 2:** Implementar structs, migração 6, APIs e serialização estrita (chaves fechadas, comprimentos, caracteres proibidos).
- [ ] **Step 3:** build + ctest: 16 alvos verdes; clang-format limpo.
- [ ] **Step 4:** Commit `feat: automation variables, conditions and schema 4`.

### Task 2: Motor — substituição, condições, permissões, repetição

**Files:** Modify `src/application/automation_engine.h/.cpp`; Test `tests/tst_automation_engine.cpp`, `tests/tst_activation_service.cpp`.

**Interfaces:**
- Produces `EngineState {QString lastRunStatus; qsizetype lastActionIndex;}` com variáveis reservadas `lc.*`.
- Produces `repeat(runId)` com novo UUID; `resolveVariables()` e `evaluateConditions()` internos mas testáveis via run outcomes.

- [ ] **Step 1:** Testes: `${nome}` resolve; placeholder desconhecido falha; Number/Path inválidos falham; condição falsa ignora acção com log; `lc.*` só leitura; permissão recusada não executa; legacy (`permissionsVersion=0`) mantém comportamento antigo com `setDesktop` confirmável; repetição de `Completed` cria novo run; repetição de `Failed`/`Refused`/`Cancelled` recusada; cooldown 5 s e reentrância por chave estável (draft incluído); revalidação de string resolvida com `..`/shell. Confirmar falha.
- [ ] **Step 2:** Implementar no motor sem alterar contratos públicos existentes (adicionar sobrecargas).
- [ ] **Step 3:** build + ctest verde; commit `feat: variable substitution, conditions and safe repeat`.

### Task 3: Gatilhos reais e consentimento

**Files:** Create `src/application/automation_trigger_dispatcher.h/.cpp`; Modify `src/main.cpp`, `src/CMakeLists.txt`; Test `tests/tst_automation_triggers.cpp`.

- [ ] **Step 1:** Testes: `SessionStart` dispara apenas com `enabled` e consentimento actual; `FileAppeared` cria ficheiro na pasta vigiada e dispara; ficheiro directo inexistente não cria watcher mas reporta estado; `Timer` dispara com intervalo válido e limites; alterar gatilho/caminho/intervalo/acções incrementa revisão e bloqueia até novo consentimento; dispatcher não dispara duas vezes para o mesmo evento. Confirmar falha.
- [ ] **Step 2:** Implementar dispatcher assíncrono (`QFileSystemWatcher` na pasta-mãe, `QTimer`) com chave de idempotência, sem bloquear GUI e sem duplicar runs.
- [ ] **Step 3:** build + ctest verde; commit `feat: real automation triggers with consent`.

### Task 4: UI — editor, permissões e histórico

**Files:** Modify `src/qml/AutomationEditor.qml`, `src/presentation/workspace_list_model.*`; Test `tests/tst_workspace_list_model.cpp`.

- [ ] **Step 1:** Testes: invokables de variáveis/condições/permissões validam antes de gravar; UI não contém regras; workspace isolado; consentimento actualizado ao alterar gatilho.
- [ ] **Step 2:** Extensão mínima do editor: secções para variáveis, condições, gatilho (com consentimento), permissões e botão Repetir no histórico; estados vazio/erro/sucesso, `Accessible.name`, foco por teclado, temas.
- [ ] **Step 3:** build + ctest + qmllint/qmlcachegen + sessão Wayland real com capturas; commit `feat: automation editor completion`.

### Task 5: Documentação e QA final

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`; Create `docs/decisions/ADR-0009-automation-completion.md`.

- [ ] **Step 1:** Documentar variáveis/condições/gatilhos/permissões/repetição, esquema 4, migração 6, modo legado de permissões e limitações reais (sem monitor physical, sem plugin execution, sem atalhos globais).
- [ ] **Step 2:** Rodar dev/release, clang-format/tidy/clazy/qmllint/validadores e verificação visual; marcar Fase 5 apenas com evidência.
- [ ] **Step 3:** Revisão final de todo o branch e relatório com decisões, ficheiros, comandos, capturas, limitações e próxima fase (Fase 6 — atalhos globais e plugins).
