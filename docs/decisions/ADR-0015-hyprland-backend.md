# ADR-0015 — Backend Hyprland: integração POC-gated com política A1/B1/C1

- Estado: aceite para integração POC-gated; **não** é uma decisão de suporte Hyprland completo
- Data: 2026-12-03
- Relacionado: ADR-0011, ADR-0014, ADR-0004, ADR-0007, `docs/capability-matrix.md`,
  `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/evidence/phase15-hyprland-backend.md`

## Contexto

A Fase 7 (ADR-0011) criou adaptadores de investigação Sway/Hyprland/GNOME sem registo em produção,
sem escrita e com capacidades globais vazias para não-Plasma. A Phase 14 (ADR-0014) integrou o
Sway com policy A1/B1/C1. A Phase 15 evolui apenas o Hyprland: endurece transporte, parsing,
identidade, comandos tipados e o caminho de captura/restauro, mas mantém a regra de não anunciar
capacidade sem prova real. Nesta máquina não há sessão Hyprland real (`HYPRLAND_INSTANCE_SIGNATURE`
ausente, `XDG_CURRENT_DESKTOP=KDE`, `hyprland`/`hyprctl` não instalados; ver
`docs/evidence/phase15-hyprland-backend.md`), pelo que qualquer comportamento de compositor real
permanece `unverified`.

## Decisão

1. **A1 — Capacidade anunciada só com validação explícita.** `CompositorBackends::capabilities()`
   devolve conjunto vazio para `Compositor::Hyprland` por omissão. A selecção em `main.cpp` pode
   instanciar `HyprlandBackend` quando o compositor detectado é Hyprland, mas `ActivationService`
   só anuncia/intersecciona capacidades presentes na policy A1; com policy vazia, o backend não é
   inicializado para acções de janela e a UI reporta «sem backend validado — capacidades por
   validar». Deteção, inicialização ou servidor IPC falso **nunca** promovem capacidades.
2. **Transporte IPC seguro e limitado.** O backend usa apenas o socket de pedidos
   `.socket.sock` sob `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/`; **nunca**
   `.socket2.sock`. Um comando por ligação, fecho obrigatório, timeout 1500 ms, payload máximo
   4 MiB, máximo 2000 itens, texto 4096, caminho 4096, assinatura 1..128 com allowlist
   `[A-Za-z0-9_.-]`. Caminho validado antes de ligar; falhas são fail-closed.
3. **B1 — Identidade de janela falha fechada.** `app_id`/campos de classe e título normalizado
   são usados como sinais de selector; `address`, PID, índice de monitor e outros ids temporários
   **nunca** são persistidos como identidade estável. Janelas sem identidade útil, transientes ou
   com sinais insuficientes são tratadas de forma conservadora/fail-closed.
4. **`dispatch` tipado e seguro.** Não existe shell, `sh -c`, `exec_cmd`, `exec_raw`, `keyword`
   nem API pública de payload arbitrário. `HyprlandCommandBuilder` só produz as quatro formas
   confirmadas de escrita: `dispatch hl.dsp.window.move`/`resize` com selector `address:0x...`,
   `relative = false`, e movimento para monitor/workspace nomeado. Endereços são validados
   (`0x` + hex 1..16), coordenadas/dimensões têm limites, e nomes de monitor/workspace usam
   allowlist estrita `[A-Za-z0-9_.:-]` (1..255); nomes com espaços são rejeitados. Respostas
   `ok`/erro são validadas; falha/malformed é fail-closed.
5. **Versão mínima para escrita.** Dispatch/captura/restauro POC exigem versão Hyprland
   documentada >= 0.57.0; abaixo disso o backend devolve `Unsupported` com diagnóstico honesto.
   A versão é lida por `j/version` e nunca é inventada.
6. **C1 — Captura/restauro POC-gated com preflight tudo-ou-nada.** `captureLayout`/`restoreLayout`
   devolvem `Unsupported` com diagnóstico honesto enquanto o POC de escrita não estiver
   explicitamente habilitado. A habilitação existe apenas como seam de teste
   (`setWritePocEnabledForTests`); fake IPC não é prova de compositor real. No caminho POC, a
   captura reutiliza inventário read-only e não persiste ids de sessão voláteis como identidade.
   O restauro valida todo o preflight antes do primeiro dispatch: resolve regras, confirma
   janelas/outputs/workspaces no inventário actual e constrói todos os payloads tipados. Qualquer
   falha de preflight resulta em `Failed` com zero comandos enviados. Se falhar depois do primeiro
   envio, o backend pára e reporta falha parcial com detalhe (comandos concluídos/total,
   regra/comando em falha) e declara explicitamente **sem rollback**.
7. **Sem serial de monitor.** O inventário Hyprland não fornece número de série fiável para
   monitores; `serialNumber` é deixado vazio e não é inventado.

## Consequências

- O Hyprland deixa de ser apenas «investigação read-only» no código: existe seleção de backend,
  builder tipado e caminho POC-gated de captura/restauro, mas **a capacidade permanece não
  anunciada em produção** (A1).
- O comportamento Hyprland é `unit-tested` contra servidor IPC falso (transporte, parsing,
  builder, dispatch, preflight C1, política A1). Isto **não** prova comportamento em compositor
  Hyprland real.
- Sem sessão Hyprland real neste ambiente, versão/protocolo/comportamento real são `unverified`.
  Antes de anunciar capacidades, é obrigatória POC em sessão Hyprland real com evidência
  reproduzível.
- KWin e Sway não são alterados por esta integração; GNOME e outros não-Plasma mantêm o estado
  anterior.
- Captura de layouts deixa de persistir `windowId`/`legacyWindowId` de sessão quando o selector
  tem sinais estáveis, ou quando o id é volátil (`0x...`), reduzindo o risco de persistir
  endereços Hyprland como identidade. Dados legados já persistidos podem ainda conter ids de
  sessão; o restauro continua a tratá-los como pistas de sessão, não como identidade estável.

## Limitações e próximos passos

- `unverified`: sessão Hyprland real, versão Hyprland, semântica real de `hl.dsp.*`, outputs/
  workspaces reais, XWayland/Wayland nativo em compositor real, topologia dinâmica, escala mista
  e dois monitores físicos.
- Nomes de workspace/monitor com espaços permanecem rejeitados pela allowlist fail-closed até
  haver sintaxe confirmada e segura.
- Próximo passo: executar POC controlada em sessão Hyprland real, recolher evidência, e só então
  propor alteração explícita da policy A1 para capacidades comprovadas.

## Verificação

- `ctest --preset dev --output-on-failure` (ou alvo `hyprland-backend` e alvos afectados) passa.
- `git diff --check` limpo.
- Código C++ alterado formatado com `clang-format`.
- Estado honesto: "Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`".
