# SDD ledger — plan: docs/superpowers/plans/2026-11-27-real-world-validation.md

- Worktree: /home/puma/.local/share/opencode/worktree/c6eb2c/phase32-real-validation (branch a criar: phase32-real-validation)
- BASE: ca75f00
- Baseline: cmake --preset dev + build + ctest 14/14; sessão Wayland live disponível; kwin-mcp e node disponíveis.
- Spec: docs/superpowers/specs/2026-11-27-real-world-validation-design.md (builder-check fechado; 5 decisões do autor incorporadas).

## Pre-flight scan

| Tarefas | Produz / consome | Achado e ruling |
|---|---|---|
| T1 → T4/T6 | matcher global com mesmo contrato | Ruling: `match()` continua a devolver um `WindowMatch` por selector; nenhum resultado parcial. Custo se errado: quebra do tracker/progresso apanhada pelo ctest. |
| T2 → T3/T4 | `InstanceController` e serviço `org.linuxcontext.App` | Ruling: o guard é registado antes da inicialização do backend; segunda instância sai sem tocar no `org.linuxcontext.Agent`. Custo se errado: «Backend indisponível» persiste, apanhado no teste real. |
| T2 → T4 | `raiseRequested` ligado no QML | Ruling: QML apenas chama `root.requestActivate()`; nenhuma regra de negócio no QML. Custo se errado: Raise sem efeito observável. |
| T3 → T2/T4 | limites D-Bus e `0600` | Ruling: verificação por `QDBusContext::calledFromDBus()` preserva testes directos; script KWin fica 0644. Custo se errado: testes directos quebram ou KWin não lê o script. |
| T4 → T6 | evidência real no TESTING | Ruling: só janelas abertas pelo procedimento são fechadas; nunca janelas do utilizador. Custo se errado: perda de dados do utilizador — inaceitável. |
| T5 → T6 | matriz/distinção KWin virtual vs físico | Ruling: nunca afirmar dois monitores físicos sem evidência. Custo se errado: documentação falsa. |
| T1 própria | 5 testes adversariais vs algoritmo | Consistente; empate global e único testados. |
| T2 própria | teste com barramento real vs guard | Consistente; nome único por teste evita colisão. |
| T3 própria | testes de limite/permissões vs implementação | Consistente. |
| T4 própria | procedimento vs evidência | Consistente. |
| T5 própria | sessão virtual 2 outputs vs docs | Consistente; fall-back de "não validado" explícito. |
| T6 própria | docs vs comandos reais | Consistente. |

Sem contradições. Nenhum teste mandatado que apenas verifique ausência de crash.

## Rulings do controller

- Ruling: matching global com arestas só Exact/High — corrige empate local com solução global única sem baixar o limiar de confiança. Custo se errado: retrabalho do matcher.
- Ruling: instância única via `org.linuxcontext.App.Raise()` com efeito real — alternativa `QLocalServer` rejeitada. Custo se errado: segunda instância continua enganosa.
- Ruling: verificação de peer com `calledFromDBus()` — chamadas directas de teste continuam válidas. Custo se errado: testes de adaptor quebrariam.
- Ruling: `0600` em SQLite/KConfig; script KWin 0644 — o compositor precisa de ler. Custo se errado: KWin não carrega o script.
- Ruling: ciclo real na sessão live só com janelas do procedimento. Custo se errado: risco inaceitável para o utilizador.
- Ruling: dois ecrãs em KWin virtual, nunca mock; se indisponível, documentar. Custo se errado: afirmação falsa de suporte multi-monitor.

## Progresso

- Task 1 review: ⚠️ 1 Medium (orçamento 20k estados -> ambiguidade falsa em grafos densos), 3 Low. Ruling: corrigir o Medium; lows (matchedWindowId em Weak/Probable, teste com reason negativo, ROADMAP) ficam para revisão final.
- Task 1: fix rounds 1-2/5 (commits 4efb592..f1b39b9), ambas re-revistas limpas; ctest 14/14, dense 16x16 resolve, 32x32 all-High ambiguo em ~0.4s.
- [x] Task 1 — atribuição global — complete (commits ca75f00..f1b39b9, review clean).
- Task 1: minor (deferred): teste de tempo <2000ms pode ser sensível a CI carregado; RSS de pico não medido; limites 100k/1M falham conservativamente em grafos muito grandes.
- Task 2 review: ❌ 1 High (`unloadScript("linux-context")` não corresponde ao plugin name usado no load = caminho completo; script fica carregado), 2 Medium (Raise não muda foco real; teste usa conflito de object path na mesma conexão), 1 Low. Ruling: corrigir High e reforçar teste; Raise passa a ser "sinal + show/raise" com limitação documentada por política do compositor.
- [x] Task 2 — instância única — complete (commits f1b39b9..e57f542, fix round clean); ctest 15/15; live isScriptLoaded(path) true→false.
- Task 2: minor (deferred): design ainda diz "apenas o script linux-context" em vez do caminho; relatório sobre ADR-0004; teste de conflito pode passar por outro motivo; shutdown até ~6s se KWin travar; foco real depende de política do compositor.
- Task 3 review: ⚠️ 2 Medium (`NextCommand()` sem verificação de UID; auditoria com residual contraditório sobre segunda instância), 4 Low. Ruling: corrigir os 2 Medium; lows (setPermissions ignorado, -wal/-shm recreados, refs desactualizadas, XDG_CONFIG_HOME leak) incluir se Baratos.
- [x] Task 3 — segurança — complete (commits e57f542..31e4fc7, fix round clean); ctest 15/15, window-protocol 28+.
- Task 3: minor (deferred): -wal/-shm recreados após checkpoint herdam umask (documentado); chamador UID estrangeiro real não exercitado (CAP_SETUID); 2 refs de linha na auditoria imprecisas; `copyResource()` setPermissions não verificado; NextCommand faz 2 queries D-Bus síncronas por poll.
- Task 4 review: ⚠️ 1 Medium (geometry final e janelas pré-existentes inalteradas sem log `window_geometry` guardado), 4 Low. Ruling: repetir ciclo C guardando baseline/final; corrigir PID, "recompilado", paths e alegações sem artefacto.
- [x] Task 4 — integração real — complete (commits 31e4fc7..348e9c8, fix round clean); ciclo real 5 janelas, novos IDs, geometria final idêntica com log `p32c-final-geometry.log`.
- Task 4: minor (deferred): log é transcrição operatória não artefacto independente; replay reutilizou contexto importado; geometria por `window_geometry` não comparação de pixels.
- Task 5 review: ⚠️ 2 Medium (geometria final `(300,150 640x420)` sem artefacto `window_geometry`; mudança de ordem não exercitada apesar de sessão funcional), 3 Low. Ruling: guardar geometria real e tentar reordenação; se impossível em KWin virtual, documentar razão exacta.
- [x] Task 5 — dois ecrãs — complete (commits 348e9c8..25ee669, fix round clean); KWin virtual real 2 outputs, move por nome discriminante, reordenação espacial kscreen-doctor, serial vazio e monitores físicos por validar.
- Task 5: minor (deferred): frase ligeiramente stale sobre reordenação em observação específica; typo "scriptos"; ordem numérica de screen e monitors físicos sem evidência.
- Final review: 0 Critical/Important; M1-M4 documentais/artefactos antes do merge; M5/M6 opcionais. Ruling: uma fix wave com M1-M6 + nits da Task 6, depois re-revisão única.
- [x] Task 6 — docs/QA/final (BASE 25ee669; fix wave final concluída; detalhe no apêndice de `task-6-report.md`)
- Fix wave final: M1-M6 e nits da Task 6 fechados; `ctest` dev/release 15/15; relatórios Task 1/2/3 e este ledger passam a ser cometidos com `git add -f` (o directório `.superpowers/` é ignorado).
- Final re-review (3d2d904..b36eff4): 14/14 itens ADDRESSED, sem nova breakage; gate final passa. Estado: 6/6 tarefas completas, pronto para merge/push.
