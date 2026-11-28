# SDD ledger — plan: docs/superpowers/plans/2026-11-27-extension-completion.md

- Worktree: /home/puma/.local/share/opencode/worktree/c6eb2c/phase6-extensibility (branch a criar: phase6-extensibility)
- BASE: 43f7115
- Baseline: cmake --preset dev + build + ctest 17/17.
- Spec: docs/superpowers/specs/2026-11-27-extension-completion-design.md (builder-check respondido; 4 decisões incorporadas).

## Pre-flight scan

| Tarefas | Produz / consome | Ruling |
|---|---|---|
| T1 → T2 | sinal `globalActivationRequested` | QML encaminha pelo fluxo de confirmação existente; C++ nunca decide activar directamente. Custo se errado: preference de confirmação ignorada. |
| T1 → T4 | manager e sync | Documentar registo/remoção e ausência de atalho por omissão. Custo se errado: atalhos órfãos. |
| T2 → T4 | menu contextual | Reutilizar diálogos existentes para acções destrutivas; sem nova lógica em QML. Custo se errado: remoção sem confirmação. |
| T3 → T4 | CLI e exemplos | Reutilizar `PluginManifest::parse`; nenhum código executado. Custo se errado: validação divergente. |
| T1 própria | atalhos vs confirmação/conflito/sync | Testes com objectName único; `isGlobalShortcutAvailable`. |
| T2 própria | menu vs acções | qmlcachegen + Wayland real. |
| T3 própria | CLI vs parser | Testes de valid/template. |
| T4 própria | docs vs comandos | Evidência real; sem plugins executados. |

Sem contradições entre tarefas.

## Rulings do controller

- Ruling: `KGlobalAccel` em vez de dependência externa — custo: comportamento dependente do KDE, mas é o alvo do projecto.
- Ruling: atalho global com confirmação — custo: mais um passo para o utilizador, mas respeita preferência e segurança.
- Ruling: configuração in-app + `sync()` — custo: mais código de gestão, evita atalhos órfãos.
- Ruling: conflito externo recusado sem roubo — custo: utilizador tem de escolher outro atalho.
- Ruling: plugins continuam declarativos — custo: nenhuma extensão executável nesta fase; decisão de segurança ADR-0001.
- Ruling: CLI C++ reutiliza o parser — custo: pequeno binário extra;evita divergência de validação.

## Progresso

- Task 1 review: ❌ 2 High (destructor apaga atalhos persistidos; restore rejeitado como conflito próprio), 3 Medium. Ruling: corrigir antes da Task 2; teste de persistência obrigatório.
- Task 1 fix round 1: ✅ H1/H2/M1/M2/M3/M4 corrigidos; 11/11 casos, ctest 18/18; persistência e despacho D-Bus testados.
- [x] Task 1 — atalhos globais — complete (commits 43f7115..5f884eb, fix round clean); ctest 18/18, global-shortcuts 11/11 com persistência e dispatch D-Bus reais.
- Task 1: minor (carry-forward): comentário de `unregisterAll()` enganoso (limpa só sequências); persistência depende de kglobalacceld; teste D-Bus usa applicationName por omissão; roubo cross-process por seam.
- [x] Task 2 — acções rápidas/menu — complete (commits 5f884eb..82bf231, review clean); ctest 18/18, qmllint 0, capturas reais do menu e confirmações.
- Task 2: minor (carry-forward): tema escuro, escala 150% e navegação por teclado dentro do menu não exercitados; algumas observações AT-SPI sem artefacto cometido.
- [x] Task 3 — ferramentas plugins — complete (commits 82bf231..c5dda0a, review clean); ctest 19/19, exemplos validados pela CLI.
- Task 3: minor (carry-forward): doc diz "não diverge da descoberta" mas CLI não aplica limite 256 KiB/ IDs duplicados; `--validate` usa `readAll()` sem limite; caminho do binário no report errado.
- [x] Task 4 — docs/ADR-0010/QA final — 19/19 dev e release, validadores e estática sem erros, capturas task2 reutilizadas (nenhuma nova). Relatório em task-4-report.md.
- FINAL REVIEW — 1 Critical (falta `kglobalaccel` em CI/README), 2 Important (teste sem graceful degradation; evidência smoke rotulada como compositor), 4 Minor. Ruling: wave única com C1/I1/I2 + nits baratos; re-revisão depois.
- Fix waves e6b4b19 e f8f6265: 10/10 achados + nit de contagens ADDRESSED, re-revisões limpas; ctest dev/release 19/19. Estado: 4/4 tarefas completas, pronto para merge/push.
- Riscos finais: CI real não corrido em contentor; kcm alterado em runtime não re-lido; conflito cross-process por seam; dark/150%/navegação por setas no menu por verificar; nenhum plugin executado por decisão.

## Task 4 — disposição dos carry-forwards

- Task 1: comentário de `unregisterAll()` corrigido no código; persistência dependente do kglobalacceld, `applicationName` por omissão no teste D-Bus e conflito por seam documentados em ADR-0010/SECURITY_AUDIT/TESTING.
- Task 2: tema escuro, escala 150 %, setas/Enter no menu e artefactos AT-SPI parciais registados como `unverified`; nenhuma captura nova nesta task.
- Task 3: `docs/PLUGIN_DEVELOPMENT.md` corrigido (binário `build/dev/bin/plugin_tool`); limite 256 KiB partilhado e aplicado antes de `readAll()` com novo teste; IDs duplicados ficaram explícitos como regra só da descoberta.
