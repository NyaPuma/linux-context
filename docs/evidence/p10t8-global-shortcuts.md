# Evidência — Fase 10, Task 8: atalhos globais reais e activação segura

- Data: 2026-11-29. HEAD `89dfd03` (`docs: add raw automation trigger evidence`).
- **Nenhuma alteração de código de produto.** O harness usado na execução viveu em
  `/tmp/opencode/p10t8-harness/`, mas as suas fontes e o CMake foram copiados para
  `docs/evidence/p10t8-harness/` para reprodução independente; liga-se ao código real de
  `src/application/global_shortcut_manager.cpp`.
- Todas as sessões de evidência usaram `dbus-run-session` com
  `XDG_CONFIG_HOME`/`XDG_DATA_HOME`/`XDG_RUNTIME_DIR`/`HOME` isolados. Uma sonda de diagnóstico
  inicial correu uma vez no barramento real por engano; a acção
  `linux-context-workspace-ws-debug` e o componente `probeA` foram removidos de imediato
  (`manager_probe remove ws-debug`, `cleanUp` em `/component/probeA`). **A afirmação de que
  nenhum atalho real do utilizador foi alterado é `unverified`**: não existe um dump «antes»; apenas
  o estado depois em `docs/evidence/p10t8-real-bus-after.txt`, que mostra cinco acções
  pré-existentes de `Linux Context` intactas e nenhuma entrada `probeA`/`ws-debug`.
- Rótulos: `virtual` = KWin 6.8.3 **real** (`kwin_wayland --virtual`), com `org.kde.kglobalaccel`
  fornecido pelo próprio processo KWin, mas ecrãs virtuais. Não é monitor físico nem é promovido a
  `actual compositor verification`. Os quatro graus de ADR-0007 mantêm-se.

## Ambiente e comandos base

```text
kwin_wayland --version                       -> kwin 6.8.3
busctl --user list | grep org.kde.kglobalaccel
  -> org.kde.kglobalaccel  46378/46676/46761/46921  kwin_wayland  (PID conforme a sessão)
```

Sessões isoladas:

| Sessão | Bus | KWin PID | Finalidade |
|---|---|---:|---|
| `p10t8b` | `unix:path=/tmp/dbus-KDH7I15xwh,guid=4b6ec4ff25be8e159dbaaccf6b0c7772` | **46378** | teste com daemon + conflito cru |
| `p10t8c` | `unix:path=/tmp/dbus-bbJnD4F5ns,guid=d40a850814ebb02fd73af4716b0c77af` | **46676** e, após reinício, **46761** | conflito no limite do produto, duplicado, persistência |
| `p10t8gui` | `unix:path=/tmp/dbus-BDq5mNQplb,guid=c74ce0ab8dc1251205c08a786b0c77e8` | **46921** | aplicação real + AT-SPI + confirmação |

Comando de arranque (exemplo da sessão `p10t8c`, reproduzível):

```sh
dbus-run-session -- bash -c '
  printf "%s\n" "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p10t8c/bus
  export HOME=/tmp/opencode/p10t8c/home XDG_CONFIG_HOME=/tmp/opencode/p10t8c/config \
         XDG_DATA_HOME=/tmp/opencode/p10t8c/data XDG_RUNTIME_DIR=/tmp/opencode/p10t8c/runtime \
         QT_QPA_PLATFORM=offscreen
  kwin_wayland --virtual --output-count 1 --width 1280 --height 800 \
      --socket p10t8c-kwin --no-lockscreen > /tmp/opencode/p10t8c/logs/kwin-1.log 2>&1 &
  echo $! > /tmp/opencode/p10t8c/kwin.pid
  wait'
```

Harness externo (CMake, `find_package(ECM)`, `KF6::GlobalAccel`); cópias exactas das fontes
usadas em `docs/evidence/p10t8-harness/{CMakeLists.txt,ga_probe.cpp,manager_probe.cpp}`. O
`CMakeLists.txt` aponta para o caminho absoluto do worktree usado na execução; para reproduzir
noutro checkout, editar esse caminho antes do `cmake -S/-B`:

- `ga_probe <componente> <sequência> <ms>` — `QApplication`, `QAction`, registo cru com
  `KGlobalAccel::setShortcut`, imprime PID, componente, `keyCode`, `availableBefore`,
  `setShortcut`, `stored`, `availableAfter`; mantém a tecla durante `ms`.
- `manager_probe <set|read|clear|remove|dup> <id> [seq] [id2]` — compila o
  `global_shortcut_manager.cpp` do produto, com
  `QCoreApplication::setApplicationName("Linux Context")`, para exercitar o limite real da app.
  A primeira versão do harness usava `QCoreApplication` e `Ctrl+Alt+Shift+F36/F37`; isso
  causou *segfault* no construtor de `QAction` e sequências inválidas no Qt. Ambos foram
  corrigidos no harness (não no produto), antes de qualquer resultado ser registado.

## 1. Registo, read-back, idempotência e despacho D-Bus com daemon real

```sh
dbus-monitor --session 'interface=org.kde.kglobalaccel.Component,member=invokeShortcut' \
  > /tmp/opencode/p10t8b/logs/dbus-test-invoke.log 2>&1 &
MON=$!
QT_QPA_PLATFORM=offscreen build/dev/bin/tst_global_shortcuts -v2 \
  > /tmp/opencode/p10t8b/logs/test-live.log 2>&1
```

Saída integral em `docs/evidence/p10t8-live-shortcuts-test.log` e
`docs/evidence/p10t8-live-invoke-dbus.log`. Extractos literais:

```text
INFO   : GlobalShortcutsTest::dbusDispatchRequestsActivation() entering
INFO   : ... QVERIFY(manager.setShortcut(id, sequence(31)))
INFO   : ... QVERIFY(manager.setShortcut(id, sequence(31)))      <- re-registo idempotente
INFO   : ... QVERIFY(component.isValid())
INFO   : ... QVERIFY(invoked.isValid())
INFO   : ... QCOMPARE(activationSpy.takeFirst().at(0).toString(), id)
PASS   : GlobalShortcutsTest::dbusDispatchRequestsActivation()
PASS   : GlobalShortcutsTest::restoredShortcutPersistsWithoutConflict()
Totals: 13 passed, 0 failed, 0 skipped, 0 blacklisted, 64ms
```

```text
method call time=1795979123.760433 sender=:1.7 -> destination=org.kde.kglobalaccel
  path=/component/tst_global_shortcuts; interface=org.kde.kglobalaccel.Component;
  member=invokeShortcut
   string "linux-context-workspace-tst-4f1ab00e-60bf-4843-a777-ab004f9329c6"
```

- Componente D-Bus: `tst_global_shortcuts` (o `QTEST_MAIN` não altera `applicationName`; o valor
  vem do nome do executável). Path: `/component/tst_global_shortcuts`.
- Sequência: `Ctrl+Alt+Shift+F31`. ID de workspace único da execução:
  `tst-4f1ab00e-60bf-4843-a777-ab004f9329c6`. O `invokeShortcut` chegou ao ID correcto,
  sem activar qualquer outro contexto. O teste de persistência usa `Ctrl+Alt+Shift+F32`.
- Grau: **`unit-tested` com daemon real**, não teste com `QSKIP`: `0 skipped`. O daemon é o
  KWin virtual da sessão isolada — rótulo `virtual`, não monitor físico.

## 2. Conflito real entre processos independentes (F35)

### 2a. `KGlobalAccel` cru — observação honesta

Dois processos independentes, com componentes diferentes, registaram a mesma sequência
`Ctrl+Alt+Shift+F35` no mesmo daemon real:

```text
PROBE pid=46450 component=lctx-probe-holder seq=Ctrl+Alt+Shift+F35 keyCode=251658322
availableBefore=1
setShortcut=1 stored=[Ctrl+Alt+Shift+F35] availableAfter=0
...
PROBE pid=46478 component=lctx-probe-contender seq=Ctrl+Alt+Shift+F35 keyCode=251658322
availableBefore=0                       <- disponibilidade detectada
setShortcut=1 stored=[Ctrl+Alt+Shift+F35] availableAfter=0   <- API bruta aceitou na mesma
```

`docs/evidence/p10t8-cross-process-raw.log` contém os `allShortcutInfos` dos dois
componentes (ambos com a tecla) e um `dbus-monitor` de `yourShortcutGotChanged` que **não
capturou sinal no curto intervalo monitorizado** — isto não prova que o daemon nunca emita esse
sinal. A cópia do ficheiro isolado
`docs/evidence/p10t8b-kglobalshortcutsrc.txt` mostra as duas entradas com F35
(`[lctx-probe-holder]` e `[lctx-probe-contender]`); essa cópia não estava no log da sessão
original e foi acrescentada nesta ronda de correcção.
**Conclusão:** a API crua do `KGlobalAccel` não recusa a gravação de uma tecla já ocupada por
outro componente; apenas `isGlobalShortcutAvailable()` a reporta como ocupada. Isto é
comportamento do daemon, **não** um defeito reproduzido no produto — a app nunca chama
`setShortcut` sem essa verificação. (`Too few parameters for signature.` no log vem de uma
chamada `globalShortcutsByKey` mal formada do harness; a evidência usa `allShortcutInfos`.)

### 2b. Limite do produto — conflito rejeitado

Com o processo externo (PID **46728**, componente `lctx-probe-holder`) a deter F35:

```text
MANAGER pid=46737 component=Linux Context mode=set id=ws-p10t8-conflict seq=Ctrl+Alt+Shift+F35
setShortcut=false readback= error=Essa sequência está ocupada por outra aplicação.
MANAGER pid=46740 component=Linux Context mode=read id=ws-p10t8-conflict seq=
readback= error=
```

O `kglobalshortcutsrc` isolado gravou
`linux-context-workspace-ws-p10t8-conflict=none,none,ws-p10t8-conflict`
(`docs/evidence/p10t8-kglobalshortcutsrc-final.txt`). Grau: **`virtual`** (daemon real, código
de produto real, processo independente real, ecrã virtual — nunca promovido a
`actual compositor verification`), mais o `unit-tested` `externalConflictRejected()` da suíte.

## 3. Duplicado interno, limpeza e persistência após reinício do daemon

Sessão `p10t8c`, KWin PID **46676** e depois **46761**; sequências descartáveis F33/F29/F30.

```text
MANAGER pid=46745 component=Linux Context mode=dup id=ws-p10t8-a seq=Ctrl+Alt+Shift+F33
first=true duplicate=false secondReadback= error=Essa sequência já está atribuída a outro contexto.
freeSequenceOnSecond=true secondReadback=Ctrl+Alt+Shift+F29 error=

MANAGER pid=46750 ... mode=set id=ws-p10t8-persist seq=Ctrl+Alt+Shift+F30
setShortcut=true readback=Ctrl+Alt+Shift+F30 error=
... (KWin terminado e reiniciado com o mesmo XDG_CONFIG_HOME) ...
KWIN_2_PID=46761
MANAGER pid=46804 ... mode=read id=ws-p10t8-persist seq=
readback=Ctrl+Alt+Shift+F30 error=
a(ssssssaiai) 4 ... "linux-context-workspace-ws-p10t8-persist" ... 1 251658317 0

MANAGER pid=46819 ... mode=remove id=ws-p10t8-persist seq=
before=Ctrl+Alt+Shift+F30
afterSyncEmpty= ids=
```

Saída integral: `docs/evidence/p10t8-conflict-persistence.log`; config final:
`docs/evidence/p10t8-kglobalshortcutsrc-final.txt`. Observações:

- Duplicado entre dois workspaces da própria app foi recusado com mensagem própria; a sequência
  livre F29 foi aceite no segundo workspace.
- `clearShortcut` e `sync({})` removeram a acção do componente e a entrada do ficheiro real;
  o `remove` acima mostra `before=F30` e `afterSyncEmpty` vazio, e o `shortcutNames` seguinte
  já não contém a acção.
- Reiniciar o **daemon** (não apenas o manager) com o mesmo config restaurou F30 — é a prova de
  persistência mais forte desta task. O teste `restoredShortcutPersistsWithoutConflict()`
  cobre a variante dentro do mesmo arranque.
- Grau: **`unit-tested` + `virtual`** (comportamento do daemon real em KWin virtual).

## 4. Confirmação na activação por atalho, com aplicação real

Sessão `p10t8gui`: bus `unix:path=/tmp/dbus-BDq5mNQplb,guid=c74ce0ab8dc1251205c08a786b0c77e8`,
KWin PID **46921**, socket `/tmp/opencode/p10t8gui/runtime/p10t8gui-kwin`.

Preparação (tudo isolado):

```sh
BASE=/tmp/opencode/p10t8gui
DB="$BASE/data/Linux Context/Linux Context/linux-context.sqlite3"
# 1) arranque da app para criar o esquema; encerramento; depois seed:
sqlite3 "$DB" "INSERT INTO workspaces (id,name,description,created_at) VALUES
  ('ws-p10t8-gui','Atalho Real','workspace isolado para atalho','2026-11-29T19:10:00.000Z');
  INSERT INTO workspaces (id,name,description,created_at) VALUES
  ('ws-p10t8-old','Contexto Antigo','workspace sem entradas, para teste negativo','2026-11-29T19:10:00.000Z');
  INSERT INTO launch_entries (id,workspace_id,desktop_id,path,arguments,working_directory,type,sort_order)
  VALUES ('p10t8-entry','ws-p10t8-gui','org.kde.konsole.desktop','','[]','','application',0);"
printf '[General]\nconfirmBeforeActivate=true\n' > "$BASE/config/linuxcontextrc"
DBUS_SESSION_BUS_ADDRESS=$(cat "$BASE/bus") QT_QPA_PLATFORM=offscreen \
  /tmp/opencode/p10t8-harness/build/manager_probe set ws-p10t8-gui Ctrl+Alt+Shift+F28
```

Resultado do registo: `setShortcut=true readback=Ctrl+Alt+Shift+F28 error=`. A app real
(PID **47314**, lançada por `kwin-mcp`, com `QT_ACCESSIBILITY=1` e
`AT_SPI_BUS_ADDRESS=unix:path=/run/user/1000/at-spi/bus_0`) recuperou o atalho ao arrancar;
a árvore AT-SPI só ficou disponível depois de iniciar `/usr/lib/at-spi2-registryd` no barramento
isolado (PID **47246**), tal como na Fase 9/Task 6. Os comandos `busctl`, as saídas AT-SPI, os
PIDs e os resultados de `invoke_ui_action` estão transcritos em
`docs/evidence/p10t8-gui-transcript.log` (**transcrição literal das saídas observadas, não log
gerado por redirecção**) e são complementados pelas três capturas cometidas.

```text
busctl --user call org.kde.kglobalaccel /component/Linux_Context \
  org.kde.kglobalaccel.Component shortcutNames
as 2 "linux-context-workspace-ws-p10t8-gui" "linux-context-workspace-ws-p10t8-old"
a(ssssssaiai) 2 ... "linux-context-workspace-ws-p10t8-gui" "Atalho Real" ... 1 251658315 0
  ... "linux-context-workspace-ws-p10t8-old" "Contexto Antigo" ... 0 0

busctl --user call org.kde.kglobalaccel /component/Linux_Context \
  org.kde.kglobalaccel.Component invokeShortcut s linux-context-workspace-ws-p10t8-gui
invoke_rc=0
```

Observações AT-SPI (kwin-mcp `find_ui_elements`/`wait_for_element`, depois do disparo):

```text
[dialog] "Confirmar acções" @ screen (100, 54, 600x480)  (modal, focused, showing, visible)
[button] "Executar acções" @ screen (548, 482, 134x34) (enabled, actions: Press, Set Focus)
[label]  "Aplicação: Konsole (org.kde.konsole.desktop)" @ screen (118, 123, 564x18)
```

- **Cancelar** (`invoke_ui_action` → `Press`) fechou o diálogo e **não** lançou nada:
  `window_geometry` continuou com apenas a janela da app. A preferência não foi contornada.
- **Acção sem entradas não activa outro contexto**: o disparo
  `invokeShortcut s linux-context-workspace-ws-p10t8-old` abriu o mesmo diálogo, mas com
  `[label] "Este contexto não tem acções para pré-visualizar."` e
  `[button] "Executar acções"` **sem o estado `enabled`**. `ws-p10t8-old` **não era um ID
  removido da BD**: era um workspace vivo e sem entradas de arranque. A cobertura para IDs
  realmente removidos/arquivados é `syncRemovesMissingAndArchived()` (`unit-tested`), não este
  disparo. Captura: `p10t8-stale-id-preview.png`.
- **Confirmação**: segundo disparo do ID correcto, `Press` em «Executar acções» resultou em
  `[dialog] "Resultados da activação"`, `[label] "Activação terminada. Cada linha indica
  sucesso ou falha."` e `[label] "Iniciado: Aplicação iniciada."`, com nova janela real
  `{6631da96-58c8-49ef-9f3e-da4b08d01fae}` de `org.kde.konsole` (PID **47436**,
  `XDG_CONFIG_HOME=/tmp/opencode/p10t8gui/config`). Capturas: `p10t8-confirm-dialog.png` e
  `p10t8-activation-result.png`.
- `linuxcontextrc` continha `confirmBeforeActivate=true`; `Main.qml` não foi alterado.
- Grau: **`virtual`** — compositor e daemon reais, aplicação real e AT-SPI real, mas ecrã
  virtual; nunca promovido a `actual compositor verification` e não é monitor físico.

Limpeza: apenas os PIDs lançados foram terminados (app 47314, Konsole 47436, registryd 47246,
KWin 46921) e `session_stop` desligou a sessão. As janelas pré-existentes do utilizador não
foram fechadas, movidas ou redimensionadas.

## 5. Mudança externa por kcm enquanto a app corre

- `grep` em `src/` não encontra qualquer ligação a `yourShortcutGotChanged`,
  `yourShortcutsChanged` ou `globalShortcutPressed`. A interface D-Bus
  `org.kde.kglobalaccel.Component` expõe esses sinais, e o daemon expõe
  `setForeignShortcut`/`setForeignShortcutKeys`, mas **a app não os escuta** e não faz polling.
- Não foi feita alteração via `systemsettings`/kcm: não há API de notificação ligada ao
  produto e a mudança externa ficaria sem reflexo na cache até reinício ou actualização
  explícita. Decisão 2 do desenho respeitada.
- Grau: **`unverified`**. Não é apresentado como suporte; nenhum polling foi introduzido.

## Matriz de graus desta task

| Verificação | Grau | Limite |
|---|---|---|
| `tst_global_shortcuts` com `kglobalaccel` vivo, F31/F32, 13/13, `invokeShortcut` ao ID único | `unit-tested` com daemon real | KWin virtual; não monitor físico |
| API bruta `KGlobalAccel` aceita F35 em dois componentes | `virtual` (observação do daemon) | Não é recusa de conflito; não é defeito do produto |
| `GlobalShortcutManager` rejeita F35 ocupado por processo independente | `virtual` + código de produto | Config e sequência descartáveis |
| Duplicado interno, limpeza e restauro após reinício do daemon | `virtual` + `unit-tested` | Não exercitado com atalhos reais do utilizador |
| Diálogo «Confirmar acções», cancelamento, acção sem entradas e activação correcta | `virtual` (app real, AT-SPI, capturas; transcrição de saídas) | Não repetido em Plasma live com ecrã físico; IDs removidos cobertos só por `unit-tested` |
| Alteração via kcm em execução | `unverified` | Requer reinício/refresh explícito; sem polling |

## Artefactos versionados

- `docs/evidence/p10t8-live-shortcuts-test.log` — saída integral `-v2` do teste com daemon.
- `docs/evidence/p10t8-live-invoke-dbus.log` — `dbus-monitor` com o `invokeShortcut`.
- `docs/evidence/p10t8-cross-process-raw.log` — F35 em dois componentes independentes.
- `docs/evidence/p10t8-conflict-persistence.log` — conflito no produto, duplicado, limpeza e
  persistência após reinício do daemon (saída integral da sessão `p10t8c`).
- `docs/evidence/p10t8-kglobalshortcutsrc-final.txt` — config KGlobalAccel final isolada.
- `docs/evidence/p10t8b-kglobalshortcutsrc.txt` — config isolada com as duas entradas F35.
- `docs/evidence/p10t8-real-bus-after.txt` — único dump disponível (depois) do barramento real;
  não há «antes», logo a afirmação de não alteração é `unverified`.
- `docs/evidence/p10t8-gui-transcript.log` — transcrição literal das saídas MCP/shell da sessão
  GUI, claramente identificada como transcrição, não log redireccionado.
- `docs/evidence/p10t8-harness/` — fontes e CMake do harness usado (reprodução independente).
- `docs/evidence/p10t8-confirm-dialog.png`, `p10t8-stale-id-preview.png`,
  `p10t8-activation-result.png` — capturas reais do KWin virtual.
