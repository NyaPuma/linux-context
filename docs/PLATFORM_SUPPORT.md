# Suporte de plataformas Linux

## Estratégia

Linux é a única plataforma-alvo, mas não existe uma API universal de gestão de janelas Wayland. A aplicação deve ter um core independente e adaptadores específicos.

| Ambiente | Prioridade | Abordagem | Estado |
|---|---:|---|---|
| KDE Plasma 6 / Wayland | 1 | KWin Script + protocolo `org.linuxcontext.kwin.v3` + D-Bus de sessão | Backend validado em sessão real; topologia multi-monitor modelada em código (`unit-tested`); validação física multi-monitor `unverified` neste host; capacidades em `docs/capability-matrix.md` |
| KDE Plasma / X11 | 2 | APIs KDE/X11 existentes, se justificadas | Detectável; sem backend validado (por validar) |
| GNOME / Wayland | 3 | Extensão GNOME e APIs/portais suportados | Detectável; adaptador `Unsupported`; sem prova de conceito (por validar) |
| Sway | 4 | IPC do Sway (i3-ipc) | Detectável; backend integrado com policy A1/POC-gated (unit-tested com IPC falso). **Sem capacidade anunciada em produção** e sem POC real (por validar). |
| Hyprland | 4 | IPC/socket do Hyprland | Detectável; backend integrado com policy A1/POC-gated (unit-tested com IPC falso). **Sem capacidade anunciada em produção** e sem POC real (por validar). |
| Outros wlroots | 5 | Só quando existir interface suportável | Não detectados de forma fiável (`Unknown`) |

## Detecção local e matriz honesta

`DesktopEnvironment::detect()` (`src/infrastructure/desktop_environment.h`) usa apenas variáveis
de ambiente locais: nenhum comando externo, acesso remoto ou privilégios de root. Sinais próprios
do compositor têm precedência sobre o nome declarado, porque Sway e Hyprland nem sempre publicam
um `XDG_CURRENT_DESKTOP` canónico. `XDG_SESSION_TYPE` prevalece quando é `wayland` ou `x11`:
`WAYLAND_DISPLAY` só é consultado se a sessão não for reconhecida, para não transformar um socket
residual numa sessão Wayland falsa.

| `Compositor` | Sinais de detecção | Backend validado |
|---|---|---|
| `PlasmaWayland` | `XDG_CURRENT_DESKTOP` contém `KDE`/`plasma` e sessão `wayland` (com `WAYLAND_DISPLAY`) | Sim (KWin 6.8.3) |
| `PlasmaX11` | `KDE`/`plasma` com `XDG_SESSION_TYPE=x11`, mesmo com `WAYLAND_DISPLAY` residual | Não |
| `GnomeWayland` | `XDG_CURRENT_DESKTOP` contém `GNOME` e sessão `wayland` | Não |
| `Sway` | `SWAYSOCK` ou `XDG_CURRENT_DESKTOP` contém `sway` | Não |
| `Hyprland` | `HYPRLAND_INSTANCE_SIGNATURE` ou `XDG_CURRENT_DESKTOP` contém `hyprland` | Não |
| `Unknown` | Sem sinal utilizável: a aplicação não adivinha o compositor | Não |

`CompositorBackends::capabilities()` devolve as cinco capacidades apenas para `PlasmaWayland`.
Para todos os outros valores devolve um conjunto vazio: a interface mostra o compositor detectado
e a mensagem «sem backend validado — capacidades por validar», sem iniciar qualquer acção de janela.
Detectar um compositor não é reivindicar suporte. Decisão em
`docs/decisions/ADR-0005-portability.md`.

## Interface de backend

A interface está implementada em `src/domain/ports/window_manager_backend.h` (sem tipos KWin):

```cpp
enum class Capability {
    EnumerateWindows, MoveResizeWindows, SwitchVirtualDesktop,
    MoveWindowBetweenDesktops, IdentifyDisplays
};
enum class CapabilityStatus { Supported, Unsupported, Unavailable, PermissionRequired, Failed };

class WindowManagerBackend {
public:
    virtual ~WindowManagerBackend() = default;
    virtual QString backendId() const = 0;
    virtual QSet<Capability> capabilities() const = 0;
    virtual void listWindows(std::function<void(BackendResult)> callback) = 0;
    virtual void captureLayout(std::function<void(BackendResult)> callback) = 0;
    virtual void restoreLayout(const WindowLayout&,
                               std::function<void(BackendResult)> callback) = 0;
};
```

`BackendResult` contém `status`, `message` e janelas. Capacidade ausente, versão incorrecta,
janela desaparecida, janela não movível e timeout são explícitos; nunca se simula sucesso.
O contrato e a decisão estão em `docs/decisions/ADR-0004-window-backend.md`.

## Wayland

Não assumir que a aplicação consegue enumerar ou posicionar janelas de outras aplicações de forma arbitrária. A política de segurança do compositor é intencional. Utilizar os mecanismos documentados do compositor e dos XDG Desktop Portals.

## KDE Plasma

O KWin dispõe de scripting API para manipulação de janelas. O backend usa um script pequeno, versionado (`org.linuxcontext.kwin.v3`), instalado ao nível do utilizador em `$XDG_DATA_HOME/kwin/scripts/linux-context/` e carregado por `org.kde.kwin.Scripting`. O script valida `protocol`, `version`, `id` e payloads, usa apenas `callDBus` e a API documentada, e não executa comandos externos. A aplicação expõe o agente D-Bus apenas no barramento de sessão.

A v2 publica atributos de identidade por janela e eventos `windowAdded`/`windowRemoved` num canal
de estado separado dos resultados. O restauro usa selectores persistentes e uma atribuição global
um-para-um, e recusa-se a mover janelas com correspondência fraca ou ambígua. O agente verifica o
UID do chamador e limita payloads a 64 KiB; ver `docs/decisions/ADR-0006-window-identity.md`,
`docs/decisions/ADR-0007-instance-and-hardening.md` e `docs/capability-matrix.md`.

**Fase 4 (perfis e regras) / Fase 16 (topologia):** o protocolo inclui `listDisplays` (v3:
`{name, serialNumber, width, height, scale, desktopCount, x, y, hasLogicalOrigin}`), em que `desktopCount` vem de
`workspace.desktops.length`. Perfis pertencem ao workspace (`layout_profiles`) e as regras do
utilizador são de igualdade exacta; a compatibilidade falha fechada e a activação auto-selecciona
um perfil compatível sem diálogo. A Fase 16 acrescenta topologia multi-monitor completa, migração 8,
schema 5, captura transaccional, remapeamento por delta de origem lógica e UI com todos os monitores
(`unit-tested`). Em 2026-11-29 (Fase 9, Task 7), `listDisplays` e o restauro por perfil passaram
a ter evidência em KWin real, **mas apenas num ecrã físico** (`eDP-1`, serial vazio, escala 1, 5
regras). Dois monitores físicos, escala mista, `outputSerial` não vazio, GTK/XWayland/transitórias
com perfis e troca real entre desktops/topologia dinâmica permanecem `unverified`. Decisões e
limitações em ADR-0008, ADR-0012 e ADR-0016.

**Fase 5 (automatização):** variáveis/condições, gatilhos, permissões e repetição usam apenas Qt
local (`QFileSystemWatcher`, `QTimer`, SQLite), sem nova capacidade de compositor. `SessionStart`
regista todas as automações activas com consentimento válido em todos os workspaces — não há
workspace activo nem filtro por sessão do compositor. `FileAppeared` vigia a pasta-mãe, filtra pelo
nome do ficheiro, canonicaliza symlinks e exige caminho absoluto dentro de `$HOME`/pasta de dados
da aplicação; sem pasta, reporta `trigger path unavailable` e não instala watcher. O editor e o
botão "Repetir" foram exercitados em Plasma Wayland real nas capturas `p5-automation-*.png`
(obtidas na Task 4), mas **nenhum gatilho automático foi observado a disparar no compositor**; o
motor e o dispatcher são `unit-tested` (17/17 alvos em dev e release). `setDesktop` continua sem
backend de áreas de trabalho e falha explicitamente. Não há atalhos globais nem execução de
plugins nesta fase (ver Fase 6 abaixo). Decisões e limitações em
`docs/decisions/ADR-0009-automation-completion.md`.

**Fase 6 (atalhos globais, acções rápidas e plugins):** os atalhos globais usam
`KF6::GlobalAccel` e, portanto, o `kglobalacceld` da sessão KDE — não há daemon próprio nem
comportamento reivindicado noutros ambientes. Dependem de registo explícito pelo utilizador em
Preferências; não há atalho por omissão, conflitos com outras aplicações são recusados (não
roubados) e a activação passa pelo diálogo de confirmação existente. A gravação é verificada por
leitura (`KGlobalAccel::shortcut`) e a persistência é `unit-tested` com o daemon `kglobalacceld`
vivo (sem sessão Plasma Wayland), com o mesmo `applicationName`; sem o serviço, o caso é `QSKIP`.
Um conflito real entre processos e alterações feitas no kcm em tempo real não foram verificados
(`unverified`). O menu de acções rápidas é independente do compositor e foi
exercitado em Wayland real (`task2-*.png`); tema escuro, escala 150 % e navegação por setas dentro
do menu não foram exercitados. Os plugins permanecem declarativos: nenhum código é executado.
Decisões e limitações em `docs/decisions/ADR-0010-extensibility.md`.

**Limitações concretas:** o nome do agente é exclusivo por sessão. Pela política de instância
única, a segunda instância chama `org.linuxcontext.App.Raise()`, levanta a primeira janela e termina
com código 0, sem registar `org.linuxcontext.Agent` nem mostrar «Backend indisponível». O efeito
garantido é sinal + `show`/`raise`; o KWin pode recusar a mudança de foco por prevenção de roubo de
foco, o que não é reivindicado como suporte (ADR-0007). Janelas GTK/XWayland/transitórias não
foram validadas. Nada disto é anunciado como suporte.

**Multi-monitor:** foi exercitado num KWin 6.8.3 **virtual isolado com dois ecrãs**
(`Virtual-0`/`Virtual-1`, 1280x800, escala 1) — compositor e script v2 reais, com janelas reais.
O backend ficou pronto, `workspace.screens` devolveu os dois ecrãs e o script resolveu movimentos
por `output.name` mesmo quando as coordenadas apontavam para o outro ecrã; um alvo com nome
inexistente devolveu `unavailable` sem mover janelas; `kscreen-doctor` trocou a posição dos dois
ecrãs na sessão isolada e um novo movimento por nome continuou a respeitar `outputName`. O campo
`output.serialNumber` veio vazio nos ecrãs virtuais. Isto **não** é evidência de dois monitores
físicos, escala mista, alteração da ordem numérica dos ecrãs ou desconexão — esses cenários
continuam por validar.
Evidência e distinção entre os quatro graus — `unit-tested`, `simulated backend`,
`actual compositor verification` e `unverified` — em
`docs/decisions/ADR-0007-instance-and-hardening.md`, `docs/capability-matrix.md` e
`docs/evidence/p32-two-output-kwin-virtual.md`. O ciclo real com um ecrã físico está em
`docs/INTEGRATION_PROCEDURE.md`; monitores físicos em configuração de dois ecrãs continuam
`unverified`.

## GNOME e wlroots

Cada adaptador deve passar por uma fase de investigação e prova de conceito. Não adicionar suporte nominal apenas porque o compositor expõe algum IPC: demonstrar os casos de uso definidos no produto e publicar uma matriz de compatibilidade por versão.

## Fase 7 — adaptadores de investigação (sem suporte reivindicado)

| Ambiente | O que existe agora | O que **não** existe |
|---|---|---|
| Hyprland | Leitura do socket local sob `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/` com `j/version`, `j/clients`, `j/monitors`, `j/workspaces`; parse fail-closed. A Phase 15 acrescentou transporte seguro, builder tipado `dispatch hl.dsp.*`, envio POC-gated e restauro C1, mas **sem capacidades anunciadas em produção** (A1). | Sessão Hyprland real, POC real, captura/restauro validados em compositor real, capacidades anunciadas em produção |
| GNOME | Adaptador `gnome-unsupported`: todas as operações devolvem `Unsupported` com explicação; sem `QtDBus` e sem chamadas assíncronas | Nenhuma extensão do Shell, nenhum D-Bus espião observado, nenhuma sessão GNOME real |

Fontes primárias **confirmadas nesta sessão (2026-11-28)**: i3/IPC em
<https://i3wm.org/docs/ipc.html>; Hyprland em
<https://raw.githubusercontent.com/hyprwm/Hyprland/main/hyprctl/src/main.cpp> e
<https://raw.githubusercontent.com/hyprwm/Hyprland/main/docs/hyprctl.1.rst>. A escrita Hyprland
usa agora `dispatch` tipado por `HyprlandCommandBuilder` (apenas formas confirmadas); sem POC em
compositor real, capacidades permanecem desactivadas.

Hyprland, Sway (sem POC real) e GNOME permanecem sem capacidades anunciadas em produção; a
aplicação continua a mostrar «sem backend validado — capacidades por validar» quando não há
policy validada.

## Phase 14 — Sway backend (POC-gated, A1/B1/C1)

O Sway passou de investigação read-only para integração POC-gated, **sem reivindicar suporte
completo**. `main.cpp` selecciona `SwayBackend` quando o compositor detectado é `Sway`; a policy A1
em `CompositorBackends` mantém **nenhuma capacidade anunciada em produção** até haver POC real com
evidência. O backend inclui parsing fail-closed, identidade B1 (`app_id` primário; XWayland via
`window_properties.class/instance`; `con_id`/PID nunca persistidos), `SwayCommandBuilder` tipado
sem shell/payload arbitrário, e captura/restauro POC-gated com preflight C1 tudo-ou-nada antes do
primeiro `RUN_COMMAND` (falha após envio reportada como parcial, sem rollback).

Evidência: `unit-tested` com IPC falso (`tst_sway_backend`, `tst_compositor_backends`,
`activation-service`/`window-protocol` relevantes). **Compositor Sway real: `unverified` nesta
máquina** (`SWAYSOCK` ausente, `sway`/`swaymsg` não instalados; ver
`docs/evidence/phase14-sway-environment.md` e `docs/evidence/phase14-sway-backend.md`). Decisão em
`docs/decisions/ADR-0014-sway-backend.md`. A próxima fase só deve anunciar capacidades após POC real
por compositor.

## Phase 15 — Hyprland backend (POC-gated, A1/B1/C1)

Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`.

O Hyprland passou de investigação read-only para integração POC-gated, **sem reivindicar suporte
completo**. `main.cpp` selecciona `HyprlandBackend` quando o compositor detectado é `Hyprland`; a
policy A1 em `CompositorBackends` mantém **nenhuma capacidade anunciada em produção** até haver
POC real com evidência. O backend inclui transporte seguro (`.socket.sock`, nunca `.socket2.sock`,
um comando por ligação, timeout 1500 ms, payload 4 MiB), parsing fail-closed, identidade B1
(`address`/PID/índice de monitor nunca persistidos como identidade), `HyprlandCommandBuilder`
tipado sem shell/`exec_cmd`/`exec_raw`/`keyword`/Lua arbitrário, e captura/restauro POC-gated com
preflight C1 tudo-ou-nada antes do primeiro dispatch (falha após envio reportada como parcial, sem
rollback).

Restrições explícitas: dispatch/captura/restauro POC exigem versão documentada >= 0.57.0 (abaixo
disso `Unsupported`); monitor serial não é inventado (`serialNumber` vazio); nomes de
monitor/workspace com espaços são rejeitados pela allowlist `[A-Za-z0-9_.:-]`. O seam
`setWritePocEnabledForTests` existe apenas em testes; fake IPC não é prova de compositor real.

Evidência: `unit-tested` com IPC falso (`tst_hyprland_backend`, `tst_compositor_backends`,
alvos afectados). **Compositor Hyprland real: `unverified` nesta máquina**
(`HYPRLAND_INSTANCE_SIGNATURE` ausente, `hyprland`/`hyprctl` não instalados; ver
`docs/evidence/phase15-hyprland-backend.md`). Decisão em
`docs/decisions/ADR-0015-hyprland-backend.md`. A próxima fase só deve anunciar capacidades após
POC real por compositor.
