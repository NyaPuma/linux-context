# Task 4 — Documentação, ADR e QA final (relatório)

## Ficheiros alterados

- Criado `docs/decisions/ADR-0010-extensibility.md`: atalhos globais (confirmação preservada,
  persistência via `kglobalacceld`, política de conflitos sem roubo), acções rápidas, API de
  plugins declarativa com ferramentas/exemplos e limitações por grau de evidência.
- Actualizados: `README.md`, `docs/ROADMAP.md` (Fase 6 marcada com evidência; Fase 7 intacta),
  `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md` (§5.2 + tabela de disposição da Fase 6),
  `docs/TESTING.md` (secção final de QA), `docs/CUSTOMIZATION.md`, `docs/PLATFORM_SUPPORT.md`,
  `docs/PLUGIN_DEVELOPMENT.md`, `docs/capability-matrix.md`, `docs/screenshots/README.md`.
- Correcções de código dos carry-forwards (pequenas, com teste):
  - `src/application/global_shortcut_manager.h`: comentário de `unregisterAll()` passou a dizer
    que limpa sequências e mantém os `QAction`, e que só é usado nos testes.
  - `src/domain/plugin_manifest.h`: `maxManifestBytes` (256 KiB) partilhado entre descoberta e CLI.
  - `src/infrastructure/plugin_registry.cpp`: usa a constante partilhada.
  - `tools/plugin_tool.cpp`: `--validate` verifica o tamanho antes de `readAll()` e falha com
    erro legível; a ajuda/documentação deixou de prometer "nenhuma divergência" absoluta.
  - `tests/tst_plugin_tool.cpp`: novo caso `validateRejectsOversizedManifest`.

## Decisões

- ADR-0010 regista: `KF6::GlobalAccel` (sem dependência nova), nenhum atalho por omissão, conflito
  externo recusado por `isGlobalShortcutAvailable`, activação sempre pelo diálogo de confirmação,
  persistência dependente do KDE, menu que reutiliza invokables/diálogos existentes, plugins
  declarativos (CLI reutiliza o analisador) e a decisão de **não executar código de plugin**.
- Carry-forwards da Task 1: comentário corrigido no código; persistência e conflito por seam
  ficaram documentados como limitações em ADR-0010, SECURITY_AUDIT (tabela da Fase 6) e ROADMAP.
  O nome `applicationName` por omissão no teste D-BUS é referido em ADR-0010, SECURITY_AUDIT
  (§5.2), ROADMAP e PLATFORM_SUPPORT — **não** em TESTING, que descreve o teste sem esse detalhe.
- Carry-forwards da Task 2: documentado que não houve capturas novas, que tema escuro, escala 150 %
  e setas/Enter no menu não foram exercitados e que algumas observações AT-SPI não têm artefacto.
- Carry-forwards da Task 3: caminho do binário corrigido para `build/dev/bin/plugin_tool`; limite
  de 256 KiB passou a ser partilhado e testado; duplicação de IDs ficou explícita como regra apenas
  da descoberta.

## Comandos e saídas reais

Executados em 2026-11-28 no worktree `phase6-extensibility`, logs em `/tmp/opencode/phase6qa/`
(extracto cometido em `docs/evidence/phase6-final-qa.log`):

- `cmake --preset dev` → exit 0.
- `cmake --build --preset dev -j 4` → exit 0.
- `ctest --preset dev --output-on-failure` → exit 0; **19/19**, 7,06 s; `global-shortcuts` e
  `plugin-tool` aprovados.
- `cmake --preset release` → exit 0.
- `cmake --build --preset release -j 4` → exit 0; build completo `[176/176]`.
- `ctest --preset release --output-on-failure` → exit 0; **19/19**, 6,76 s.
- `clang-format --dry-run --Werror` nos cinco ficheiros C++ alterados → exit 0.
- `git clang-format --diff HEAD` → "clang-format did not modify any files" (exit 0);
  `git diff --check` → exit 0.
- `clang-tidy`/`clazy-standalone` com compile DB filtrada (119 entradas, sem
  `-mno-direct-extern-access`): multi-ficheiro `src/*.cpp` → exit 0, 4 avisos (`main.cpp`), 0 erros;
  `tools/plugin_tool.cpp` + `tests/tst_plugin_tool.cpp` → exit 0, 19 avisos clang-tidy e 7 clazy,
  0 erros. Verificações isoladas concluídas: `instance_controller.cpp` 1, `automation_trigger_dispatcher.cpp`
  13, `layout_compatibility.cpp` 3, `window_startup_tracker.cpp` 2 avisos (todos exit 0);
  `automation_engine.cpp` 34 avisos isolados. Total exaustivo por ficheiro não concluído (cada TU
  demora dezenas de segundos em 4 núcleos) — não apresentado como medição completa.
- `/usr/lib/qt6/bin/qmllint -E` nos cinco QML → exit 0; 0 erros; 645 avisos conhecidos
  (`unqualified`, `i18n`).
- `appstreamcli validate --no-net ...metainfo.xml` → "✔ Validação bem sucedida: redundante: 1".
- `desktop-file-validate ...desktop` → exit 0, sem saída.
- `msgfmt --check --check-header -o /dev/null po/linux-context.pot` → exit 0, 4 avisos de cabeçalho.
- `node --check src/infrastructure/kwin/script/contents/code/main.js` → exit 0.
- `build/dev/bin/plugin_tool --validate examples/plugins/*.json` → ambos exit 0, IDs
  `org.linuxcontext.exemplo.automacao` e `org.linuxcontext.exemplo.leitura`.
- Não disponível no `PATH`: `qmllint` (existe em `/usr/lib/qt6/bin/qmllint`); `flatpak-builder`,
  GitHub Actions, assinatura de artefactos e POCs de outros compositores não foram executados.

Nota metodológica: a passagem multi-ficheiro e o glob `src/*.cpp` só cobriram `src/main.cpp`
(os fontes estão em subdirectórios) e as ferramentas reportaram apenas os avisos do primeiro
ficheiro. Foram executados casos isolados por ficheiro para não sobrestimar a cobertura; o total
exaustivo não foi medido por limitação de tempo de execução.

## Evidência visual

Sessão `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`, KWin
6.8.3. Smoke de arranque com XDG isolado e `timeout -s TERM 8s`: saída vazia, exit 124 (timeout
esperado), sem erros/QML warnings. **Nenhuma verificação visual nova nesta task e nenhuma captura
acrescentada**: as capturas
`docs/screenshots/task2-context-menu.png`, `task2-context-menu-right-click.png`,
`task2-activate-confirmation.png` e `task2-remove-confirmation.png` são as reais da Task 2 e
foram reinspeccionadas. `grim` falha nesta sessão; as capturas originais vieram do backend
`screenshot2` do `kwin-mcp`. Não há captura das Preferências com atalhos globais (Task 1), nem de
tema escuro/escala 150 %/navegação por setas no menu (Task 2).

## Graus de evidência e limitações

- `unit-tested`: 19/19 em dev e release; manager (persistência, conflito por seam, despacho D-Bus),
  CLI (incluindo manifesto oversizado), núcleo e automatizações.
- `simulated backend`: substituição do virtual `isGlobalShortcutAvailable` — sem roubo real de tecla.
- `actual compositor verification`: apenas menu/confirmações em Plasma Wayland real (`task2-*.png`);
  o arranque com atalhos sem erros é `smoke / sem erros de runtime`, não verificação de compositor.
- `unverified`: conflito real entre processos, alteração no kcm em tempo real, menu em tema escuro
  e escala 150 %, setas/Enter no menu, plugins executados, dois monitores físicos, escala mista,
  GTK/XWayland/transitórias e todos os backends de outros compositores.

## Próxima fase recomendada

Fase 7 — outros ambientes Linux — **só** com provas de conceito reais por compositor (GNOME,
wlroots/Hyprland/Sway) e matriz de compatibilidade por versão/capacidade. Não iniciar execução de
plugins nativos sem nova decisão de segurança/API, nem reivindicar suporte a monitores físicos ou
escala mista sem evidência de compositor.

---

## Fix wave final (2026-11-28)

Escopo: todos os achados da revisão final do branch e os três `Low` da revisão da Task 4. Sem
subagentes, sem Fase 7, sem execução de plugins e sem dependência nova — apenas a declaração do
pacote `kglobalaccel` já usado por `find_package(KF6 COMPONENTS GlobalAccel)`.

| Achado | Alteração | Evidência de cobertura |
|---|---|---|
| **C1** — CI/README não instalavam `kglobalaccel` | `kglobalaccel` acrescentado à lista do job `build-test` em `.github/workflows/ci.yml` e ao `pacman -S` do README; nota em `docs/DEVELOPMENT_SETUP.md` e item em `docs/RELEASE_CHECKLIST.md` | `pacman -Qi kglobalaccel` → `Nome : kglobalaccel`, `Versão : 6.32.0-1.1`, `Grupos : kf6`; `pacman -Ql kglobalaccel \| grep cmake` → `KF6GlobalAccelConfig.cmake`. Configure/build/test locais continuam com exit 0 (o pacote já estava instalado; a correção é para máquina limpa/CI) |
| **I1** — teste exigia daemon vivo | `storedShortcut`, `autoloadShortcut` e `removeStoredShortcuts` passaram a virtuals protegidos em `GlobalShortcutManager`; `tests/tst_global_shortcuts.cpp` usa uma costura `SeamManager` (registo/leitura em memória) para oito casos (nove instâncias, porque `syncRemovesMissingAndArchived` cria dois managers), e detecta `org.kde.kglobalaccel` em `ListNames` com `QSKIP` nos dois casos reais (despacho D-Bus e persistência). Documentado em `docs/TESTING.md` e `docs/RELEASE_CHECKLIST.md` | O alvo tem **10 slots**: com daemon, `Totals: 12 passed` (10 slots + `initTestCase`/`cleanupTestCase`); sem daemon, 8 slots `PASS` e 2 `QSKIP`, com `Totals: 10 passed, 0 failed, 2 skipped` (de novo com as duas entradas do harness). `ctest --preset dev`/release mantêm 19/19 com e sem daemon; conflito/idempotência/validação/remoção continuam `PASS` |
| **I2** — inflação de grau de evidência | Smoke de `timeout 8s` rebaixado para `smoke / sem erros de runtime` em `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/decisions/ADR-0010-extensibility.md` e neste relatório; persistência passa a `unit-tested` com `kglobalacceld` vivo (sem Plasma Wayland) em `docs/SECURITY_AUDIT.md` e `docs/PLATFORM_SUPPORT.md`. `actual compositor verification` fica reservado ao menu/diálogos `task2-*.png` | `grep -rE 'arranque com atalhos\|persistência foi exercitada\|teste real de persistência\|foco por tab em Plasma Wayland real' --include='*.md' docs/ README.md` → nenhum resultado; tabela de graus de evidência actualizada com parágrafo explícito |
| **Task 4 Low** — intervalo de código `8acd690..c5dda0a` | Corrigido para `8acd690..365dc65` em `docs/ROADMAP.md:149` e `docs/SECURITY_AUDIT.md:14` (o commit de QA também alterou código) | `grep -rn '8acd690\.\.c5dda0a' --include='*.md' docs/ README.md` → nenhum resultado |
| **Task 4 Low** — relatório sobrestimava documentação de `applicationName` | O ponto «Carry-forwards da Task 1» agora diz que a limitação está em ADR-0010, SECURITY_AUDIT, ROADMAP e PLATFORM_SUPPORT, e **não** em TESTING | Revisão do texto e `grep applicationName` em `docs/` (ADR-0010:44, SECURITY_AUDIT:405/512/515, ROADMAP:164 e PLATFORM_SUPPORT:110) |
| **Task 4 Low** — `capability-matrix.md:97` citava `task2-*.png` como prova de foco por `Tab` | Passou a dizer que as capturas cobrem menu e confirmações e que a ordem de `Tab` foi observada na árvore AT-SPI, sem artefacto cometido (relatório da Task 2) | Texto da linha 97 revisto; `docs/screenshots/README.md:82` já registava a mesma limitação |
| **M1** — `sync()` ignora todas as sequências excepto a primeira | Documentado em `docs/CUSTOMIZATION.md` e `docs/decisions/ADR-0010-extensibility.md`: cada contexto guarda uma sequência; as restantes devolvidas pelo daemon são ignoradas | Leitura das secções de limitações; comportamento de `for (...) { ... break; }` mantido por desenho |
| **M2** — arquivar/remover limpa o atalho | Documentado nos mesmos dois ficheiros: o atalho do contexto não é preservado para restauração futura | `removeAction()`/`clearShortcut()` continuam a chamar `removeStoredShortcuts()`; texto de limitação acrescentado |
| **M3** — Preferências mostravam o valor introduzido | `src/qml/Preferences.qml`: `onEditingFinished` passa a repor sempre `text = modelData.shortcut`, que é o valor devolvido pelo manager/daemon, mesmo quando a gravação é aceite | `qmllint -E src/qml/Preferences.qml` → exit 0; `qmlcachegen` nos builds dev/release → exit 0 |
| **M4** — referências de linha desactualizadas e caminho errado | `docs/SECURITY_AUDIT.md`: `plugin_manifest.h:35-105` → `:36-107`, `plugin_registry.cpp:49-85` → `:48-84`, `:113-159` → `:132-173`; `docs/DEVELOPMENT_SETUP.md`: `./build/dev/src/linux-context` → `./build/dev/bin/linux-context` | Conferido com `plugin_manifest.h:36-107`, `plugin_registry.cpp:48-84` e `132-173`; `ls -l build/dev/bin/linux-context` → executável presente, `build/dev/src/` não existe |

### Comandos e saídas desta fix wave

```text
pacman -Qi kglobalaccel
  Nome : kglobalaccel; Versão : 6.32.0-1.1; Grupos : kf6
pacman -Ql kglobalaccel | grep cmake
  /usr/lib/cmake/KF6GlobalAccel/KF6GlobalAccelConfig.cmake (e variantes)
cmake --build --preset dev -j 4                     -> exit 0, [35/35]
ctest --preset dev --output-on-failure              -> exit 0, 100% tests passed out of 19, 7.11 s
cmake --preset release && cmake --build --preset release -j 4 -> exit 0, [35/35]
ctest --preset release --output-on-failure          -> exit 0, 100% tests passed out of 19, 8.99 s
dbus-run-session -- ctest --preset dev --output-on-failure
  exit 0, 100% tests passed out of 19, 8.92 s
grep -c '^void GlobalShortcutsTest::' tests/tst_global_shortcuts.cpp
  10 slots (8 com SeamManager, 2 que exigem kglobalacceld)
build/dev/bin/tst_global_shortcuts (com daemon)
  Totals: 12 passed, 0 failed, 0 skipped = 10 slots + initTestCase + cleanupTestCase
dbus-run-session -- ctest --preset dev -V -R '^global-shortcuts$'
  8 slots PASS, 2 SKIP (dbusDispatchRequestsActivation, restoredShortcutPersistsWithoutConflict);
  Totals: 10 passed, 0 failed, 2 skipped = 8 slots + initTestCase + cleanupTestCase; alvo #18 Passed
clang-format --dry-run --Werror src/application/global_shortcut_manager.{h,cpp} tests/tst_global_shortcuts.cpp
  exit 0
git clang-format --diff HEAD                        -> "clang-format did not modify any files"
git diff --check                                    -> exit 0
/usr/lib/qt6/bin/qmllint -E src/qml/Preferences.qml -> exit 0 (avisos conhecidos de `unqualified`)
python3 -c 'import yaml; ... ci.yml'                -> ModuleNotFoundError (yaml); o CI instala python-yaml
```

Não foram feitas capturas novas nesta fix wave: a evidência visual continua a ser a das Tasks 1–2.
O smoke de arranque e a persistência com daemon não são apresentados como verificação de compositor.
