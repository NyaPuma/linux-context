# Evidência live — instância única, `Raise()` e descarrego do script

- Data/hora: 2026-11-27 17:27 UTC.
- Sessão: Plasma Wayland nativo (`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`),
  `kwin_wayland --version` → `kwin 6.8.3`.
- Binário: `build/dev/bin/linux-context` deste worktree, branch `phase32-real-validation`.
- Isolamento: `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, `XDG_STATE_HOME` e `XDG_CACHE_HOME` apontados
  para `/tmp/opencode/lc-single-evidence/`. Nenhum dado ou configuração do utilizador foi alterado.
- Grau: `actual compositor verification` (sessão live real). A emissão de `raiseRequested` e o
  handler QML são cobertos por `unit-tested`; esta captura não instrumenta o QML.

## 1. Registo do guard e da interface

```text
$ busctl --user list | grep -i linuxcontext
org.linuxcontext.Agent  47170 linux-context puma :1.863 user@1000.service -       -
org.linuxcontext.App    47170 linux-context puma :1.863 user@1000.service -       -

$ busctl --user status org.linuxcontext.App   (extracto)
PID=47170
UID=1000
Comm=linux-context
Exe=/home/puma/.local/share/opencode/worktree/c6eb2c/phase32-real-validation/build/dev/bin/linux-context
UniqueName=:1.863

$ busctl --user status org.linuxcontext.Agent   (extracto)
PID=47170
UID=1000
Comm=linux-context
UniqueName=:1.863

$ busctl --user introspect org.linuxcontext.App /linuxcontext/app
NAME                                TYPE      SIGNATURE RESULT/VALUE FLAGS
org.freedesktop.DBus.Introspectable interface -         -            -
.Introspect                         method    -         s            -
org.freedesktop.DBus.Peer           interface -         -            -
.GetMachineId                       method    -         s            -
.Ping                               method    -         -            -
org.freedesktop.DBus.Properties     interface -         -            -
.Get                                method    ss        v            -
.GetAll                             method    s         a{sv}        -
.Set                                method    ssv       -            -
.PropertiesChanged                  signal    sa{sv}as  -            -
org.linuxcontext.App1               interface -         -            -
.Raise                              method    -         -            -
```

Ambos os nomes pertencem ao mesmo PID/ligação: a primeira instância registou o agente **depois** de
exclusivar `org.linuxcontext.App`.

## 2. Segunda instância e `Raise()`

```text
$ env XDG_DATA_HOME=... build/dev/bin/linux-context
exit=0
$ cat second.log
(empty)

$ busctl --user status org.linuxcontext.App   (extracto)
PID=47170
UniqueName=:1.863

$ busctl --user status org.linuxcontext.Agent  (extracto)
PID=47170
UniqueName=:1.863

$ busctl --user call org.linuxcontext.App /linuxcontext/app org.linuxcontext.App1 Raise
(sem saída; exit 0)
```

A segunda instância saiu com código 0, sem log e sem alterar os donos dos serviços: não registou um
novo `org.linuxcontext.Agent` nem mostrou «Backend indisponível». `Raise()` foi aceite pelo
barramento. A mudança de janela activa **não** é afirmada (política de foco do KWin; ADR-0007 §1.4).

## 3. Shutdown limpo e descarrego pelo caminho carregado

`dbus-monitor --session "type=method_call,member='unloadScript'"` foi iniciado antes de fechar a
janela da aplicação com `Alt+F4` (encerramento graceful, `aboutToQuit`):

```text
method call time=1795800452.879192 sender=:1.873 -> destination=:1.6 serial=8 path=/Scripting; interface=org.kde.kwin.Scripting; member=unloadScript
   string "/tmp/kwin-mcp-script-76y_24b4/script.js"
method call time=1795800458.697452 sender=:1.863 -> destination=org.kde.KWin serial=246 path=/Scripting; interface=org.kde.kwin.Scripting; member=unloadScript
   string "/tmp/opencode/lc-single-evidence/data/kwin/scripts/linux-context/contents/code/main.js"

$ busctl --user call org.kde.KWin /Scripting org.kde.kwin.Scripting isScriptLoaded s \
    /tmp/opencode/lc-single-evidence/data/kwin/scripts/linux-context/contents/code/main.js
b false

$ busctl --user call org.kde.KWin /Scripting org.kde.kwin.Scripting isScriptLoaded s linux-context
b false

$ busctl --user list | grep -i linuxcontext
(none)

$ cat first.log
(empty)
```

A ligação da aplicação (`:1.863`) descarregou **apenas** o caminho completo que ela própria
carregou. O `unloadScript` de `/tmp/kwin-mcp-script-*/script.js` veio de outra ligação (`:1.873`),
do harness kwin-mcp, e não foi provocado pela aplicação. O nome curto `linux-context` nunca aparece
como argumento de `unloadScript`.

## Limitações desta captura

- Não foi exercitado um chamador com UID estrangeiro real; `Raise()` não verifica UID por decisão
  explícita (ADR-0007 §1.6): o efeito é apenas `show`/`raise` da própria janela.
- `SIGTERM`/crash não foi repetido aqui; o script pode ficar carregado nesses caminhos, como
  documentado em ADR-0007 e `docs/SECURITY_AUDIT.md`.
- A confirmação do handler QML e do sinal `raiseRequested` vem dos testes C++, não desta transcrição.
