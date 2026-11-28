# Design — Fase 7: portabilidade com prova de conceito restrita

- Data: 2026-11-28
- Estado: aceite (utilizador delegou decisões; "avança para a fase 7")
- Relacionado: ROADMAP Fase 7, ADR-0004/0005, `docs/PLATFORM_SUPPORT.md`

## Intenção

Implementar a investigação e os adaptadores para outros compositores **sem reivindicar suporte**
sem prova de conceito real. Nesta máquina não existem `sway`, `hyprland`, `gnome-shell`, `weston`
nem Xvfb — apenas Plasma Wayland — pelo que a validação real desses ambientes é impossível aqui.

## Objectivos

- Backends independentes do KWin para Sway e Hyprland, usando apenas IPC documentado e local.
- Backend GNOME que reporta `Unsupported` com explicação, sem inventar API.
- Testes determinísticos contra servidores IPC locais (fake) para os protocolos implementados.
- Matriz de compatibilidade por compositor/versão/capacidade com graus de evidência explícitos.
- Nenhuma capacidade de mover janelas numa sessão não validada.

## Não objectivos

- Afirmar suporte a GNOME/Sway/Hyprland sem sessão real.
- Instalar compositores, usar sudo, iniciar VMs ou descarregar binários externos.
- Alterar o backend KWin validado ou a UI não relacionada.

## Abordagens

| Opção | Decisão |
|---|---|
| Adaptadores somente leitura + matriz `unverified` | **Escolhida** — permite investigação e testes sem falsa compatibilidade |
| Portar capacidades completas por analogia com KWin | Rejeitado — mover janelas sem POC real é inseguro |
| Nenhum código novo até existir sessão real | Rejeitado — deixa a roadmap sem investigação concreta |

## APIs documentadas (verificadas nesta sessão)

- **Sway/i3 IPC** (`https://i3wm.org/docs/ipc.html`): socket Unix em `$SWAYSOCK`; framing `i3-ipc` + uint32 length + uint32 type (little-endian); `GET_WORKSPACES=1`, `GET_OUTPUTS=3`, `GET_TREE=4`, `GET_VERSION=7`, `RUN_COMMAND=0`. Tree contém `id`, `name`, `type`, `rect`, `window_properties` (`class`, `instance`, `title`, `window_role`) e `output` via workspace. Sem root.
- **Hyprland** (`docs/hyprctl.1.rst` no repositório oficial): comandos `version`, `monitors`, `workspaces`, `clients`, opção `-j` para JSON, `dispatch`; socket local sob `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/`. A sintaxe de dispatch mudou para expressões Lua na versão atual — não se assume compatibilidade com versões antigas.

## Decisões

1. `SwayBackend`: `listWindows()` via `GET_TREE`, `listDisplays()` via `GET_OUTPUTS`, versão via `GET_VERSION`. `captureLayout()` devolve os metadados observados mas `restoreLayout()` reporta `Unsupported` (sem POC de `RUN_COMMAND` seguro). Capacidades declaradas pelo backend: `EnumerateWindows` e `IdentifyDisplays` **apenas no backend**; a matriz global permanece vazia até POC real.
2. `HyprlandBackend`: `listWindows()` via `clients -j`, `listDisplays()` via `monitors -j`, versão via `version -j`; restauro `Unsupported`. Mesma regra de matriz.
3. `GnomeBackend`: `initialize()` e todas as operações devolvem `Unsupported` com mensagem explicando que não existe API documentada sem extensão do Shell; nenhuma tentativa de D-Bus arbitrário.
4. `CompositorBackends::capabilities()` continua a devolver conjunto vazio para todos os não-Plasma; a activação não pode usar estes backends sem decisão explícita futura.
5. Testes com `QLocalServer` fake e payloads reais estruturados; timeouts/cancelamento e validação de JSON; nenhum mock apresentado como evidência de compositor.
6. Matriz documentada com colunas: compositor, versão observada/API, capacidade, grau de evidência, próximo passo para POC. Todas as linhas não-KWin `unverified`.

## Decisões do builder-check

1. **Hyprland framing:** confirmado em `hyprctl/src/main.cpp` do repositório oficial — `AF_UNIX`/`SOCK_STREAM`, um comando por conexão, comando enviado como texto cru com prefixo de opções (ex.: `j/clients`, `j/monitors`, `j/version`), resposta lida até o servidor fechar, erro quando começa por `error:`. O fake IPC seguirá exactamente este contrato.
2. **Backends investigation-only:** não há factory nem selecção em `main.cpp`; as classes são independentes e testadas directamente. `CompositorBackends::capabilities()` mantém conjunto vazio para não-Plasma, pelo que a UI continua a dizer «por validar».
3. **`captureLayout()`:** devolve `Unsupported` com mensagem explícita e os metadados observados em `windows` como diagnóstico; nunca `Supported`, porque captura/restauro não foram provados. `listWindows` devolve `Supported` apenas para os campos que o IPC realmente fornece.
4. **Versão:** nova virtual opcional `backendVersion()` no port (default vazio), sem alterar assinaturas existentes; versão ilegível => `initialize()` reporta `Unavailable`, sem enumeração.
5. **Mapeamento:** IDs de janela do Sway (`container.id`) e Hyprland (`address`) são apenas de sessão, nunca persistidos como chave; `resourceClass`/`resourceName` vêm de `window_properties.class`/`instance` (Sway) e `class` (Hyprland); `desktopFileName` fica vazio quando não há `.desktop` real; `title` vem de `name`/`title`; `desktop` da workspace; `outputName` do output/workspace; `serialNumber` vazio; `GET_WORKSPACES`/`workspaces -j` entram no cálculo de `desktopCount`.

## Segurança

- Nenhum comando de shell; sockets apenas locais, com caminho validado e sem `..`.
- Dados IPC tratados como não fiáveis: limites de tamanho, tipos e comprimentos; IDs convertidos para string estável sem confiar em ponteiros como chave persistida.
- Nenhuma janela é movida; nenhuma capacidade é anunciada à UI sem POC.

## Verificação

Testes unitários com fake IPC, dev/release 19+ alvos, clang-format/tidy/clazy/qmllint/validadores; documentação com distinção clara entre protocolo testado e compositor não validado. Nenhuma captura de outro compositor será reivindicada.
