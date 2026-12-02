# ADR-0014 — Backend Sway: integração POC-gated com política A1/B1/C1

- Estado: aceite para integração POC-gated; **não** é uma decisão de suporte Sway completo
- Data: 2026-12-02
- Relacionado: ADR-0011, ADR-0004, ADR-0005, ADR-0007, `docs/capability-matrix.md`,
  `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/evidence/phase14-sway-environment.md`, `docs/evidence/phase14-sway-backend.md`

## Contexto

A Fase 7 (ADR-0011) criou adaptadores de investigação Sway/Hyprland/GNOME sem registo em produção,
sem movimento de janelas e com capacidades globais vazias para não-Plasma. A Phase 14 evolui apenas
o Sway: endurece parsing, identidade, comandos e o caminho de restauro, mas mantém a regra de não
anunciar capacidade sem prova real. Nesta máquina não há sessão Sway real (`SWAYSOCK` vazio,
`sway`/`swaymsg` não instalados; ver `docs/evidence/phase14-sway-environment.md`), pelo que
qualquer comportamento de compositor real permanece `unverified`.

## Decisão

1. **A1 — Capacidade anunciada só com validação explícita.** `CompositorBackends::capabilities()`
   devolve conjunto vazio para `Compositor::Sway` por omissão. A selecção em `main.cpp` pode
   instanciar `SwayBackend` quando o compositor detectado é Sway, mas `ActivationService` só
   anuncia/intersecciona capacidades presentes na policy A1; com policy vazia, o backend não é
   inicializado para acções de janela e a UI reporta «sem backend validado — capacidades por
   validar». Deteção, inicialização ou servidor IPC falso **nunca** promovem capacidades.
2. **B1 — Identidade de janela falha fechada.** Para nós nativos Wayland, `app_id` é a identidade
   primária e mapeia para `resourceClass`/`resourceName`. Para XWayland, `window_properties.class`
   e `window_properties.instance` mapeiam para `resourceClass`/`resourceName`; `appId` usa `app_id`
   quando presente, senão `class`. Nós sem identidade útil, transientes, tipos não normais ou sinais
   insuficientes são excluídos. `con_id` e `PID` são apenas dados de sessão; **nunca** são
   persistidos como identidade.
3. **C1 — Captura/restauro POC-gated com preflight tudo-ou-nada.** `captureLayout`/`restoreLayout`
   devolvem `Unsupported` com diagnóstico honesto enquanto o POC de escrita não estiver
   explicitamente habilitado. A habilitação existe apenas como seam de teste
   (`setWritePocEnabledForTests`); fake IPC não é prova de compositor real. No caminho POC, a
   captura reutiliza inventário read-only. O restauro valida todo o preflight antes do primeiro
   `RUN_COMMAND`: resolve regras, confirma janelas/outputs/workspaces no inventário actual e
   constrói todos os payloads tipados. Qualquer falha de preflight resulta em `Failed` com zero
   comandos enviados. Se falhar depois do primeiro envio, o backend pára e reporta falha parcial com
   detalhe (comandos concluídos/total, regra/comando em falha) e declara explicitamente **sem
   rollback**.
4. **`RUN_COMMAND` tipado e seguro.** Não existe shell, `sh -c`, nem API pública de payload
   arbitrário. `SwayCommandBuilder` só produz as formas confirmadas
   (`[con_id=<id>] move absolute position ...`, `resize set ...`, `move container to output ...`,
   `move container to workspace ...`) a partir de inputs validados. `con_id` é decimal estrito
   (`1..2^53-1`), nomes de output/workspace usam allowlist estrita e são verificados contra
   inventário pré-validado nos overloads de restauro; coordenadas/dimensões são validadas com
   limites. Respostas `RUN_COMMAND` são validadas como array JSON não vazio com `success` booleano
   por elemento; falha/malformed é fail-closed.
5. **Parsing robusto e fail-closed.** Geometrias e campos numéricos usam validação finita/limites;
   dimensões/rects inválidos falham o parse em vez de truncar silenciosamente. GET_OUTPUTS/
   GET_WORKSPACES validam tipos/campos obrigatórios e falham fechados; dados inesperados não geram
   inventário parcial inventado.

## Consequências

- O Sway deixa de ser apenas «investigação read-only» no código: existe seleção de backend e caminho
  POC-gated de captura/restauro, mas **a capacidade permanece não anunciada em produção** (A1).
- O comportamento Sway é `unit-tested` contra servidor IPC falso (framing i3-ipc, parsing, B1,
  builder RUN_COMMAND, preflight C1, política A1). Isto **não** prova comportamento em compositor
  Sway real.
- Sem sessão Sway real neste ambiente, versão/protocolo/comportamento real são `unverified`. Antes
  de anunciar capacidades, é obrigatória POC em sessão Sway real com evidência reproduzível.
- GNOME, Hyprland e outros não-Plasma mantêm o estado anterior: sem suporte reivindicado.

## Limitações e próximos passos

- `unverified`: sessão Sway real, versão Sway, semântica real de `RUN_COMMAND`, outputs/workspaces
  reais, XWayland/Wayland nativo em compositor real, topologia dinâmica, escala mista e dois
  monitores físicos.
- O restauro POC emite comandos de geometria e, quando aplicável, movimentos para output/workspace
  validados; `screen` index não é mapeado como alvo Sway ambíguo. Workspaces nomeados com espaços
  permanecem rejeitados pela allowlist fail-closed até haver sintaxe confirmada e segura.
- Próximo passo: executar POC controlada em sessão Sway real, recolher evidência, e só então propor
  alteração explícita da policy A1 para capacidades comprovadas.
