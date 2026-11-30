# Hardware & API Gaps 0.1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fechar as três lacunas da Fase 10 — sincronização externa de atalhos, QuickTest automatizado e AT-SPI verdadeiramente observado — e confirmar o bloqueio de hardware físico sem promover evidência virtual.

**Architecture:** `GlobalShortcutManager` passa a escutar os sinais D-Bus do KGlobalAccel e a espelhar o estado gravado sem mutar o daemon; um harness `Qt6::QuickTest` com context properties reais exercita o editor sem pixel-diff; um script `pyatspi` versionado observa a app real numa sessão KWin isolada. Nenhuma lógica de negócio vai para QML e nenhum adaptador de outro compositor é activado.

**Tech Stack:** C++20, Qt 6.12 (Core/DBus/Quick/QuickTest), KF6 GlobalAccel/Kirigami, QML, CMake/Ninja presets `dev`/`release`, CTest, pyatspi, `dbus-run-session` + `kwin_wayland --virtual`, `qdbus6`/`busctl`, clang-format/tidy, `/usr/lib/qt6/bin/qmllint`.

**Spec:** `docs/superpowers/specs/2026-11-30-hardware-and-api-design.md`

## Global Constraints

- Não publicar/taggear/assinar; identidade `Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org` e versão `0.1.0` technical preview inalteradas.
- Não activar GNOME/Sway/Hyprland, plugins nativos, root, rede, telemetria, contas ou polling.
- Quatro níveis de evidência preservados: `unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`. KWin virtual nunca é prova de monitor físico.
- Não matar, mover ou alterar janelas/atalhos/config do utilizador; usar XDG dirs isolados e PIDs próprios.
- O handler de alteração externa **nunca escreve** no KGlobalAccel; apenas espelha o valor gravado.
- `SessionStart` = arranque da aplicação; limites de timer e limiares de matching inalterados.
- Após cada tarefa: build `dev`, `ctest --preset dev`, clang-format nos C++ alterados, qmllint no QML alterado, commit independente.

## Review Focus

1. **Espelho do daemon:** quando o KGlobalAccel limpa uma tecla externamente, a app deve refletir `""` sem apagar a entrada do daemon — teste de seam na Task 1.
2. **Duplicado externo:** se o novo valor colidir com outro contexto local, a app deve manter o espelho e avisar, não eliminar a entrada do daemon — teste na Task 1.
3. **Daemon tardio:** se o `org.kde.kglobalaccel` aparecer depois do arranque, o estado deve ser actualizado sem polling — `QDBusServiceWatcher` na Task 1.
4. **QML sem wiring:** o harness QuickTest deve fornecer `i18n`, `settingsModel`, `workspaceModel` e `activationService` sem alterar QML de produção — Task 3.
5. **AT-SPI sem matar a app do utilizador:** o script deve correr em sessão isolada e parar após uma repetição se o worker morrer — Task 4.

---

### Task 1: Sincronização externa de atalhos via D-Bus

**Files:**
- Modify: `src/application/global_shortcut_manager.h`, `src/application/global_shortcut_manager.cpp`
- Modify: `tests/tst_global_shortcuts.cpp`
- Create: `docs/decisions/ADR-0013-shortcut-runtime-sync.md`

**Interfaces:**
- Consumes: sinais `yourShortcutGotChanged(QStringList, int[])` e `yourShortcutsChanged(QStringList, ...)` de `org.kde.KGlobalAccel`; `storedShortcut(QAction*)` existente.
- Produces: `void GlobalShortcutManager::refreshShortcuts()` público e idempotente; sinais `shortcutChanged(id, seq)` e `contextsChanged()`; nenhuma escrita no daemon no handler.

- [ ] **Step 1: Testes falhantes de seam** em `tests/tst_global_shortcuts.cpp`:
  - `externalKeyRemovalIsMirroredWithoutWritingDaemon()`: com `SeamManager`, gravar sequência F40, mudar a seam para devolver nenhum valor gravado, chamar `refreshShortcuts()`, verificar `shortcut(id).isEmpty()`, um `shortcutChanged` com `""`, e que `removeStoredShortcuts` **não** foi chamado (contador na seam).
  - `externalDuplicateIsMirroredAndReported()`: gravar F41 no workspace A; na seam, fazer a acção de A devolver F42 e a de B devolver F42; chamar `refreshShortcuts()`; verificar que ambos os contextos mostram F42 e que `errorMessage()` menciona conflito — sem apagar a entrada da seam.
- [ ] **Step 2: Verificar RED** — `cmake --build --preset dev && ctest --preset dev -R global-shortcuts --output-on-failure`; esperado: compilação ou asserções falhadas.
- [ ] **Step 3: Implementar** — adicionar `QDBusServiceWatcher* m_daemonWatcher` construído no construtor com `sessionBus()`, `setWatchMode(WatchForNameCreated)`, `addWatchedService("org.kde.kglobalaccel")`; ligar `serviceCreated` a `refreshShortcuts()`; ligar os dois sinais D-Bus com `QDBusConnection::sessionBus().connect("org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel", "yourShortcutGotChanged", ...)` e o equivalente para `yourShortcutsChanged`, ignorando action ids que não comecem por `linux-context-workspace-`; em `refreshShortcuts()`, para cada acção, reler `storedShortcut`, actualizar `m_sequences`, detectar duplicados locais para errorMessage, e emits apenas quando o valor muda. Não chamar `isGlobalShortcutAvailable`, `registerShortcut` nem `removeStoredShortcuts`.
- [ ] **Step 4: Verificar GREEN** — `cmake --build --preset dev && ctest --preset dev -R global-shortcuts --output-on-failure`; confirmar que os 13 testes existentes continuam a passar; depois `ctest --preset dev`.
- [ ] **Step 5: ADR-0013** — registar decisão, sinais usados, rejeição de polling e limitações do espelho; referência cruzada em ADR-0010.
- [ ] **Step 6: Commit** — `git add src/application/global_shortcut_manager.{h,cpp} tests/tst_global_shortcuts.cpp docs/decisions && git commit -m "feat: sync global shortcuts with KGlobalAccel changes"`.

### Task 2: Evidência real de alteração externa por D-Bus

**Files:**
- Create: `docs/evidence/p11-shortcut-external-change.md`
- Create (se necessário): `docs/evidence/p11-shortcut-probe.cpp` (pequeno cliente KF6/KGlobalAccel) com receita CMake documentada
- Modify: `docs/TESTING.md`, `docs/capability-matrix.md`

**Interfaces:**
- Consumes: `org.kde.KGlobalAccel.setShortcut`, sinais da Task 1, app com config isolado.
- Produces: evidência manual com comandos/IDs/teclas/respostas D-Bus; classificação `virtual` para a sessão isolada.

- [ ] **Step 1: Preparar sessão** — `dbus-run-session` + `kwin_wayland --virtual --socket p11-kwin`, XDG dirs isolados; confirmar `qdbus6 org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel.allComponents` e registar PID/bus.
- [ ] **Step 2: Alterar externamente** — com a app aberta, usar o probe (ou `qdbus6 ... setShortcut`) para mudar a tecla de um workspace de teste para uma sequência descartável; capturar a resposta D-Bus e o estado da app antes/depois (`contexts`/`shortcutChanged` observados via log ou AT-SPI). Repetir com limpeza da tecla (lista vazia) e verificar espelho para `""`.
- [ ] **Step 3: Documentar** — escrever `docs/evidence/p11-shortcut-external-change.md` com comandos crus, nomes de componentes/acções, PIDs e resultado; actualizar `TESTING.md`/`capability-matrix.md` com `virtual` (não `actual compositor verification`) e sem promover hardware.
- [ ] **Step 4: Commit** — `git add docs/evidence docs/TESTING.md docs/capability-matrix.md && git commit -m "docs: record external KGlobalAccel change evidence"`.

### Task 3: QuickTest estável no CTest

**Files:**
- Create: `tests/qml/tst_layout_editor.cpp`, `tests/qml/CMakeLists.txt` (ou bloco em `tests/CMakeLists.txt`)
- Modify: `tests/CMakeLists.txt`
- Possibly modify: `CMakeLists.txt` (apenas se `Qt6::QuickTest` precisar de `find_package` explícito)

**Interfaces:**
- Consumes: `LayoutEditor.qml`, `WorkspaceListModel`, `WorkspaceRepository`, `Settings`, `SettingsModel`, `i18n` via context property.
- Produces: alvo CTest `qml-layout-editor` com testes de validação/remoção e erro; sem pixel-diff.

- [ ] **Step 1: Harness** — criar `tests/qml/tst_layout_editor.cpp` com `QTEST_MAIN`, `QQmlEngine`, `WorkspaceRepository` sobre `QTemporaryDir`, `WorkspaceListModel`, `Settings`/`SettingsModel` reais; fornecer context properties `workspaceModel`, `settingsModel`, `activationService` (QObject mínimo com os métodos usados por LayoutEditor) e um objecto `i18n` com `Q_INVOKABLE QString i18n(const QString&)`; carregar `LayoutEditor.qml` por caminho relativo passado por macro de compilação (`P11_QML_DIR`), nunca path absoluto.
- [ ] **Step 2: Testes** — slots: `editorLoadsEmptyState()`, `removeProfileButtonUsesAccessibleName()` (verifica `Accessible.name`/`description` e que `workspaceModel.removeProfile` é chamado ao activar o botão via `QMetaObject::invokeMethod` ou `QQuickItem` signal), `danglingUserRuleIdShowsError()`. Se um destes não puder ser estável, documentar o motivo exacto e manter apenas os estáveis.
- [ ] **Step 3: Registar no CTest** — adicionar `add_subdirectory(qml)` em `tests/CMakeLists.txt`, `find_package(Qt6 COMPONENTS QuickTest REQUIRED)` quando `BUILD_TESTING`, `qt_add_executable`, link `Qt6::QuickTest` e as fontes necesárias do modelo; `add_test(NAME qml-layout-editor ...)`, `ENVIRONMENT QT_QPA_PLATFORM=offscreen`.
- [ ] **Step 4: Verificar** — `cmake --build --preset dev && ctest --preset dev -R qml-layout-editor --output-on-failure`; depois `ctest --preset dev` (contagem nova) e `cmake --preset release && cmake --build --preset release && ctest --preset release`.
- [ ] **Step 5: Commit** — `git add tests/CMakeLists.txt tests/qml CMakeLists.txt && git commit -m "test: add QML editor coverage with Qt Quick Test"`.

### Task 4: AT-SPI observado em sessão isolada

**Files:**
- Create: `tests/qml/p11_atspi_probe.py`, `docs/evidence/p11-atspi.md`
- Modify: `docs/TESTING.md`, `docs/capability-matrix.md`

**Interfaces:**
- Consumes: `org.a11y.Bus`, `pyatspi`, app isolada em KWin virtual.
- Produces: evidência manual com árvore AT-SPI bruta, nomes/descrições/estados e regra de paragem.

- [ ] **Step 1: Verificar barramento** — confirmar `busctl --user list | grep a11y`; criar `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime` novo e verificar que o socket `at-spi/bus_0` é diferente do da sessão do utilizador; se não for, parar e classificar `blocked`.
- [ ] **Step 2: Script** — escrever `tests/qml/p11_atspi_probe.py` que liga ao barramento, encontra a aplicação `Linux Context`, lista janelas/elements com `name`, `description`, `role`, `states`, procura os botões «Remover perfil»/«Remover regra» e escreve a árvore bruta em stdout; sem cliques em janelas alheias; `timeout` externo de 60 s.
- [ ] **Step 3: Executar** — uma tentativa; se o worker morrer (`-6`), repetir no máximo uma vez com runtime dir novo; depois classificar `blocked`. Guardar stdout/stderr em `docs/evidence/p11-atspi-tree.log`.
- [ ] **Step 4: Documentar** — `docs/evidence/p11-atspi.md` com comandos, resultados e rótulo `virtual`; actualizar `TESTING.md`/`capability-matrix.md`; não alegar AT-SPI na sessão do utilizador.
- [ ] **Step 5: Commit** — `git add tests/qml/p11_atspi_probe.py docs/evidence docs/TESTING.md docs/capability-matrix.md && git commit -m "test: observe editor accessibility via pyatspi"`.

### Task 5: Hardware, documentação e fecho

**Files:**
- Modify: `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md`, `docs/INTEGRATION_PROCEDURE.md`, `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`, `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`, `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/decisions/ADR-0010-extensibility.md`
- Create/Modify: evidência de hardware em `docs/evidence/p11-hardware.md`

**Interfaces:**
- Consumes: resultados das Tasks 1–4; CI green `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (19/19).
- Produces: documentação coerente, Fase 11 no roadmap, classificações explícitas.

- [ ] **Step 1: Hardware** — executar `kscreen-doctor -o` e `wayland-info` na sessão real, guardar saída bruta em `docs/evidence/p11-hardware.md`; confirmar uma saída física e marcar dois monitores, escala mista, serial e topologia dinâmica como `unverified`/`blocked`. Não criar saídas virtuais adicionais para fingir hardware.
- [ ] **Step 2: Reconciliação** — actualizar docs com a sincronização de atalhos (incluindo sinais D-Bus e ausência de polling), QuickTest agora no CTest (se estável), AT-SPI observado/blocked conforme resultado, CI verde com URL e 19/19, e Fase 11 no roadmap; corrigir a afirmação de que o CI da Fase 10 estava `unverified`.
- [ ] **Step 3: Verificar** — `git diff --check`, `ctest --preset dev` e `ctest --preset release` com as contagens finais, `qmllint`, `clang-format --diff`; confirmar que nenhum documento alega publicação, assinatura, outro compositor ou monitor físico duplo.
- [ ] **Step 4: Commit** — `git add README.md docs && git commit -m "docs: reconcile phase 11 evidence and status"`.

## Verificação final

1. Debug e Release: configure/build/ctest com contagens exactas.
2. clang-format, qmllint, clang-tidy quando aplicável; `git diff --check`.
3. Revisão global do branch por subagente independente e um único wave de correcções se necessário.
4. Merge em `main` e push apenas após revisão limpa; sem tag, assinatura ou Release. Relatório final com classificações explícitas e URL do CI.
