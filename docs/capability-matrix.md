# Matriz de capacidades — KDE Plasma 6 / Wayland

Estado verificado em 2026-11-26 numa sessão real: KWin 6.8.3, Qt 6.12.1, Plasma Wayland,
1 ecrã (`eDP-1`, 1920x1080, escala 1), 1 área de trabalho virtual.

## Matriz por compositor detectado

A detecção usa apenas variáveis de ambiente locais (`docs/PLATFORM_SUPPORT.md`). O conjunto
devolvido por `CompositorBackends::capabilities()` é explícito e não é inferido da existência de
um IPC qualquer.

| Compositor detectado | Backend validado | Capacidades anunciadas | Apresentação na interface |
|---|---|---|---|
| `PlasmaWayland` | Sim — KWin Script `org.linuxcontext.kwin.v1` | As cinco capacidades abaixo, em interseção com as declaradas pelo backend | Estado real da sondagem D-Bus |
| `PlasmaX11` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `GnomeWayland` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `Sway` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `Hyprland` | Não | Nenhuma | «sem backend validado — capacidades por validar» |
| `Unknown` | Não | Nenhuma | «sem backend validado — capacidades por validar» |

Nenhuma operação de janela (`listWindows`, `captureLayout`, `restoreLayout`) é iniciada para um
compositor sem backend validado. GNOME, Sway e Hyprland **não** têm prova de conceito nesta versão:
não devem ser anunciados como suporte completo. As linhas abaixo descrevem apenas Plasma Wayland
e, quando uma capacidade não foi exercitada em sessão múltipla, o limite está indicado.

## Protocolo

- Nome/versão: `org.linuxcontext.kwin.v1`, versão `1`. Qualquer outra versão é recusada.
- Transporte: barramento D-Bus de sessão (sempre local). A aplicação expõe
  `org.linuxcontext.Agent`, objecto `/linuxcontext`, interface `org.linuxcontext.Agent1`:
  - `NextCommand() -> s`: devolve o próximo comando JSON (ou `""`).
  - `PushResult(id, json)` e `PushState(id, json)` (ambos `ss`): recebem resultados do script.
- Comandos: `list`, `capture`, `restore`, `move`, `switchDesktop`, com `id`, `protocol`,
  `version` e `payload` validados nos dois lados.
- Resultados: `ok`, `unsupported`, `unavailable`, `permission-required`, `failed`, `timeout`.
  `timeout` é exposto à aplicação como `Failed`, nunca como sucesso.
- Timeout de pedido: 3 s. Janelas desaparecidas ou não movíveis produzem `Failed` com os IDs
  explicitos na mensagem; nunca se reporta sucesso parcial como sucesso completo.
- Todo o comando enviado é revalidado pelo mesmo validador antes de entrar na fila; um comando
  inválido devolve `Failed` sem chegar ao script. O script exige `targets` como lista (máx. 256),
  coordenadas finitas e largura/altura positivas.
- Restauro/move com janelas ainda ausentes reenvia o comando até 3 vezes (150 ms entre tentativas,
  sem bloquear a interface); cada tentativa é registada no log e o resultado final só é `Failed`
  com os IDs em falta se as janelas nunca aparecerem.
- O script é instalado por utilizador em `$XDG_DATA_HOME/kwin/scripts/linux-context/`
  (`metadata.json` + `contents/code/main.js`), sem root, recusa symlinks. Não executa comandos externos:
  usa apenas `callDBus`, `workspace.stackingOrder`, `window.internalId`, `frameGeometry`,
  `output.name` (via índice de `workspace.screens`), `desktops`, `moveable`, `resizeable`,
  `sendClientToScreen` e `setCurrentDesktopForScreen`.

## Capacidades

| Capacidade | Estado | Evidência | Limites reais |
|---|---|---|---|
| `EnumerateWindows` | `Supported` | Sessão real devolveu 2 janelas com `internalId`, `appId`, título, geometria, desktop e ecrã | Exclui janelas apagadas, `outline`, fundo de ecrã e painéis (`dock`); IDs são `{uuid}` válidos apenas durante a sessão |
| `MoveResizeWindows` | `Supported` por janela | `move` com a geometria actual de uma janela Dolphin devolveu `ok` | `moveable === false` ou `resizeable === false` (ex.: painéis Plasmashell) devolve `Failed` com `immutableWindows`; não é ignorado |
| `SwitchVirtualDesktop` | `Supported` | `switchDesktop(0, ecrã actual)` devolveu `ok` | Sessão de teste tem apenas 1 desktop; troca entre vários desktops não foi exercitada |
| `MoveWindowBetweenDesktops` | `Supported` por API; não verificado em sessão múltipla | Script usa `window.desktops = [workspace.desktops[i]]` | Índice de desktop é posicional e pode mudar se a topologia virtual mudar; sessão de teste tem 1 desktop |
| `IdentifyDisplays` | `Supported` | Janelas reportaram `screen = 0`, correspondente a `eDP-1` | É devolvido apenas o índice; nomes e mapeamento multi-monitor não são persistidos |

- `desktop` e `screen` de cada janela são opcionais no formato exportado (compatível com exports
  antigos) e reaplicados por janela no restauro; valores inválidos falham em vez de serem ignorados.

## Estados explícitos

- `Unsupported`: sessão não Plasma Wayland, KWin < 6, versão de protocolo diferente ou capacidade
  ausente do conjunto anunciado pelo backend.
- `Unavailable`: sessão/compositor não detectado, KWin sem resposta D-Bus, script não instalado
  ou não carregado, serviço de agente não registado.
- `PermissionRequired`: reservado para futuras capacidades que exijam consentimento; o KWin
  não exige uma autorização adicional para as operações acima.
- `Failed`: timeout, payload inválido, janela desaparecida, janela não movível ou erro do compositor.

## Limitações documentadas

- A aplicação não controla janelas arbitrárias fora do script KWin; Wayland não oferece uma API
  universal para isso.
- A captura guarda geometria da moldura (`frameGeometry`), não o estado completo (minimizada,
  ecrã inteiro, maximização, actividades ou estado de tiling).
- Alterações de escala/topologia entre captura e restauro não são reconciliadas: os índices de
  ecrã/desktop são reinterpretados no momento do restauro e podem não corresponder ao layout original.
- Janelas XWayland, diálogos transitórios, GTK e aplicações Qt não foram todas exercitadas; a matriz
  acima não afirma compatibilidade para esses casos.
- O script pode permanecer carregado no KWin se o agente terminar abruptamente; nesse caso faz
  polling de `NextCommand` sem efeito. Pode ser descarregado com
  `org.kde.kwin.Scripting.unloadScript`.
- `org.kde.kwin.Scripting.start()` inicia todos os scripts carregados, não apenas este.
- Não há telemetria, sincronização remota, root ou comandos de shell no protocolo.
