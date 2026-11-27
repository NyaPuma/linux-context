# SDD ledger — plan: docs/superpowers/plans/2026-11-27-layout-editor.md

- Worktree: /home/puma/.local/share/opencode/worktree/c6eb2c/phase4-layout-editor (branch a criar: phase4-layout-editor)
- BASE: 086efb4
- Baseline: cmake --preset dev + build + ctest 15/15.
- Spec: docs/superpowers/specs/2026-11-27-layout-editor-design.md (builder-check respondido; 5 decisões incorporadas).

## Pre-flight scan

| Tarefas | Produz / consome | Ruling |
|---|---|---|
| T1 → T2/T3/T4 | `LayoutProfile`, `UserMatchRule`, migração 5, esquema 3 | Perfis ligados ao workspace, não à linha volátil de `window_layouts`; recaptura nunca apaga perfis. Custo se errado: perda de dados, apanhada pelo teste de recaptura. |
| T2 → T4 | regras do utilizador no matcher | `userRuleId` é etiqueta, não fonte de confiança; só arestas `Exact`/`High`. Custo se errado: regra fraca moveria janela errada, apanhada pelo teste de ambiguidade. |
| T3 → T4 | `listDisplays` + `LayoutCompatibility` | `desktopCount` vem de `workspace.desktops.length`; script desactualizado = `unsupported`, nunca lista inventada. Custo se errado: falso sucesso de compatibilidade. |
| T4 → T5 | invokables do serviço/modelo | QML apenas apresenta; validação em C++. Custo se errado: regra de negócio em QML, apanhada na revisão. |
| T5 → T6 | capturas e estado real | Sem afirmação de dois monitores físicos; Fase 4 marcada só com evidência. Custo se errado: documentação falsa. |
| T1 própria | migração 5 + esquema 3 vs testes | Consistente; rollback e versões futuras testados. |
| T2 própria | 6 testes vs regras | Consistente. |
| T3 própria | comando e compatibilidade vs testes | Consistente; `node --check` complementa. |
| T4 própria | perfil automático vs activação | Consistente; sem diálogo no meio da activação. |
| T5 própria | editor vs validação C++ | Consistente. |
| T6 própria | docs vs comandos reais | Consistente. |

Sem contradições entre tarefas. Nenhum teste mandatado que apenas verifique ausência de crash.

## Rulings do controller

- Ruling: editor de formulário em vez de canvas drag-and-drop — Wayland não permite manipulação arbitrária e seria reformulação ampla. Custo se errado: retrabalho de UI.
- Ruling: perfis pertencem ao workspace; `window_layouts` mantém-se para legado. Custo se errado: perda de perfis na recaptura.
- Ruling: regras do utilizador por igualdade exacta, sem regex/wildcards. Custo se errado: ambiguidade ou injecção.
- Ruling: `listDisplays` inclui `desktopCount`; compatibilidade falha fechada. Custo se errado: mover para desktop inexistente.
- Ruling: restauro auto-selecciona perfil compatível; escolha manual só por invokable explícito. Custo se errado: activação interrompida por diálogo.
- Ruling: identidade de saída serial→nome→índice legado; escala em porcentagem inteira. Custo se errado: perfis falsamente incompatíveis.

## Progresso

- [x] Task 1 — modelo/migração/esquema — complete (commits 086efb4..b9a7d31, review clean); ctest 15/15.
- Task 1: minor (carry-forward): doc design ainda diz FK para `window_layouts` (corrigir na Task 6); mensagens de erro sobre escrevidas; `safeRuleText` não aplicado em `saveProfile`/`saveUserRule` — a validação do editor (Task 5) tem de aplicar antes de gravar.
- [x] Task 2 — regras do utilizador — complete (commits b9a7d31..37fff00, review clean); ctest 15/15.
- Task 2: minor (deferred): reason `user-rule:<id>` vira contrato de facto — documentar `startsWith`; teste `weakAndProbableAreNeverPromotedByUserRules` não aplica regra; duplicados de id silenciosamente last-wins; `userRuleId` no selector não passa por `safeRuleText`.
- [x] Task 3 — listDisplays/compatibilidade — complete (commits 37fff00..186cfbc, review clean); ctest 16/16, node --check OK.
- Task 3: minor (carry-forward): compatibilidade não valida `outputName`/`outputSerial` por regra; perfil com zero regras é "compatible"; `desktopCount` tem duas fontes (argumento é autoritativo); `listDisplays` não corrido em KWin real (verificar na Task 6).
- [x] Task 4 — serviços — complete (commits 186cfbc..ba57e57, review clean); ctest 16/16, activation 47/47.
- Task 4: minor (carry-forward): validar/regenerar `profile.id`/`userRule.id` no editor; testar isolamento entre workspaces com id falso; precheck IdentifyDisplays assimétrico na captura (falha segura); ruído de formatação.
- [x] Task 5 — editor visual — complete (commits ba57e57..b024551, review clean); ctest 16/16, qmllint OK, capturas reais via spectacle.
- Task 5: minor (carry-forward): legenda de `task5-editor-success-dark.png` errada (mostra Validate, não Save); sem captura do estado "Disposição guardada"; delete de perfis/regras persistentes não ligado; `saveLayoutDraft` não transaccional; tema Light mantém campos escuros (documentado).
- [x] Task 6 — docs/QA/final — complete (HEAD b024551); ADR-0008 + docs actualizados; dev/release
  16/16 (3,88 s / 6,30 s), format/clazy/tidy/qmllint/validadores sem erros; legenda corrigida e
  sem captura nova. Relatório em `task-6-report.md`.
- Task 6: encerrados os carry-forwards — FK corrigido no design (só `workspaces`), reason
  `user-rule:<id>` documentado com `startsWith`, `userRuleId` sem `safeRuleText` documentado,
  legenda de `task5-editor-success-dark.png` corrigida e ausência de captura «Disposição guardada.»
  registada, remoção sem UI e `saveLayoutDraft` não transaccional documentados como limitações.
- Task 6: pendências reais para a próxima fase — `listDisplays` e restauro por perfil em KWin real,
  dois monitores físicos/escala mista, GTK/XWayland, remoção na UI, transacção da gravação e
  campos escuros no tema `Light`. Nenhuma funcionalidade de Phase 5/compositores adicionada.
- Task 6 review: 3 Low nits (linha de build dev vs release, contagem avisos clazy, cabeçalho screenshots).
- FINAL REVIEW — 1 Critical (export da app omite perfis/regras -> perda de dados), 2 Important (`userRuleId` sem UI; recovery/delete só API), 4 Minor. Ruling: uma wave única com C1/I1/I2/M1-M4 + nits; depois re-revisão escopada, sem segunda wave.
- Fix wave 3f911c0..3c447c2: 8/8 findings ADDRESSED, re-review clean; ctest dev/release 16/16, qmllint/qmlcachegen/format OK. Estado final: 6/6 tarefas completas, pronto para merge/push.
- Riscos finais aceites: botões/campo novos sem revalidação AT-SPI; remoção de rascunho de regra com id gerado por verificar; erro reutilizado em cinco cargas na exportação; status de substituição de regras emitido antes do save.
