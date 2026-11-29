# Evidência — Fase 10, Task 7: gatilhos automáticos em execução real

- Data: 2026-11-29 (UTC)
- HEAD: `5b148e6` (Tasks 1–6 cometidas). **Sem alterações de código nesta task.**
- Objecto: `SessionStart`, `FileAppeared` e `Timer` na aplicação real, com dados/config isolados e
  histórico SQLite como resultado determinístico.
- Nível de evidência: **`actual compositor verification`** para todos os disparos observados abaixo
  (aplicação real em sessão KDE Plasma Wayland **live**, sistema de ficheiros real, base SQLite
  isolada). Os casos sem execução são verificados por ausência de linha no histórico; quando o
  texto do estado da interface não pôde ser lido, isso está assinalado como `unverified`.

## 1. Ambiente isolado e comandos

Sessão live: `session_connect({enable_accessibility: true})` (Wayland `wayland-1`, KWin 6.8.3,
`DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus`). A árvore AT-SPI do kwin-mcp falhou
(`AT-SPI2 worker exited (status -6)`), pelo que a observação foi feita por `window_geometry`,
capturas de ecrã e, sobretudo, pelo histórico SQLite. Nenhuma janela, atalho ou contexto do
utilizador foi alterado.

```sh
BASE=/tmp/opencode/p10t7
mkdir -p "$BASE/home" "$BASE/data" "$BASE/config" \
         "$BASE/home/watch" "$BASE/home/watch-pre" \
         "$BASE/home/watch-link" "$BASE/home/watch-revoke"
touch "$BASE/home/watch-pre/entrada.txt"     # pré-existente antes de registar
DB="$BASE/data/Linux Context/Linux Context/linux-context.sqlite3"
sqlite3 "$DB" < "$BASE/seed.sql"             # workspace + 8 automatizações
```

Semente (`/tmp/opencode/p10t7/seed.sql`): workspace `ws-p10t7`; `start-a` (`sessionStart`),
`start-b` (manual), `file-once`, `file-pre`, `file-noparent`, `file-symlink`, `file-revoke`
(`fileAppeared`), `timer-main` (`timer`, `trigger_interval_ms=60000`). Todas com `enabled=1` e
consentimento válido (`consent_given=1`, revisão 1 autorizada na revisão 1), acção `delay`
(`80 ms`; `3000 ms` em `file-revoke`), `permissions_version=1`, sem permissões exigidas. Os
caminhos vigiados ficam dentro de `$HOME` isolado (`$BASE/home`), raiz permitida por
`src/application/automation_path_guard.h`.

Lançamento (kwin-mcp `launch_app`, uma instância de cada vez):

```sh
command: /home/puma/.local/share/opencode/worktree/c6eb2c/phase10-integration/build/dev/bin/linux-context
env: {
  HOME: "/tmp/opencode/p10t7/home",
  XDG_DATA_HOME: "/tmp/opencode/p10t7/data",
  XDG_CONFIG_HOME: "/tmp/opencode/p10t7/config",
  QT_ACCESSIBILITY: "1",
  QT_LOGGING_RULES: "linuxcontext.automation=true"
}
```

Consulta canónica (todas as verificações abaixo):

```sh
sqlite3 -header -column "$DB" \
  "select id,started_at,finished_at,status,source_automation_id,log \
   from automation_history order by rowid;"
```

PIDs lançados: 42431 (baseline, sem automatizações), **42686** (arranque principal),
42727 (segunda instância, terminou sozinha), **43513** (relaunch final). Fecho sempre pelo botão
**X** da janela da própria app; nenhum `kill` foi necessário. Capturas:
`/tmp/kwin-mcp-screenshots-xorgm3uc/screenshot_20261129_182851.png` (editor vazio),
`..._183218.png`, `..._183542.png` (gravação pela interface), `..._183757.png` (estado após gravar),
`..._184215.png` (relaunch). `*app_linux-context_2.log` e `_4.log` sem erros nem avisos.

## 2. SessionStart

| Acção | Hora UTC | Resultado | ID do run | Estado |
|---|---|---|---|---|
| seed + primeiro arranque (PID 42686) | 18:30:11.531Z → 18:30:11.955Z | 1 linha para `start-a`, `delay: 80 ms` | `4ad9cfc1-84f5-4491-a392-0b516f0d7c99` | `Completed` |
| segunda instância (PID 42727, 18:30:28Z) | — | PID desapareceu; contagem de `start-a` permaneceu 1 | — | sem run |
| criação e gravação de `Guarda Sem Refire` pela interface (18:35:54Z → 18:36:10Z) + segunda gravação (18:37:37Z) | — | `registerTriggers(false)` executado duas vezes; `start-a` continuou com 1 | — | sem refire |
| fecho normal (18:41:13Z) e relaunch (PID 43513) | 18:41:19.812Z → 18:41:20.231Z | exactamente **uma** nova linha para `start-a` | `24b68e95-9002-4870-a33a-3f863ae691b0` | `Completed` |

A gravação pela interface criou
`d8d68dd1-8c0c-4e95-8a34-16f4df56c29c` (`Guarda Sem Refire`, `manual`, acção `delay` 1000 ms).
O segundo guardar revogou o consentimento da nova entidade, como esperado pela regra de alteração
de configuração. A contagem final de `start-a` é 2 para **dois arranques** — execução por arranque,
não por gravação nem por instância adicional. `SessionStart`= arranque da aplicação, não login do
sistema.

Comando de verificação da segunda instância:

```sh
pgrep -af 'build/dev/bin/linux-context'   # apenas 42686
sqlite3 "$DB" "select count(*) from automation_history where source_automation_id='start-a';"  # 1
```

## 3. FileAppeared

| Caso | Hora UTC | Comando/acção | Resultado | ID do run | Estado |
|---|---|---|---|---|---|
| ficheiro criado | 18:30:43.748Z → 18:30:43.828Z | `touch "$BASE/home/watch/entrada.txt"` | 1 execução de `file-once` | `7ca6d2e3-6365-4b6b-aaf9-7d5e621f0b5b` | `Completed` |
| notificações repetidas da pasta | 18:30:46–18:30:52Z | 5× `touch .../ruido-N.tmp; sleep .2; rm ...` na mesma pasta | nenhuma linha nova (`file-once`=1) | — | sem duplicado |
| apagar + recriar após cooldown | 18:30:59.069Z → 18:30:59.149Z | `rm entrada.txt; sleep .4; touch entrada.txt` | nova execução de `file-once` | `a4a24bc9-012e-4f31-9d3e-43c6698c4337` | `Completed` |
| apagar + recriar imediato (< 5 s) | 18:31:00.279Z | mesma sequência imediatamente a seguir | recusada por cooldown | `ee4cca1e-fca8-4300-b83e-a130e2119c14` | `Refused` — `Repetição recusada: cooldown de 5 s entre execuções.` |
| ficheiro pré-existente no registo | 18:31:16Z | `touch .../watch-pre/entrada.txt` e 3× ruído na pasta | `file-pre`=0 linhas | — | sem disparo |
| pasta-mãe ausente no registo | 18:31:23Z | `mkdir -p .../sem-pasta; touch .../sem-pasta/entrada.txt` | `file-noparent`=0 linhas | — | sem disparo |
| pasta substituída por symlink para fora das raízes | 18:31:30Z | `mv watch-link watch-link-antiga; ln -s /tmp watch-link; touch watch-link-antiga/entrada.txt` | `file-symlink`=0 linhas; pasta restaurada a seguir | — | sem disparo |
| consentimento revogado durante execução | início 18:31:38.091Z, fim 18:31:41.207Z | `touch .../watch-revoke/entrada.txt`, ~0.3 s depois `update automations set consent_given=0, consent_revision_at_grant=-1 where id='file-revoke'` | execução em curso terminou (`delay: 3000 ms`); nova criação do ficheiro às 18:31:43Z não gerou run | `643add86-a39e-4ef7-8ec6-249d192a1479` | `Completed` na revogação; nenhum run depois |
| desligar com watcher activo | 18:41:13Z | botão **X** da janela; relaunch às 18:41:19Z | app fechou sem erro; ficheiros já existentes não dispararam no novo registo | — | sem run de ficheiro |

A revogação impediu o **disparo seguinte**, não abortou a execução já iniciada: é o contrato
observável do motor (o consentimento é verificado em `allowedNow()`, antes de `run()`).

`unverified`: o texto exacto dos estados `active` / `trigger path unavailable` / `trigger path
invalid` apresentado em **Gatilhos registados** não foi lido — a árvore AT-SPI do kwin-mcp falhou
na sessão live e a roda do rato não deslocou o `ScrollView` até essa secção. Os comportamentos
acima são conclusivos pelo histórico; os rótulos da interface não são aqui afirmados.

## 4. Timer

Intervalo de produção inalterado: `kMinAutomationIntervalMs = 60000` (`src/domain/automation_action.h`);
nenhum intervalo artificial foi introduzido.

| Caso | Hora UTC | ID do run | Estado |
|---|---|---|---|
| execuções periódicas (5 antes de qualquer re-registo) | 18:31:11.709Z, 18:32:11.709Z, 18:33:11.709Z, 18:34:11.709Z, 18:35:11.709Z | `1ba92148-6223-441e-bd50-9e392de27e02`, `e0ded7fe-a359-43be-9b28-c40fdce5f185`, `7a4e550c-25cb-4c00-8e4e-1dcc0d677e4a`, `bb92e266-1f00-48bb-b52a-c659c8ee84e4`, `1c4f8f14-4746-4d8d-94a5-66a36035928a` | `Completed` (`delay: 80 ms`) |
| ausência de run no minuto da gravação (18:36:11Z) | gravação às 18:35:54–18:36:10Z | — | sem run — timer reiniciado por `registerTriggers(false)` |
| 1. re-registo: um único run na janela seguinte | 18:37:01.710Z (66 s após a gravação) | `a1b3ef9a-456f-4580-8d36-43b6ac7a5537` | `Completed` |
| 2. re-registo (18:37:37Z): um único run na janela seguinte | 18:38:43.708Z (66 s após a 2. gravação) | `6b70aa24-9c85-4cf6-bbb2-fe7961671011` | `Completed` |
| consentimento revogado às 18:39:29Z | verificado às 18:40:57Z, depois do minuto esperado (18:39:43Z) | — | sem run — `timer-main`=7 linhas |
| desligar limpamente às 18:41:13Z e relançar | 18:41:28Z | — | sem crash; nenhum run de timer no relaunch |

Não houve acumulação: duas chamadas de `registerTriggers(false)` produziram exactamente um run
por janela de 60 s. A contagem final de `timer-main` é 7 (5 periódicos + 2 após re-registo).

`unverified` em execução real: reentrância/cooldown **do próprio temporizador** não foi exercitada
com um intervalo inferior a 60 s (o limite de produção foi mantido). O cooldown de 5 s foi
verificado na app real com `FileAppeared` (run `ee4cca1e…`, acima) e a reentrância do motor é
coberta por `tests/tst_automation_engine.cpp` / `tests/tst_automation_triggers.cpp` (`unit-tested`).

## 5. Classificação e validação estática

| Item | Classificação |
|---|---|
| SessionStart (arranque, segunda instância, gravação, relaunch) | `actual compositor verification` |
| FileAppeared (criar, dedupe, recriar, cooldown, pré-existente, pasta ausente, symlink, revogação, shutdown) | `actual compositor verification` |
| Timer (periodicidade 60 s, re-registo, revogação, shutdown) | `actual compositor verification` |
| Reentrância/cooldown interno do motor e limiares de intervalo | `unit-tested` |
| Rótulos de estado em **Gatilhos registados** e árvore AT-SPI | `unverified` (AT-SPI worker falhou na sessão live) |

Sem defeito de execução reproduzido: nenhuma alteração de código, nenhum teste enfraquecido e
nenhum limite de produção alterado. Validação final (após a execução, sem alterações):

```sh
cmake --build --preset dev     # ninja: no work to do.
ctest --preset dev             # 22/22 passed, 17.40 s
```

Limpeza: `session_stop` no fim; apenas os PIDs lançados pela app foram fechados; os directórios
`/tmp/opencode/p10t7/*` são dados isolados e não pertencem ao utilizador.
