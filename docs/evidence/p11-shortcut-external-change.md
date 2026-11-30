# Evidência — Fase 11, Task 2: alteração externa de atalho KGlobalAccel espelhada em runtime

- Data: 2026-11-30. Worktree `phase11-hardware-api`, HEAD `3faa3be` (Task 1 já cometida).
- **Nenhuma alteração de código de produto nesta task.** O observador é um helper versionado
  (`p11-shortcut-probe.cpp` + `p11-probe/CMakeLists.txt`) que **compila o
  `src/application/global_shortcut_manager.cpp` de produto**, com o mesmo nome de componente
  (`Linux Context`) e as mesmas ligações aos sinais `yourShortcutGotChanged`/
  `yourShortcutsChanged` da Task 1. Não há dependências novas no produto e não foi introduzido
  polling.
- **Grau explícito: `virtual`** — `dbus-run-session` isolado, KWin 6.8.3 real com
  `--virtual --output-count 2`, `org.kde.kglobalaccel` fornecido por esse KWin. **Não é** monitor
  físico, não é `actual compositor verification` e não promove hardware. Os quatro graus de
  ADR-0007 mantêm-se.
- Nenhum atalho real do utilizador foi lido ou alterado: todo o tráfego correu no bus isolado
  com `XDG_CONFIG_HOME`/`XDG_DATA_HOME`/`XDG_RUNTIME_DIR`/`HOME` próprios. O ficheiro isolado
  `kglobalshortcutsrc` está versionado em `p11t2-kglobalshortcutsrc.txt`.

## 1. Sessão isolada (comandos e saídas brutas)

```sh
kwin_wayland --version
  -> kwin 6.8.3
cat /tmp/opencode/p11t2/bus
  -> unix:path=/tmp/dbus-NOz3CpTFXT,guid=c7364d0d45952e5f6d2044666b0d627f
cat /tmp/opencode/p11t2/kwin.pid
  -> 8482
```

PIDs observados: `dbus-daemon` **8477**, `kwin_wayland` **8482** (dono de
`org.kde.kglobalaccel`, `busctl --user list`), `dbus-monitor` **8911**, probe **9223**,
aplicação real **9434**, chamador externo `gdbus` com unique names `:1.46`, `:1.51`, `:1.53`,
`:1.55` (ligações independentes; os PIDs de SO dessas chamadas não foram gravados nos pares
observados — o PID de SO **9402** corresponde a uma chamada posterior sem observador activo).

Launcher usado (`/tmp/opencode/p11t2/run-session.sh`):

```sh
dbus-run-session -- bash -c '
  printf "%s\n" "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p11t2/bus
  export HOME=/tmp/opencode/p11t2/home
  export XDG_CONFIG_HOME=/tmp/opencode/p11t2/config
  export XDG_DATA_HOME=/tmp/opencode/p11t2/data
  export XDG_CACHE_HOME=/tmp/opencode/p11t2/cache
  export XDG_STATE_HOME=/tmp/opencode/p11t2/state
  export XDG_RUNTIME_DIR=/tmp/opencode/p11t2/runtime
  export QT_QPA_PLATFORM=offscreen
  kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
      --socket p11-kwin --no-lockscreen > /tmp/opencode/p11t2/logs/kwin.log 2>&1 &
  echo $! > /tmp/opencode/p11t2/kwin.pid
  wait'
```

`allComponents` no bus isolado, antes de qualquer registo da app:

```text
qdbus6 --literal org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel.allComponents
[Argument: ao {[ObjectPath: /component/org_kde_dolphin_desktop], [ObjectPath: /component/org_kde_kcalc_desktop], [ObjectPath: /component/org_kde_krunner_desktop], [ObjectPath: /component/systemsettings_desktop], [ObjectPath: /component/org_kde_konsole_desktop], [ObjectPath: /component/org_kde_kscreen_desktop], [ObjectPath: /component/org_kde_plasma_emojier_desktop], [ObjectPath: /component/org_kde_screenreader_desktop], [ObjectPath: /component/org_kde_touchpadshortcuts_desktop], [ObjectPath: /component/org_kde_plasma_systemmonitor_desktop], [ObjectPath: /component/org_kde_spectacle_desktop], [ObjectPath: /component/kwin], [ObjectPath: /component/KDE_Keyboard_Layout_Switcher]}]
```

Os componentes listados vêm dos ficheiros `.desktop` instalados nesta máquina; **nenhum foi
alterado**. Depois do registo do helper aparece `/component/Linux_Context`.

## 2. Helper probe — receita de compilação

```sh
# A partir da raiz do worktree (o CMakeLists do helper já usa caminhos relativos):
cmake -S docs/evidence/p11-probe -B /tmp/opencode/p11t2/probe-build -G Ninja \
      -DCMAKE_BUILD_TYPE=Debug
cmake --build /tmp/opencode/p11t2/probe-build
# -> /tmp/opencode/p11t2/probe-build/p11-shortcut-probe
```

O `CMakeLists.txt` usa `find_package(ECM 6.0)`, `Qt6::Core/Gui/DBus`, `KF6::GlobalAccel/Config`
e compila o `.cpp` de produto a partir de `../../../src/application/`. O `CMAKE_CXX_STANDARD`
é 20 e `CMAKE_AUTOMOC` está ligado. Não há dependências novas.

Modos: `keycode <seq>` imprime o código Qt; `watch <id> <seq> <ms> [componentName]` regista a
tecla com o `GlobalShortcutManager` de produto, imprime sinais `shortcutChanged`/
`contextsChanged` e termina após `ms`.

Nota de recon: `Ctrl+Alt+Shift+F40` (sugerida no briefing) não é uma tecla Qt válida nesta
versão — o helper devolveu `keys=33554431` (`Key_unknown` com modificadores) para F36..F40.
Foram usadas as teclas válidas e livres `Ctrl+Alt+Shift+F33` (`251658320`) e
`Ctrl+Alt+Shift+F35` (`251658322`); `isGlobalShortcutAvailable` devolveu `true` para ambas
antes do registo.

## 3. Registo da tecla descartável pelo código de produto

```sh
env DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/opencode/p11t2/bus) \
    HOME=/tmp/opencode/p11t2/home XDG_CONFIG_HOME=/tmp/opencode/p11t2/config \
    XDG_DATA_HOME=/tmp/opencode/p11t2/data XDG_RUNTIME_DIR=/tmp/opencode/p11t2/runtime \
    QT_QPA_PLATFORM=offscreen \
    /tmp/opencode/p11t2/probe-build/p11-shortcut-probe watch \
      ws-p11t2-r3 'Ctrl+Alt+Shift+F33' 180000 'Linux Context'
```

Componente D-Bus: `Linux Context`, path `/component/Linux_Context`.
Action id completo (4 campos, obtido por `allActionsForComponent`):
`['Linux Context','linux-context-workspace-ws-p11t2-r3','Linux Context','ws-p11t2-r3']`;
action unique name: `linux-context-workspace-ws-p11t2-r3`.

Saída crua do registo (`docs/evidence/p11t2-probe.log`, linhas 1-4):

```text
SIGNAL contextsChanged pid=9223
SIGNAL shortcutChanged id=ws-p11t2-r3 seq='Ctrl+Alt+Shift+F33' pid=9223
SIGNAL contextsChanged pid=9223
PROBE pid=9223 component=Linux Context id=ws-p11t2-r3 requested=Ctrl+Alt+Shift+F33 keycode=251658320 setShortcut=true readback='Ctrl+Alt+Shift+F33' error=''
```

Leitura D-Bus («antes»):

```text
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.shortcut \
  "['Linux Context','linux-context-workspace-ws-p11t2-r3','Linux Context','ws-p11t2-r3']"
([251658320],)
```

`qdbus6 --literal ... shortcut 'Linux Context' 'linux-context-workspace-...'` não serve para
esta leitura: devolveu `Invalid number of parameters`; com dois ou três campos devolveu `(@ai [],)`
porque o daemon exige o action id de 4 campos. `gdbus` com assinatura explícita foi usado para
todas as leituras/escritas abaixo.

## 4. Alteração por processo independente e espelho observado

Monitor raw activo durante todo o exercício:

```sh
DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/opencode/p11t2/bus) \
  dbus-monitor --session "interface='org.kde.KGlobalAccel'" \
  > /tmp/opencode/p11t2/logs/dbus-signals.log 2>&1
```

### 4a. `org.kde.KGlobalAccel.setShortcut` — resultado parcial, sem notificação

Tentativa descartada com `flags=0` (`Autoloading`, valor por omissão do enum KF6) sobre a
acção **`ws-p11t2-r1`**, e não sobre `$ID` (= `ws-p11t2-r3`). O monitor cru confirma o alvo
(`p11t2-dbus-signals.log`, linhas 87-97):

```text
method call time=1796039637.184347 sender=:1.30 -> destination=org.kde.kglobalaccel serial=3 path=/kglobalaccel; interface=org.kde.KGlobalAccel; member=setShortcut
   array [
      string "Linux Context"
      string "linux-context-workspace-ws-p11t2-r1"
      string "Linux Context"
      string "ws-p11t2-r1"
   ]
   array [
      int32 251658322
   ]
   uint32 0
```

Comando e resposta observados:

```text
2026-11-30T11:53:57Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setShortcut \
  "['Linux Context','linux-context-workspace-ws-p11t2-r1','Linux Context','ws-p11t2-r1']" \
  "[251658322]" 0
([251658321],)
```

`([251658321],)` é a tecla **antiga de `ws-p11t2-r1`** (F34), não a cache de `ws-p11t2-r3`
(F33, `251658320`). O daemon devolveu o valor guardado em config em vez de aceitar as novas keys
e não houve `yourShortcutsChanged`. Com `flags=4` (`NoAutoloading`), já sobre `$ID` =
`ws-p11t2-r3`:

```text
2026-11-30T11:55:52Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setShortcut "$ID" "[251658322]" 4
([251658322],)
rc=0
gdbus call ... org.kde.KGlobalAccel.shortcut "$ID"
([251658322],)
```

O valor no daemon mudou (F33 → F35), mas **nenhum sinal `yourShortcutsChanged`/
`yourShortcutGotChanged` foi emitido nesta chamada** e o log do probe ficou inalterado — sem
espelho. Grau desta sub-verificação: **`unverified`** para o espelho por `setShortcut`; o valor
no daemon é `virtual` (observado). Não se afirma que `setShortcut` espelha.

(Também se registou uma tentativa descartada com F34 já detida pela acção `ws-p11t2-r1` do
mesmo componente: o produto rejeitou-a com `Essa sequência está ocupada por outra aplicação.`;
essa acção e a de teste `ws-p11t2-r2` foram limpas antes do exercício válido.
`docs/evidence/p11t2-failed-attempts.log`.)

### 4b. `org.kde.KGlobalAccel.setForeignShortcut` — espelho observado

Chamada de processo independente (unique name `:1.53`) para uma tecla diferente da cache.

Estado imediatamente antes: o `setShortcut` com `flags=4` tinha deixado o daemon em F35, mas uma
chamada anterior de `:1.51` (`setForeignShortcut ... "[251658320]"`,
`p11t2-dbus-signals.log` linha 257; `yourShortcutsChanged` de serial **195**, linha 267) repôs a
tecla em **F33**. A leitura D-Bus feita logo a seguir devolveu `([251658320],)` e o `dbus-monitor`
registou `int32 251658320` nesse sinal. Como F33 era também o valor em cache do helper, essa
reposição **não** devia gerar `shortcutChanged` e não gerou — por isso a chamada abaixo muda para
F35, diferente da cache.

```text
2026-11-30T11:57:12Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setForeignShortcut "$ID" "[251658322]"
()
rc=0
gdbus call ... org.kde.KGlobalAccel.shortcut "$ID"
([251658322],)
```

Sinal bruto no bus (`docs/evidence/p11t2-dbus-signals.log`, linhas 291-317):

```text
method call time=1796039832.282804 sender=:1.53 -> destination=org.kde.kglobalaccel serial=3 path=/kglobalaccel; interface=org.kde.KGlobalAccel; member=setForeignShortcut
   array [
      string "Linux Context"
      string "linux-context-workspace-ws-p11t2-r3"
      string "Linux Context"
      string "ws-p11t2-r3"
   ]
   array [
      int32 251658322
   ]
signal time=1796039832.283220 sender=:1.0 -> destination=(null destination) serial=200 path=/kglobalaccel; interface=org.kde.KGlobalAccel; member=yourShortcutsChanged
   array [
      string "Linux Context"
      string "linux-context-workspace-ws-p11t2-r3"
      string "Linux Context"
      string "ws-p11t2-r3"
   ]
   array [
      struct {
         array [
            int32 251658322
            int32 0
            int32 0
            int32 0
         ]
      }
   ]
```

Reacção do código de produto, no mesmo instante (`docs/evidence/p11t2-probe.log`, linhas 5-6):

```text
SIGNAL shortcutChanged id=ws-p11t2-r3 seq='Ctrl+Alt+Shift+F35' pid=9223
SIGNAL contextsChanged pid=9223
```

Ou seja: uma ligação D-Bus independente alterou o valor no daemon; o `GlobalShortcutManager`
da app recebeu `yourShortcutsChanged`, releu o valor gravado (F35) e emitiu `shortcutChanged`
e `contextsChanged` **sem polling e sem escrever de volta no KGlobalAccel**.

### 4c. Limpeza da tecla (lista vazia) — espelho para `""`

```text
2026-11-30T11:57:12Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setForeignShortcut "$ID" "[]"
()
rc=0
gdbus call ... org.kde.KGlobalAccel.shortcut "$ID"
(@ai [],)
```

Sinal bruto (`p11t2-dbus-signals.log`, linhas 325-342) com `yourShortcutsChanged` e o array de
keys vazio. Reacção do produto (`p11t2-probe.log`, linhas 7-8):

```text
SIGNAL shortcutChanged id=ws-p11t2-r3 seq='' pid=9223
SIGNAL contextsChanged pid=9223
```

O `kglobalshortcutsrc` isolado terminou com
`linux-context-workspace-ws-p11t2-r3=none,none,ws-p11t2-r3`, coerente com a limpeza.

## 5. Aplicação real — arranque isolado e limite da observação

```sh
env DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/opencode/p11t2/bus) \
    HOME=/tmp/opencode/p11t2/home XDG_CONFIG_HOME=/tmp/opencode/p11t2/config \
    XDG_DATA_HOME=/tmp/opencode/p11t2/data XDG_CACHE_HOME=/tmp/opencode/p11t2/cache \
    XDG_STATE_HOME=/tmp/opencode/p11t2/state XDG_RUNTIME_DIR=/tmp/opencode/p11t2/runtime \
    QT_QPA_PLATFORM=offscreen \
    sh -c 'echo "APP_PID=$$"; exec timeout -s TERM 8s \
      /home/puma/.local/share/opencode/worktree/c6eb2c/phase11-hardware-api/build/dev/bin/linux-context'
```

Saída integral (`docs/evidence/p11t2-app-launch.log`): `APP_PID=9434`, nenhuma outra linha;
`app_rc=124` (terminada pelo `timeout`, padrão das smokes anteriores). A app real foi lançada
com os mesmos XDG dirs isolados, **depois** do exercício D-Bus e **sem** atalhos próprios
registados, para não disputar o componente `Linux Context` com o observador.

**Limite honesto:** o estado interno do *processo GUI* não foi introspectado (sem `gdb`, AT-SPI
fiável ou D-Bus de estado da app); o canal observável foi o `GlobalShortcutManager` de produto
compilado no helper, que é exactamente a classe usada pela GUI e emite os mesmos sinais. A
afirmação «o processo GUI 9434 espelhou a alteração» é **`unverified`**; a afirmação «o código
de produto que a GUI usa espelhou a alteração, com sinais D-Bus reais» é **`virtual`**.

## 6. Matriz de graus desta task

| Verificação | Grau | Limite |
|---|---|---|
| Sessão `dbus-run-session` + KWin 6.8.3 `--virtual --output-count 2`, bus e PIDs registados, `allComponents` lido | `virtual` | Compositor real, ecrãs virtuais; não é monitor físico |
| Registo F33 pelo `GlobalShortcutManager` de produto, read-back D-Bus `[251658320]` | `virtual` | Config e action id descartáveis; helper, não o processo GUI |
| `setShortcut`: `flags=0` devolveu a tecla antiga de `ws-p11t2-r1`; `flags=4` alterou o valor de `ws-p11t2-r3` no daemon mas não emitiu sinal nem espelho | `virtual` para o valor; **`unverified`** para o espelho | Não se reivindica espelho por este método |
| `setForeignShortcut` de ligação independente → F35, `yourShortcutsChanged` cru, `shortcutChanged(F35)` + `contextsChanged` no código de produto | `virtual` | Sem polling; observado no helper, não na GUI |
| `setForeignShortcut` com lista vazia → `shortcutChanged("")` + `contextsChanged` | `virtual` | Idem |
| Estado interno do processo GUI 9434 | **`unverified`** | Sem canal de introspecção fiável na sessão isolada |
| Dois monitores físicos, escala mista, serial, topologia dinâmica | **`unverified`** | Nada aqui promove hardware |

## 7. Artefactos versionados

- `p11-shortcut-probe.cpp` e `p11-probe/CMakeLists.txt` — helper e receita de compilação.
- `p11t2-external-change.log` — transcrição bruta (`tee`) das chamadas externas, read-backs e
  saídas do probe (88 linhas).
- `p11t2-probe.log` — saída integral do observador de produto (8 linhas).
- `p11t2-dbus-signals.log` — `dbus-monitor` filtrado por `org.kde.KGlobalAccel` (409 linhas),
  com **cinco** `yourShortcutsChanged` (seriais **195, 200, 205, 211 e 216**). As duas
  afirmações de espelho apoiam-se nos sinais de serial **200** (F35, §4b) e **205** (lista
  vazia, §4c); o serial 195 é a reposição para F33 com valor igual à cache, e os seriais 211/216
  são chamadas posteriores ao `setInactive` do observador (`1796039915.790335`, linha 350), já
  sem observador activo.
- `p11t2-failed-attempts.log` — tentativa descartada com tecla ocupada.
- `p11t2-app-launch.log` — arranque da app real com XDG dirs isolados.
- `p11t2-kglobalshortcutsrc.txt` — config KGlobalAccel isolada final.

Limpeza: apenas os processos lançados nesta sessão foram terminados; as acções descartáveis
`ws-p11t2-r1` e `ws-p11t2-r2` foram removidas/limpas no bus isolado, e `ws-p11t2-r3` ficou sem
tecla. As janelas pré-existentes do utilizador não foram fechadas, movidas ou redimensionadas.
