# Phase 15 — Hyprland backend: auditoria de ambiente e adaptador

Data: 2026-12-02

## Ambiente real

Comandos executados no worktree `/home/puma/.local/share/opencode/worktree/c6eb2c/phase15-hyprland-backend`:

```bash
printf 'HYPRLAND_INSTANCE_SIGNATURE=%s\nXDG_CURRENT_DESKTOP=%s\n' "${HYPRLAND_INSTANCE_SIGNATURE:-}" "${XDG_CURRENT_DESKTOP:-}"
command -v hyprland || echo 'hyprland not installed'
command -v hyprctl || echo 'hyprctl not installed'
```

Saída exacta:

```text
HYPRLAND_INSTANCE_SIGNATURE=
XDG_CURRENT_DESKTOP=KDE
hyprland not installed
hyprctl not installed
```

Conclusão: não existe sessão Hyprland real neste ambiente. `HYPRLAND_INSTANCE_SIGNATURE` está ausente, o desktop actual é KDE, e `hyprland`/`hyprctl` não estão instalados. Qualquer capacidade de escrita, captura ou restauro permanece **não verificada**; não se deve declarar suporte.

## Fontes oficiais consultadas

Data de consulta: 2026-12-02.

- https://wiki.hypr.land/ipc/
- https://wiki.hypr.land/configuring/core/dispatchers/
- https://wiki.hypr.land/configuring/core/advanced-configuration/using-hyprctl/
- https://wiki.hypr.land/configuring/selectors/
- https://github.com/hyprwm/Hyprland

Factos relevantes recolhidos das fontes (para orientar a evolução futura, sem assumir implementação verificada):

- IPC Hyprland tem sockets separados para pedidos e eventos; ligações são síncronas e o fecho é obrigatório.
- `dispatch` pode ser invocado via `eval 'hl.dispatch(...)'`.
- `hl.dsp.window.move/resize` recebe `window`, `x`, `y`, `relative`, `workspace`, `monitor`.
- Selectores incluem `address:0x...`, workspace por nome e monitor por nome.

## Auditoria do adaptador actual

Ficheiros auditados (leitura, sem modificação):

- `src/infrastructure/hyprland/hyprland_backend.h`
- `src/infrastructure/hyprland/hyprland_backend.cpp`
- `tests/tst_hyprland_backend.cpp`

### Problemas concretos encontrados

1. **Valores por omissão silenciosos em parsing numérico/geométrico** (`src/infrastructure/hyprland/hyprland_backend.cpp`): `boundedInt()` devolve `fallback` para valores ausentes/não numéricos/fora de intervalo (linhas ~56-65); `geometryOf()` usa `0` como fallback para `at/size` e força dimensões negativas a `0` (linhas ~87-95); `parseDisplays()` usa `0` para `width/height` ausentes/inválidos e `1.0` para `scale` inválida (linhas ~168-172). Isto pode mascarar dados incompletos ou malformados.
2. **Campos do cliente ignorados** (`parseWindows`, linhas ~115-139): `mapped`, `hidden`, `window_type`, `pid` e `workspace.name` são recebidos no JSON de teste/IPC mas não são validados nem mapeados para `WindowInfo`. A semântica de visibilidade/tipo/PID fica ausente do modelo actual.
3. **Detecção incompleta de monitores/workspaces** (`parseDisplays`/`countWorkspaces`, linhas ~143-205): não há detecção de monitores duplicados por nome; workspaces cujo `monitor` não corresponde a nenhum display conhecido são ignoradas silenciosamente (`continue`, linha ~196), sem erro nem diagnóstico; `desktopCount` é apenas incrementado sem validar consistência.
4. **Cobertura de testes insuficiente para caminhos de falha/fila/cancelamento** (`tests/tst_hyprland_backend.cpp`): existem testes para erro prefixado, JSON inválido, payload oversized, workspaces inválidas, timeout, falha de ligação, versão indisponível e unsupported capture/restore. Não há teste explícito para caminho de socket inválido/ausente além do fluxo indirecto, nem para comportamento de fila/cancelamento quando pedidos pendentes falham em sequência; o fake server não modela cancelamento explícito.
5. **`captureLayout`/`restoreLayout` apenas `Unsupported`** (`hyprland_backend.cpp`, linhas ~489-500): ambos reportam `CapabilityStatus::Unsupported` com mensagem e, no caso de capture/restore, fazem diagnóstico via `j/clients`. Não existe prova de conceito de captura/restauro; restauração por dispatch não está implementada. Sem sessão real, estas capacidades devem permanecer não suportadas/não verificadas.

## Limitações desta auditoria

- Sem sessão Hyprland real, sem `hyprctl`, sem VM e sem mocks de sessão real: não houve execução contra compositor.
- Não foram feitas alterações de código nem instalações.
- A auditoria baseia-se na leitura do código actual e nas fontes oficiais; factos de API Hyprland devem ser revalidados quando houver ambiente real.

## Phase 15 — estado da integração (Tasks 1-8, 2026-12-03)

**Estado honesto:** Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`.

### O que foi implementado (unit-tested, IPC falso)

- Transporte seguro: socket de pedidos `.socket.sock` (nunca `.socket2.sock`), um comando por ligação, timeout 1500 ms, payload 4 MiB, 2000 itens, texto 4096, path 4096, assinatura 1..128 com allowlist `[A-Za-z0-9_.-]`.
- Parsing fail-closed e identidade B1: campos/numéricos/geométricos validados; ids temporários (`address`, PID, índice de monitor) não são promovidos a identidade persistente.
- `HyprlandCommandBuilder` tipado: apenas as quatro formas de escrita confirmadas (`dispatch hl.dsp.window.move/resize` com selector `address:0x...`, relativo `false`, e movimentos para monitor/workspace nomeado). Sem shell, `sh -c`, `exec_cmd`, `exec_raw`, `keyword`, Lua arbitrário ou payload público.
- Dispatch com resposta `ok`/erro validada; versão mínima documentada >= 0.57.0 para escrita, abaixo disso `Unsupported`.
- Captura POC-gated com `setWritePocEnabledForTests(bool)`; produção `Unsupported`.
- Restauro C1: inventário actual, matcher, preflight completo, zero comandos na falha, falha parcial honesta sem rollback.
- Política A1: `CompositorBackends::capabilities(Hyprland)` vazio; `main.cpp` selecciona `HyprlandBackend` sem promover capacidades; KWin/Sway intactos.

### Restrições confirmadas

- Sem POC real de compositor: capacidades de produção desactivadas.
- Versão < 0.57.0: dispatch/captura/restauro POC devolvem `Unsupported`.
- Sem serial de monitor fiável: `serialNumber` fica vazio, nunca inventado.
- Nomes de monitor/workspace com espaços: rejeitados pela allowlist fail-closed `[A-Za-z0-9_.:-]`.
- Sem sessão Hyprland real neste ambiente: comportamento de compositor real `unverified`.

### Follow-up obrigatório (Task 5 review): persistência de `windowId`/`legacyWindowId`

`ActivationService::captureWorkspaceLayout()` copiava `info.id` (endereço Hyprland `0x...`) para
`rule.windowId` e `rule.selector.legacyWindowId`. `workspace_repository.cpp`,
`domain/window_selector_json.h` e `application/workspace_serializer.cpp` persistiam/exportavam
esses campos, o que conflituia com a restrição global "nunca persistir address/PID/índice de
monitor ou outro id temporário como identidade".

**Tratamento aplicado (mínimo e explícito):** a captura deixa de persistir ids de sessão quando o
selector tem sinais estáveis, ou quando o id é volátil (`0x...`). Para regras sem sinais estáveis e
com id de sessão não volátil, mantém-se o comportamento legado para não quebrar dados antigos sem
identidade alternativa. A resolução de restauro continua a usar selectores estáveis; `windowId` em
layouts resolvidos em memória é sessão efémera, não identidade persistida nova por captura Hyprland.

**Limitação residual documentada:** dados legados já persistidos podem conter ids de sessão em
`windowId`/`legacyWindowId`; as leituras fazem backfill de `legacyWindowId` a partir de `windowId`
quando vazio (compatibilidade de formato). Estes ids são tratados como pistas de sessão, não como
identidade estável, e não devem ser usados para promover capacidade Hyprland.

### Verificação

- `ctest --preset dev --output-on-failure`: executado na Task 8 (ver report/log desta task).
- `git diff --check`: limpo.
- C++ alterado formatado com `clang-format`.
