# Task 5 report — validação multi-monitor com KWin virtual

Data: 2026-11-27. Branch `phase32-real-validation`, HEAD inicial `348e9c8`.

## O que foi feito

### 1. Descoberta da ferramenta

A assinatura real de `kwin-mcp.session_start` neste ambiente não tem `output_count`
(nem `home`/`retention`; esses nomes só existem na documentação do skill, desactualizada).
Uma chamada `session_start({output_count: 2, isolate_home: true})` foi **aceite mas o
parâmetro ignorado**: `wayland_info(filter="wl_output")` devolveu 1 global e a captura
reportou `origin (0,0); size 1920x1080`. Sessão iniciada e terminada com `session_stop`.

Nessa sessão de 1 ecrã, a aplicação (`build/dev/bin/linux-context`) foi lançada com
`XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`: registou `org.linuxcontext.Agent`,
o script v2 foi instalado em `$XDG_DATA_HOME` com `isScriptLoaded=true` e a interface
mostrou «Backend kwin-wayland pronto». Evidência: `docs/evidence/p32-virtual-1out-backend-ready.png`.

### 2. Sessão KWin real com dois ecrãs virtuais

Como o MCP não consegue criar dois ecrãs, foi iniciado um KWin isolado fora do MCP:

```text
dbus-run-session + kwin_wayland --virtual --no-lockscreen --output-count 2 \
  --width 1280 --height 800 --socket lc-2out
```

e ligado ao MCP com `session_connect({dbus_address, wayland_display: "/tmp/opencode/kwin2out/runtime/lc-2out"})`.
`session_stop` foi chamado no fim; o KWin isolado e o script observador temporário foram removidos.

Observações reais:

- `wayland-info`: `Virtual-0` a (0,0) e `Virtual-1` a (1280,0), 1280x800, escala 1;
  MCP `screenshot`: workspace 2560x800, cobertura completa.
- Script KWin temporário (só `console.log`, sem operações de janela, descarregado no fim)
  leu `workspace.screens`: `count=2`, `name=Virtual-0|Virtual-1`,
  `geometry=0,0 1280x800 | 1280,0 1280x800`, **`serialNumber` vazio** nos dois.
- Aplicação na mesma sessão: `org.linuxcontext.Agent` registado, `isScriptLoaded=true`,
  «Backend kwin-wayland pronto» (`p32-two-outputs-backend-ready.png`).
- Com o **script v2 real** e apenas a fonte de comandos substituída por um cliente Python
  (`p32-two-outputs-mock-agent.py`): duas janelas Konsole reais, uma por ecrã; `list` devolveu
  `screen=0/outputName=Virtual-0` e `screen=1/outputName=Virtual-1` com geometrias correctas;
  `move` com `outputName="Virtual-DOES-NOT-EXIST"` devolveu `unavailable` com
  `unavailableMonitors=["Virtual-DOES-NOT-EXIST"]` e sem mover janelas; `move` com
  `outputName="Virtual-0"` devolveu `ok` e `window_geometry` confirmou a janela em
  `(120,100 640x420)` no ecrã 0 no replay da secção de correcções (com coordenadas
   a apontarem para o outro ecrã). Logs integrais em `p32-two-outputs-script-results.log`
   e `p32-two-outputs-final-geometry.log`.

Toda a evidência em `docs/evidence/`; screenshots com windows nos dois ecrãs e após o
move por nome também guardados.

## Documentação

- `docs/capability-matrix.md`: estado actualizado, linha `IdentifyDisplays` reescrita,
  limitação de «sem validação em dois ecrãs» corrigida e nova tabela com quatro graus de
  evidência (unitário, simulação JS, KWin virtual real, monitor físico).
- `docs/PLATFORM_SUPPORT.md`: parágrafo de multi-monitor com o que é e o que não é provado.
- `docs/TESTING.md`: item de dois ecrãs dividido (virtual real ✓ / físico ✗) e nova secção
  com o procedimento, comandos, resultados e limites.

## Limites / preocupações

- **Não há dois monitores físicos.** KWin real, ecrãs virtuais. Nada foi escrito no sentido
  contrário.
- `output.serialNumber` está vazio no backend virtual; matching por serial continua sem
  evidência de execução (só testes unitários). Não é uma falha do código — é o valor que o
  compositor fornece.
- Não exercitados: escala mista, reordenação/desconexão de ecrã, restauro completo pela
  aplicação a partir de um layout multi-ecrã, janelas GTK/XWayland.
- O comando via agente Python simula apenas a **origem dos comandos**; o compositor, o script
  KWin, as janelas e as geometrias são reais. Isto está identificado na documentação.
- Nenhum comando de build/teste de C++ foi alterado nesta task (só documentação e evidência).

## Correcções da revisão (round 1) — 2026-11-27 16:27–16:33 UTC

Replay integral da sessão KWin virtual com dois ecrãs: novo `dbus-run-session`
com `kwin_wayland --virtual --no-lockscreen --output-count 2 --width 1280 --height 800
--socket lc-2out`, ligado por `session_connect`, script v2 real carregado com
`loadScript`/`start` (`isScriptLoaded=true`) e duas janelas Konsole reais, uma
por ecrã. `session_stop` chamado no fim; o KWin isolado foi terminado e os
scripts temporários descarregados (a sessão live do utilizador não foi tocada).

1. **MEDIUM — geometria sem evidência (corrigida).** Foi guardada a saída
   integral do `window_geometry` do MCP logo após o `move` por nome, com
   timestamps, comandos SENT/RESULT e a geometria dos dois ecrãs
   (`wayland-info -i wl_output`): `docs/evidence/p32-two-outputs-final-geometry.log`.
   Valor real observado: janela `{89c56561…}` em `(120,100 640x420)` no ecrã 0,
   e `list-final` do script v2 com `screen:0, outputName:"Virtual-0"`. O valor
   antigo `(300,150 640x420)` foi substituído em `docs/TESTING.md`,
   `docs/evidence/p32-two-output-kwin-virtual.md` e neste relatório.

2. **MEDIUM — ordem dos ecrãs (verificada em parte, com evidência).** Tentativas
   registadas no log: `kwin_wayland --help` não expõe posição por ecrã; a
   introspecção de `org.kde.KWin /KWin` não tem método de reordenação;
   `qdbus6 org.kde.KScreen /KScreen org.kde.KScreen` devolveu
   `Service 'org.kde.KScreen' does not exist.`; dois scripts KWin temporários
   falharam com `Cannot assign to read-only property "geometry"` e
   `Cannot assign to read-only property "screenOrder"`. O comando seguro
   `kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`
   (exit 0, sem root nem alterações globais) **conseguiu** trocar as posições:
   `wayland-info` passou a mostrar `Virtual-0` em (1280,0) e `Virtual-1` em
   (0,0), confirmado por `workspace.screens`/`screenOrder` no compositor. Um
   novo `move` por nome com coordenadas dentro do outro ecrã continuou a
   respeitar `outputName="Virtual-0"` (`window_geometry`: `(1380,100 640x420)`).
   A ordem **numérica** (`screen`) não trocou — essa parte permanece marcada
   como não verificada; nenhum sucesso foi afirmado sem evidência.

3. **LOW — ficheiro órfão (corrigido).** Removido
   `docs/evidence/p32-two-outputs-empty-desk.png` (não referenciado em
   documento nenhum).

4. **LOW — texto desactualizado (corrigido).** `docs/TESTING.md`: o «Não
   exercitado em sessão real» passou a «Não exercitado em sessão live com
   monitor físico», alinhado com os quatro graus de evidência.

5. **LOW — teste positivo não discriminante (corrigido).** O replay enviou
   `x=1400,y=100` (dentro de Virtual-1) com `outputName="Virtual-0"`; a janela
   acabou em x=120, no ecrã 0. O teste negativo com
   `outputName="Virtual-DOES-NOT-EXIST"` foi mantido e voltou a devolver
   `unavailable` com `unavailableMonitors=["Virtual-DOES-NOT-EXIST"]`.
   `docs/evidence/p32-two-outputs-mock-agent.py` passou a ler o ID da janela
   de `LC_WINDOW_ID` e a incluir um `list` final, para o replay ser auditável.

Documentação actualizada: `docs/TESTING.md`,
`docs/evidence/p32-two-output-kwin-virtual.md`, `docs/capability-matrix.md`,
`docs/PLATFORM_SUPPORT.md`. Não houve alteração a C++/QML, pelo que não foram
necessários build/ctest/clang-format/qmllint nesta ronda.

Preocupações restantes: dois monitores físicos, escala mista, ordem numérica
dos ecrãs, desconexão/reconexão, `outputSerial` não vazio e restauro completo
pela aplicação com layout multi-ecrã continuam sem evidência de execução.
