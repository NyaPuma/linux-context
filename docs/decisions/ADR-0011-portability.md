# ADR-0011 — Portabilidade investigatória: Sway/i3, Hyprland e GNOME

- Estado: aceite para investigação; **não** é uma decisão de suporte a outros compositores
- Data: 2026-11-28
- Relacionado: ADR-0004, ADR-0005, ADR-0007, `docs/superpowers/specs/2026-11-27-portability-design.md`,
  `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/TESTING.md`

## Contexto

A Fase 7 pediu adaptadores independentes do KWin sem reivindicar suporte. Nesta máquina só existe
Plasma Wayland: não há `sway`, `hyprland`, `gnome-shell`, `weston` ou Xvfb, e a política do projecto
proíbe instalar compositores, usar `sudo` ou iniciar VMs. Portar capacidades por analogia com o KWin
permitiria mover janelas sem prova de que a API existe ou é segura. A Fase 7 herdou ainda dois
achados da revisão do backend Sway, um do Hyprland e a ausência de QA estático na Task 3.

## Decisão

1. **Adaptadores de investigação, não de produção.** `SwayBackend`, `HyprlandBackend` e
   `GnomeBackend` implementam `WindowManagerBackend`, mas não há fábrica nem selecção em `main.cpp`.
   Sway e Hyprland são compilados nos respectivos alvos de teste; GNOME é ligado ao alvo
   `desktop-environment`. `CompositorBackends::capabilities()` continua a devolver conjunto vazio
   para todos os não-Plasma (`unprovenCompositorsHaveNoCapabilities`). Nenhuma janela é movida e
   nenhuma capacidade nova é anunciada à interface.
2. **Sway/i3 IPC — fonte confirmada nesta sessão:** <https://i3wm.org/docs/ipc.html> (HTTP 200,
   consultado em 2026-11-28). Socket Unix em `$SWAYSOCK` (caminho obrigatoriamente absoluto e sem
   `..`); framing `i3-ipc` + uint32 length + uint32 type, inteiros em ordem nativa (little-endian
   em x86_64), uma resposta por pedido. `GET_VERSION=7` valida a versão (`major`/`minor`/`patch`
   inteiros finitos em 0..1000); `GET_TREE=4` fornece `id`, `type`, `rect`,
   `window_properties` (`class`, `instance`, `title`, `window_role`) e o output via nós
   `output`/workspace; `GET_OUTPUTS=3` e `GET_WORKSPACES=1` fornecem ecrãs e `desktopCount`.
   `RUN_COMMAND=0` **não é enviado**: `captureLayout()`/`restoreLayout()` devolvem `Unsupported`.
3. **Hyprland IPC — fontes confirmadas nesta sessão:** `hyprctl/src/main.cpp` e
   `docs/hyprctl.1.rst` do repositório oficial
   <https://github.com/hyprwm/Hyprland> (acessados em
   <https://raw.githubusercontent.com/hyprwm/Hyprland/main/hyprctl/src/main.cpp> e
   <https://raw.githubusercontent.com/hyprwm/Hyprland/main/docs/hyprctl.1.rst>, 2026-11-28).
   Socket `AF_UNIX`/`SOCK_STREAM` em `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock`
   (com fallback `/run/user/<uid>/hypr`); um comando por ligação, enviado como texto cru com prefixo
   de opções (`j/version`, `j/clients`, `j/monitors`, `j/workspaces`), resposta lida até `EOF` e
   erro quando começa por `error:`. Os dados vêm de `version`/`clients`/`monitors`/`workspaces`
   com `-j`. A sintaxe actual de `dispatch` usa expressões Lua (ex.: `hl.dsp.window.close()`),
   pelo que não se assume compatibilidade com versões antigas e **nenhum** `dispatch` é enviado.
4. **GNOME explicitamente `Unsupported`.** `GnomeBackend` tem `backendId() == gnome-unsupported`,
   capacidades vazias e `backendVersion()` vazio (herdado). `initialize()`, listagens, captura e
   restauro devolvem `Unsupported` de forma síncrona com uma mensagem que explica que não existe
   API documentada de janelas sem extensão do Shell e que não foi feita POC. Não há `QtDBus`,
   registo ou chamada D-Bus, nem extensão inventada.
5. **IDs apenas de sessão.** `container.id` (Sway) e `address` (Hyprland) são convertidos para
   string estável e usados só no `WindowInfo` da sessão; nunca são chaves persistidas.
   `resourceClass`/`resourceName` vêm de `class`/`instance` no Sway; o Hyprland não expõe
   `instance`, pelo que `resourceName = resourceClass` — uma escolha explícita, não uma
   identidade descoberta. `desktopFileName` e `serialNumber` ficam vazios quando o IPC não os
   fornece; `title`, `desktop` e `outputName` vêm dos campos documentados acima.
6. **Validação fail-closed nas fronteiras IPC.** Caminho de socket validado, payload limitado
   (4 MiB), contagem de nós/itens limitada, timeouts e cancelamento, JSON e tipos obrigatórios
   verificados. Três limitações conhecidas ficam registadas, não escondidas:
   - Sway: `boundedInt()` trunca componentes fraccionários (`static_cast<int>`) em geometria/num
     de workspace; IDs ausentes, não-numéricos, com mais de 4096 caracteres ou fora de
     `[0, 2^53-1]` são recusados em bloco (`parseWindows()` devolve vazio com erro —
     **tudo-ou-nada**, sem janela parcial). Outputs e workspaces seguem o mesmo contrato do
     Hyprland: JSON inválido, tipo não-array, array acima de 2000 itens, elemento não-objecto
     ou nome de output ilegível propagam `Failed` em `listDisplays()`.
   - Hyprland: a contagem de workspaces é `bool` com `error`; JSON inválido, tipo não-array,
     array acima do limite ou elemento não-objecto falham e propagam `Failed`.
   - Ciclo de vida: o chamador mantém o adaptador vivo enquanto houver pedido/callback pendente.
     Erro, timeout ou fecho de ligação chamam `failAll()`, que cancela a fila e notifica cada
     callback com falha antes de qualquer destruição; a destruição do QObject não invoca
     callbacks pendentes e os callbacks não devem usar o adaptador depois dela.
7. **Quatro graus de evidência, sem alteração de significado** (ADR-0007): `unit-tested`,
   `simulated backend`, `actual compositor verification`, `unverified`. Os testes com
   `QLocalServer` falso são **`unit-tested`**: provam o framing e o mapeamento implementados,
   **não** são evidência de Sway, Hyprland ou GNOME reais. Nenhuma sessão real destes compositores
   correu nesta máquina; todas as linhas não-KWin da matriz são `unverified` quanto ao compositor.
   A ausência de D-Bus no GNOME é garantida pelo código e pelo teste de callbacks síncronos;
   **não** foi observada com um barramento espião.
8. **Próximos passos de POC (fora desta fase, sem iniciar a Fase 8):**
   > **Superseded by ADR-0012:** a preparação da Fase 8 fechou; a publicação continua bloqueada e
   > nenhuma POC de Sway/Hyprland/GNOME foi executada.
   - Sway: abrir sessão Sway real, confirmar `window_properties`/outputs e a estabilidade de IDs;
     só depois propor um conjunto restrito de `RUN_COMMAND` em sessão isolada.
   - Hyprland: abrir sessão real, comparar o esquema actual de `clients`/`monitors`/`workspaces`
     com os campos mapeados e validar a sintaxe Lua de `dispatch` antes de qualquer escrita.
   - GNOME: decidir e documentar uma extensão do Shell com API documentada e consentimento
     explícito; repetir a POC em sessão GNOME real.
   - Só com POC real por compositor se pode atualizar a matriz global e considerar a Fase 8.

## Alternativas consideradas

- Portar as capacidades de movimento por analogia com o KWin: rejeitado — mover janelas sem POC é
  inseguro e Wayland não tem API universal.
- Registar os adaptadores na fábrica e anunciar capacidades: rejeitado — faria passar testes
  contratuais como suporte de compositor.
- Não escrever código até existir sessão real: rejeitado — deixaria a investigação sem contrato
  testável; aceita-se apenas investigação com evidência explícita.

## Consequências

- O núcleo, o KWin validado e a interface não mudam; nenhuma dependência nova é introduzida.
  `linux-context` não compila nem liga os adaptadores de investigação e não usa Qt Network;
  `Qt6::Network` é ligado explicitamente apenas nos alvos de teste (`find_package` no topo
  disponibiliza o alvo; outras bibliotecas Qt/KF6 podem trazê-lo transitivamente).
- A Task 3 não executou `clang-tidy` nem build release; ambos foram executados na QA final da
  Task 4 e os resultados estão em `docs/TESTING.md` e `docs/evidence/phase7-final-qa.log`.
- Os adaptadores continuam `unverified` na matriz até POC real; a Fase 8 (lançamento) não deve
  começar antes dessas provas.
  > **Superseded by ADR-0012:** preparação da Fase 8 concluída; publicação/tag continuam bloqueados
  > e os adaptadores não-KWin permanecem `unverified`.

## Verificação

`ctest --preset dev` e `ctest --preset release`: **21/21** alvos (inclui `sway-backend` e
`hyprland-backend`, ambos com servidor IPC falso). `clang-format --dry-run --Werror` nos ficheiros
alterados, `clang-tidy` (26 ficheiros `src/**/*.cpp`, compile DB filtrada, 0 erros) e `clazy-standalone`
(0 erros) executados na Task 4. Nenhuma execução em sessão Sway/Hyprland/GNOME real.
