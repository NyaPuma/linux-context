# Task 2 — Instância única e Raise (relatório)

## Estado
Concluído. Commit: `feat: single-instance policy with raise`.

## O que foi feito
- `src/application/instance_controller.h/.cpp`: `InstanceController` com `tryAcquire()`,
  `requestRaise()` e sinal `raiseRequested()`. Serve `org.linuxcontext.App`,
  `/linuxcontext/app`, interface `org.linuxcontext.App1`, método `Raise()` via
  `QDBusAbstractAdaptor`. O destrutor desregista objecto e serviço.
- `src/main.cpp`: guard instalado antes de qualquer inicialização do backend; segunda
  instância chama `Raise()`, imprime nada e sai com código 0 sem registar
  `org.linuxcontext.Agent`. No shutdown: `windowBackend.shutdown()` (desregista Agente)
  e `unloadKWinScript()` com argumento exacto `linux-context`.
- `src/qml/Main.qml`: `Connections` liga `raiseRequested` a `root.requestActivate()`
  (apresentação apenas).
- CMake: novas fontes ligadas ao alvo `linux-context` e novo alvo/teste
  `instance-controller`.

## TDD
1. `tests/tst_instance_controller.cpp` escrito primeiro com nome de serviço único por
   teste (`org.linuxcontext.test.App.test<uuid>`): primeira adquire, segunda detecta,
   chama `Raise()` e a primeira recebe o sinal; após a primeira libertar, nova
   instância adquire.
2. Build falhou antes da implementação (ficheiro de origem inexistente) — falha
   observada.
3. Implementação e ligação CMake; build e ctest passaram.
4. Corrigido nome D-Bus inválido intermitente: UUID podia começar por dígito; passou
   a ter prefixo alfabético. 15 execuções consecutivas do teste passaram.

## Verificação
- `cmake --build --preset dev`: OK.
- `ctest --preset dev --output-on-failure`: **15/15** (base 14/14 + 1 novo).
- `clang-format` aplicado aos ficheiros C++ alterados; `git diff --check` limpo.
- `/usr/lib/qt6/bin/qmllint src/qml/Main.qml`: saída 0 (apenas avisos
  preexistentes de `unqualified access`).
- Sessão KDE Plasma Wayland real (KWin MCP ligado ao live session):
  - `busctl --user introspect org.linuxcontext.App /linuxcontext/app` mostra
    `org.linuxcontext.App1.Raise`.
  - Primeira instância registou `org.linuxcontext.App` e `org.linuxcontext.Agent`
    com o mesmo PID.
  - Segunda instância: `exit=0`, log vazio (sem «Backend indisponível»), donos dos
    serviços inalterados — nenhum `org.linuxcontext.Agent` novo.
  - `Raise()` via `busctl` chegou ao handler QML (confirmado com marcador temporário
    no título da janela, depois revertido).
  - Shutdown limpo: `dbus-monitor` capturou
    `unloadScript("linux-context")` apenas da ligação da aplicação; os scripts
    alheios do kwin-mcp (`/tmp/kwin-mcp-script-*/script.js`) não foram afectados.

## Limitações / atenção
- Em Wayland/KWin ao vivo, `root.requestActivate()` **não alterou a janela activa**
  quando outra aplicação estava focada (prevenção de roubo de foco do compositor).
  O sinal e o handler QML foram confirmados; a activação depende da política do KWin.
  Não foi adicionado atalho alternativo porque o desenho especifica
  `requestActivate()`.
- O teste unitário detecta a segunda instância pelo conflito de caminho de objecto
  na mesma ligação D-Bus; o caminho real multi-processo (conflito de nome de
  serviço) foi verificado manualmente na sessão ao vivo.

## Fix round 1 (revisão de 22ebbe1)

As afirmações acima sobre `unloadScript("linux-context")` e sobre janela activa ficam
**supercedidas** pelo que se segue.

### Correcções
- **HIGH — descarrego do script:** `KWinWindowBackend` guarda `m_scriptPath` com o
  caminho completo usado em `loadScript`/`isScriptLoaded`. O novo
  `KWinWindowBackend::unloadScript(scriptPath, service = "org.kde.KWin")` chama
  `unloadScript` com esse identificador, verifica a resposta D-Bus e confirma com
  `isScriptLoaded`, avisando em `qWarning` qualquer falha. `shutdown()` chama esse
  método com `m_scriptPath` (uma vez) e é ligado também a
  `QCoreApplication::aboutToQuit` em `main.cpp`; o desregisto do Agente continua no
  backend. O helper incorrecto `unloadKWinScript()` foi removido de `main.cpp`.
- **MEDIUM — Raise:** `Main.qml` passa a chamar `root.show()`, `root.raise()` e
  `root.requestActivate()`. A aceitação no desenho passou a ser «sinal emitido e
  janela mostrada/elevada»; a política do compositor pode ainda impedir a mudança
  de foco, o que está documentado no desenho e no ADR-0004. Não se afirma mudança de
  janela activa.
- **MEDIUM — ramo de conflito de nome:** novo teste
  `serviceConflictCleansUpObject()` ocupa o serviço a partir de uma
  `QDBusConnection` separada; `registerObject` sucede, `registerService` falha, e o
  testo verifica que o objecto não fica registado.
- **LOW — erros de Raise:** `requestRaise()` avisa com `qWarning` quando a chamada
  D-Bus devolve erro; novo teste `failedRaiseWarns()` cobre o aviso.

### Testes e verificação
- Novos testes: `tst_instance_controller.cpp` (+2 casos) e
  `tst_window_protocol.cpp` (`unloadUsesLoadedScriptPath`, com adaptador falso de
  `org.kde.kwin.Scripting` que verifica o identificador e a consulta posterior).
- `cmake --build --preset dev`: OK. `ctest --preset dev --output-on-failure`:
  **15/15**. Casos novos executaram sem skip (instância: 5 passed; protocolo:
  26 passed, apenas o probe live opcional em skip).
- `clang-format` aplicado aos ficheiros C++ alterados; `git diff --check` limpo.
- `qmllint` em `Main.qml`: saída 0 (avisos preexistentes).
- Sessão KDE Plasma Wayland real: antes do shutdown,
  `isScriptLoaded(<caminho completo>)` devolveu `true` e
  `isScriptLoaded("linux-context")` devolveu `false`; após fecho graceful,
  `dbus-monitor` capturou `unloadScript(<caminho completo>)` apenas da ligação da
  aplicação, `isScriptLoaded(<caminho>)` passou a `false`, o log da aplicação ficou
  vazio (sem avisos) e os serviços `org.linuxcontext.*` desapareceram. Scripts
  alheios do kwin-mcp não foram afectados.

### Risco residual
- A activação real da janela continua dependente da política de foco do KWin; o que
  está garantido e testado é o sinal, `show`/`raise` e o pedido de activação.
- O teste automatizado de descarrego usa um serviço D-Bus falso com nome único; a
  verificação contra o KWin real foi feita manualmente na sessão ao vivo.
