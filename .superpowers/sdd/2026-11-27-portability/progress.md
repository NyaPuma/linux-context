# SDD ledger — plan: docs/superpowers/plans/2026-11-27-portability.md

- Worktree: /home/puma/.local/share/opencode/worktree/c6eb2c/phase7-portability (branch a criar: phase7-portability)
- BASE: e331b39
- Baseline: cmake --preset dev + build + ctest 19/19.
- Spec: docs/superpowers/specs/2026-11-27-portability-design.md (builder-check respondido; 5 decisões incorporadas).
- Ambiente: sem sway/hyprland/gnome-shell/weston/Xvfb; apenas Plasma Wayland. POC real noutro compositor impossível aqui.

## Pre-flight scan

| Tarefas | Produz / consome | Ruling |
|---|---|---|
| T1 → T3/T4 | `backendVersion()` e SwayBackend | Port acrescenta virtual default; assinaturas existentes intactas. Custo se errado: quebra de compatibilidade. |
| T2 → T3/T4 | HyprlandBackend | Protocolo verificado no `hyprctl` oficial; fake segue o mesmo framing. Custo se errado: teste valida protocolo inexistente. |
| T3 → T4 | matriz e adaptador GNOME | Matriz continua vazia para não-Plasma; nenhuma UI nova. Custo se errado: suporte fingido. |
| T1/T2 → T4 | documentação | Quatro graus de evidência; fake IPC ≠ compositor. Custo se errado: documentação falsa. |
| T1 própria | fake IPC i3 | Testes com framing documentado. |
| T2 própria | fake IPC Hyprland | Testes com comando cru + read-to-EOF. |
| T3 própria | GNOME Unsupported | Sem D-Bus arbitrário. |
| T4 própria | docs vs comandos | Nada presumido. |

Sem contradições entre tarefas.

## Rulings do controller

- Ruling: backends somente leitura sem wiring — custo: não usados em produção até POC, mas sem risco de mover janela errada.
- Ruling: Hyprland com um comando por conexão e leitura até EOF (verificado no código oficial) — custo: mais conexões, mas protocolo real.
- Ruling: `captureLayout`/`restoreLayout` Unsupported fora do KWin — custo: nenhuma recuperação noutros compositores por agora.
- Ruling: versão via `backendVersion()` opcional — custo: pequena extensão do port.
- Ruling: IDs de janela apenas de sessão — custo: nenhuma chave persistida inválida.
- Ruling: matriz vazia e docs `unverified` — custo: nenhum suporte anunciado sem POC.

## Progresso

- Task 1 review: ⚠️ 1 Medium (`serialNumber` preenchido contra decisão do desenho), 4 Low. Ruling: corrigir serial/versão/precisão/contagem antes da Task 2.
- [x] Task 1 — Sway — complete (commits e331b39..6348a6e, fix round clean); ctest 20/20, sway-backend 11 casos, IPC falso apenas.
- Task 1: minor (carry-forward): `boundedInt()` trunca/clampa; um ID inválido aborta árvore; serial vazio impede matching por serial (sem wiring); sem POC real.
- Task 2 review: ⚠️ 1 Medium (`resourceName` vazio), 5 Low. Ruling: corrigir resourceName, teste >4 MiB, contagem workspaces fail-closed e contagem de casos.
- [x] Task 2 — Hyprland — complete (commits 6348a6e..567a3aa, fix round + micro-fix clean); ctest 21/21, fake IPC apenas.
- Task 2: minor (carry-forward): `resourceName == resourceClass` (uma só classe Hyprland); `countWorkspaces` fail-closed pode rejeitar shapes futuros; sem POC real.
- [x] Task 3 — GNOME/matriz — complete (commits 567a3aa..2876ab4, fix round clean); ctest 21/21, matriz não-Plasma vazia.
- Task 3: minor (carry-forward): GNOME sem wiring, sem D-Bus spy; clang-tidy/relase para Task 4; contagem 20+1 esclarecida.
- FINAL REVIEW — 0 Critical, 2 Important (Sway fail-open; Qt Network/sway em produção contra ADR), 6 Minor. Ruling: uma wave única com todos + correcção dos números de QA da Task 4; re-revisão depois.
- Fix waves 2b67e3c e de61b0a: todos os achados ADDRESSED, re-revisões limpas; ctest dev/release 21/21. Estado: 4/4 tarefas completas, pronto para merge/push.
- Riscos finais aceites: nenhum POC real noutro compositor; adaptadores não ligados à UI; IPC falso é `unit-tested` apenas; Sway/Hyprland/GNOME `unverified`.
- [x] Task 4 — docs/QA/final (BASE 2876ab4; fix wave concluída — relatório em `task-4-report.md`)
