# Evidência — Fase 10, Task 7: gatilhos automáticos em execução real

- Data: 2026-11-29 (UTC). Fix round 1/5 às 18:49–18:51Z.
- HEAD de entrada: `5b148e6`. **Sem alterações de código nesta task.**
- Objecto: `SessionStart`, `FileAppeared` e `Timer` na aplicação real, com dados/config isolados e
  histórico SQLite como resultado determinístico.
- Nível: **`actual compositor verification`** para os disparos observados (aplicação real em Plasma
  Wayland **live**, sistema de ficheiros real, base SQLite isolada). Sub-casos não exercitados
  estão explicitamente `unverified` / `unit-tested`.
- **Resultado bruto** (todas as linhas abaixo, incluindo a coluna `log`, foram copiadas da saída
  literal do `sqlite3`; nenhuma linha foi inventada ou editada).

## 1. Ambiente isolado, semente e comandos

Sessão live: `session_connect` em Wayland `wayland-1`, KWin 6.8.3,
`DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus`. A árvore AT-SPI do kwin-mcp falhou
(`AT-SPI2 worker exited (status -6)`); a observação usou `window_geometry`, capturas de ecrã e,
sobretudo, o histórico SQLite. Nenhuma janela, atalho ou contexto do utilizador foi alterado.

A configuração exacta da semente está arquivada em **`docs/evidence/p10-automation-seed.sql`**
(cópia byte-a-byte de `/tmp/opencode/p10t7/seed.sql`, SHA-256
`e3477efb4d7074df683aa89f5b5da5011e2474132a7b8412a87832564b9dbad0`). Define o workspace
`ws-p10t7`, os IDs, os tipos de gatilho, os **caminhos vigiados e o nome do ficheiro** de cada
automatização, os intervalos (`timer-main` = 60000 ms), `enabled=1` e o consentimento
(`consent_given=1`, revisão 1 autorizada na revisão 1). As acções são só `delay` (80 ms;
3000 ms em `file-revoke`), `permissions_version=1`, sem permissões exigidas. Todos os caminhos
vigiados ficam dentro de `$HOME` isolado (`/tmp/opencode/p10t7/home`), raiz permitida por
`src/application/automation_path_guard.h`.

```sh
BASE=/tmp/opencode/p10t7
mkdir -p "$BASE/home" "$BASE/data" "$BASE/config" \
         "$BASE/home/watch" "$BASE/home/watch-pre" \
         "$BASE/home/watch-link" "$BASE/home/watch-revoke"
touch "$BASE/home/watch-pre/entrada.txt"     # criado ANTES da semente e do registo
DB="$BASE/data/Linux Context/Linux Context/linux-context.sqlite3"
sqlite3 "$DB" < docs/evidence/p10-automation-seed.sql   # 8 automatizações
```

Lançamento (kwin-mcp `launch_app`, uma instância de cada vez):

```sh
command: /home/puma/.local/share/opencode/worktree/c6eb2c/phase10-integration/build/dev/bin/linux-context
env: { HOME: "/tmp/opencode/p10t7/home",
       XDG_DATA_HOME: "/tmp/opencode/p10t7/data",
       XDG_CONFIG_HOME: "/tmp/opencode/p10t7/config",
       QT_ACCESSIBILITY: "1",
       QT_LOGGING_RULES: "linuxcontext.automation=true" }
```

Consulta canónica — usada em todos os resultados brutos abaixo:

```sh
sqlite3 -header -column "$DB" \
  "select id,started_at,finished_at,status,source_automation_id,log \
   from automation_history order by rowid;"
```

PIDs: 42431 (baseline sem automatizações), **42686** (arranque principal), 42727 (segundo
lançamento), **43513** (relaunch), **44113** (fix round). Fecho pelo botão **X** da janela da
própria app. Logs `*app_linux-context_*.log` sem erros nem avisos. Capturas:
`/tmp/kwin-mcp-screenshots-xorgm3uc/screenshot_20261129_182851.png`, `..._183218.png`,
`..._183542.png`, `..._183757.png`, `..._184215.png`.

## 2. Resultado bruto completo (consulta canónica, 2026-11-29T18:51:37Z)

```
                 id                          started_at               finished_at          status    source_automation_id                            log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  --------------------------------------------------------
4ad9cfc1-84f5-4491-a392-0b516f0d7c99  2026-11-29T18:30:11.531Z  2026-11-29T18:30:11.955Z  Completed  start-a               ["delay: 80 ms"]
7ca6d2e3-6365-4b6b-aaf9-7d5e621f0b5b  2026-11-29T18:30:43.748Z  2026-11-29T18:30:43.828Z  Completed  file-once             ["delay: 80 ms"]
a4a24bc9-012e-4f31-9d3e-43c6698c4337  2026-11-29T18:30:59.069Z  2026-11-29T18:30:59.149Z  Completed  file-once             ["delay: 80 ms"]
ee4cca1e-fca8-4300-b83e-a130e2119c14  2026-11-29T18:31:00.279Z  2026-11-29T18:31:00.279Z  Refused    file-once             ["Repetição recusada: cooldown de 5 s entre execuções."]
1ba92148-6223-441e-bd50-9e392de27e02  2026-11-29T18:31:11.709Z  2026-11-29T18:31:11.789Z  Completed  timer-main            ["delay: 80 ms"]
643add86-a39e-4ef7-8ec6-249d192a1479  2026-11-29T18:31:38.091Z  2026-11-29T18:31:41.207Z  Completed  file-revoke           ["delay: 3000 ms"]
e0ded7fe-a359-43be-9b28-c40fdce5f185  2026-11-29T18:32:11.709Z  2026-11-29T18:32:11.789Z  Completed  timer-main            ["delay: 80 ms"]
7a4e550c-25cb-4c00-8e4e-1dcc0d677e4a  2026-11-29T18:33:11.709Z  2026-11-29T18:33:11.797Z  Completed  timer-main            ["delay: 80 ms"]
bb92e266-1f00-48bb-b52a-c659c8ee84e4  2026-11-29T18:34:11.709Z  2026-11-29T18:34:11.796Z  Completed  timer-main            ["delay: 80 ms"]
1c4f8f14-4746-4d8d-94a5-66a36035928a  2026-11-29T18:35:11.709Z  2026-11-29T18:35:11.796Z  Completed  timer-main            ["delay: 80 ms"]
a1b3ef9a-456f-4580-8d36-43b6ac7a5537  2026-11-29T18:37:01.710Z  2026-11-29T18:37:01.798Z  Completed  timer-main            ["delay: 80 ms"]
6b70aa24-9c85-4cf6-bbb2-fe7961671011  2026-11-29T18:38:43.708Z  2026-11-29T18:38:43.801Z  Completed  timer-main            ["delay: 80 ms"]
24b68e95-9002-4870-a33a-3f863ae691b0  2026-11-29T18:41:19.812Z  2026-11-29T18:41:20.231Z  Completed  start-a               ["delay: 80 ms"]
e84745ba-20be-4de9-8aee-84f1b0433a8c  2026-11-29T18:49:44.049Z  2026-11-29T18:49:44.471Z  Completed  start-a               ["delay: 80 ms"]
96d434a4-a082-477a-b764-b441feaffa7b  2026-11-29T18:50:01.361Z  2026-11-29T18:50:01.441Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
c7cb1243-e344-4633-b833-cf5063a277a7  2026-11-29T18:50:07.268Z  2026-11-29T18:50:07.349Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
01fa5fdc-1d4e-4660-b5b8-dc29c792af0b  2026-11-29T18:50:13.177Z  2026-11-29T18:50:13.258Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
```

## 3. SessionStart

Resultado bruto por caso (mesmas colunas da consulta canónica, filtradas por origem):

```
                 id                          started_at               finished_at          status    source_automation_id        log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ----------------
4ad9cfc1-84f5-4491-a392-0b516f0d7c99  2026-11-29T18:30:11.531Z  2026-11-29T18:30:11.955Z  Completed  start-a               ["delay: 80 ms"]
24b68e95-9002-4870-a33a-3f863ae691b0  2026-11-29T18:41:19.812Z  2026-11-29T18:41:20.231Z  Completed  start-a               ["delay: 80 ms"]
e84745ba-20be-4de9-8aee-84f1b0433a8c  2026-11-29T18:49:44.049Z  2026-11-29T18:49:44.471Z  Completed  start-a               ["delay: 80 ms"]
```

- Seed + primeiro arranque (PID 42686, 18:30:11Z) → linha `4ad9cfc1…`, `Completed`,
  `["delay: 80 ms"]`.
- **Segundo lançamento** (PID 42727, 18:30:28Z): `pgrep -af 'build/dev/bin/linux-context'`
  mostrou apenas 42686; o pedido levantou a instância existente e o segundo processo terminou
  sem registar run. **Não foi observada uma segunda instância em simultâneo** — a afirmação é
  apenas "segundo lançamento pedido, instância existente levantada, processo 42727 saiu".
  Não há captura da janela levantada: esse detalhe fica `unverified`.
- Editor QML: criação e gravação de `Guarda Sem Refire` (18:35:54–18:36:10Z) e nova gravação
  (18:37:37Z) chamaram `registerTriggers(false)`; não apareceu linha `start-a` nova nesse período.
  A entidade criada foi `d8d68dd1-8c0c-4e95-8a34-16f4df56c29c` (`manual`, `delay` 1000 ms).
- Fecho normal (18:41:13Z) + relaunch (PID 43513) → linha `24b68e95…`; fix-round relaunch
  (PID 44113, 18:49:44Z) → linha `e84745ba…`. Três arranques, três linhas, uma por arranque.
  `SessionStart` = arranque da aplicação, não login do sistema.

## 4. FileAppeared

### 4.1 Criação, recriação e cooldown — resultado bruto

```
                 id                          started_at               finished_at          status    source_automation_id                            log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  --------------------------------------------------------
7ca6d2e3-6365-4b6b-aaf9-7d5e621f0b5b  2026-11-29T18:30:43.748Z  2026-11-29T18:30:43.828Z  Completed  file-once             ["delay: 80 ms"]
a4a24bc9-012e-4f31-9d3e-43c6698c4337  2026-11-29T18:30:59.069Z  2026-11-29T18:30:59.149Z  Completed  file-once             ["delay: 80 ms"]
ee4cca1e-fca8-4300-b83e-a130e2119c14  2026-11-29T18:31:00.279Z  2026-11-29T18:31:00.279Z  Refused    file-once             ["Repetição recusada: cooldown de 5 s entre execuções."]
```

Comandos (UTC): `touch .../watch/entrada.txt` às 18:30:43Z → `7ca6d2e3…`; `rm entrada.txt;
sleep .4; touch entrada.txt` às 18:30:59Z → `a4a24bc9…`; repetição imediata às 18:31:00Z →
`ee4cca1e…`, `Refused`, com o texto exacto do `log`.

### 4.2 Dedupe — reexecutado no fix round com notificações na mesma pasta

Sonda `file-dedupe-probe` (INSERT completo no fix round abaixo) vigia **`notify.tmp` na mesma
pasta** de `file-once` (`entrada.txt`), com consentimento válido e `delay` 80 ms. Três ciclos
às 18:50:01Z, 18:50:07Z e 18:50:13Z: `touch notify.tmp; sleep .4; rm notify.tmp; sleep 5.5`
(intervalo > cooldown da sonda). Resultado bruto da sonda:

```
                 id                          started_at               finished_at          status    source_automation_id        log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ----------------
96d434a4-a082-477a-b764-b441feaffa7b  2026-11-29T18:50:01.361Z  2026-11-29T18:50:01.441Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
c7cb1243-e344-4633-b833-cf5063a277a7  2026-11-29T18:50:07.268Z  2026-11-29T18:50:07.349Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
01fa5fdc-1d4e-4660-b5b8-dc29c792af0b  2026-11-29T18:50:13.177Z  2026-11-29T18:50:13.258Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
```

As três notificações de criação foram entregues ao dispatcher (três runs da sonda) enquanto
`entrada.txt` **já existia e foi registado como visto**; `file-once` não acrescentou nenhuma linha
(o bloco bruto de `file-once` em 4.1 contém apenas as três linhas das 18:30–18:31Z). Isto remove
a explicação alternativa de "filtro por nome" ou "cooldown": as notificações ocorreram, a sonda
disparou, o ficheiro vigiado não. O teste anterior com `ruido-N.tmp` não é usado como prova.

### 4.3 Pré-existente, pasta ausente e symlink — resultados brutos (zero linhas)

```
RAW-CASE file-pre
id  started_at  finished_at  status  source_automation_id  log
--  ----------  -----------  ------  --------------------  ---
RAW-CASE file-noparent
id  started_at  finished_at  status  source_automation_id  log
--  ----------  -----------  ------  --------------------  ---
RAW-CASE file-symlink
id  started_at  finished_at  status  source_automation_id  log
--  ----------  -----------  ------  --------------------  ---
```

- **Pré-existente:** `touch "$BASE/home/watch-pre/entrada.txt"` foi executado às **18:29:53Z**,
  *antes* da semente (18:30:01Z) e do registo no arranque (18:30:11Z). Às **18:31:16Z** o comando
  foi apenas `touch` **novamente no mesmo ficheiro já existente** (actualização de metadados, não
  criação) e 3 ciclos `touch/rm ruido.tmp` na mesma pasta. Não foi gerado nenhum evento de criação
  de `entrada.txt`; a ausência de linhas é consistente com a dedupe de ficheiro pré-existente.
  **Não se afirma** que um ficheiro criado antes do registo tenha sido "recriado" em execução.
- **Pasta ausente:** `mkdir -p .../sem-pasta; touch .../sem-pasta/entrada.txt` às 18:31:23Z,
  com a pasta inexistente no momento do registo → nenhum observador, zero linhas.
- **Symlink (reexecutado no fix round):** às 18:50:29Z, com a app a correr e o observador registado
  na pasta real: `mv watch-link watch-link-antiga`, `mkdir -p /tmp/p10t7-outside`,
  `ln -s /tmp/p10t7-outside watch-link`, **`touch watch-link/entrada.txt`** — o ficheiro foi criado
  **através do symlink, no caminho vigiado**, e `ls -l` confirmou
  `/tmp/p10t7-outside/entrada.txt`. Depois `touch watch-link-antiga/sinal.tmp` gerou a notificação
  no inode antigo que o `QFileSystemWatcher` observa; o dispatcher voltou a resolver o pai
  canónico do caminho vigiado (`/tmp/p10t7-outside`, fora das raízes permitidas) e **não** executou
  a automatização. Resultado bruto: bloco `RAW-CASE file-symlink` acima, zero linhas. A pasta foi
  restaurada às 18:50:30Z e o directório externo removido. A tentativa original às 18:31:30Z
  criou o ficheiro na pasta renomeada e **não** exercitou o guarda — está superada por esta
  reexecução.

### 4.4 Revogação durante execução e shutdown

```
                 id                          started_at               finished_at          status    source_automation_id         log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ------------------
643add86-a39e-4ef7-8ec6-249d192a1479  2026-11-29T18:31:38.091Z  2026-11-29T18:31:41.207Z  Completed  file-revoke           ["delay: 3000 ms"]
```

`touch .../watch-revoke/entrada.txt` às 18:31:38Z; ~0,3 s depois
`update automations set consent_given=0, consent_revision_at_grant=-1 where id='file-revoke'`.
A execução em curso terminou `Completed` com `["delay: 3000 ms"]`; nova criação do ficheiro às
18:31:43Z não gerou linha. Fecho com observadores activos às 18:41:13Z e relaunch às 18:41:19Z:
nenhuma linha nova de ficheiro (o bloco bruto de `file-once` em 4.1 é o mesmo).

`unverified`: os rótulos exactos de **Gatilhos registados** (`active`, `trigger path unavailable`,
`trigger path invalid`) não foram lidos — AT-SPI falhou e a roda do rato não deslocou o
`ScrollView`. O comportamento é conclusivo pelo histórico; os rótulos não são afirmados.

## 5. Timer

Resultado bruto:

```
                 id                          started_at               finished_at          status    source_automation_id        log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ----------------
1ba92148-6223-441e-bd50-9e392de27e02  2026-11-29T18:31:11.709Z  2026-11-29T18:31:11.789Z  Completed  timer-main            ["delay: 80 ms"]
e0ded7fe-a359-43be-9b28-c40fdce5f185  2026-11-29T18:32:11.709Z  2026-11-29T18:32:11.789Z  Completed  timer-main            ["delay: 80 ms"]
7a4e550c-25cb-4c00-8e4e-1dcc0d677e4a  2026-11-29T18:33:11.709Z  2026-11-29T18:33:11.797Z  Completed  timer-main            ["delay: 80 ms"]
bb92e266-1f00-48bb-b52a-c659c8ee84e4  2026-11-29T18:34:11.709Z  2026-11-29T18:34:11.796Z  Completed  timer-main            ["delay: 80 ms"]
1c4f8f14-4746-4d8d-94a5-66a36035928a  2026-11-29T18:35:11.709Z  2026-11-29T18:35:11.796Z  Completed  timer-main            ["delay: 80 ms"]
a1b3ef9a-456f-4580-8d36-43b6ac7a5537  2026-11-29T18:37:01.710Z  2026-11-29T18:37:01.798Z  Completed  timer-main            ["delay: 80 ms"]
6b70aa24-9c85-4cf6-bbb2-fe7961671011  2026-11-29T18:38:43.708Z  2026-11-29T18:38:43.801Z  Completed  timer-main            ["delay: 80 ms"]
```

Intervalo de produção inalterado: `kMinAutomationIntervalMs = 60000`. Janelas explícitas:

| Janela | Conjunto de linhas do bloco bruto | Interpretação |
|---|---|---|
| 18:31:11–18:35:11Z, sem re-registo | 5 linhas (`1ba92148…`, `e0ded7fe…`, `7a4e550c…`, `bb92e266…`, `1c4f8f14…`), uma a cada 60 s | periodicidade |
| gravação 18:35:54–18:36:10Z (`registerTriggers(false)`) | **nenhuma linha** às 18:36:11Z | timer reiniciado; janela de 18:36:11Z sem run |
| após 1. re-registo (até 18:37:37Z) | **uma** linha: `a1b3ef9a…` às 18:37:01.710Z; nenhuma outra antes da 2. gravação | sem acumulação nesta janela |
| após 2. re-registo (18:37:37Z → revogação 18:39:29Z) | **uma** linha: `6b70aa24…` às 18:38:43.708Z | sem acumulação nesta janela |
| após revogação às 18:39:29Z (verificado 18:40:57Z) | **nenhuma** linha depois das 18:38:43Z; total permaneceu 7 | consentimento bloqueou o run esperado às 18:39:43Z |

A afirmação "sem acumulação" apoia-se nos conjuntos de linha por janela acima **e** na contagem
final de 7 (5 periódicos + 2 após re-registos), não apenas na contagem.

`unverified` em execução real: reentrância/cooldown **do próprio temporizador** com intervalo
inferior a 60 s não foi exercitado — limite de produção mantido. O cooldown de 5 s foi observado
na app real com `FileAppeared` (`ee4cca1e…`) e a reentrância do motor é `unit-tested`
(`tests/tst_automation_engine.cpp`, `tests/tst_automation_triggers.cpp`).

## 6. Fix round 1/5 — configuração adicional e comandos

```sh
# /tmp/opencode/p10t7/fix-round.sql (sonda; nome de ficheiro fixo notify.tmp)
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-dedupe-probe', 'ws-p10t7', 'Sonda Notificacoes', 'fileAppeared', 1,
        '[{"id":"act-dedupe-probe","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/watch/notify.tmp', 0, 1, 1, 1, '[]', 1);

sqlite3 "$DB" < /tmp/opencode/p10t7/fix-round.sql        # 18:49:28Z
rm -f "$BASE/home/watch-link/entrada.txt" "$BASE/home/watch/notify.tmp"
# relaunch PID 44113 às 18:49:44Z -> start-a e84745ba… (linha bruta em §2/§3)
for i in 1 2 3; do touch "$BASE/home/watch/notify.tmp"; sleep .4; \
                 rm "$BASE/home/watch/notify.tmp"; sleep 5.5; done
# 18:50:01Z / 18:50:07Z / 18:50:13Z -> três linhas file-dedupe-probe (§4.2)
# symlink: ver comandos literais em §4.3; zero linhas file-symlink
```

Nenhuma linha foi acrescentada artificialmente: a sonda é uma automatização real, gravada na
mesma base isolada, com consentimento válido, e os seus runs são a prova de que as notificações
da pasta foram entregues.

## 7. Classificação

| Item | Classificação |
|---|---|
| SessionStart (3 arranques, gravações, relaunch) | `actual compositor verification` |
| Segundo lançamento: instância existente levantada, processo saiu | `actual compositor verification` (PID + ausência de run); janela levantada `unverified` |
| FileAppeared criar/recriar/cooldown/dedupe/revogação/shutdown | `actual compositor verification` |
| FileAppeared symlink (reexecutado através do symlink) | `actual compositor verification` |
| FileAppeared pré-existente (sem evento de criação no teste) | `actual compositor verification` para ausência de disparo com notificações; criação antes do registo `unit-tested` |
| Timer (60 s, janelas de re-registo, revogação, shutdown) | `actual compositor verification` |
| Reentrância/cooldown interno do motor e limiares de intervalo | `unit-tested` |
| Rótulos de estado em **Gatilhos registados** e árvore AT-SPI | `unverified` |

Sem defeito de execução reproduzido: nenhuma alteração de código, nenhum teste enfraquecido e
nenhum limite de produção alterado. Validação final (sem alterações de código):
`cmake --build --preset dev` → `ninja: no work to do.`; `ctest --preset dev` → **22/22**, 17,40 s.

Limpeza: `session_stop` no fim; apenas os PIDs lançados foram fechados; `/tmp/opencode/p10t7/*`
são dados isolados e não pertencem ao utilizador.
