# Release Candidate 0.1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

> Sincronização 2026-11-29: os 47 passos abaixo foram marcados `[x]` com base nos commits
> `0ca2740..e8e2268` (trabalho concluído); o conteúdo histórico não foi alterado.
> **Actualização Fase 10/Task 9:** a afirmação «tema corrigido com a evidência obtida» no Step 1
> abaixo está **superseded** — o sintoma histórico não se reproduziu e nenhuma correcção do tema
> `Light` é reivindicada. Ver `docs/evidence/p10-theme-a11y.md` e ADR-0012 §D.

**Goal:** Tornar o `0.1.0` technical preview um Release Candidate técnico para Plasma 6/Wayland, com persistência atómica, repetição após reinício, permissões, CI Debug+Release, interface legível no tema claro e documentação honesta.

**Architecture:** As correções ficam nas camadas existentes (repositórios SQLite, motor/gatilhos em C++, modelos Q_INVOKABLE, QML de apresentação). Nenhuma nova dependência, serviço, plugin nativo, root, rede, assinatura ou tag. A validação real em KWin/Krigami é executada na sessão viva com artefactos e classificação explícita de evidência.

**Tech Stack:** C++20, Qt 6.12, KDE Frameworks 6, QML/Kirigami, CMake/Ninja presets `dev`/`release`, CTest/Qt Test, clang-format/tidy, qmllint, `kwin-mcp` em sessão live.

**Spec:** `docs/superpowers/specs/2026-11-29-release-candidate-design.md` (inclui as decisões do builder-check).

## Global Constraints

- Não publicar release, criar tag, assinar artefactos nem alterar identidade (`Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org`).
- Não activar adaptadores Sway/Hyprland/GNOME em produção; continuar `unverified`.
- Não mudar `umask` global; não exigir root; não adicionar telemetria/rede/sync.
- Não promover correspondências `Weak`/`Probable`; falha fechada e tudo-ou-nada no restauro.
- Não apresentar backend falso, KWin virtual ou sessão simulada como prova de compositor real/físico.
- Depois de cada tarefa: `cmake --build --preset dev`, `ctest --preset dev`; C++ alterado passa por `clang-format`; QML alterado passa por `qmllint`.
- Mensagens de erro e rótulos visíveis em português, como o resto do projecto.
- Commits separados por tarefa, com mensagem `feat:`/`fix:`/`docs:`/`ci:` curta.

## Review Focus

1. **Falha no meio de um rascunho:** se a segunda escrita falha, nenhuma das escritas anteriores pode persistir — teste com gatilho SQLite `RAISE(ABORT)` na tarefa 1.
2. **ID de perfil/regra de outro workspace:** não pode apagar nem reatribuir registos de outro contexto — teste de isolamento na tarefa 1.
3. **Ficheiros e pastas com permissão larga ou symlink:** a abertura deve falhar ou corrigir apenas a pasta da aplicação — teste na tarefa 2.
4. **Repetição depois de reinício:** histórico antigo sem origem gravada não deve ser repetível; consentimento revogado deve bloquear — testes na tarefa 3.
5. **Tema `Light`:** campos de texto/ spinboxes devem ter fundo claro e texto escuro; teste visual real + `qmllint` na tarefa 6.
6. **CI que "passa" sem testar Release:** ambas as matrizes devem configurar, compilar e correr `ctest` — verificação na tarefa 8 (local + leitura do workflow).

---

### Task 1: Persistência atómica do rascunho de layout

**Files:**
- Modify: `src/infrastructure/workspace_repository.h` (nova declaração pública)
- Modify: `src/infrastructure/workspace_repository.cpp` (implementação transaccional)
- Modify: `src/presentation/workspace_list_model.cpp:752-767` (`saveLayoutDraft` usa o novo método)
- Test: `tests/tst_workspace_repository.cpp`, `tests/tst_workspace_list_model.cpp`

**Interfaces:**
- Consumes: `insertProfile(const LayoutProfile&, const QString&, QString*)`, `insertUserRule(const UserMatchRule&, const QString&, QString*)`, `LayoutProfile`, `UserMatchRule`, `WorkspaceListModel::validateLayoutDraft`.
- Produces: `bool WorkspaceRepository::saveLayoutDraft(const QString& workspaceId, const QList<LayoutProfile>& profiles, const QList<UserMatchRule>& rules, QString* error = nullptr);` — uma única transacção; IDs com workspace diferente são tratados como novos (`QUuid`); perfis/regras ausentes do rascunho **não** são apagados.

- [x] **Step 1: Escrever teste falhante de transacção** em `tests/tst_workspace_repository.cpp`, slot `saveLayoutDraftRollsBackWholeDraftOnFailure()`: criar workspace, semear 1 perfil + 1 regra, criar trigger SQLite `BEFORE INSERT ON match_rules ... SELECT RAISE(ABORT, 'inject')`, chamar `saveLayoutDraft` com 2 perfis e 2 regras novas, verificar `false`, erro não vazio, e que a leitura devolve exaktamente os registos semeados. Remover o trigger no fim.
- [x] **Step 2: Verificar que falha** — `cmake --build --preset dev && ctest --preset dev -R workspace-repository --output-on-failure`; esperado: compilação falha por método inexistente.
- [x] **Step 3: Implementar** `WorkspaceRepository::saveLayoutDraft()`: uma transacção; para cada perfil/regra faz `DELETE ... WHERE id = :id AND workspace_id = :workspace_id` seguido de `insertProfile`/`insertUserRule` com `workspaceId` da chamada; rollback em qualquer falha; erroSQLite devolvido em `error`.
- [x] **Step 4: Teste de isolamento** em `tests/tst_workspace_list_model.cpp`, slot `saveLayoutDraftKeepsOtherWorkspaceRecords()`: criar dois workspaces, guardar perfis/regras no primeiro, chamar `saveLayoutDraft` no segundo com IDs do primeiro; verificar que o primeiro mantém os seus registos e que o segundo tem novos IDs. Ajustar `WorkspaceListModel::saveLayoutDraft()` para resolver todos os IDs uma só vez (`resolvedRecordId` com as listas existentes de cada workspace) e chamar o novo método do repositório.
- [x] **Step 5: Verificar** — `cmake --build --preset dev && ctest --preset dev -R 'workspace-repository|workspace-list-model' --output-on-failure`; esperado: PASS.
- [x] **Step 6: Commit** — `git add src/infrastructure/workspace_repository.{h,cpp} src/presentation/workspace_list_model.cpp tests/tst_workspace_repository.cpp tests/tst_workspace_list_model.cpp && git commit -m "fix: make layout draft saves atomic"`.

### Task 2: Permissões do diretório e sidecars SQLite

**Files:**
- Modify: `src/infrastructure/file_permissions.h` (helper de directório)
- Modify: `src/infrastructure/database.cpp` (`open`, `restrictFilePermissions`)
- Test: `tests/tst_schema_migrations.cpp`

**Interfaces:**
- Consumes: `FilePermissions::restrictToOwner(const QString&)`, `QFileInfo::isSymLink()`.
- Produces: `bool FilePermissions::ensurePrivateDirectory(const QString& path, QString* error = nullptr)` — rejeita symlink, cria se necessário, aplica `0700` apenas ao directório indicado, devolve erro legível.

- [x] **Step 1: Testes falhantes** em `tests/tst_schema_migrations.cpp`: (a) `databaseFilesAreOwnerOnly()` — depois de `initialize()`, verificar `QFile::permissions()` da BD e, se existirem, `-wal`/`-shm` contêm `ReadOwner|WriteOwner` e não contêm bits de grupo/outros; (b) `symlinkedDataDirectoryIsRejected()` — criar directório real e symlink para ele, abrir `Database` no caminho do symlink, verificar `open/initialize` devolve `false` e erro menciona pasta/symlink.
- [x] **Step 2: Verificar que falham** — `cmake --build --preset dev && ctest --preset dev -R schema-migrations --output-on-failure`; esperado: falha nos novos slots.
- [x] **Step 3: Implementar** `ensurePrivateDirectory()` em `file_permissions.h`; em `Database::open()`, chamá-lo com `QFileInfo(m_path).absolutePath()` antes de abrir, falhando com erro; pré-criar `-wal`/`-shm` com `QFile` e aplicar `0600`; manter `restrictFilePermissions()` depois de `PRAGMA journal_mode = WAL` e depois das migrações.
- [x] **Step 4: Verificar** — `cmake --build --preset dev && ctest --preset dev -R schema-migrations --output-on-failure`; esperado: PASS. Confirmar que nenhum `chmod` é aplicado a pais de `XDG_DATA_HOME`.
- [x] **Step 5: Commit** — `git add src/infrastructure/file_permissions.h src/infrastructure/database.cpp tests/tst_schema_migrations.cpp && git commit -m "fix: enforce private data directory and SQLite sidecars"`.

### Task 3: Repetição persistente após reinício

**Files:**
- Modify: `src/domain/automation_action.h` (`AutomationRun`: dois campos de origem)
- Modify: `src/infrastructure/database.cpp` (migração 7)
- Modify: `src/infrastructure/automation_repository.cpp` (`saveRun`, `history`)
- Modify: `src/application/automation_engine.cpp` (construtor, `repeat`, `runHistory`)
- Test: `tests/tst_automation_engine.cpp`, `tests/tst_schema_migrations.cpp`

**Interfaces:**
- Consumes: `AutomationRepository::history()`, `saveRun()`, `WorkspaceRepository::automations()`, `AutomationEngine::run()`.
- Produces: `AutomationRun::sourceWorkspaceId`, `AutomationRun::sourceAutomationId` (QString, vazios para rascunhos/registos legados); `AutomationEngine::repeat()` passa a usar a automatização actual da BD e consentimento **actual**, nunca o booleano da execução original.

- [x] **Step 1: Testes falhantes** em `tests/tst_automation_engine.cpp`: (a) slot `repeatWorksAfterEngineRestart()` — gravar automatização `manual` com acção `launch`, correr, esperar `Completed`, destruir o engine, criar um novo `AutomationEngine` sobre os mesmos repositórios, chamar `repeat(runId)` e verificar novo UUID, `Completed` e novo lançamento; (b) slot `legacyHistoryWithoutSourceIsNotRepeatable()` — inserir manualmente uma linha em `automation_history` sem origem, construir engine e verificar `repeat()` devolve vazio com erro Que explica a ausência de origem; (c) aditar em `tests/tst_schema_migrations.cpp` a verificação de que a migração 7 cria as duas colunas com `DEFAULT ''` e que uma BD legada com dados é migrada sem perda.
- [x] **Step 2: Verificar que falham** — `cmake --build --preset dev && ctest --preset dev -R 'automation-engine|schema-migrations' --output-on-failure`.
- [x] **Step 3: Migração e persistência** — adicionar 7 à lista de versões e `runMigration(7)` com `ALTER TABLE automation_history ADD COLUMN source_workspace_id TEXT NOT NULL DEFAULT ''` e `source_automation_id` idem; `saveRun` escreve os dois campos; `history()` lê as duas colunas (`SELECT id, started_at, finished_at, status, log, source_workspace_id, source_automation_id`).
- [x] **Step 4: Motor** — no construtor, para cada run com `sourceAutomationId` não vazio, preencher `m_runSources` com `qMakePair(Automation{id, workspaceId}, false)` e `m_keyByRunId` com o id da automatização; em `finish()`, copiar os campos de origem do `PendingRun` para o `AutomationRun` gravado; em `repeat()`: exigir run `Completed`, origem não vazia, automatização existente e `enabled`; para gatilhos que exigem consentimento, exigir `consentGiven && consentRevisionAtGrant == consentRevision` na entidade lida; chamar `run(stored, stored.id, {}, needsConsent(kind))`; em `runHistory()`, usar `sourceAutomationId` para `isDraft`/`repeatable`. Rascunhos continuam com origem vazia e não repetíveis.
- [x] **Step 5: Revisar consentimento** — actualizar `repeatReevaluatesPermissionsAndConsent()` e `repeatRequiresCompletedAndCreatesNewUuid()` para o novo contrato (consentimento actual, não o da execução antiga); verificar que `repeatRefusesWhenSourceUnavailable()` continua a passar.
- [x] **Step 6: Verificar** — `cmake --build --preset dev && ctest --preset dev -R 'automation-engine|schema-migrations' --output-on-failure`; depois `ctest --preset dev` completo.
- [x] **Step 7: Commit** — `git add src/domain/automation_action.h src/infrastructure/database.cpp src/infrastructure/automation_repository.cpp src/application/automation_engine.cpp tests/tst_automation_engine.cpp tests/tst_schema_migrations.cpp && git commit -m "fix: persist automation run source for repeat after restart"`.

### Task 4: Endurecimento do ciclo de vida dos gatilhos

**Files:**
- Modify: `src/application/automation_trigger_dispatcher.cpp` (registo e disparo de `FileAppeared`/`Timer`)
- Test: `tests/tst_automation_triggers.cpp`

**Interfaces:**
- Consumes: `AutomationPathGuard::insideAllowedRoots()`, `AutomationEngine::run()`, `allowedNow()`.
- Produces: registos com `status` explícito quando o caminho não é seguro; `FileAppeared` usa sempre o directório-mãe canonicalizado e revalida o caminho antes de disparar; `Timer` substitui timers anteriores no mesmo `registerTriggers()`.

- [x] **Step 1: Testes falhantes** em `tests/tst_automation_triggers.cpp`: (a) slot `fileTriggerRejectsParentSymlinkSwap()` — criar ficheiro permitido, registar gatilho, substituir o directório-mãe por symlink para fora das raízes permitidas, gerar novo ficheiro e verificar que nenhuma execução extra ocorre e o estatuto passa a `trigger path invalid/unavailable`; (b) slot `timerRebuildReplacesOldTimers()` — com `engine.setCooldownMs(0)`, registar timer a 100 ms, mudar `triggerIntervalMs` para 200 ms, voltar a registar e esperar 350 ms com `QTRY_VERIFY_WITH_TIMEOUT`; verificar no máximo 2 execuções (um timer novo, não acumulação do antigo).
- [x] **Step 2: Verificar que falham** — `cmake --build --preset dev && ctest --preset dev -R automation-triggers --output-on-failure`.
- [x] **Step 3: Implementar** — em `registerFileAppeared()`, guardar o directório canonicalizado (`QFileInfo(...).absolutePath()` → `QDir::canonicalPath()`), verificar `safeTriggerPath()` também sobre o directório canonicalizado; em `onDirectoryChanged()`, revalidar `safeTriggerPath(m_paths.value(id))` e o directório canonicalizado actual antes de `fire()`, e deduplicar eventos repetidos para o mesmo ficheiro; em `registerTimer()`, validar limites e garantir um timer por id; reportar falha de `addPath()` com `qCWarning` incluindo o caminho.
- [x] **Step 4: Verificar** — `cmake --build --preset dev && ctest --preset dev -R automation-triggers --output-on-failure`; confirmar que os testes existentes de consentimento revogado e `SessionStart` continuam a passar.
- [x] **Step 5: Commit** — `git add src/application/automation_trigger_dispatcher.cpp tests/tst_automation_triggers.cpp && git commit -m "fix: harden automatic trigger lifecycle"`.

### Task 5: Medir leituras síncronas de consentimento

**Files:**
- Test: `tests/tst_automation_triggers.cpp`
- Docs (após medição real): `docs/TESTING.md`

**Interfaces:**
- Consumes: `AutomationTriggerDispatcher::registeredTriggers()`, `AutomationEngine::consentValid()`.

- [x] **Step 1: Teste de medição** — slot `synchronousConsentChecksStayCheap()`: com um workspace/automatização gravados, medir com `QElapsedTimer` 50 chamadas públicas a `AutomationEngine::consentValid()` e 50 leituras `WorkspaceRepository::automations()` (o trabalho que `allowedNow()` faz), imprimir `qDebug()` com a média e verificar `< 100 ms` no total (limite generoso, apenas contra regressão patológica). `allowedNow()` é privado: não o expor só para o teste.
- [x] **Step 2: Verificar** — `cmake --build --preset dev && ctest --preset dev -R automation-triggers -V`; registar o valor medido.
- [x] **Step 3: Decisão** — se o valor for < 1 ms por chamada, manter as leituras síncronas (revogação imediata) e documentar a medição em `docs/TESTING.md`; caso contrário, parar e registar o problema em vez de tornar tudo assíncrono sem evidência.
- [x] **Step 4: Commit** — `git add tests/tst_automation_triggers.cpp docs/TESTING.md && git commit -m "test: measure synchronous consent lookups"`.

### Task 6: Tema `Light` legível no editor e verificação QML

**Files:**
- Modify: `src/qml/Main.qml` (paleta comum da janela) e/ou `src/qml/LayoutEditor.qml` (apenas se a causa não for global)
- Test/evidence: `qmllint`, captura real em Plasma Wayland

**Interfaces:**
- Consumes: `SettingsModel` propriedades `textColor`, `backgroundColor`, `highlightColor`, `highlightedTextColor`, `disabledTextColor`, `applicationPalette`.

- [x] **Step 1: Reproduzir** — iniciar a app em sessão Wayland real com tema `Light` (perfil isolado), abrir "Editor de disposição", adicionar um perfil e observar fundo/texto dos `Controls.TextField`/`SpinBox`. Guardar captura em `docs/screenshots/` com nome `p9-light-editor-before.png` (ou registar o bloqueio com o comando usado).
- [x] **Step 2: Corrigir** — binding explícito da paleta da `ApplicationWindow` em `src/qml/Main.qml` (`palette.window`, `palette.windowText`, `palette.base`, `palette.text`, `palette.button`, `palette.highlight`, `palette.highlightedText`) às cores expostas por `settingsModel`; se os controlos do editor ignorarem a paleta da janela, aplicar o mesmo conjunto uma vez num componente partilhado dentro de `LayoutEditor.qml` e usá-lo nos campos, sem duplicar bindings em todas as páginas.
- [x] **Step 3: Verificar sintaxe** — `/usr/lib/qt6/bin/qmllint src/qml/*.qml`; esperado: nenhum erro.
- [x] **Step 4: Verificar visualmente** — repetir o passo 1 no tema `Light` e no `Dark`; guardar `p9-light-editor-after.png`/`p9-dark-editor-after.png` e descrever contraste observado em `docs/TESTING.md`. Verificar também o estado vazio (sem perfis), conteúdo longo e que os botões continuam acessíveis por teclado.
- [x] **Step 5: Commit** — `git add src/qml/Main.qml src/qml/LayoutEditor.qml docs/TESTING.md docs/screenshots/ && git commit -m "fix: make editor fields readable in Light theme"`.

### Task 7: Validação real de restauro e perfis em KWin

**Files:**
- Evidence/docs: `docs/TESTING.md`, `docs/INTEGRATION_PROCEDURE.md`, `docs/capability-matrix.md`, `docs/ROADMAP.md`

**Interfaces:**
- Consumes: procedimento em `docs/INTEGRATION_PROCEDURE.md`, `kwin-mcp` sessão **live**, `dbus-monitor`.

- [x] **Step 1: Ligar sessão live** com `session_connect(enable_accessibility=true, keep_screenshots=true)`; registar `window_geometry` inicial de todas as janelas pré-existentes. Não fechar nem mover janelas alheias.
- [x] **Step 2: Executar o ciclo** exacto dos passos 2–8 do procedimento com PIDs isolados e `XDG_DATA_HOME`/`XDG_CONFIG_HOME` próprios. Guardar log D-Bus, geometrias e capturas em `/tmp/opencode/` e `docs/screenshots/`.
- [x] **Step 3: Exercitar perfis** — com o mesmo contexto, tentar `listDisplays` via backend real e um restauro por perfil gravado; verificar geometria antes/depois. Se a sessão não permitir reinício do compositor, usar KWin virtual de dois ecrãs **rotulado como virtual** e manter "perfil em KWin real" como `unverified`.
- [x] **Step 4: Classificar evidência** — atualizar `docs/TESTING.md` com a data, comandos, IDs, geometrias e resultado; actualizar `docs/capability-matrix.md` e `docs/ROADMAP.md` sem promover `Weak`/`Probable` nem fingir monitor físico; limpar com `session_stop`.
- [x] **Step 5: Commit** — `git add docs/TESTING.md docs/INTEGRATION_PROCEDURE.md docs/capability-matrix.md docs/ROADMAP.md docs/screenshots/ && git commit -m "docs: record real KWin RC validation"`.

### Task 8: CI completo (Debug + Release) e validações estáticas

**Files:**
- Modify: `.github/workflows/ci.yml`

**Interfaces:**
- Consumes: presets `dev`/`release`, `/usr/lib/qt6/bin/qmllint`, `tools/plugin_tool.cpp`, exemplos em `docs/PLUGIN_DEVELOPMENT.md`.

- [x] **Step 1: Verificar estado actual** — ler o workflow e confirmar que só existe configuração/build/test de `dev` e que não há passo de `qmllint`.
- [x] **Step 2: Adicionar matriz/ passos** — configurar, compilar e testar também `release` (`cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`); adicionar passo de `qmllint` sobre `src/qml/*.qml` com `qmllint` ou `/usr/lib/qt6/bin/qmllint`; validar todos os manifestos de plugin de exemplo com `plugin_tool --validate` (verificando a sintaxe real da CLI em `tools/plugin_tool.cpp`); manter format, clang-tidy, AppStream, desktop-file, gettext, JSON/YAML.
- [x] **Step 3: Validar localmente** — executar os novos comandos localmente nos presets `dev` e `release`; confirmar que os comandos do workflow existem na imagem Arch usada (ou instalar o pacote explícito no passo apropriado).
- [x] **Step 4: Commit** — `git add .github/workflows/ci.yml && git commit -m "ci: build and test both dev and release presets"`.

### Task 9: Documentação coerente e ADR-0012

**Files:**
- Modify: `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`, `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`
- Create: `docs/decisions/ADR-0012-release-candidate.md`
- Modify (referências cruzadas curtas): `docs/decisions/ADR-0007-instance-and-hardening.md`, `ADR-0008-layout-rules.md`, `ADR-0009-automation-completion.md`

**Interfaces:**
- Consumes: resultados das tarefas 1–8 e decisões do spec.

- [x] **Step 1: Corrigir afirmações falsas** — no README, a linha do editor de layouts deve deixar de dizer «sem apagar perfis/regras na interface; `saveLayoutDraft` não é transaccional; campos escuros no tema `Light`» e passar a descrever o estado real (remoção disponível, rascunho atómico, tema corrigido com a evidência obtida). Actualizar a lista "21 alvos CTest" se o número mudar.
- [x] **Step 2: Semântica e reinício** — documentar que `SessionStart` = arranque da aplicação (não login do sistema), que `repeat()` usa a automatização actual da BD (consentimento incluído) e que histórico legado sem origem não é repetível; explicar a distinção entre dados guardados e rascunhos na secção de automatizações/TESTING.
- [x] **Step 3: ADR-0012** — registar decisões A1 (transacção única sem apagar omissos), A2 (0700/0600 sem umask global), B1 (migração 7 + consentimento actual), B2/B3 (gatilhos e leitura síncrona medida), D/E (escopo do tema e CI). Adicionar uma linha de referência nos ADR-0007/0008/0009 sem reescrever o seu conteúdo.
- [x] **Step 4: Estado de release** — `RELEASE_CHECKLIST.md` e `RELEASE_PROCESS.md` devem classificar cada bloqueio como `verified`, `partial` ou `blocked` com a evidência da tarefa 7; manter identidade e versão `0.1.0` technical preview, sem tag nem publicação.
- [x] **Step 5: Verificar** — `git diff --check`, confirmar que nenhum documento afirma suporte validado a outros compositores ou a dois monitores físicos.
- [x] **Step 6: Commit** — `git add README.md docs && git commit -m "docs: reconcile RC documentation and add ADR-0012"`.

## Verificação final (depois das 9 tarefas)

1. `cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure`.
2. `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`.
3. `clang-format --dry-run --Werror` nos `.cpp`/`.h` alterados; `clang-tidy` para os alvos alterados; `/usr/lib/qt6/bin/qmllint src/qml/*.qml`.
4. Revisão final de todo o branch (`git diff main...HEAD`) por subagente independente antes de qualquer merge.
5. Só depois da revisão: merge em `main` e push, seguidos do relatório A–H pedido pelo utilizador. Nenhuma tag, assinatura ou GitHub Release.
