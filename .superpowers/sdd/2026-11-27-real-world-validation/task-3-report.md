# Task 3 — Endurecimento de segurança (relatório)

- Data: 2026-11-27
- Branch: `phase32-real-validation`, base `e57f542`
- Estado: concluído; `cmake --build --preset dev` e `ctest --preset dev --output-on-failure`
  verdes (15/15).

## O que mudou

### D-Bus (`src/infrastructure/kwin/kwin_window_backend.{h,cpp}`)

- `KWinAgentAdaptor::PushResult`/`PushState`/`push` passam por `canProcess()` **antes** de
  `QJsonDocument::fromJson`: strings UTF-8 acima de 64 KiB são recusadas com aviso e, quando a
  chamada vem do barramento, erro `InvalidArgs`.
- A verificação do peer usa `QDBusContext` no **objecto exportado** (`KWinWindowBackend`), não no
  adaptador — a documentação Qt 6.12 proíbe herdar `QDBusContext` e `QDBusAbstractAdaptor` ao
  mesmo tempo. O adaptador obtém o contexto via `dynamic_cast<QDBusContext*>(parent())`.
- Para chamadas D-Bus: `serviceOwner(message().service())` → `serviceUid(owner)`; UID diferente
  do `getuid()` do processo, ou falha nas consultas, produce `AccessDenied` + `qWarning`.
  Chamadas directas em processo (testes existentes, com `parent == nullptr`) continuam permitidas.
- Sem polkit, sem rede, sem nova dependência.
- Nota de teste: `AgentOwner` herda `QObject` e `QDBusContext` para simular o objecto exportado.
  O nome de serviço de teste tem prefixo alfabético porque elementos D-Bus não começam por dígito.

### Ficheiros locais

- Novo `src/infrastructure/file_permissions.h` (header-only, sem novos alvos CMake):
  `configFilePath()` resolve nomes relativos via `locationType()`/`QStandardPaths`, e
  `restrictToOwner()` aplica `0600` quando o ficheiro existe.
- `Database::restrictFilePermissions()` chamado no fim de `open()` e de `applyMigrations()`,
  cobrindo o ficheiro principal, `-wal` e `-shm` (estes só existem após escrita/migração).
- `Settings::persist()` aplica `0600` após `sync()`. `PluginRegistry` aplica o mesmo após os três
  `sync()` (ficheiro de confiança também é KConfig).
- `docs/SECURITY_AUDIT.md`: riscos residuais actualizados e exclusão documentada — o script KWin
  mantém `0644` porque o compositor precisa de o ler; a instalação continua a recusar symlinks
  e a limitar o recurso a 64 KiB.

## TDD — evidência

1. Testes escritos primeiro: `oversizedPushPayloadsAreRejected`,
   `dbusPushFromOwnUidIsAccepted`, `peerUidIsComparedWithProcessUid`,
   `databaseFilesArePrivate`, `configFilesArePrivateAfterSync`.
2. Falhas observadas antes da implementação:
   - compilação falhava por `uidIsAllowed` inexistente; com stub temporário,
     `oversizedPushPayloadsAreRejected` falhava em `!completed`,
     `peerUidIsComparedWithProcessUid` aceitava UID sintético estranho,
     `databaseFilesArePrivate` e `configFilesArePrivateAfterSync` falhavam com permissões
     diferentes de `0600` (Qt reporta `0x6600` para um ficheiro 0600: owner+user bits).
   - após a implementação, `dbusPushFromOwnUidIsAccepted` falhou uma vez por nome de serviço
     D-Bus inválido (UUID começava por dígito); corrigido com prefixo alfabético.
3. Implementação, rebuild e repeição dos testes até verdes.

## Comandos e resultados

- `cmake --build --preset dev` — OK (todos os alvos, incluindo `linux-context`).
- `ctest --preset dev --output-on-failure` — **15/15 passed**, 0 skipped (executei três vezes;
  estável). `window-protocol` reporta 28 passed, 1 skipped (sonda KWin ao vivo, desligada por
  omissão).
- `git clang-format --diff HEAD` — "did not modify any files"; `clang-format --dry-run -Werror
  src/infrastructure/file_permissions.h` — OK.
- Não executei `clang-tidy`/`clazy`/`qmllint` nesta tarefa: nenhum ficheiro QML foi alterado e as
  ferramentas não são exigidas pelo brief da task.

## Limitações / preocupações

- Não foi possível simular um chamador D-Bus com UID estranho: o utilizador não tem CAP_SETUID.
  O teste cobre a comparação de UID com valor sintético e o fluxo D-Bus real com UID próprio;
  o ramo de recusa por UID depende de revisão do código (aviso + `AccessDenied`).
- Processos com o **mesmo UID** continuam autorizados — decisão explícita do spec (sem polkit).
- `0600` protege o conteúdo, mas não impede substituição do ficheiro por quem pode escrever na
  pasta; documentado na auditoria.
- A roadmap não foi alterada: a actualização global compete ao integrador das tasks da Fase 3.2.

---

# Ronda 1 — correcções da revisão (2026-11-27)

Base: `ecfa3c7`. Mutação intencional: nenhuma funcionalidade nova; apenas os seis achados da
revisão.

## Achados corrigidos

1. **MEDIUM — `NextCommand()` sem verificação de peer.** Extraí o controlo de UID de
   `canProcess()` para `KWinAgentAdaptor::peerIsAllowed()`; `NextCommand()` chama-o antes de
   `nextCommand()`, pelo que um chamador com UID diferente não lê nem esvazia a fila. O adaptador aceita
   agora um `std::optional<uint> allowedUid` opcional no construtor (por omissão `std::nullopt`,
   sem alteração de comportamento em produção), usado apenas para injectar um UID sintético no
   teste de recusa. Teste `nextCommandChecksPeerUid`: chamada D-Bus com UID esperado diferente
   devolve `AccessDenied` e **não** consome a fila; chamada directa em processo consome-a.
2. **MEDIUM — residual contraditório sobre segunda instância.** O bullet de
   `docs/SECURITY_AUDIT.md` que dizia «Backend indisponível» foi substituído pela disposição real:
   `InstanceController` com `org.linuxcontext.App` levanta a primeira instância via `Raise()` e a
   segunda termina com código 0 sem registar `org.linuxcontext.Agent`. Sem barramento, o arranque
   continua. A conclusão já não contradiz o risco residual.
3. **LOW — `setPermissions()` ignorado.** `FilePermissions::restrictToOwner()` agora avisa
   (`qWarning`) quando a aplicação de `0600` falha.
4. **LOW — `-wal`/`-shm` recriados após o arranque.** Não há ponto de aplicação fiável sem
   interferir no ciclo interno do SQLite; documentado como limitação conhecida no resumo e em §5
   da auditoria (recriações depois de checkpoint dependem do `umask`).
5. **LOW — referências de linha desactualizadas.** Corrigidas em §3 (`kwin_window_backend.cpp`
   e limites do script) e §5 (`database.cpp`, `main.cpp`), além das referências vizinhas no mesmo
   parágrafo.
6. **LOW — restauro de `XDG_CONFIG_HOME` apenas no caminho de sucesso.**
   `configFilesArePrivateAfterSync()` usa `qScopeGuard`, que restaura a variável mesmo se um
   `QVERIFY` abortar o teste.

## Verificação

- `cmake --build --preset dev` — OK (43 alvos).
- `ctest --preset dev --output-on-failure` — **15/15 passed**.
- Execução isolada: `tst_window_protocol nextCommandChecksPeerUid` — 3 passed, 0 skipped; o aviso
  `D-Bus: chamador recusado ... UID=1000` confirma que o ramo de recusa foi exercitado.
- `git clang-format --diff HEAD` — "did not modify any files"; `git diff --check` — limpo.
