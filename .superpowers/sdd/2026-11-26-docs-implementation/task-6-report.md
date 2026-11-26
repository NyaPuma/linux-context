# Task 6 — Relatório de implementação (Backend KWin / Plasma Wayland)

Data: 2026-11-26. Branch `feature/docs-implementation`, HEAD initial `5a2b432`.

## 1. O que foi feito

- Port `WindowManagerBackend` no domínio, sem tipos KWin/QtDBus: `backendId()`, `capabilities()`,
  `listWindows`, `captureLayout`, `restoreLayout`; resultados tipados (`CapabilityStatus`,
  `BackendResult`, `WindowInfo`) e operações assíncronas com callback.
- Protocolo versionado `org.linuxcontext.kwin.v1` (`src/infrastructure/window_protocol.h/.cpp`):
  comandos `list`, `capture`, `restore`, `move`, `switchDesktop`; serialização/deserialização
  validada (nome, versão, ID, limites de tamanho, geometria, estados); `timeout` mapeado para
  `Failed`; janelas ausentes/não movíveis nunca viram sucesso.
- Backend `KWinWindowBackend`: detecção de sessão Plasma Wayland, serviço `org.kde.KWin`, versão
  via `supportInformation()`, instalação do script por utilizador, registo do agente D-Bus de
  sessão, carga do script via `org.kde.kwin.Scripting`, e execução dos comandos com timeout de 3 s.
- Script KWin 6 em `src/infrastructure/kwin/script/` (`metadata.json`, `contents/code/main.js`),
  incorporado por `qrc`; usa apenas `callDBus` e a API documentada, sem comandos externos.
- Documentação: `docs/capability-matrix.md`, `docs/decisions/ADR-0004-window-backend.md`,
  actualizações de `docs/PLATFORM_SUPPORT.md` e `docs/ROADMAP.md` (Fase 3).
- CMake: `Qt6::DBus` (módulo já instalado com o Qt 6.12, sem nova dependência externa), novos
  fontes, recurso qrc e target de teste `window-protocol`.

## 2. RED — testes antes da implementação

Escrevi `tests/tst_window_protocol.cpp` e o target CMake antes de criar os headers/implementação.

Comando:

```sh
cmake --preset dev && cmake --build --preset dev --target tst_window_protocol
```

Saída relevante (falha de configuração, esperada):

```
CMake Error at tests/CMakeLists.txt:139 (add_executable):
  Cannot find source file:

    ../src/infrastructure/window_protocol.cpp

-- Generating done (0.2s)
CMake Generate step failed.  Build files cannot be regenerated correctly.
ninja: error: rebuilding 'build.ninja': subcommand failed
```

Ou seja, os testes não podiam compilar sequer contra a implementação inexistente.

## 3. GREEN — implementação e verificação

Comandos:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
clang-format -i <ficheiros C++ alterados>
cmake --build --preset dev && ctest --preset dev --output-on-failure
```

Saída final:

```
[6/7] Linking CXX executable bin/tst_window_protocol
[7/7] Linking CXX executable bin/linux-context

100% tests passed out of 7
Total Test time (real) = 0.27 sec
```

Teste novo (`7/7 window-protocol`): 8 casos — round trip de comandos, round trip de resultados,
rejeição de versão, janela desaparecida nunca é sucesso, capacidade ausente → `Unsupported`,
timeout → `Failed`, payloads malformados rejeitados, instalação do script sem root. Mais um caso
`liveSessionProbe`, saltado por omissão e activado só com `LINUXCONTEXT_LIVE_KWIN=1`.
`qmllint` continua indisponível (documentado); nenhum ficheiro QML foi alterado.

`clang-tidy`/`clazy` não foram corridos sobre os novos ficheiros nesta task (o projecto não os
invoca nos comandos de preset); o build usa `-Wall -Wextra` do KDECompilerSettings sem avisos.

## 4. Evidência em sessão Wayland real

Ambiente: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`.
Versão real confirmada com D-Bus:

```
$ busctl --user call org.kde.KWin /KWin org.kde.KWin supportInformation | grep -i 'KWin version'
KWin version: 6.8.3
Qt Version: 6.12.1
Operation Mode: Wayland
```

### 4.1 Descoberta da API

```
$ busctl --user introspect org.kde.KWin /Scripting | grep -E 'loadScript|start|unloadScript|isScriptLoaded'
.isScriptLoaded       method    s         b
.loadScript           method    s         i
.loadScript           method    ss        i
.start                method    -         -
.unloadScript         method    s         b
```

Sondas controladas em `/tmp/opencode/kwin-probe*` (carregadas e descarregadas) confirmaram:
`typeof QTimer === "function"`, `callDBus` disponível, `Qt` indefinido, `new QTimer()` devolve
`KWin::ScriptTimer` com propriedade `interval` (não `setInterval`), e atribuir um objecto
`{x,y,width,height}` a `window.frameGeometry` funciona. Essas sondas revelaram também que
painéis Plasmashell têm `moveable=false, resizeable=false`.

### 4.2 Agente e script em execução

Com o probe a correr (`LINUXCONTEXT_LIVE_HOLD_MS=7000`):

```
$ busctl --user status org.linuxcontext.Agent
PID=16817
UID=1000
...

$ busctl --user introspect org.linuxcontext.Agent /linuxcontext
org.linuxcontext.Agent1             interface -         -            -
.NextCommand                        method    -         s            -
.PushResult                         method    ss        -            -
.PushState                          method    ss        -            -
```

`busctl --user call ... NextCommand` devolveu `s ""` (sem comandos pendentes). O script foi
carregado por `org.kde.kwin.Scripting.loadScript` com o caminho de
`~/.local/share/kwin/scripts/linux-context/contents/code/main.js`, sem root.

### 4.3 Resultados do probe real

Comando:

```sh
QT_QPA_PLATFORM=offscreen LINUXCONTEXT_LIVE_KWIN=1 LINUXCONTEXT_LIVE_MOVE=1 \
  ./build/dev/bin/tst_window_protocol liveSessionProbe
```

Saída:

```
PASS   : WindowProtocolTest::liveSessionProbe()
QINFO  : live KWin initialize: 0 ""
QINFO  : live KWin windows: 0 2 "ok"
QINFO  : window "{831cd797-...a15}" "org.kde.dolphin" "linux-context-starter — Dolphin" QRect(580,188 760x658) desktop 0 screen 0
QINFO  : window "{69e753b7-...81}" "ai.opencode.desktop" "verifica todos os .md ... · OpenCode" QRect(0,0 1920x1034) desktop 0 screen 0
QINFO  : live KWin restore(missing): 4 "some windows were not applied; janela desaparecida: {linux-context-no-such-window}"
QINFO  : live KWin move (same geometry): 0 "ok"
QINFO  : live KWin switchDesktop(0, current screen): 0 "ok"
Totals: 3 passed, 0 failed, 0 skipped, 0 blacklisted, 3573ms
```

`0` = `Supported`, `4` = `Failed`. O `move` usou a geometria actual (sem alteração visível) para
provar o caminho de comando/resultado sem perturbar o utilizador. Depois do probe, o script foi
descarregado (`unloadScript` → `(true,)`) e `busctl --user list` não mostra `org.linuxcontext.Agent`.

Falha intermediária honesta: na primeira execução o polling não arrancou porque usei
`timer.setInterval(...)`, que não existe no `KWin::ScriptTimer` (`TypeError: Property 'setInterval'
... is not a function`). O `list` devolveu `timeout` (`Failed`), não sucesso. Corrigido para
`timer.interval = POLL_MS` e o agente passou a ser registado antes do script iniciar.

### 4.4 Aplicação gráfica

```sh
timeout 6s ./build/dev/bin/linux-context > /tmp/opencode/task6-app.log 2>&1   # exit=124 (timeout)
```

Sem erros no log. Tentativa de captura com `grim` falhou:
`compositor doesn't support the screen capture protocol` — limitação do ambiente, não da app;
logo não há screenshot anexado. A UI não foi alterada e ainda não expõe o backend (Fase 3 é
backend/protocolo).

## 5. Ficheiros

Novos:
- `src/domain/ports/window_manager_backend.h`
- `src/infrastructure/window_protocol.h/.cpp`
- `src/infrastructure/kwin/kwin_window_backend.h/.cpp`
- `src/infrastructure/kwin/kwin_script.qrc`
- `src/infrastructure/kwin/script/metadata.json`
- `src/infrastructure/kwin/script/contents/code/main.js`
- `tests/tst_window_protocol.cpp`
- `docs/capability-matrix.md`
- `docs/decisions/ADR-0004-window-backend.md`
- `.superpowers/sdd/2026-11-26-docs-implementation/task-6-report.md`

Modificados: `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`,
`docs/PLATFORM_SUPPORT.md`, `docs/ROADMAP.md`.

## 6. Auto-revisão

- Verifiquei todos os chamadores do novo port: só o backend e o teste; o core existente não foi
  tocado. Nenhuma regra de negócio foi para QML.
- `QT_NO_KEYWORDS`: usei `Q_SIGNALS`/`Q_SLOTS` no adaptador e `private Q_SLOTS:` no teste.
- Trust boundary: o agente valida que `id` do D-Bus corresponde ao JSON; o protocolo valida nome,
  versão, limites e tipos; o script valida comando/versão e não executa nada externo.
- Async/timeouts: D-Bus (`asyncCall` com watcher + timer) e pedidos (`WindowProtocolSession`, 3 s).
- Sem root: instalação em `$XDG_DATA_HOME`; sem telemetria/rede; D-Bus apenas de sessão.
- O estado de janelas ausentes/não movíveis é `Failed`, com IDs na mensagem — nunca sucesso fingido.
- Removi artefacto `CMakeFiles/` criado por uma sonda `cmake --find-package` antes de commitar.

## 7. Preocupações / não feito

- Adicionei `Qt6::DBus` ao `find_package`: é um módulo do Qt 6 já instalado, mas é tecnicamente
  uma nova dependência de build. Foi necessário para o agente D-Bus; não há pacote novo.
- `MoveWindowBetweenDesktops` e o mapeamento multi-desktop/multi-monitor não foram exercitados: a
  sessão tem 1 desktop e 1 ecrã. Índices de desktop/ecrã são posicionais e podem mudar.
- Não testei GTK, XWayland e diálogos transitórios; não afirmo compatibilidade nesses casos.
- Mudanças de escala/topologia entre captura e restauro não são reconciliadas (documentado).
- O script permanece carregado se o agente morrer abruptamente; apenas faz polling sem efeito.
- Não há UI para capturar/restaurar layouts nesta fase; o backend é usado por testes/probe.
- Não corri `qmllint` (indisponível) nem `clang-tidy`/`clazy` específicos para os novos ficheiros.

---

# Round 1 — correções da revisão

Data: 2026-11-26. Branch `feature/docs-implementation`, base `e013adc`.

## Achados corrigidos

1. **Comandos de saída validados (MEDIUM).** `WindowProtocolSession::execute()` agora passa todo
   o comando por `WindowProtocol::commandFromJson(toJson(command))` antes de o colocar na fila;
   um comando inválido (ex.: `WindowRule` com largura/altura 0, >256 alvos, ID inválido) devolve
   `Failed` imediato e nunca chega ao script. `main.js` exige `payload.targets` como array (máx.
   256), `windowId` não vazio, coordenadas/largura/altura finitas e positivas e índices de
   desktop/ecrã dentro do intervalo; valores de `payload` inválidos produzem `failed` explícito.
   Os testes cobrem a validação de saída e as formas de alvo que o script assume (via validador
   C++, conforme pedido).
2. **Janelas tardias (MEDIUM).** `handleMessage()` reenvia o comando original até 3 vezes, com
   150 ms entre tentativas (`QTimer::singleShot` com o sessão como contexto), apenas quando o
   resultado é `Failed` com `missingWindows` e o comando é `restore`/`move`. Cada tentativa é
   registada com `qInfo()` (progresso); se as janelas nunca aparecerem, o resultado final é
   `Failed` com os IDs e o número de tentativas. O timeout original de 3 s continua a valer e
   nada bloqueia a thread da interface.
3. **Desktop/ecrã capturados (MEDIUM).** `WindowRule` passa a ter `desktop`/`screen` opcionais
   (`-1`), persistidos tanto no JSON de exportação (`workspace_serializer.cpp`) como na base
   local (`workspace_repository.cpp`). A validação estrita usa `knownKeysOnly` + `hasKeys`, pelo
   que exports antigos (sem as duas chaves) continuam válidos e um valor < -1 é recusado.
   `restoreLayout()` mapeia esses valores por janela para `WindowTarget`; o script aplica
   `window.desktops = [workspace.desktops[i]]` e `workspace.sendClientToScreen(...)` por janela
   (o `setCurrentDesktopForScreen` continua a ser usado por `switchDesktop`, sem alterar o ecrã
   de todas as janelas).
5. **Instalação via symlink (LOW).** `copyResource()` verifica `QFileInfo::isSymLink()` no alvo
   e recusa a escrita com erro `alvo é uma ligação simbólica: ...`, sem apagar o ficheiro
   apontado.
6. **Evidência documental.** A linha do log passou a `live KWin windows: 0 2 "ok"` (0=`Supported`,
   2 janelas), coerente com a matriz de capacidades. A matriz documenta também validação de
   saída, retry, persistência de desktop/ecrã e recusa de symlinks.

Não alterados (adiados pelo revisor): #4 capacidades declaradas sem verificação individual e
#7 limites de tamanho do payload D-Bus.

## Testes e comandos

Novos casos: `outgoingCommandsAreValidated`, `jsTargetShapesAreRejected`,
`lateWindowIsRetriedThenApplied`, `lateWindowRetryExhaustionFails`,
`scriptInstallRefusesSymlink` (`tst_window_protocol.cpp`) e
`windowRulePlacementRoundTrips` (`tst_workspace_serializer.cpp`). Além disso,
`commandRoundTrip` verifica `desktop`/`screen` por alvo.

```sh
cmake --build --preset dev
ctest --preset dev --output-on-failure
git clang-format --diff HEAD -- <ficheiros C++ alterados>   # sem alterações pendentes
node --check src/infrastructure/kwin/script/contents/code/main.js
```

Resultado: build sem erros; `100% tests passed out of 7` (window-protocol: 13 passados, 1
`liveSessionProbe` saltado; workspace-serializer: 10 passados); `clang-format` não encontrou
alterações a aplicar; sintaxe JS válida. Nenhuma dependência nova.

## Preocupações restantes

- O progresso do retry é visível no log do KWin (`qInfo`), não na UI: a aplicação ainda não tem
  interface para esta fase e `PushState` não tem consumidor (encaminhá-lo para `handleMessage`
  terminaria o pedido antes da hora).
- O probe ao vivo não foi repetido nesta ronda; a correção da evidência é apenas a linha do log
  que estava invertida. Os testes de retry usam o protocolo em memória, não um KWin real.
- Índices de desktop/ecrã continuam posicionais: uma mudança de topologia entre captura e
  restauro pode reaplicar o índice a outro ecrã (limitação já documentada).
