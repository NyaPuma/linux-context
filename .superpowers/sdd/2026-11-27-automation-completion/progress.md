# SDD ledger — plan: docs/superpowers/plans/2026-11-27-automation-completion.md

- Worktree: /home/puma/.local/share/opencode/worktree/c6eb2c/phase5-automation (branch a criar: phase5-automation)
- BASE: 64da716
- Baseline: cmake --preset dev + build + ctest 16/16.
- Spec: docs/superpowers/specs/2026-11-27-automation-completion-design.md (builder-check respondido; 9 decisões incorporadas).

## Pre-flight scan

| Tarefas | Produz / consome | Ruling |
|---|---|---|
| T1 → T2/T3/T4 | variáveis, condições, permissões, consentimento | Condições têm `id` UUID; permissões com `permissionsVersion` (0 legacy, 1 explícito); consentimento por `consentRevisionAtGrant`. Custo se errado: quebra de automações antigas ou bypass. |
| T2 → T3/T4 | motor e dispatcher | Dispatcher usa o motor existente; sem duplicar runs; chave de idempotência por automação/rascunho. Custo se errado: execuções em duplicate. |
| T3 → T5 | gatilhos reais | Consentimento gravado e revalidado; `FileAppeared` vigia pasta-mãe; sem root. Custo se errado: watcher inerte ou fuga de path. |
| T4 → T5 | editor e listagem | QML só apresenta; validação em C++. Custo se errado: lógica em QML apanhada na revisão. |
| T1 própria | migração 6 + esquema 4 | Rollback, v1-3 e rejeição v5 testados. |
| T2 própria | substituição/condições/permissões/repetição | Testes com falsos e revalidação da string resolvida. |
| T3 própria | quatro gatilhos | Testes com ficheiro/timer reais e consentimento revogado. |
| T4 própria | editor | Invokables validam; workspace isolado. |
| T5 própria | docs vs comandos | Evidência real; nada presumido. |

Sem contradições entre tarefas.

## Rulings do controller

- Ruling: substituição/condições orientadas a dados, sem expressões JavaScript — custo: menos flexibilidade, mais segurança.
- Ruling: condições com id UUID; acções referenciam ids — custo: mais campos no esquema 4.
- Ruling: `permissionsVersion=0` para automações legadas (comportamento anterior, `setDesktop` ainda confirmável) — custo: permissões antigas não são retroactivamente restritas; documentado.
- Ruling: consentimento por revisão, não booleano isolado — custo: UI e API mais complexas, mas alterações revogam consentimento.
- Ruling: `FileAppeared` vigia pasta-mãe e revalida path após substituição — custo: ligeira complexidade extra.
- Ruling: `SessionStart` cobre todas as automações com consentimento, sem noção de workspace activo — custo: automações de vários workspaces podem disparar; listadas na UI.
- Ruling: repetição só de `Completed` e com novo UUID — custo: impedir bypass de consentimento.
- Ruling: variáveis reservadas `lc.*` só leitura — custo: menos flexibilidade, sem sobreposição por utilizador.
- Ruling: cooldown por chave estável, incluindo rascunhos — custo: editor precisa manter UUID estável.

## Progresso

- Task 1 review: ❌ 1 High (saveAutomation reconstrói automação e apaga campos ao editar pela UI), 1 Medium (condições órfãs aceites), 3 Low. Ruling: corrigir High+Medium antes da Task 2; lows (UUID de id, limites de id, self-heal) diferidos.
- [x] Task 1 — modelo/migração/esquema — complete (commits 64da716..ea2f2ac, fix round clean); ctest 16/16.
- Task 1: minor (carry-forward): action-level `conditions`/`requiredPermissions`/`confirmBeforeRun` não viajam no canal do editor e podem bump consentimento espúrio; ids de acção por índice; `automations()` sem error pointer; comentário sobre preservação exagerado.
- Task 2 review: ⚠️ 2 Medium (caminhos da UI sem chave de cooldown/reentrância; repeat usa permissões obsoletas se repo falhar), 4 Low. Ruling: corrigir os 2 Medium e relógio monotónico/poda do mapa; lows restantes para Tasks 3/4.
- [x] Task 2 — motor — complete (commits ea2f2ac..2395c8a, fix round clean); ctest 16/16.
- Task 2: minor (carry-forward BLOQUEANTE Task 4): QML usa `runDraft` de 5 args com draftId vazio -> sem cooldown/reentrância estável; codificação de 6 campos; `m_lastStartByKey` não limpo no caminho rascunho; `repeat` pós-reinício recusa; action-id por índice.
- [x] Task 3 — gatilhos — complete (commits 2395c8a..020248e, review clean); ctest 17/17, 7 casos automation-triggers.
- Task 3: minor (carry-forward): registos estáticos até `registerTriggers()`; `m_seenPaths` só por caminho; SQLite síncrono no disparo; `cleanPath` não resolve symlinks; cast de revisão.
- Task 4 review: ⚠️ 3 Medium (consentimento re-grantedo na mesma gravação, teste repeat de rascunho divergente, condições extra perdidas), 3 Low. Ruling: corrigir os 3 Medium e os lows Baratos antes da Task 5.
- [x] Task 4 — editor — complete (commits 020248e..bbdb209, fix round clean); dev/release 17/17, real Wayland flow.
- Task 4: minor (carry-forward): validConditionReferences pode rejeitar legados com órfãos; aviso de consentimento mal formulado em automação nova; `consentValid()` lê SQLite na thread UI; clang-tidy exit 1 por flag GCC-only.
- [x] Task 5 — docs/QA/final — ADR-0009, docs e roadmap actualizados, QA dev/release 17/17, análise estática e validadores com saídas reais em `docs/TESTING.md`. Carry-forwards da Task 4 dispostos honestamente em ADR-0009 e `docs/SECURITY_AUDIT.md`.
- FINAL REVIEW — 0 Critical, 3 Important (I1 save re-fires SessionStart; I2 `${var}` trigger path falha reimport; I3 editor não grava condições com placeholder), 7 Minor. Ruling: uma wave única com I1-I3 + minors baratos e 2 nits da Task 5; re-revisão escopada depois.
- Fix waves 5afdaf8 e 0b53a0a: 12/12 achados ADDRESSED, ambas re-revistas limpas; ctest dev/release 17/17, qmllint/format OK. Estado final: 5/5 tarefas completas, pronto para merge/push.
- Riscos finais aceites: auto-disparo no compositor não observado; repeat pós-reinício; rascunhos não repetíveis; leitura SQLite na UI; `${lc.*}` rejeitado na importação (fail-closed); HEAD nos docs é snapshot de QA.
