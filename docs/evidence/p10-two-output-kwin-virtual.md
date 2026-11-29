# Fase 10, Task 5 — `listDisplays()` num KWin virtual de duas saídas

Data: 2026-11-29, 17:43–17:45 UTC. Branch `phase10-integration`, HEAD `4ff8949`.
Compositor: KWin 6.8.3 (Wayland nativo, `--virtual`), Qt 6.12.1.
**Rótulo desta evidência: `virtual`.** O compositor e o script v2 são reais, mas as duas
saídas são virtuais. Isto **não** é `actual compositor verification` e não prova dois
monitores físicos. Os quatro graus de evidência continuam os definidos em ADR-0007.

## 1. Ambiente reproduzível

Todos os artefactos ficaram em `/tmp/opencode/`; nada foi escrito nos XDG dirs do utilizador
e nenhuma janela alheia foi fechada, movida ou redimensionada.

```bash
mkdir -p -m 700 /tmp/opencode/p10-runtime /tmp/opencode/p10-config \
                /tmp/opencode/p10-data /tmp/opencode/p10-evidence

dbus-run-session -- bash -c '
  echo "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p10-dbus
  echo $$ > /tmp/opencode/p10-kwin.pid
  XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
  XDG_CONFIG_HOME=/tmp/opencode/p10-config \
  XDG_DATA_HOME=/tmp/opencode/p10-data \
  exec kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
       --socket p10-kwin --no-lockscreen > /tmp/opencode/p10-kwin.log 2>&1
'
```

- PID do KWin: **37404** (`/tmp/opencode/p10-kwin.pid`); PID do `dbus-run-session`: 37395.
- Barramento: `unix:path=/tmp/dbus-oADVQcOtAE,guid=<guid omitido>` (lido de
  `/tmp/opencode/p10-dbus`; o guid é específico da execução).
- Socket: `/tmp/opencode/p10-runtime/p10-kwin`.

`WAYLAND_DISPLAY=p10-kwin XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime wayland-info -i wl_output`
mostrou exatamente duas saídas:

```text
interface: 'wl_output', version: 4, name: 64
	name: Virtual-0
	x: 0, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
interface: 'wl_output', version: 4, name: 65
	name: Virtual-1
	x: 1280, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
```

Ligação ao `kwin-mcp` (não usei `session_start`: o parâmetro `output_count` não é exposto):

```text
session_connect({
  dbus_address: <conteúdo de /tmp/opencode/p10-dbus>,
  wayland_display: "/tmp/opencode/p10-runtime/p10-kwin",
  enable_accessibility: true,
  keep_screenshots: true
})
```

Nota operacional: `wayland_display: "p10-kwin"` falhou com
`Cannot reach Wayland display (p10-kwin): ... '/run/user/1000/p10-kwin'`; o MCP só encontra
o socket fora do runtime dir padrão se receber o **caminho absoluto**.

## 2. `listDisplays()` no backend real

O binário do teste CTest `build/dev/bin/tst_window_protocol` foi executado dentro do
mesmo barramento, com o protocolo v2 real e o script v2 instalado em
`/tmp/opencode/p10-data/kwin/scripts/linux-context/contents/code/main.js`:

```bash
env DBUS_SESSION_BUS_ADDRESS="unix:path=/tmp/dbus-oADVQcOtAE,guid=<guid>" \
    XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
    XDG_CONFIG_HOME=/tmp/opencode/p10-config \
    XDG_DATA_HOME=/tmp/opencode/p10-data \
    XDG_CURRENT_DESKTOP=KDE XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=p10-kwin \
    LINUXCONTEXT_LIVE_KWIN=1 LINUXCONTEXT_LIVE_DISPLAY_COUNT=2 \
    build/dev/bin/tst_window_protocol \
    liveListDisplaysReturnsNonInventedInventory -vs
```

Três execuções (duas antes e uma depois da troca espacial descrita em §4) terminaram
`PASS`, `Totals: 3 passed, 0 failed`, com o mesmo inventário:

```text
QINFO : live KWin displays: 0 2 "ok"
QINFO : display "Virtual-0" "" 1280 800 1 1
QINFO : display "Virtual-1" "" 1280 800 1 1
```

O `dbus-monitor --session` capturou a resposta bruta do script (`PushResult` em
`org.linuxcontext.Agent1`) — o comando e o resultado, sem qualquer dado inventado:

```text
command: {"command":"listDisplays","id":"ac88dfae-2699-4c16-9fd7-e5921db4f560","payload":{"desktop":-1,"screen":-1,"targets":[]},"protocol":"org.linuxcontext.kwin.v2","version":2}
result:  {"protocol":"org.linuxcontext.kwin.v2","version":2,"id":"ac88dfae-2699-4c16-9fd7-e5921db4f560","status":"ok","message":"","windows":[],"displays":[{"name":"Virtual-0","serialNumber":"","width":1280,"height":800,"scale":1,"desktopCount":1},{"name":"Virtual-1","serialNumber":"","width":1280,"height":800,"scale":1,"desktopCount":1}],"missingWindows":[],"immutableWindows":[],"unavailableMonitors":[]}
```

Inventário observado (id bruto `ac88dfae-…`, timestamp D-Bus `1795974225.390775` =
2026-11-29T17:43:45Z):

| name | serialNumber | width×height | scale | desktopCount |
|---|---|---|---:|---:|
| `Virtual-0` | `""` (vazio) | 1280×800 | 1 | 1 |
| `Virtual-1` | `""` (vazio) | 1280×800 | 1 | 1 |

O `list` imediatamente a seguir devolveu `"displays":[]` — o inventário não é inventado
por comandos que não o pedem. O teste também cruzou `listWindows`: todo `outputName`
não vazio de uma janela tem de existir no inventário; não houve falha.

Saída integral em `p10-two-output-list-displays.log` (comandos/resultados de
`listDisplays` e `list` no D-Bus, as três execuções do teste, `kscreen-doctor` e
`wayland-info` após a troca).

## 3. Aplicação real na mesma sessão

```text
kwin-mcp launch_app({
  command: "<worktree>/build/dev/bin/linux-context",
  env: { XDG_DATA_HOME: "/tmp/opencode/p10-data",
         XDG_CONFIG_HOME: "/tmp/opencode/p10-config",
         XDG_RUNTIME_DIR: "/tmp/opencode/p10-runtime",
         XDG_CURRENT_DESKTOP: "KDE", XDG_SESSION_TYPE: "wayland",
         WAYLAND_DISPLAY: "p10-kwin" }
})
```

PID 37567, janela `{278a320b-8681-4b7a-be5e-929e03d18a74}`. A captura
`p10-two-output-backend-ready.png` mostra
`Capacidades do compositor: Backend kwin-wayland pronto` num workspace de 2560×800
(`screenshot2`, cobertura completa). Não foi aberta a árvore AT-SPI da aplicação nesta
sessão (veja «Não verificado»); o estado do backend foi confirmado pela captura real.

## 4. Verificações pedidas

- **Duas entradas, nenhuma inventada:** `wayland-info` e `listDisplays` concordam em duas
  saídas; nomes únicos, `width`/`height`/`scale`/`desktopCount` positivos, `serialNumber`
  vazio nos dois (a API existe, o backend virtual não o preenche). Nenhum número, nome ou
  serial ficou preenchido com valor de fallback.
- **Nomes estáveis na sessão:** as três execuções devolveram `Virtual-0` e `Virtual-1`,
  com os mesmos valores, incluindo depois da troca espacial.
- **Ordem do array não é identidade:** o teste usa `name`/`serialNumber` e só depois o
  índice como fallback (`resolveOutputIndex`, caso `outputResolutionPrefersIdentityThenIndex`
  em `tst_window_protocol.cpp`: com `screen=1` e `outputName="eDP-1"` resolve para o índice 0).
  Na sessão real, `kscreen-doctor output.Virtual-0.position.1280,0
  output.Virtual-1.position.0,0` trocou as posições — `wayland-info` passou a mostrar
  `Virtual-0` em (1280,0) e `Virtual-1` em (0,0) — e o inventário continuou com os mesmos
  nomes e valores. O índice numérico não mudou nesta observação; a precedência do nome
  sobre o índice está provada pelo teste unitário e pela evidência real anterior de `move`
  por `outputName` (`p32-two-outputs-final-geometry.log`).
- **Sem promoção:** a sessão é rotulada `virtual`. Nada aqui promove `Weak`/`Probable`,
  matching por serial (serial vazio), escala mista ou dois monitores físicos.

## 5. Limpeza

`session_stop` desligou o MCP, a aplicação lançada foi terminada por PID (`kill -TERM 37567`),
e o KWin isolado e o `dbus-run-session` foram terminados por PID (`37404`, `37395`).
O `/tmp/opencode/p10-runtime` ficou sem socket; a sessão Wayland do utilizador
(`wayland-1`, KWin 1636/1657) não foi tocada.

## 6. Não verificado

Dois monitores físicos, `outputSerial` não vazio, escala mista, alteração da ordem
numérica dos ecrãs, desconexão/reconexão, restauro por perfil com **duas saídas físicas** e a
árvore AT-SPI da aplicação **nesta sessão (Task 5)**. O estado do backend foi verificado por
captura, não por AT-SPI. Nenhum destes casos é apresentado como suporte validado. O restauro
por perfil com duas saídas **virtuais** foi verificado depois, com rótulo `virtual`, nas
secções 7 e 8 (`docs/evidence/p10t6-two-output-restore-virtual.log`); continua `unverified`
com dois monitores físicos.

## 7. Fase 10, Task 6 — restauro multi-saída (rótulo: `virtual`)

Data: 2026-11-29, 17:54–18:06 UTC; HEAD `2fc8f92`; **nenhuma alteração de código**.
Compositor isolado `kwin_wayland --virtual --output-count 2` (PID 38561, barramento
`unix:path=/tmp/dbus-JHAZE7Nx2P,…`, socket absoluto
`/tmp/opencode/p10t6-runtime/p10t6-kwin`), `Virtual-0` a (0,0) e `Virtual-1` a (1280,0),
ambos 1280×800, escala 1. Aplicação real PID 39077, XDG dirs isolados em
`/tmp/opencode/p10t6-*`. A árvore AT-SPI só ficou disponível depois de iniciar
`at-spi2-registryd` no barramento isolado (PID 39046) e lançar a app com
`QT_ACCESSIBILITY=1`/`QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`; `enable_accessibility` do
`session_connect`, por si só, não chegou.

### 7.1 Captura e restauro (duas saídas)

- Contexto `P10'Teste'Duas'Saidas` criado pela interface. Konsole PID 39129, janela
  `{ea0b059d-…}`, ficou em (80,80) 740×560 em `Virtual-0`; Dolphin PID 39130, janela
  `{7942c5e0-…}`, ficou em (1360,180) 760×520 em `Virtual-1`. O `PushResult` bruto da
  captura confirma `outputName` por janela (`Virtual-0`/`Virtual-1`).
- Estado da app após **Capturar janelas**: `Disposição guardada: 3 janela(s) [backend:
  supported] Perfil guardado: Virtual-0.` Perfil
  `90e19ffa-2e1d-4364-bfbb-176ad9c1ca32`, `output_key=Virtual-0`, `output_serial=""`,
  1280×800, 100%, `is_default=1`, com três regras: Konsole (`Virtual-0`, x=80,y=80),
  Dolphin (`Virtual-1`, x=1360,y=180) e a própria aplicação (`Virtual-0`, x=100,y=26).
- Fechados **apenas** os PIDs 39129/39130 com `kill -TERM`; `window_geometry` mostrou só a
  janela da aplicação. Relançados: Konsole PID 39306 janela `{f651671f-…}` e Dolphin PID
  39307 janela `{f2e36c49-…}` (IDs/PIDs novos). Foram postos nas saídas **erradas**
  (Konsole x=1400 em `Virtual-1`, Dolphin x=200 em `Virtual-0`).
- **Restauro por selecção automática** (`Repor janelas`): `Disposição reposta: 3
  janela(s) [backend: supported]`; Konsole voltou a (80,80) em `Virtual-0` e Dolphin a
  (1360,180) em `Virtual-1`. Comando v2 bruto `fce9b6e1-…` com `outputName` por alvo.
- **Restauro explícito por ID** (`Restaurar este perfil` no editor, perfil acima): depois de
  voltar a trocar as posições, mesmo rótulo de sucesso e mesma geometria/saída; comando
  `2ba7e0b3-…`. Ambos os comandos de restauro carregam `outputName`/`outputSerial` de
  **cada regra**, não a identidade do perfil.
- **Ordem das saídas trocada** com `kscreen-doctor` (`Virtual-0` passou a (1280,0) e
  `Virtual-1` a (0,0)): `Repor janelas` voltou a ter sucesso; Konsole ficou em (1360,80)
  na região de `Virtual-0` e Dolphin em (80,180) na região de `Virtual-1` — prova de
  resolução por nome, não por índice. Comando `9c3b7a0a-…` manteve os `outputName`.
  As posições das saídas foram repostas no fim.

### 7.2 Negativos

| Caso | Como foi exercitado | Resultado observado |
|---|---|---|
| Selector em falta (live) | Dolphin PID 39307 fechado; Konsole posto em (1400,120) | Após 20 s: `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.dolphin (p10t6-data — dolphin) (Aplicação em falta: org.kde.dolphin)`. Konsole **não** se moveu — tudo-ou-nada. |
| Selector ambíguo (live) | Segundo Konsole PID 39741 com título idêntico | Após 20 s: `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.konsole (…) (Correspondência ambígua: …)`. Nenhuma janela se moveu. |
| Saída em falta (live) | `output_key` do perfil editado para `Virtual9` e guardado no SQLite isolado | `Falha ao repor janelas: nenhum perfil compatível ('Virtual-0': saída Virtual9 ausente)`; geometria inalterada. |
| Resolução incompatível (live) | `width=1000` no perfil | `… resolução/escala da saída Virtual-0 diferentes do perfil`; geometria inalterada. |
| Escala incompatível (live) | `scale_percent=125` no perfil | O mesmo motivo de resolução/escala; geometria inalterada. |
| Tempo esgotado (live) | os dois casos de selector acima | Falha explícita com o tempo e o selector em falta; nada movido. |
| Cancelamento explícito, regra com monitor ausente, `Weak`/`Probable`, ambiguidade estrutural | não exercitados na sessão | `unit-tested`: `cancelWhileWaitingClearsReasonAndProgress`, `cancelStopsSequence`, `reentrantRestoreDoesNotReportPreviousCancellation`, `ruleWithMissingMonitorRefusesRestore`, `weakAndProbableMatchesDoNotMoveWindows`, `weakAndProbableEdgesAreNeverPromoted`, `weakAndProbableAreNeverPromotedByUserRules`, `ambiguousMatchIsRejectedWithoutMovingWindows`. |

O perfil foi reposto aos valores originais (SQLite confirmado: `output_key=Virtual-0`,
1280×800, 100%, regras inalteradas) e um último `Repor janelas` voltou a ter sucesso com
as três janelas na geometria capturada.

### 7.3 Decisão sobre a identidade do perfil multi-saída

O defecto suspeito **reproduziu-se apenas na atribuição**: a captura gravou o perfil com a
identidade da primeira regra (`Virtual-0`) apesar de conter regras das duas saídas.
**Não impediu o restauro correcto**: os restauros automático e por ID moveram as janelas
para as saídas nomeadas correctas, incluindo após a troca de ordem, e os comandos v2
brutos usam a identidade de cada regra. Pela decisão 5 do desenho, **nenhum código foi
alterado** e não foi acrescentado teste de regressivo. Limitação remanescente: com uma
saída ausente ou resolução por saída diferente, a compatibilidade falha fechada com base
na identidade do perfil; isso não foi observado como falha de restauro nesta sessão e
dois monitores físicos/escala mista continuam `unverified`.

Artefactos: `p10t6-two-output-restore-virtual.log` (D-Bus bruto, PIDs, perfil),
`p10t6-virtual-baseline.png`, `p10t6-virtual-captured.png`,
`p10t6-virtual-after-close.png`, `p10t6-virtual-relaunched-wrong.png`,
`p10t6-virtual-after-restore-by-id.png`, `p10t6-virtual-after-order-swap.png`,
`p10t6-virtual-final-auto-restore.png`. Limpeza: `session_stop`, PIDs das aplicações
lançadas terminados por PID, `at-spi2-registryd` isolado e KWin isolado terminados,
socket removido; a sessão Wayland do utilizador não foi tocada. Nada aqui é
`actual compositor verification`: o rótulo é **`virtual`**.

## 8. Fix round 1 — observação bruta após cada restauro e negativos (2026-11-29, `virtual`)

Sessão isolada repetida (`p10t6r2-*`: KWin PID 40667, bus
`unix:path=/tmp/dbus-c07CTlwIbR,…`, socket `/tmp/opencode/p10t6r2-runtime/p10t6r2-kwin`,
`Virtual-0` (0,0) e `Virtual-1` (1280,0), 1280×800, escala 1). Todos os comandos e saídas
brutas — `window_geometry`, AT-SPI, SQLite e `dbus-monitor` — estão no fim de
`docs/evidence/p10t6-two-output-restore-virtual.log`; captura final:
`p10t6r2-final-virtual.png`. Baseline `window_geometry({})` = `windows: []`.

- Perfil `2959b2e5-834c-4d40-8f21-f3b31a9689dc` (`output_key=Virtual-0`, regras Konsole
  `Virtual-0` (80,80), Dolphin `Virtual-1` (1360,180), aplicação `Virtual-0` (100,26)).
- **Restauro automático:** comando v2 `7c7a86d1-…`; AT-SPI
  `Disposição reposta: 3 janela(s) [backend: supported]`; `window_geometry` devolveu
  Konsole `{208b701b-…}` (80,80) 740×560 e Dolphin `{7581b9a2-…}` (1360,180) 760×520.
  A seguir, um `capture` bruto (`a348009e-…`) confirmou os **mesmos** IDs, PIDs 40995/40996,
  x/y/w/h e `outputName` `Virtual-0`/`Virtual-1`.
- **Restauro por ID** (`Restaurar este perfil`): comando `d5f133db-…`; mesmo rótulo e
  geometria; `capture` bruto `44d507df-…` voltou a mostrar IDs/PIDs/geom/outputName.
- **Ordem trocada** (`kscreen-doctor`): comando `7321ac85-…`; Konsole (1360,80) em
  `Virtual-0`, Dolphin (80,180) em `Virtual-1`; `capture` bruto `e22a6e4f-…` confirmou
  `outputName` por regra. Isto é verificação positiva de identidade, **não** uma falha.
- **Negativos com texto exacto capturado:** selector em falta (Dolphin 40996 terminado)
  `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.dolphin
  (p10t6r2-data — dolphin) (Aplicação em falta: org.kde.dolphin)`; ambiguidade (dois
  Konsoles novos, sem ID legado) `… (Correspondência ambígua: org.kde.konsole
  (phase10-integration : fish — konsole))`; `output_key=Virtual9` → `nenhum perfil
  compatível ('Virtual-0': saída Virtual9 ausente)`; `width=1000` e `scale_percent=125`
  → `nenhum perfil compatível ('Virtual-0': resolução/escala da saída Virtual-0 diferentes
  do perfil)`. Em todos, a geometria observada antes/depois é idêntica e nenhum comando
  `restore` novo foi emitido. A ambiguidade **não** se reproduziu enquanto o ID legado do
  Konsole original estava presente (o restauro correu); por isso foram lançados dois
  Konsoles novos para o exercitar.
- **Limitação do negativo de saída em falta:** editar `output_key` mexe na identidade a
  nível de **perfil**, não nas identidades `outputName` das **regras**. Esse caso não
  exerce o defecto suspeito em `activation_service.cpp` e **não** é usado para justificar
  a decisão de não alterar código: essa decisão assenta nos restauros com sucesso
  (incluindo a troca de ordem) e nos comandos v2 com `outputName` por regra.
- **Reconciliação:** os `windowAdded` com x=270/x=260 são as posições iniciais dadas pelo
  KWin ao relançar; as posições trocadas (x=1400/x=200) foram `window_set_geometry`
  explícitos posteriores, ambos com `observed` registado. No log antigo, o `x=45`/`x=8`
  era artefacto de uma edição temporária do perfil durante os negativos, não a geometria
  capturada; nesta repetição as regras ficaram sempre em x=80/1360/100 (verificadas no
  SQLite após cada edição). O ID extra no log antigo era o segundo Konsole da ambiguidade
  (e/ou o Dolphin relançado); nesta repetição todos os IDs/PIDs estão mapeados no log.
- Cancelamento explícito, `Weak`/`Probable` e monitor ausente numa regra continuam apenas
  `unit-tested`. Grau de evidência desta secção: **`virtual`**, nunca `actual compositor
  verification`; dois monitores físicos e escala mista permanecem `unverified`.
