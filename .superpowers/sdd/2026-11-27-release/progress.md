# SDD ledger — plan: docs/superpowers/plans/2026-11-27-release.md

- Worktree: /home/puma/.local/share/opencode/worktree/c6eb2c/phase8-release (branch a criar: phase8-release)
- BASE: 28fb80f
- Baseline: cmake --preset dev + build + ctest 21/21.
- Spec: docs/superpowers/specs/2026-11-27-release-design.md (builder-check respondido; 3 decisões incorporadas).
- Ambiente: sem flatpak-builder; sem chave de assinatura decidida; CI remoto não executável; apenas Arch/CachyOS + Plasma Wayland validados.

## Pre-flight scan

| Tarefas | Produz / consome | Ruling |
|---|---|---|
| T1 → T4 | slots de upgrade/recuperação | Sem novo alvo CTest; QA mantém 21/21. Custo se errado: contagem errada. |
| T2 → T3/T4 | inventário de dependências | Licenças reais de `pacman -Qi`, não suposição. Custo se errado: atribuição legal falsa. |
| T3 → T4 | guia/notas/política | Nome/domínio permanecem bloqueados; Issues do remote real. Custo se errado: identidade falsificada. |
| T4 → docs | processo de release | Flatpak/assinatura/CI/outras distros marcados como não executados. Custo se errado: sucesso inventado. |

Sem contradições entre tarefas.

## Rulings do controller

- Ruling: slots no target existente em vez de novo alvo — custo: nenhum.
- Ruling: dados representativos construídos no teste, sem BD publicada — custo: não prova upgrade de uma release real (inexistente).
- Ruling: identidade/domínio mantidos provisórios — custo: publicação bloqueada até confirmação.
- Ruling: licenças de dependências lidas de `pacman -Qi` — custo: nenhum.
- Ruling: Flatpak/CI/assinatura/outras distros documentados como bloqueio — custo: checklist incompleta, mas honesta.

## Progresso

- [x] Task 1 — upgrade/recuperação — complete (commits 28fb80f..f76b81a, review clean); ctest 21/21, schema-migrations 20 slots (+init/cleanup).
- Task 1: minor (carry-forward): fixture v1 não regista versão em `schema_migrations`; "v1-shaped → v6", não BD real publicada.
- [x] Task 2 — dependências/licenças — complete (commits f76b81a..97bb239, review pass); ctest 21/21, 16 pacotes auditados.
- Task 2: carry-forward: `RELEASE_CHECKLIST.md:52` frase antiga contradiz auditoria concluída; exemplo de licença no design omite LicenseRef-Qt-Commercial; `qt6-tools` purpose inferido; checklist 19/19 vs 21/21. Corrigir na wave final.
- [x] Task 3 — guia/notas/política — complete (commits 97bb239..8145dd1, review pass); ctest 21/21, quatro docs novos.
- Task 3: carry-forward para wave final: `kwin_x11 --version` inexistente; README diz Fase 8 só após POCs; `0600` dito absoluto mas é best-effort; design license example incompleto; `qmllint` path; wording "customizações de topic"; RELEASE_CHECKLIST:52 contradição.
- [x] Task 4 — processo/QA final — complete; docs/RELEASE_PROCESS.md, QA real dev 21/21 e release
  21/21, análise estática/validadores/CLI sem erros; relatório em task-4-report.md.
- Task 4: carry-forwards corrigidos (licenças/checklist, exemplo do design, qt6-tools, transcrição
  do pacman no relatório Task 2, kwin_wayland, README Fase 8, 0600 best-effort, caminho do
  qmllint, «customizações de topic»). Bloqueios mantidos: assinatura/Flatpak/CI/outras distros/
  identidade.
- FINAL REVIEW — 0 Critical/Important, 6 Minor editoriais; Ruling: wave única antes do merge, re-revisão depois.
- [ ] Task 4 — processo/QA final (BASE 8145dd1; fix wave pendente)
- Fix wave 74b7356: 10/10 itens editoriais ADDRESSED, re-review clean; ctest dev/release 21/21, diff-check limpo.
- Estado final: 4/4 tarefas completas, pronto para merge/push. Bloqueios de publicação mantidos: identidade/domínio, Flatpak, CI remoto, assinatura, outras distros e POCs por compositor.
