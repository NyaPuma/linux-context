# Fase 3.2 — sessão KWin virtual com dois ecrãs (evidência real)

Data: 2026-11-27. Compositor: KWin 6.8.3, Qt 6.12.1, Plasma Wayland.

## Como a sessão foi obtida

O MCP `kwin-mcp` instalado neste ambiente **não expõe** `output_count` em
`session_start` (ver assinatura real do tool). Uma chamada
`session_start({output_count: 2, isolate_home: true})` foi aceite mas o parâmetro
foi silenciosamente ignorado: `wayland_info(filter="wl_output")` devolveu apenas
**um** global e a captura reportou `origin (0,0); size 1920x1080`.

Para obter dois ecrãs reais foi iniciado um KWin isolado fora do MCP com:

```text
kwin_wayland --virtual --no-lockscreen --output-count 2 --width 1280 --height 800 --socket lc-2out
```

num `dbus-run-session` próprio, e ligado ao MCP com
`session_connect({dbus_address: ..., wayland_display: "/tmp/opencode/kwin2out/runtime/lc-2out"})`.
Isto é KWin **real**, mas os ecrãs são **virtuais** — não são dois monitores físicos.

## Observação do compositor (real, não simulada)

`wayland-info -i wl_output` dentro da sessão:

```text
interface: 'wl_output', version: 4, name: 64
	name: Virtual-0
	description: Virtual-0
	x: 0, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
interface: 'wl_output', version: 4, name: 65
	name: Virtual-1
	description: Virtual-1
	x: 1280, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
```

MCP `screenshot`: `Coordinate space: logical; origin (0, 0); size 2560x800;
backend screenshot2; coverage full`.

Script KWin de observação temporário (`linux-context-output-probe`, apenas
`console.log`, sem operações de janela) carregado com
`org.kde.kwin.Scripting.loadScript` + `start`; saída real em `journalctl --user`:

```text
kwin_wayland[40899]: LCOUTPUTPROBE count=2 :: index=0 name=Virtual-0 serial= geometry=0,0 1280x800 || index=1 name=Virtual-1 serial= geometry=1280,0 1280x800
```

Conclusões: `workspace.screens.length === 2`; `output.name` é `Virtual-0`/`Virtual-1`;
`output.serialNumber` está **vazio** no backend virtual (a API existe, mas o valor
não é preenchido); a geometria por ecrã é contígua em X, sem escala mista.

## Aplicação dentro da mesma sessão

`launch_app` com `XDG_CURRENT_DESKTOP=KDE` e `XDG_SESSION_TYPE=wayland` (PID 41003):

- `org.linuxcontext.Agent` e `org.linuxcontext.App` registados no barramento da sessão;
- `org.kde.kwin.Scripting.isScriptLoaded` devolveu `true` para
  `$XDG_DATA_HOME/kwin/scripts/linux-context/contents/code/main.js`;
- captura `p32-two-outputs-backend-ready.png` mostra
  «Capacidades do compositor: Backend kwin-wayland pronto».

Isto valida o arranque e o carregamento do backend **numa sessão KWin real de dois
ecrãs virtuais**. Não prova ainda restauro por identidade de monitor, escala mista,
reordenação de ecrãs ou desconexão física.

## Comandos no script v2 real (fonte de comandos simulada)

Para exercitar o **script KWin v2 real** sem a aplicação, o agente D-Bus foi
substituído por um cliente Python (`p32-two-outputs-mock-agent.py`) que apenas
encaminha comandos e imprime `PushResult`. O compositor, o script e as janelas
são reais. Duas janelas Konsole foram colocadas uma em cada ecrã:
`p32-two-outputs-windows-both.png`.

`list` (resultado integral em `p32-two-outputs-script-results.log`) devolveu:

```text
id={fb5e78ab…} x=1400,y=100 700x500 screen=1 outputName=Virtual-1 outputSerial=""
id={d91bf033…} x=100,y=100 700x500  screen=0 outputName=Virtual-0 outputSerial=""
```

`move` com `outputName="Virtual-DOES-NOT-EXIST"` devolveu
`status=unavailable`, `unavailableMonitors=["Virtual-DOES-NOT-EXIST"]`, sem
mover janelas — mesmo comportamento já coberto por testes unitários, aqui
observado no compositor.

`move` com `outputName="Virtual-0"` e coordenadas `x=1400,y=100` — dentro de
Virtual-1 — devolveu `status=ok`; o `window_geometry` real confirmou a janela
em `(120,100 640x420)` no ecrã 0, e o `list` final do script reportou
`screen=0, outputName="Virtual-0"`. O nome, não as coordenadas, decidiu o ecrã.
O campo `serialNumber` está vazio nos dois ecrãs virtuais, pelo que a resolução
por **serial** não pôde ser verificada nesta sessão (permanece coberta apenas
por testes unitários). Replay com timestamps, screen geometry e saída integral
do `window_geometry`: `p32-two-outputs-final-geometry.log`.

Reordenação **espacial** exercitada na mesma sessão isolada, sem alterações ao
sistema: `kscreen-doctor output.Virtual-0.position.1280,0
output.Virtual-1.position.0,0` trocou as posições (`wayland-info` passou a
mostrar `Virtual-0` em (1280,0) e `Virtual-1` em (0,0); o script de observação
também confirmou as geometrias). Um novo `move` por nome com coordenadas dentro
do outro ecrã continuou a respeitar `outputName="Virtual-0"`. O índice numérico
`screen` não trocou, pelo que a alteração da ordem dos índices continua por
verificar. Os comandos tentados sem sucesso e as suas mensagens exactas estão
no mesmo log.

Não foi exercitado: alteração da ordem numérica dos ecrãs, escala mista,
desconexão/reconexão, restauro completo pela aplicação a partir de um layout
com identidade de ecrã, e monitores físicos.
