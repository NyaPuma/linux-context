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

O binário do teste CTest `build/dev/bin/tst_window_protocol.cpp` foi executado dentro do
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
numérica dos ecrãs, desconexão/reconexão, restauro por perfil com duas saídas e a árvore
AT-SPI da aplicação nesta sessão. O estado do backend foi verificado por captura, não por
AT-SPI. Nenhum destes casos é apresentado como suporte validado.
