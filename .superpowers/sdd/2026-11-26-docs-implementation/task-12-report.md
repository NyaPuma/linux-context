# Task 12 — relatório final (embalagem, CI, auditoria)

- Branch: `feature/docs-implementation`, base `c0ae5de`.
- Data: 2026-11-26. Ambiente: CachyOS, CMake 4.5.1, Ninja 1.13.2, GCC 16.2.1,
  Qt 6.12.1, KDE Frameworks 6.32, KWin 6.8.3, sessão Plasma Wayland real.
- Status: **concluído com limitações documentadas**. Nenhuma funcionalidade nova de runtime
  foi adicionada; apenas embalagem, CI, documentação e auditoria.

## 1. O que foi feito

### Ficheiros criados

| Ficheiro | Conteúdo |
|---|---|
| `org.linuxcontext.LinuxContext.metainfo.xml` | Metainfo AppStream para `desktop-application`, licenças CC0-1.0/GPL-3.0-or-later, descrição honesta do protótipo, `launchable`, `provides`, `developer`, categorias, palavras-chave, OARS 1.1 e release 0.1.0. |
| `icons/hicolor/scalable/apps/org.linuxcontext.LinuxContext.svg` | Ícone SVG original, 128×128, sem recursos externos. |
| `flatpak/org.linuxcontext.LinuxContext.yaml` | Manifesto Flatpak esqueleto: `org.kde.Platform//6.8`, `org.kde.Sdk`, build `cmake-ninja` a partir de `..`, `BUILD_TESTING=OFF`, `finish-args` sem rede/root e com permissões D-Bus mínimas. |
| `.github/workflows/ci.yml` | CI em contentor `archlinux:base`: configure → build → test → format (linhas alteradas) → clang-tidy → validação de metadados (AppStream, desktop, POT, JSON, YAML). |
| `po/linux-context.pot` | 145 mensagens geradas com `xgettext --language=JavaScript --keyword=i18n` a partir de `src/qml/*.qml`. |
| `docs/SECURITY_AUDIT.md` | Auditoria real de subprocessos, importação, D-Bus/KWin script, plugins, dados locais e qualidade de processo, com riscos residuais. |

### Ficheiros modificados

- `CMakeLists.txt`: instala metainfo em `${KDE_INSTALL_METAINFODIR}` e ícone em
  `${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps`.
- `org.linuxcontext.LinuxContext.desktop`: `Icon=` passa a apontar para o ícone da aplicação.
- `README.md`: remove a afirmação falsa de que a app não inicia aplicações/captura janelas;
  estado real do protótipo, instalação, estrutura, documentação e verificação executada.
- `docs/RELEASE_CHECKLIST.md`: só itens com evidência real foram marcados; os restantes
  mantêm-se desmarcados com nota curta.
- `docs/ROADMAP.md`: Fase 8 actualizada com estado parcial honesto.
- `docs/REFERENCES.md`: referências AppStream/Flatpak/GitHub Actions/gettext e notas sobre
  ferramentas disponíveis/ausentes.

### Decisões tomadas (sem humano disponível)

1. `--nonet` não existe no `appstreamcli` 1.2.3 instalado; usei `--no-net` (equivalente) e
   documentei a diferença em `docs/REFERENCES.md`.
2. O metainfo não inventa uma homepage verificada: usei `https://linuxcontext.org`, o mesmo
   domínio provisório já declarado em `src/main.cpp`, com comentário XML a avisar que é
   provisório. A checklist mantém "nome/ID verificados" por confirmar.
3. Não reformatei os ~88 ficheiros com deriva pré-existente de `clang-format` (Task 1): seria
   um diff amplo e não relacionado. O CI verifica apenas linhas alteradas; `git clang-format
   --diff HEAD` está limpo. O risco fica registado na auditoria (§6).
4. Não concedi acesso de escrita a `xdg-data/kwin` no Flatpak: isso deixaria código sandboxed
   influenciar o compositor. O controlo de janelas fica indisponível na sandbox e é reportado
   como tal.
5. Revisão final feita por mim (este subagente), não por um subagente separado: a missão
   proíbe subagents. A auto-revisão está na secção 4.

## 2. Comandos executados e resultados

### Build e testes

```
$ cmake --preset dev
-- The following OPTIONAL packages have not been found:
 * Qt6QmlCompilerPlusPrivateTools (required version >= 6.12.1)
-- Configuring done (6.1s)
-- Generating done (0.2s)
-- Build files have been written to: .../build/dev

$ cmake --build --preset dev
ninja: no work to do.        # apenas regras de install mudaram

$ ctest --preset dev --output-on-failure
      Start  1: appstreamtest .................... Passed
      Start  2: workspace-repository ............. Passed
      ...
      Start 11: desktop-environment ............. Passed
100% tests passed out of 11
Total Test time (real) = 1.61 sec
```

### Instalação em prefixo temporário (metainfo instalado é validado pelo CTest/ECM)

```
$ cmake --install build/dev --prefix /tmp/opencode/lc-install
-- Installing: .../bin/linux-context
-- Installing: .../share/applications/org.linuxcontext.LinuxContext.desktop
-- Installing: .../share/metainfo/org.linuxcontext.LinuxContext.metainfo.xml
-- Installing: .../share/icons/hicolor/scalable/apps/org.linuxcontext.LinuxContext.svg

$ ctest --preset dev -R appstreamtest --output-on-failure
1/1 Test #1: appstreamtest .................... Passed   0.03 sec
```

### Formatação, metadados e sintaxe

```
$ git clang-format --diff HEAD
no modified files to format                       (exit 0)

$ appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
✔ Validação bem sucedida: redundante: 1            (exit 0; 0 erros, 0 avisos)

$ desktop-file-validate org.linuxcontext.LinuxContext.desktop
                                                   (exit 0, sem saída)

$ msgfmt --check --check-header -o /dev/null po/linux-context.pot
aviso: "PO-Revision-Date" / "Last-Translator" / "Language-Team" / "Language"
ainda com valores predefinidos de template           (exit 0; normal em POT)

$ python3 -m json.tool CMakePresets.json > /dev/null
CMakePresets.json OK

$ python3 /tmp/opencode/yamlcheck.py flatpak/org.linuxcontext.LinuxContext.yaml .github/workflows/ci.yml
OK   flatpak/... -> ['id','runtime','runtime-version','sdk','command','finish-args','modules']
OK   .github/... -> ['name','on','jobs']

$ python3 - <<'PY'  # xml.etree.ElementTree
ET.parse("icons/hicolor/scalable/apps/org.linuxcontext.LinuxContext.svg")
PY
SVG OK, root: {http://www.w3.org/2000/svg}svg viewBox: 0 0 128 128
```

Nota sobre YAML: `yamllint`, PyYAML e `ruby` não estão instalados; usei um analisador de
subconjunto YAML escrito para esta validação (blocos de mapeamento/sequência, escalares e
blocos literais). Verifiquei também a estrutura interpretada: 6 `finish-args`, 1 módulo,
8 passos no job de CI. **Não** é uma substituição completa de `yamllint`.

### clang-tidy (opcional — não concluído localmente)

```
$ find src -name '*.cpp' -print0 | xargs -0 clang-tidy -p build/dev --quiet --warnings-as-errors=
exit=123; 133 avisos, 1 erro: error: unknown argument: '-mno-direct-extern-access'
```

O `compile_commands.json` gerado por GCC contém uma flag que o driver clang não conhece; por
isso o `clang-tidy` local falha antes de analisar. O workflow de CI filtra essa flag num
`compile_commands.json` temporário e executa o `clang-tidy` com avisos não-fatais
(`.clang-tidy` tem `WarningsAsErrors: ''`). A execução completa do `clang-tidy` foi interrompida
a pedido e **não** é apresentada como verificação concluída nesta entrega.

## 3. Resultado da auditoria

Veredito por área (detalhe e referências de código em `docs/SECURITY_AUDIT.md`):

| Área | Veredito | Risco residual |
|---|---|---|
| Subprocessos | `QProcess::start(programa, args)`, sem shell; `.desktop` com tokenização estrita, listas negras e timeout de arranque | lista negra incompleta; `-c` nos argumentos do utilizador; timeout real de 30 s não testado |
| Importação | 1 MiB, chaves exactas, tipos/versão/format validados, transacção com rollback e IDs duplicados rejeitados | regras de argumento mais fracas na importação do que no lançamento; sem fuzzing |
| D-Bus/KWin | barramento de sessão apenas, `id` verificado no adaptador, protocolo validado nos dois sentidos, KWin ≥ 6, script por utilizador sem root | qualquer processo do mesmo utilizador pode chamar o agente (spoofing de estado, sem execução de código) |
| Plugins | apenas metadados, `apiVersion` 1, capacidades fechadas, confiança explícita e desactivação | confiança ligada ao ID (não ao conteúdo); manifesto sem limite de tamanho |
| Dados | SQLite/KConfig do utilizador, WAL, FKs, prepared statements, migrações transaccionais, sem rede | permissões do SQLite dependem do `umask`; histórico sem teste de concorrência |

Deferidos do ledger `progress.md` que foram nomeados explicitamente na auditoria: erros
`error=nullptr` e rollback não testado (Task 2); `reorder()` e ramos de `commit()` sem rollback
(Tasks 3/4); lista negra de wrappers, `-c`, timeout real, confirmação por clique, índice por
item (Task 5); capacidades não verificadas individualmente, limite de payload D-Bus, sonda ao
vivo não repetida na ronda de correcções (Task 6); foco por teclado, cor importada, prefixo
duplicado, `backendId` sem notify, sucesso/erro sem distinção visual (Task 7); `refuse()` morta,
include unused, consentimento no editor, segunda ligação SQLite sem teste (Task 9); manifesto
sem limite de tamanho e sem native loading (Task 10); tokens/wording (Task 11); deriva de
formatação pré-existente (Task 1).

## 4. Auto-revisão

- [x] Scope: só embalagem/CI/docs; nenhuma lógica de negócio alterada; nenhuma dependência
      de runtime nova (`finish-args` do Flatpak não adiciona pacotes ao build).
- [x] Todos os chamadores relevantes verificados: `.desktop` (ícone) e CMake (instalação).
- [x] Nenhum dado destruído ou exposto: nenhuma migração de esquema, nenhuma alteração de
      validação, nenhum segredo ou telemetria.
- [x] Afirmações dos docs confrontadas com o código: removida a frase falsa do README sobre
      "não inicia aplicações"; corrigida a afirmação sobre a documentação do relatório da Task 5
      (o "12 casos" nunca esteve em documento versionado).
- [x] Metainfo validado também **instalado**, não apenas no source tree.
- [x] `appstreamcli validate` com o flag correcto para a versão instalada.
- [x] YAML verificado com parser e inspecção da estrutura interpretada.
- [x] Sem subagentes (restrição da missão); a revisão final é própria.
- [x] Itens da checklist deixados por fazer donde a evidência não existe (Release, XWayland,
      Flatpak, assinatura, dependências).

## 5. Preocupações e riscos que o utilizador deve conhecer

1. **Flatpak não foi compilado**: `flatpak-builder` não existe nesta máquina; o manifesto é um
   esqueleto sintacticamente válido com versão de runtime provisória.
2. **CI não foi executada localmente**: o workflow foi validado como YAML, mas a correcção
   `git clang-format` usa SHA de base e o passo `clang-tidy` pode ser lento em CI real.
3. **Homepage do metainfo é provisória** (`https://linuxcontext.org`), herdada do domínio
   placeholder em `main.cpp`; confirmar antes de publicar.
4. **POT é um template**: cabeçalho com valores por preencher é normal; é necessário um
   `msginit`/tradução real para cada idioma.
5. **Deriva de formatação pré-existente** (~88 violações) continua; CI verifica só o diff.
6. **Riscos de segurança aceites**: ver secção 3 e `docs/SECURITY_AUDIT.md`; o mais relevante
   é a exposição do agente D-Bus a processos do mesmo utilizador.
7. **`qmllint` e `clazy`** não estão disponíveis; não foi possível executá-los nesta fase.

## 6. Encerramento

Verificação final repetida antes do commit: `cmake --build --preset dev` → `ninja: no work to do`;
`ctest --preset dev --output-on-failure` → **100% tests passed, 11/11**, 1.65 s;
`git clang-format --diff HEAD` → `no modified files to format`. Os restantes comandos de
validação (AppStream, desktop, POT, JSON, YAML, SVG e instalação em prefixo temporário) estão
registados na secção 2 e passaram. Nem o build Flatpak nem o GitHub Actions foram executados
localmente, e o `clang-tidy` local não chegou a conclusão — ambos ficam documentados como tal.
Todos os ficheiros de embalagem, CI, auditoria e documentação são incluídos no commit final
`feat: packaging, CI and release documentation`.

---

# Apêndice — ronda final de correcções (achados da revisão `666e6aa..3f47e6d`)

Data: 2026-11-26. Branch: `feature/docs-implementation`. Base desta ronda: `3f47e6d`.
Commits: `ba214b3` (backend, validações, persistência e testes) e `6913d15` (QML, POT e docs),
mais o commit deste relatório. Nenhum subagente foi usado.

## 1. Achados importantes

### 1. Disposições de janelas guardadas mas nunca restauradas
- **Alteração:** `WorkspaceRepository::saveWindowLayout()` substitui a disposição antiga dentro
  de uma transacção (DELETE + INSERT com rollback em qualquer falha, incluindo `commit()`).
  `ActivationService` ganhou `captureWorkspaceLayout()`/`restoreWorkspaceLayout()`, a propriedade
  `layoutStatus` e chama a reposição no fim de `activate()`, acrescentando uma linha explícita a
  `resultList`. Captura e reposição só arrancam quando o backend está em estado `supported` e a
  capacidade correspondente está validada para o compositor; o estado devolvido pelo backend é
  sempre incluído na mensagem (`[backend: supported|failed|...]`). Sem backend, sem disposição
  guardada ou com janela ausente, a operação falha com mensagem — nunca finge sucesso.
- **UI:** botões "Capturar janelas"/"Repor janelas" em cada cartão e um rótulo com o estado.
- **Teste:** `tst_activation_service.cpp`:
  `capturesAndRestoresLayoutThroughValidatedBackend`,
  `layoutBackendUnavailableIsNeverReportedAsSuccess`,
  `activationRestoresLayoutWithExplicitBackendStatus`; `tst_workspace_repository.cpp`:
  `savesSingleWindowLayout`.
- **Limitação:** a reposição depende das janelas existirem com o mesmo ID volátil da sessão KWin;
  janelas tardias/ausentes são reportadas pelo protocolo, não simuladas. Não se implementou a
  detecção de topologia de monitores.

### 2. Sem interface para associar aplicações/ficheiros/URLs
- **Alteração:** `WorkspaceRepository::{add,update,remove}LaunchEntry()` e
  `WorkspaceListModel::{launchEntries,addLaunchEntry,updateLaunchEntry,removeLaunchEntry}`
  (invokables) com validação de tipo, ID `.desktop`, URL, `..`, caracteres de shell e ordem.
  Nova página `src/qml/LaunchEditor.qml` com linha compacta de edição, lista de acções e botões
  de editar/remover/pré-visualizar. A pré-visualização reutiliza
  `ActivationService::showPreview()` → `buildLaunchCommand()`, incluindo erros de `.desktop`.
- **Teste:** `tst_workspace_repository.cpp::crudLaunchEntries`,
  `tst_workspace_list_model.cpp::managesLaunchEntriesWithValidation`.
- **Limitação:** argumentos são introduzidos separados por vírgula (não por espaço), para não
  partir caminhos com espaços; edição de listas grandes não tem paginação.

### 3. Remoção de contexto sem confirmação
- **Alteração:** `Main.qml` abre `removeDialog` com o nome do contexto e aviso de que acções,
  disposições e automatizações (cascata FK) serão removidas; `removeWorkspace()` só corre após
  aceitação explícita.
- **Teste:** cobertura indirecta pelo teste de remoção do repositório; o diálogo é QML puro e foi
  verificado por carregamento real em Wayland (não há teste automatizado de clique no diálogo).
- **Limitação:** nenhuma funcionalidade de "anular remoção" (soft delete) — intencional.

### 4. Automatizações não podiam ser guardadas nem round-trip completas
- **Alteração:** `AutomationEngine::saveAutomation()` (invokable) valida nome, gatilho, tipos,
  destinos e atrasos e grava via `WorkspaceRepository::saveAutomation()` (upsert transaccional).
  `saveError` expõe falhas à UI; botão "Guardar sequência" e lista actualizada após gravação.
  `WorkspaceSerializer` passa a exportar `target`/`delayMs` em cada acção e a validá-los
  simetricamente (inteiro 0..300000, destino sem `..`/caracteres de shell, tipo conhecido).
  Acções antigas com apenas `id`/`type` continuam a ser aceites — não foi necessário bump de
  `schemaVersion`, mantendo-se o esquema 1; a decisão está documentada no `ROADMAP.md`.
  Constante partilhada `kMaxAutomationDelayMs` em `domain/automation_action.h`.
- **UI:** consentimento de sequência guardada passou a ser derivado de `modelData.trigger` com
  uma caixa própria por linha (achado 11), em vez do gatilho do rascunho.
- **Teste:** `tst_automation_engine.cpp::savesAndRunsSavedAutomation` (grava, lê, executa e
  rejeita destino inválido); `tst_workspace_serializer.cpp`:
  `automationActionsRoundTripWithTargetAndDelay`, `acceptsLegacyAutomationActions`,
  `rejectsInvalidAutomationActionsAndAppearance`.
- **Limitação:** não há edição de uma sequência guardada a partir da lista (só gravação
  sob o mesmo ID pelo rascunho actual); disparo automático de ficheiro/temporizador continua por
  fazer, consentimento é sempre explícito.

### 5. Ramos de `commit()` sem rollback
- **Alteração:** `duplicate()` e `reorder()` em `workspace_repository.cpp` chamam
  `database.rollback()` antes de `setError()` quando `commit()` falha, por simetria com a
  importação. `reorder()` valida lista vazia/IDs repetidos **antes** de abrir a transacção
  (achado 14), evitando transacções órfãs e sort orders duplicados.
- **Teste:** `tst_workspace_repository.cpp::leavesDatabaseUsableAfterFailure` e
  `rejectsDuplicateSortOrders`; verificam que falhas normais não deixam a BD presa.
- **Limitação:** não é possível forçar deterministicamente uma falha de `commit()` no SQLite
  destes testes; a correcção é estrutural (padrão idêntico ao ramo já testado da importação).
  A validação da "lista completa" não é aplicada porque a vista de arquivados submete
  legitimamente apenas um subconjunto.

## 2. Achados menores

| # | Alteração | Teste / verificação |
|---|---|---|
| 6 | `xdg_desktop_entry.cpp`: `flatpak` voltou a ser permitido apenas como `flatpak run <app-id>`, com ID de ≥3 segmentos validado; `flatpak` sem `run`, ID inválido ou `-c` continua recusado. Restantes wrappers/shells mantidos. | `tst_activation_service.cpp::flatpakRunAppIdAllowedButWrappersRejected` |
| 7 | Validação de ícone/cor passou a ser partilhada: `WorkspaceSerializer::{validIconName,validAccentColor}` é chamada pelo validador de importação e pelo `WorkspaceListModel`. | `tst_workspace_serializer.cpp::rejectsInvalidAutomationActionsAndAppearance`; validação da UI em `tst_workspace_list_model.cpp::editsAppearanceAndRejectsInvalidValues` |
| 8 | `Database::runMigration(version, error)` propaga o erro da consulta que falhou; `applyMigrations()` já não sobrescreve esse erro com `database.lastError()` vazio. | `tst_schema_migrations.cpp::migrationFailureReportsRealCause` (trigger que aborta a inserção em `schema_migrations`; mensagem "migração bloqueada" chega ao chamador) |
| 9 | **Não implementado por decisão:** autenticação de pares D-Bus mantém-se como limitação MVP documentada em `docs/SECURITY_AUDIT.md`. | n/a |
| 10 | Removidas a declaração morta `refuse()` e o include `<QJsonArray>` sem uso em `automation_engine.*`. | build limpo |
| 11 | Consentimento de sequência guardada derivado de `modelData.trigger` na UI; ver detalhe no achado 4. | `tst_automation_engine.cpp::consentRequiredForFileAndTimer` (motor) + carga real em WAYLAND da página |
| 12 | `PluginRegistry::discover()` rejeita manifestos >256 KiB antes de `readAll()`. | `tst_plugin_registry.cpp::oversizedManifestSkippedDuringDiscovery` |
| 13 | Texto obsoleto do `Main.qml` e entrada do POT actualizados: captura/reposição é real em Plasma Wayland com KWin 6 e backend validado, recusada com estado explícito nos restantes ambientes. | POT regenerado com `xgettext`; texto visível na captura em sessão real |
| 14 | Ver detalhe no achado 5. | `rejectsDuplicateSortOrders` |

## 3. Comandos e resultados

```
$ cmake --build --preset dev -j4
[54/54] Linking CXX executable bin/linux-context     (sem erros; qmlcachegen gerou Main, LaunchEditor,
                                                     AutomationEditor, Preferences e Plugins)

$ ctest --preset dev --output-on-failure
      Start  1: appstreamtest ........ Passed
      Start  2: workspace-repository . Passed      # 17 slots
      Start  3: workspace-list-model . Passed      # 9 slots
      Start  4: workspace-serializer . Passed      # 12 slots
      Start  5: schema-migrations .... Passed      # 9 slots
      Start  6: activation-service ... Passed      # 18 slots
      Start  7: window-protocol ...... Passed
      Start  8: settings ............. Passed
      Start  9: automation-engine .... Passed      # 9 slots
      Start 10: plugin-registry ...... Passed      # 9 slots
      Start 11: desktop-environment .. Passed
100% tests passed out of 11

$ git add -A && git clang-format HEAD
clang-format did not modify any files

$ git clang-format --diff HEAD
clang-format did not modify any files        (exit 0)

$ xgettext --language=JavaScript --keyword=i18n --from-code=UTF-8 -o po/linux-context.pot src/qml/*.qml
$ msgfmt --check --check-header -o /dev/null po/linux-context.pot
exit 0 (4 avisos normais de template POT; 173 mensagens)
```

Validação QML e visual em sessão Plasma Wayland real (`XDG_SESSION_TYPE=wayland`,
`WAYLAND_DISPLAY=wayland-1`, KWin 6.8.3):

```
$ XDG_DATA_HOME=/tmp/opencode/lc-visual/data XDG_CONFIG_HOME=... timeout 8s ./build/dev/bin/linux-context
app_exit=124 (a correr até ao timeout), 0 bytes de stderr — sem erros QML/QQmlApplicationEngine
```

Capturas com `kwin-mcp` (backend `screenshot2`, cobertura total, 1920x1080):

- `frame_20261126_211419.png`: janela inicial com o novo botão "Acções do contexto" e o texto
  actualizado sobre o suporte limitado a Plasma Wayland.
- `frame_20261126_211452.png`: contexto "Teste" criado; botões de acção no cartão.
- `frame_20261126_211506.png`: página "Acções do contexto" carregada, estado vazio e filtros.
- `frame_20261126_211523.png`: acção `org.kde.kate.desktop` adicionada e pré-visualização com
  comando resolvido (`Executável: kate`, argumentos e directório) — confirma o CRUD e a reutilização
  de `buildLaunchCommand()` em execução real.
- `frame_20261126_211538.png`: página de automatizações com o botão "Guardar sequência".

`grim` não funciona nesta sessão ("compositor doesn't support the screen capture protocol"),
por isso as capturas foram feitas com `kwin-mcp`.

## 4. Documentação e decisões

- `README.md`, `docs/ROADMAP.md` e `docs/SECURITY_AUDIT.md` descrevem agora o que ficou
  implementado; nenhuma afirmação foi retirada como substituto da implementação.
- O esquema de exportação continua `schemaVersion: 1`: `target`/`delayMs` são campos acrescentados
  às acções e o leitor aceita também acções antigas sem esses campos. Isto preserva ficheiros
  já exportados sem exigir uma migração de formato.
- A excepção Flatpak foi documentada como lista de permissões estreita, não como confiança geral
  no wrapper.
- Não foi acrescentada nenhuma dependência nova; 11 alvos CTest mantidos.

## 5. Limitações e riscos restantes

1. A falha de `commit()` em SQLite não é reproduzível de forma determinística; o rollback foi
   corrigido por simetria e testado apenas nos caminhos de erro normais.
2. A reposição de janelas depende de IDs voláteis/KWin e de capacidades validadas; janelas
   transitórias e mudanças de topologia de monitores não foram testadas.
3. A autenticação de pares D-Bus continua sem implementação (limitação MVP documentada).
4. A edição de acções usa vírgula como separador de argumentos e não tem paginação; sequências
   guardadas não têm editor dedicado na lista.
5. `qmllint`, `clazy`, Flatpak e GitHub Actions não foram executados localmente; a validação QML
   foi feita por `qmlcachegen` (durante o build) e por carga real em Wayland com capturas.
6. A deriva de formatação pré-existente (~88 violações fora do diff) mantém-se; apenas linhas
   alteradas nesta ronda foram formatadas, conforme verificado por `git clang-format --diff HEAD`.
