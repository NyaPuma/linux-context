# Phase 14 — Sway backend: evidência e estado (Task 7)

- Data: 2026-12-02
- Worktree: `/home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend`
- Branch: `phase14-sway-backend`
- Âmbito desta task: documentação/evidência apenas (sem alterações de C++/QML)

## Ambiente

- Sistema: CachyOS/Arch Linux (ver `<env>` da sessão), sessão Wayland (`XDG_SESSION_TYPE=wayland`).
- Auditoria Sway local: `docs/evidence/phase14-sway-environment.md` regista `SWAYSOCK=` vazio,
  `sway not installed`, `swaymsg unavailable`.
- **Sem sessão Sway real nesta máquina.** Qualquer comportamento de compositor Sway real é
  `unverified`.

## Comandos executados nesta task

```bash
git diff --check
ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure
```

## Resultados

### `git diff --check`

Limpo após as edições de documentação (sem erros de whitespace/diff).

### CTest alvo (preset dev)

```text
Test project /home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend/build/dev
    Start  6: activation-service
1/4 Test  #6: activation-service ...............   Passed    0.79 sec
    Start  7: window-protocol
2/4 Test  #7: window-protocol ..................   Passed    0.73 sec
    Start 13: compositor-backends
3/4 Test #13: compositor-backends ..............   Passed    0.01 sec
    Start 21: sway-backend
4/4 Test #21: sway-backend .....................   Passed    9.34 sec

100% tests passed out of 4

Total Test time (real) =  10.87 sec
```

### Build / lint

- Não houve alterações de C++/QML nesta task; não foram executados rebuild completo, clang-tidy,
  clazy, qmllint ou suite CTest completa como parte desta task de documentação.
- A validação de código das Tasks 1-6 está registada nos relatórios de task em
  `.superpowers/sdd/2026-12-02-sway-backend-phase14/task-{1..6}-report.md`.

## Estado implementado (resumo factual)

- **A1:** `CompositorBackends::capabilities(Compositor::Sway)` devolve vazio por omissão; sem
  capacidades Sway anunciadas em produção. Deteção/init/IPC falso não promovem capacidades.
- **B1:** identidade fail-closed; `app_id` primário; XWayland via
  `window_properties.class/instance`; `con_id`/PID apenas sessão, nunca persistidos.
- **C1:** captura/restauro POC-gated por seam de teste; preflight tudo-ou-nada antes do primeiro
  `RUN_COMMAND`; falha após envio reportada como parcial, sem rollback.
- **RUN_COMMAND:** `SwayCommandBuilder` tipado, sem shell/payload arbitrário/API pública; allowlist,
  limites, inventário pré-validado; validação de resposta fail-closed.
- `main.cpp` selecciona `SwayBackend` para `Compositor::Sway`, mas `ActivationService` não anuncia
  capacidades sem policy A1 validada.

## Não verificado (`unverified`)

- Sessão Sway real, versão Sway/protocolo em compositor real, semântica real de `GET_*` e
  `RUN_COMMAND`.
- Identidade B1 observada em Sway real (Wayland nativo e XWayland).
- Captura/restauro real, movimento de janelas, switch/move desktop em Sway real.
- Outputs/workspaces reais, `current_workspace`, serial, escala mista, topologia dinâmica, dois
  monitores físicos.
- Qualquer comportamento fora do IPC falso usado nos testes.

## Não anunciado em produção

- Capacidades Sway permanecem **não anunciadas** (A1). Nenhum suporte Sway completo é reivindicado.
  Antes de anunciar, é necessária POC controlada em sessão Sway real com evidência reproduzível e
  alteração explícita da policy.
