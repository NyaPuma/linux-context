# Fase 14 — Primeiro backend alternativo: Sway Wayland

## Objetivo

Evoluir o `SwayBackend` de investigação (somente leitura) para uma integração Sway Wayland funcional, segura e verificável, demonstrando que o domínio/serviços do Linux Context não dependem do KWin. Prioridade: compatibilidade real, segurança das operações, precisão geométrica, identidade persistente e testes de integração.

## Decisões confirmadas

- **Abordagem A (confirmada):** evolução segura com POC-gated. Escrita/captura/restauro só são anunciadas em produção quando comprovadas em sessão Sway real; neste ambiente (sem `sway`/`SWAYSOCK`) permanecem `unverified` e desativadas.
- Sem novo redesign de UI; reutilizar apresentação existente de compositor/capacidades.
- Sem Hyprland/GNOME/i3-X11/Plasma X11 nesta fase.
- Não alterar contratos por conveniência sem analisar consumidores; preservar comportamento KWin.

## Decisões resolvidas (builder check)

- **A1 — Anúncio de capacidades Sway:** em produção, Sway só anuncia `EnumerateWindows`/`IdentifyDisplays` quando inicializado com sucesso numa sessão Sway real observada pelo backend. Escrita/captura/restauro nunca são anunciadas sem POC real validada. Neste ambiente, sem sessão Sway real, essas capacidades permanecem `unverified`/não anunciadas; código e testes determinísticos ficam prontos. O gate é representado por policy explícita (compositor+backend+evidência/capacidade verificada), não por inferência de deteção.
- **B1 — Mapeamento de identidade Sway:** preencher `appId=app_id`. Nativo Wayland sem `window_properties.class/instance`: usar `app_id` também como `resourceClass`/`resourceName` para compatibilidade com o matcher atual. XWayland: `window_properties.class/instance`. Nunca usar `con_id`/PID como identidade persistente. Testes específicos para ambos os casos.
- **C1 — Tudo-ou-nada:** garantir preflight completo antes do primeiro envio (selectores resolvidos, matches válidos, outputs/workspaces/inventário, comandos construídos e validados). Execução sequencial controlada; se falhar após envio, parar e reportar falha parcial com detalhe, **sem declarar rollback**. Documentar honestamente a limitação não-transacional do Sway.

## Decisões minhas (builder check)

- **normalWindow/transient (fail-closed):** só considerar nós `con`/`floating_con` com identidade de app utilizável. Excluir transitórios/popups/tooltips quando sinais Sway indicarem (ex. `window_type`, ausência de app/window útil, ou outros sinais claros); quando faltar sinal mínimo, não incluir. Campos desconhecidos não são inventados.
- **Validação RUN_COMMAND:** `con_id` inteiro estrito; apenas operações tipadas permitidas; outputs/workspaces validados contra inventário atual do preflight e por regras estritas de formato/caracteres; sem comando arbitrário, sem shell, sem critérios por título. Só operações necessárias ao POC comprovado.

## Estado atual (audit)

- `main.cpp` instancia `KWinWindowBackend` diretamente e define compositor via `DesktopEnvironment::detect()`.
- `CompositorBackends::capabilities()` anuncia capacidades apenas para `PlasmaWayland`; restantes vazias.
- `ActivationService` bloqueia por `CompositorBackends::capabilities(m_compositor)` e interseção com backend.
- `SwayBackend` (`src/infrastructure/sway/sway_backend.*`): `GET_VERSION/TREE/OUTPUTS/WORKSPACES`, fila 1 pedido por vez, framing i3-ipc, limites/payload/timeout, `boundedInt()` trunca double para int, `capture/restore` retornam `Unsupported` com diagnóstico.
- Testes fake-IPC: `tests/tst_sway_backend.cpp`, `tests/tst_hyprland_backend.cpp`.
- Contrato de domínio: `WindowInfo.geometry` é `QRect` (int); `WindowRule` usa ints. `WindowManagerBackend` é o porto genérico.

## Restrições de ambiente

- Local: Wayland ativo (`WAYLAND_DISPLAY=wayland-1`), `SWAYSOCK` ausente, binário `sway` ausente. Nenhuma POC real Sway possível aqui.
- Regra: servidor IPC falso nunca é prova de compositor real. Evidência real só com sessão Sway real e comandos/logs documentados.

## Arquitetura proposta

### 1) Seleção/fábrica de backend

Adicionar mecanismo de seleção de backend por `Compositor` (fábrica simples em infraestrutura/composição, sem expor tipos Sway ao QML/ActivationService além do porto `WindowManagerBackend`).

- `PlasmaWayland`: `KWinWindowBackend` (comportamento atual).
- `Sway`: `SwayBackend` quando integrado; inicialização assíncrona como hoje.
- Outros: sem backend validado (estado atual).

`CompositorBackends`/policy de capacidades deixa de ser hardcode único para “anunciável ao utilizador”. A decisão combina: compositor detetado + backend inicializado com sucesso + capacidade comprovada pela policy da fase. **A1:** para Sway, `EnumerateWindows`/`IdentifyDisplays` só são anunciadas com sessão Sway real observada pelo backend; escrita/captura/restauro só com POC real validada. Neste ambiente, sem sessão Sway real, Sway permanece `unverified`/não anunciado em produção; testes determinísticos/fake-IPC cobrem o código. A policy é explícita no código (não inferida pela deteção).

`ActivationService` continua a consumir `WindowManagerBackend` genérico e `CompositorBackends`/policy para gates; não adicionar lógica Sway no serviço.

### 2) Evolução do SwayBackend

#### Leitura

- `GET_TREE`: mapear apenas nós utilizáveis (`con`/`floating_con` com propriedades de janela relevantes). Ignorar nós sem app/window úteis, transitórios conforme contrato, containers internos sem janela. Extrair `id` container, `pid`, `app_id`, `window_properties.class/instance/title/window_role`, `rect`, workspace, output. Mapear identidade por **B1**: `appId=app_id`; nativo Wayland sem class/instance usa `app_id` como `resourceClass/resourceName`; XWayland usa `window_properties.class/instance`. `normalWindow/transient` determinados fail-closed; campos desconhecidos não inventados.
- `GET_OUTPUTS`: mapear `name`, `active`/`make/model/serial` apenas se protocolarmente disponíveis; `serialNumber` vazio quando não fornecido (nunca inventado). Geometria, escala, posição. `desktopCount` preenchido a partir de `GET_WORKSPACES`.
- `GET_WORKSPACES`: `name`, `num`, `output`, `visible`, `focused`/`urgent` conforme disponível; contagem por output.
- IDs de contentor Sway são de sessão; nunca persistidos como identidade permanente.

#### Precisão geométrica

- Substituir `boundedInt()` por parsing numérico rigoroso: aceitar números finitos dentro de limites; rejeitar NaN/Inf/fora de limites.
- `rect` do Sway é tipicamente inteiro; ainda assim o parser não pode truncar silenciosamente doubles. Representar internamente como `double` durante parse/validação e converter para `QRect` com regra explícita: `qRound`/regra documentada e testada, aplicada de forma consistente, nunca `static_cast<int>` silencioso. Se valor fraccionário for recebido, registar/validar conforme política e cobrir em teste.
- Coordenadas negativas legítimas validadas; dimensões inválidas (<0/0) rejeitadas ou normalizadas conforme regra segura explícita.
- Se no futuro for necessária fração persistida, introduzir extensão compatível do contrato (não nesta fase sem evidência).

#### RUN_COMMAND seguro (POC-gated)

Nova camada interna `SwayCommandBuilder`/método tipado privado, sem API pública de comando arbitrário.

- Operações explícitas: `moveContainerToWorkspace`, `moveContainerToOutput`, `movePosition`, `resizeAbsolute`, `focusWorkspace` etc., apenas as validadas.
- Seleção por `con_id` numérico validado estritamente (intervalo seguro, inteiro). Nunca critérios por título/janela vindos de dados não confiáveis.
- Outputs/workspaces: validar contra inventário conhecido ou regras estritas de caracteres/forma permitida; preferir identificadores seguros. Sem concatenação shell.
- Construir payload `RUN_COMMAND` com framing i3-ipc tipo 0; validar resposta `[{success:...}]` por comando.
- Registo diagnóstico seguro (sem dados desnecessários).
- Testes de injeção: nomes de output/workspace, aspas, ponto-e-vírgula, newlines, IDs malformados, payloads grandes.

Sem sessão Sway real: implementação pode existir com testes fake-IPC, mas capacidade de escrita não é anunciada em produção e restore/capture não devem ser ativados como suportados.

### 3) Captura e restauro

- `captureLayout()`: só quando POC real comprovar dados necessários; caso contrário `Unsupported/Unavailable` explícito. Captura inclui regras/targets com selectores persistentes, geometria, output/workspace.
- Identidade persistente: reutilizar `WindowMatcher`/`WindowSelector`/`UserMatchRule`. Sway fornece `app_id` (Wayland nativo) e `window_properties.class/instance/window_role/title`; mapear com cuidado para `appId/resourceClass/resourceName/windowRole/title`. Não usar `con_id`/PID como identidade persistente.
- `restoreLayout()`: **C1 tudo-ou-nada preflight**. Antes do primeiro envio: resolver todos os selectores, validar matches (sem ambiguidade/fraco/provável conforme política existente), validar outputs/workspaces/inventário, e construir/validar todos os comandos. Se algo falhar, não mover nenhuma janela. Execução sequencial controlada; se falhar após envio, parar e reportar falha parcial com detalhe, sem declarar rollback (limitação não-transacional Sway). Usar `WindowStartupTracker`/fluxo existente onde aplicável.
- Resultados por operação, cancelamento/timeout, progresso.

### 4) Contratos e camadas

- `WindowManagerBackend`: manter genérico; adicionar apenas o mínimo necessário e justificado (se necessário). Preferir reutilizar `listWindows/listDisplays/captureLayout/restoreLayout`.
- Sem lógica IPC em QML. Sem tipos Sway em ActivationService/domínio.
- I/O assíncrono com `QLocalSocket`; callbacks protegidos contra destruição; cancelamento/timeout.
- Não executar shell; sem root; sockets locais apenas.

## Testes

### Unit/fake-IPC (determinísticos)

- Framing i3-ipc, versão, tree, outputs, workspaces.
- Janelas normais/flutuantes, nós ignorados, transitórios, sem propriedades.
- Geometria: negativos legítimos, fraccionários, fora de limites, NaN/Inf, dimensões inválidas.
- IDs inválidos, payloads excessivos, JSON inválido, timeout, ligação fechada, respostas incompletas/inesperadas.
- RUN_COMMAND: construção tipada, escaping/validação, rejeição de injeção, falhas, respostas success false.
- Restore tudo-ou-nada: selector ausente/ambíguo/fraco/provável, output ausente, workspace incompatível, falha parcial não iniciada.

### Integração real (apenas com sessão Sway real)

- Lista janelas/outputs/workspaces.
- POC move/resize/move workspace/output com apps de teste.
- Ciclo captura→mover/fechar→reabrir→restaurar→comparar.
- Não movimentar janelas pessoais sem isolamento/consentimento.

### Regressão

- Suíte completa dev/release. Preservar 24 testes existentes (ou contagem atual) e acrescentar novos.
- Validar Plasma Wayland/KWin inalterado.

## Documentação/evidência

- Atualizar: `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`.
- Criar: `docs/decisions/ADR-0014-sway-backend.md`, evidência em `docs/evidence/`.
- Registar versão Sway/protocolo/sessão, comandos, resultados, limitações, e o que é `unverified`.

## Critérios de conclusão (fase)

1. SwayBackend auditado/corrigido.
2. Precisão geométrica sem truncamento silencioso.
3. Identificação correta janelas/outputs/workspaces.
4. Construtor seguro RUN_COMMAND.
5. POC move/resize (real ou claramente `unverified` sem sessão).
6. POC captura/restauro com selectores persistentes quando demonstrável.
7. Tudo-ou-nada.
8. Testes regressão/segurança.
9. Produção só anuncia capacidades verificadas.
10. Matriz de compatibilidade atualizada.
11. CI verde.
12. ADR-0014 e docs atualizados.

Sem sessão Sway real: não ativar escrita em produção, não declarar suporte completo; concluir trabalho técnico/testes determinísticos e classificar POC como `unverified`.