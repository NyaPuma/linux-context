# Linux Context — implementação integral da documentação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Implementar, em fases verificáveis, todos os requisitos funcionais e de qualidade descritos em `docs/*.md`, mantendo o protótipo compilável e testado após cada fase.

**Architecture:** Camadas Domain → Application/Ports → Infrastructure → Presentation. SQLite é a fonte de verdade, com migrações versionadas; QML apenas apresentação. Integrações de compositor por adaptadores com capacidades e resultados explícitos, nunca sucesso simulado.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, CMake+Ninja, Qt Test/CTest, KWin Script (QML/JS).

**Spec:** `docs/PRODUCT_SPEC.md`, `docs/ARCHITECTURE.md`, `docs/ROADMAP.md`, `docs/CUSTOMIZATION.md`, `docs/SECURITY.md`, `docs/PLATFORM_SUPPORT.md`, `docs/TESTING.md`, `docs/OPENCODE_START_PROMPT.md`, `docs/decisions/ADR-0001..0003.md`. Os restantes docs são contexto de ambiente/qualidade e devem ser mantidos actualizados.

## Global Constraints

- C++20; Qt 6; QML; Kirigami; KDE Frameworks 6; CMake e Ninja. Respeitar `cmake --preset dev`, `cmake --build --preset dev`, `ctest --preset dev`.
- `QT_NO_KEYWORDS`: usar `Q_SIGNALS:`, `Q_SLOTS:`, `Q_EMIT`. Incluir explicitamente cabeçalhos Qt utilizados.
- QML só apresentação; regras, persistência e integração em C++.
- SQLite: migrações versionadas; datas UTC ISO 8601; IDs UUID; transacções em operações compostas; nunca alterar tabelas sem migração.
- `QProcess` com executável e argumentos separados; nunca `sh -c`/`bash -c` com dados do utilizador.
- Nenhum `sudo`, root, telemetria, cloud, conta obrigatória ou serviço remoto.
- Backends declaram capacidades; ausência produz `Unsupported`/`Unavailable`/`PermissionRequired`/`Failed`, nunca sucesso falso.
- Operações lentas não bloqueiam a thread GUI; cancelamento e timeout fazem parte dos contratos.
- Importação valida tamanho, versão, tipos, paths, argumentos e acções antes de tocar na BD; rejeitar campos desconhecidos perigosos; não executar scripts importados.
- Um objectivo por fase; cada fase termina com build + testes + clang-format e actualização de documentação/roadmap relevante.

## Review Focus

- Contexto com descrição vazia / strings nulas → criar com `description = ""`, nunca violar `NOT NULL` (Task 1, teste `createsWorkspaceWithoutDescription`).
- Importação maliciosa ou inválida (JSON grande, versão futura, tipo errado, `../` em paths, argumentos com shell) → rejeitar sem alterar BD (Task 4).
- Argumentos/caminhos com espaços e caracteres especiais → executar exactamente como dados, sem shell (Task 5).
- Compositor sem capacidade ou script ausente → estado explícito no UI, nunca "sucesso" (Tasks 6, 11).
- Cancelamento/timeout de execução e de movimentação de janelas → resultado `Cancelled`/`Failed`, sem bloqueio da UI (Tasks 5, 9).

---

### Task 1: Corrigir base de testes (descrição vazia)

**Files:** Modify `src/infrastructure/workspace_repository.cpp`, `tests/tst_workspace_repository.cpp`.

- [ ] **Step 1:** Escrever teste `createsWorkspaceWithoutDescription()`: criar com `QString()` e confirmar `listAll()` devolve `description == ""`.
- [ ] **Step 2:** Rodar `cmake --build --preset dev && ctest --preset dev --output-on-failure`; confirmar falha actual (`NOT NULL constraint failed: workspaces.description`) e o novo teste a falhar.
- [ ] **Step 3:** Em `create()`, usar `description.trimmed().isNull() ? QStringLiteral("") : description.trimmed()` antes de bindValue.
- [ ] **Step 4:** Rodar build + `ctest --preset dev --output-on-failure`: todos os testes passam.
- [ ] **Step 5:** `clang-format -i` nos ficheiros C++ alterados; commit `fix: allow empty workspace description`.

### Task 2: Modelo de domínio e migrações versionadas

**Files:** Create `src/infrastructure/database.h/.cpp`, `src/domain/launch_entry.h`, `src/domain/window_layout.h`, `src/domain/automation.h`, `tests/tst_schema_migrations.cpp`; Modify `src/infrastructure/workspace_repository.*`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `docs/ARCHITECTURE.md`.

**Interfaces:**
- Produces: `Database::open(QString* error) -> bool`, `Database::database() -> QSqlDatabase`, `Database::path() -> QString`.
- Produces: `Workspace` alargado com `iconName`, `accentColor`, `tags` (`QStringList`), `favorite` (bool), `archived` (bool), `sortOrder` (int), `updatedAt` (`QDateTime`).
- Produces structs `LaunchEntry {id, workspaceId, desktopId, path, arguments: QStringList, workingDirectory, type, sortOrder}`, `WindowLayout {id, workspaceId, name, windows: QList<WindowRule>}`, `Automation {id, workspaceId, name, trigger, enabled, actions: QList<AutomationAction>}`.
- Produces: tabela `schema_migrations(version INTEGER PRIMARY KEY, applied_at TEXT)`; v1=original, v2=colunas/novas tabelas; `Database::initialize()` aplica migrações pendentes em transacção.

- [ ] **Step 1:** Escrever `tst_schema_migrations.cpp` com testes: BD v1 criada à mão é migrada para v2 sem perder dados; migração idempotente; tabela `launch_entries`, `window_layouts`, `automations` existem após migração; colunas `workspaces` novas com defaults.
- [ ] **Step 2:** Rodar teste (novo target ainda sem código) e confirmar falha de compilação/ligação esperada.
- [ ] **Step 3:** Implementar `Database` com `QSqlDatabase` por conexão nomeada (UUID), `PRAGMA foreign_keys=ON`, `journal_mode=WAL`, `schema_migrations` e `applyMigrations()` com `INSERT` versionado dentro de transacção; adaptar `WorkspaceRepository` para receber `Database*` (mantendo construtor com path para compatibilidade de testes) e mapear novos campos em `listAll()`/`create()`.
- [ ] **Step 4:** Rodar build + `ctest --preset dev --output-on-failure`: testes antigos e novos passam.
- [ ] **Step 5:** clang-format; actualizar `docs/ARCHITECTURE.md` (camada Database/migrações); commit `feat: versioned schema and extended domain model`.

### Task 3: CRUD completo e organização de contextos

**Files:** Modify `src/infrastructure/workspace_repository.*`, `src/presentation/workspace_list_model.*`, `tests/tst_workspace_repository.cpp`, `src/qml/Main.qml`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: `Database`, `Workspace` (Task 2).
- Produces no repositório: `update(const Workspace&, QString*) -> bool`, `duplicate(const QString& id, QString*) -> std::optional<Workspace>`, `setArchived(const QString&, bool, QString*) -> bool`, `setFavorite(const QString&, bool, QString*) -> bool`, `reorder(const QStringList& ids, QString*) -> bool`, `search(const QString& text, bool includeArchived, QString*) -> QList<Workspace>`.

- [ ] **Step 1:** Escrever testes para editar, duplicar (novo UUID, cópia de campos), arquivar (oculto por omissão), favorito, ordenação manual e pesquisa por nome/descrição/tags (case-insensitive).
- [ ] **Step 2:** Rodar o teste e confirmar falha por métodos ausentes.
- [ ] **Step 3:** Implementar métodos no repositório com prepared statements; `update()` escreve `updatedAt = UTC now`; `duplicate()` copia tags e entra em transacção; `listAll()` ordena por `sortOrder, created_at` e exclui arquivados por omissão (parâmetro `includeArchived`). Expor no modelo: `updateWorkspace`, `duplicateWorkspace`, `archiveWorkspace`, `toggleFavorite`, `moveWorkspace`, `setSearchFilter`, papéis `iconName/accentColor/tags/favorite/archived/sortOrder`.
- [ ] **Step 4:** Rodar build + todos os testes; validar QML com `qmllint` se disponível (senão documentar ausência).
- [ ] **Step 5:** Actualizar UI mínima para editar/duplicar/arquivar/favorito/pesquisa (sem ainda import/export); marcar Fase 1 itens concluídos no roadmap; clang-format; commit `feat: full workspace CRUD and organization`.

### Task 4: Importação/exportação JSON versionada

**Files:** Create `src/application/workspace_serializer.h/.cpp`, `tests/tst_workspace_serializer.cpp`; Modify `src/infrastructure/workspace_repository.*`, `src/presentation/workspace_list_model.*`, `src/qml/Main.qml`, `docs/ROADMAP.md`, `docs/SECURITY.md`.

**Interfaces:**
- Consumes: `Workspace`, `LaunchEntry`, `WindowLayout`, `Automation` (Task 2).
- Produces: `WorkspaceSerializer::exportWorkspace(const Workspace&, QList<LaunchEntry>, std::optional<WindowLayout>, QList<Automation>) -> QJsonObject` com `{"format":"org.linuxcontext.workspace","schemaVersion":1,"workspace":{...}}`.
- Produces: `WorkspaceSerializer::validate(const QByteArray& data, QString* error) -> bool` (máx. 1 MiB, `schemaVersion == 1`, `format` exacto, tipos obrigatórios, paths absolutos ou relativos sem `..`, argumentos sem `;`/`|`/`` ` ``/`$()`; rejeitar chaves desconhecidas no nível raiz).
- Produces: `WorkspaceSerializer::importWorkspace(const QByteArray&, WorkspaceRepository* repo, QString* error) -> std::optional<Workspace>` — transaccional, não altera dados se falhar.

- [ ] **Step 1:** Escrever testes: round-trip export→validate→import; JSON com `schemaVersion: 2` rejeitado; >1 MiB rejeitado; campo desconhecido rejeitado; path `../../etc/passwd` rejeitado; argumento `foo; rm -rf /` rejeitado; BD inalterada após falha.
- [ ] **Step 2:** Rodar teste e confirmar falha.
- [ ] **Step 3:** Implementar serializer/validador e `importWorkspace()` com transacção no repositório; ligar botões Exportar/Importar no QML com `FileDialog` e mensagem de erro/sucesso.
- [ ] **Step 4:** build + ctest + (se disponível) qmllint; verificar que BD não muda em caso de erro.
- [ ] **Step 5:** clang-format, actualizar docs, commit `feat: versioned workspace import/export`.

### Task 5: Lançamento seguro de aplicações, ficheiros e URLs

**Files:** Create `src/domain/ports/application_launcher.h`, `src/infrastructure/xdg_desktop_entry.h/.cpp`, `src/infrastructure/process_launcher.h/.cpp`, `src/application/activation_service.h/.cpp`, `tests/tst_activation_service.cpp`; Modify `src/CMakeLists.txt`, `tests/CMakeLists.txt`, top-level `CMakeLists.txt`, `src/qml/Main.qml`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: `LaunchEntry` (Task 2).
- Produces: `enum class LaunchStatus { Launched, MissingApplication, InvalidEntry, Failed, Cancelled, TimedOut }`; `struct LaunchResult { LaunchStatus status; QString message; }`.
- Produces: `class ApplicationLauncher` (port) com `virtual void launch(const LaunchEntry&, std::function<void(LaunchResult)>) = 0`, `virtual void cancel() = 0`.
- Produces: `ProcessLauncher : ApplicationLauncher` com `QProcess`, `start(program, arguments)`, timeout 30 s, `cancel()`; `XdgDesktopEntry::find(const QString& desktopId) -> std::optional<XdgDesktopEntry>` lendo XDG_DATA_DIRS + `~/.local/share/applications`, parseando `Exec`/`Icon`/`Name`/`NoDisplay`/`TryExec`, expandindo `%f/%F/%u/%U` com **paths validados** e rejeitando `%` desconhecidos.
- Produces: `ActivationService::preview(workspaceId) -> QStringList` e `activate(workspaceId, std::function<void(LaunchResult, int index)> callback) -> void` assíncrono; abrir URLs com `QDesktopServices::openUrl` e ficheiros/pastas com paths existentes.
- NUNCA usar `sh -c`; `Exec` com `sh -c` deve ser recusado com `InvalidEntry`.

- [ ] **Step 1:** Escrever testes: entrada com desktopId inexistente → `MissingApplication`; `Exec=sh -c ...` → `InvalidEntry`; caminho com espaços e aspas → argumentos preservados; ficheiro inexistente → `Failed`; cancelamento e timeout → `Cancelled`/`TimedOut` (usar fake launcher nos testes de serviço, launcher real apenas em teste de integração manual).
- [ ] **Step 2:** Rodar teste e confirmar falha.
- [ ] **Step 3:** Implementar port, parser XDG, launcher com QProcess, serviço assíncrono e pré-visualização no QML com lista de acções e resultados por item.
- [ ] **Step 4:** build + ctest; teste manual com `.desktop` real (ex.: konsole) e registar resultado no relatório.
- [ ] **Step 5:** clang-format, actualizar roadmap, commit `feat: safe async activation pipeline`.

### Task 6: Backend KWin / Plasma Wayland e capacidades

**Files:** Create `src/domain/ports/window_manager_backend.h`, `src/infrastructure/kwin/kwin_window_backend.h/.cpp`, `src/infrastructure/kwin/script/*` (`metadata.json`, `contents/code/main.js`), `src/infrastructure/window_protocol.h/.cpp`, `tests/tst_window_protocol.cpp`, `docs/capability-matrix.md`; Modify `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `docs/PLATFORM_SUPPORT.md`, `docs/ROADMAP.md`, `docs/decisions/ADR-0004-window-backend.md`.

**Interfaces:**
- Consumes: `WindowLayout`/`WindowRule` (Task 2).
- Produces: `enum class Capability { EnumerateWindows, MoveResizeWindows, SwitchVirtualDesktop, MoveWindowBetweenDesktops, IdentifyDisplays }`; `enum class CapabilityStatus { Supported, Unsupported, Unavailable, PermissionRequired, Failed }`; `struct WindowInfo { QString id, appId, title; QRect geometry; int desktop, screen; }`; `struct BackendResult { CapabilityStatus status; QString message; QList<WindowInfo> windows; }`.
- Produces: `class WindowManagerBackend` port com `backendId()`, `capabilities()`, `listWindows(callback)`, `captureLayout(callback)`, `restoreLayout(const WindowLayout&, callback)`; todos assíncronos.
- Produces: protocolo local versionado (`org.linuxcontext.kwin.v1`) entre app e script, com comandos `list`, `capture`, `restore`, `move`, `switchDesktop`; instalação do script por utilizador em `$XDG_DATA_HOME/kwin/scripts/linux-context/` sem root; script valida pedidos e não executa comandos externos.

- [ ] **Step 1:** Consultar documentação oficial KWin (develop.kde.org) para confirmar API/DBus disponível; escrever testes do protocolo: serialização/desserialização de comandos e resultados, erro de versão, janela desaparecida, capacidade ausente → `Unsupported`, timeout → `Failed`.
- [ ] **Step 2:** Rodar testes e confirmar falha.
- [ ] **Step 3:** Implementar port, backend KWin com detecção de sessão/compositor/versão, script versionado e instalador por utilizador; `captureLayout`/`restoreLayout` com tolerância a janelas tardias e estado explícito para janelas não movíveis.
- [ ] **Step 4:** build + ctest; verificar objectos D-Bus com `busctl --user` e executar app em sessão Wayland real, capturando logs; se o ambiente não permitir controlo real, documentar limitação com evidência (sem fingir sucesso).
- [ ] **Step 5:** clang-format, escrever matriz de capacidades e ADR-0004; commit `feat: KWin backend with explicit capabilities`.

### Task 7: Interface de gestão completa e estados visuais

**Files:** Modify `src/qml/Main.qml`, `src/presentation/workspace_list_model.*`, `src/application/activation_service.h/.cpp`; Create `tests/tst_workspace_list_model.cpp`, `docs/screenshots/README.md`.

- [ ] **Step 1:** Escrever testes C++ do modelo: papéis novos, filtro de pesquisa, favorito, arquivar/duplicar, sinais `countChanged`/`errorMessageChanged`, pré-visualização de acções.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Ligar QML: diálogo de edição com nome/descrição/ícone/cor/etiquetas, botões duplicar/arquivar/favorito, pesquisa, pré-visualização e resultados de activação, painel de capacidades do compositor; estados vazio/carregamento/erro/sucesso, navegação por teclado e `Accessible.name`.
- [ ] **Step 4:** build + ctest + qmllint (se disponível); abrir app em Wayland e validar temas claro/escuro, texto longo e escala; guardar capturas em `docs/screenshots/` quando possível.
- [ ] **Step 5:** clang-format, actualizar `docs/TESTING.md` com resultados, commit `feat: complete management UI and visual states`.

### Task 8: Personalização e preferências

**Files:** Create `src/infrastructure/settings.h/.cpp`, `src/presentation/settings_model.h/.cpp`, `src/qml/Preferences.qml`, `tests/tst_settings.cpp`; Modify `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp`, `docs/CUSTOMIZATION.md`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: KF6::ConfigCore/ConfigGui, KF6::GlobalAccel (quando disponível).
- Produces: `Settings` com `theme()` (`System`/`Light`/`Dark`), `density()`, `viewMode()` (`List`/`Grid`), `confirmBeforeActivate()`, `shortcut()`; persistência via `KConfigGroup`; `SettingsModel` expõe propriedades e `Q_INVOKABLE` setters ao QML.

- [ ] **Step 1:** Escrever testes de persistência/values por omissão e de alteração de tema densidade e atalho com ficheiro temporário (`KConfig::openConfig` com path isolado).
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar Settings/SettingsModel, aplicar tema (Kirigami/Qt Quick Controls palette), densidade e grelha/lista no QML, página Preferências com confirmação por acção e atalho configurável; ligar ao `main.cpp`.
- [ ] **Step 4:** build + ctest + verificação visual em Wayland com tema claro/escuro; registar resultados.
- [ ] **Step 5:** clang-format, actualizar docs, commit `feat: user preferences and customization`.

### Task 9: Motor de automatização

**Files:** Create `src/domain/automation_action.h`, `src/application/automation_engine.h/.cpp`, `src/infrastructure/automation_repository.h/.cpp`, `tests/tst_automation_engine.cpp`, `src/qml/AutomationEditor.qml`; Modify `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/qml/Main.qml`, `docs/ROADMAP.md`, `docs/SECURITY.md`.

**Interfaces:**
- Consumes: `Automation`, `AutomationAction`, `LaunchEntry` (Tasks 2, 5), `ActivationService`.
- Produces: `enum class TriggerKind { Manual, SessionStart, FileAppeared, Timer }`; `struct AutomationRun { QString id; QDateTime startedAt, finishedAt; QString status; QStringList log; }`; `AutomationEngine::run(const Automation&, callback)`, `cancel(runId)`, `history() -> QList<AutomationRun>`; acções tipadas (`launch`, `delay`, `setDesktop`, `openUrl`) com validação e confirmação para destrutivas; triggers com `consentGiven` obrigatório para `FileAppeared`/`Timer`.

- [ ] **Step 1:** Escrever testes: sequência com atraso executa por ordem; cancelamento pára e regista `Cancelled`; acção desconhecida regista falha sem executar; trigger sem consentimento é recusado; histórico persistido e limitado.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar engine assíncrono (QTimer + callbacks, sem bloquear GUI), repositório de histórico e editor QML com lista de acções, atrasos, gatilhos e consentimento.
- [ ] **Step 4:** build + ctest + verificação manual do fluxo; registar logs.
- [ ] **Step 5:** clang-format, actualizar docs, commit `feat: auditable automation engine`.

### Task 10: API de plugins e confiança

**Files:** Create `src/domain/plugin_manifest.h`, `src/infrastructure/plugin_registry.h/.cpp`, `tests/tst_plugin_registry.cpp`, `src/qml/Plugins.qml`; Modify `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp`, `docs/CUSTOMIZATION.md`, `docs/SECURITY.md`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: KF6::I18n, QJson.
- Produces: `PluginManifest::parse(const QByteArray&, QString*) -> std::optional<PluginManifest>` com `id` reverse-DNS, `name`, `version`, `author`, `license`, `apiVersion`, `capabilities` (`QStringList`), `description`; `PluginRegistry::discover()`, `trust(id)`, `untrust(id)`, `setEnabled(id, bool)`, `trusted()`, `available()`; descoberta em `$XDG_DATA_HOME/linuxcontext/plugins/*.json`; nenhum código carregado.

- [ ] **Step 1:** Escrever testes: manifesto válido; ID inválido rejeitado; `apiVersion` incompatível rejeitado; capacidade desconhecida rejeitada; plugin não confiável permanece desactivado; confiar e activar persiste.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar parser, registry com ficheiro de confiança em `$XDG_CONFIG_HOME`, UI de listagem com origem/autor/capacidades e aviso antes de confiar; documentar que plugins nativos não são carregados nesta fase (API declarativa apenas).
- [ ] **Step 4:** build + ctest + verificação visual; registar resultados.
- [ ] **Step 5:** clang-format, actualizar docs, commit `feat: versioned plugin metadata and trust`.

### Task 11: Detecção de outros compositores e matriz

**Files:** Create `src/infrastructure/desktop_environment.h/.cpp`, `src/infrastructure/compositor_backends.h/.cpp`, `tests/tst_desktop_environment.cpp`; Modify `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/ROADMAP.md`, `docs/decisions/ADR-0005-portability.md`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`.

**Interfaces:**
- Produces: `enum class Compositor { PlasmaWayland, PlasmaX11, GnomeWayland, Sway, Hyprland, Unknown }`; `DesktopEnvironment::detect() -> Compositor`; `CompositorBackends::capabilities(Compositor) -> QSet<Capability>`; detectar apenas por variáveis de ambiente/serviços disponíveis; nenhuma acção de janela fora do backend validado.

- [ ] **Step 1:** Escrever testes com ambientes simulados (XDG_CURRENT_DESKTOP, WAYLAND_DISPLAY, XDG_SESSION_TYPE, HYPRLAND_INSTANCE_SIGNATURE, SWAYSOCK) e mapeamento de capacidades explícito.
- [ ] **Step 2:** Rodar e confirmar falha.
- [ ] **Step 3:** Implementar detecção e matriz; UI mostra "não suportado/por validar" com valores reais; documentar que GNOME/Sway/Hyprland não têm POC e não devem ser anunciados como suporte completo.
- [ ] **Step 4:** build + ctest; confirmar detecção na sessão real (`XDG_SESSION_TYPE=wayland`, Plasma).
- [ ] **Step 5:** clang-format, actualizar docs/ADR, commit `feat: compositor detection and honest capability matrix`.

### Task 12: Lançamento, embalagem e auditoria final

**Files:** Create `org.linuxcontext.LinuxContext.metainfo.xml`, `src/qml/icons/` ou `icons/hicolor/scalable/apps/org.linuxcontext.LinuxContext.svg`, `flatpak/org.linuxcontext.LinuxContext.yaml`, `.github/workflows/ci.yml`, `po/linux-context.pot`, `docs/SECURITY_AUDIT.md`; Modify `CMakeLists.txt`, `README.md`, `docs/RELEASE_CHECKLIST.md`, `docs/ROADMAP.md`, `docs/REFERENCES.md`.

- [ ] **Step 1:** Verificar requisitos do checklist: metainfo válido (`appstreamcli validate`), ícone, traduções base, manifesto Flatpak, CI com configure/build/test/format/lint, auditoria de subprocessos e paths.
- [ ] **Step 2:** Implementar ficheiros e ligar instalação CMake; actualizar README/roadmap com estado real (marcar apenas concluído o que tem código e testes).
- [ ] **Step 3:** Rodar `cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure`, `clang-format --dry-run -Werror` nos ficheiros alterados, `clang-tidy` quando viável; validar metainfo e JSON/YAML.
- [ ] **Step 4:** Revisão final de todo o branch por subagente; corrigir achados críticos/importantes; relatório final com decisões, ficheiros, testes, limitações e riscos.
- [ ] **Step 5:** Commit `feat: packaging, CI and release documentation`.

---

### Task 13: Fechar minors finais, validar Release e estática

**Files:** Modify `src/qml/Main.qml`, `src/application/automation_engine.cpp`, `tests/tst_automation_engine.cpp`, `docs/RELEASE_CHECKLIST.md`, `docs/ROADMAP.md`, `docs/TESTING.md` (conforme evidência real).

**Interfaces:**
- Consumes: `AutomationEngine::saveAutomation(workspaceId, id, name, trigger, enabled, actions)` (Task 9); `activationService.layoutStatus` (Task 12).
- Produces: nada novo — apenas correcções e verificação.

- [ ] **Step 1:** Corrigir os dois minors do re-review final: (a) botões «Capturar janelas»/«Repor janelas» em `Main.qml` não devem abrir o diálogo modal de resultados — o estado real já está em `activationService.layoutStatus`; (b) `saveAutomation()` deve rejeitar `target` não vazio em acções `delay`, espelhando a validação do serializador, com teste em `tst_automation_engine.cpp`.
- [ ] **Step 2:** Rodar `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`; registar resultado exacto.
- [ ] **Step 3:** Executar as verificações estáticas disponíveis (`clang-tidy` com a compile DB filtrada como no CI; `clazy` se compatível) e validadores de metadados; registar output. `qmllint` e `flatpak-builder` não estão instalados — documentar sem inventar sucesso.
- [ ] **Step 4:** Actualizar `RELEASE_CHECKLIST.md`, `ROADMAP.md` e `TESTING.md` apenas com itens verificados; manter por fazer o que exige ambiente/credenciais externas (Flatpak, GitHub Actions, assinatura, licenças de terceiros, XWayland, backends GNOME/Sway/Hyprland) com uma nota factual. Não marcar fases 7-8 como concluídas.
- [ ] **Step 5:** `git clang-format --diff HEAD` limpo, commit `fix: close residual findings and verify release build`.

---

### Task 14: Precisão final da documentação

**Files:** Modify `docs/RELEASE_CHECKLIST.md`, `docs/TESTING.md`.

- [ ] **Step 1:** Clearly state that `clang-tidy`/`clazy-standalone` analysed `src/*.cpp` only (17 files, same scope as CI), not `tests/*.cpp`; replace "nenhum aviso novo veio das linhas alteradas" with a scope-qualified claim.
- [ ] **Step 2:** Document that `activationService.layoutStatus` persists until the next capture/restore (accepted UX behaviour; stale *results* dialog was removed in Task 13).
- [ ] **Step 3:** Verify `ctest --preset dev`, `ctest --preset release`, `git clang-format --diff HEAD`, commit `docs: clarify static-analysis scope and layout status`.

---

### Task 15: Traduzir nota de layoutStatus

**Files:** Modify `docs/TESTING.md`.

- [ ] **Step 1:** Traduzir para português europeu a frase em `docs/TESTING.md:131`, mantendo o identificador `activationService.layoutStatus` e a referência "Task 13".
- [ ] **Step 2:** Confirmar `ctest --preset dev` e `ctest --preset release` (11/11) e `git clang-format --diff HEAD`; commit `docs: translate layout status note`.
