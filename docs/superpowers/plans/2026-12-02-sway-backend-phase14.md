# Sway Wayland Backend (Phase 14) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Evoluir o `SwayBackend` para uma integração Sway segura e verificável, com POC de escrita/captura/restauro coberta por testes determinísticos e integração em produção apenas para capacidades comprovadas (A1: leitura só com sessão Sway real observada; escrita/captura/restauro sem POC real permanecem `unverified`/não anunciadas).

**Architecture:** Manter `WindowManagerBackend` como porto genérico; evoluir `SwayBackend` (i3-ipc) com parsing preciso, mapeamento B1, construtor tipado de `RUN_COMMAND`, e preflight tudo-ou-nada C1. Adicionar seleção/fábrica de backend e policy de capacidade explícita para não anunciar capacidades não comprovadas. Sem lógica Sway em QML/ActivationService além do porto existente.

**Tech Stack:** C++20, Qt 6 (Core/DBus/Network/QLocalSocket/Test), CMake/Ninja, QtTest fake IPC servers, KDE Plasma/KWin existente sem regressão.

**Spec:** `docs/superpowers/specs/2026-12-02-sway-backend-phase14-design.md`

## Global Constraints

- Preservar C++20, Qt 6, Kirigami/KF6, SQLite, CMake, arquitetura por camadas.
- Sem novas integrações de compositor/backend além de Sway nesta fase; sem telemetria/contas/root/rede; sem dependências visuais externas.
- Não mover lógica de negócio para QML; não comprometer contratos C++ existentes; não remover funcionalidades KWin.
- Não criar `.superpowers` nem artefactos de planeamento no repositório além do spec/plan já aprovados em `docs/superpowers/...`.
- Anunciar apenas capacidades verificadas (A1). Servidor IPC falso nunca é prova de compositor real. Sem sessão Sway real: escrita/captura/restauro `unverified` e não anunciadas em produção.
- Não executar comandos shell; sem root; sockets locais; validar dados não confiáveis.

## Review Focus

- **RUN_COMMAND injection / unsafe command construction:** nomes de output/workspace, aspas, ponto-e-vírgula, newlines, IDs malformados, critérios por título — deve rejeitar/falhar fechado, nunca concatenar comando arbitrário.
- **Identidade persistente incorreta:** `con_id`/PID usados como chave persistida ou match fraco promovido — deve usar selectores B1 e recusar ambiguidade/fraco/provável conforme política existente.
- **Tudo-ou-nada violado:** falha após validar parte do restore move janelas parcialmente — C1 exige preflight completo antes do primeiro envio; falha após envio reportada como falha parcial sem declarar rollback.
- **Regressão KWin/capability gating:** Sway muda `CompositorBackends`/ActivationService e quebra Plasma Wayland ou anuncia capacidades não validadas — testes de activation/compositor devem permanecer verdes e KWin inalterado.
- **Geometria truncada silenciosamente:** doubles/fracionários/NaN/Inf/out-of-range passam por `static_cast<int>` ou viram geometria inválida silenciosa — parser deve ser explícito, finito, limitado e testado.

---
## File Structure

- Modify: `src/infrastructure/sway/sway_backend.h` — expandir parsing/estado para RUN_COMMAND, displays/workspaces, helpers de validação; manter QObject+WindowManagerBackend.
- Modify: `src/infrastructure/sway/sway_backend.cpp` — parsing numérico preciso, mapeamento B1, GET_WORKSPACES enriquecido, RUN_COMMAND i3-ipc tipo 0, construtor tipado seguro, capture/restore POC-gated com C1 preflight.
- Modify: `src/infrastructure/compositor_backends.h/.cpp` — separar capacidades potencialmente suportadas de capacidades anunciáveis/validadas por policy; A1 para Sway.
- Modify: `src/application/activation_service.h/.cpp` — usar gate de policy explícita (KWin inalterado; Sway não anunciado sem prova).
- Modify: `src/main.cpp` — fábrica/seleção de backend por compositor detectado (`KWinWindowBackend` para PlasmaWayland, `SwayBackend` para Sway), mantendo wiring existente.
- Modify: `src/CMakeLists.txt` — compilar `sway_backend.cpp/.h` no target de produção quando necessário.
- Modify: `tests/CMakeLists.txt` — adicionar/ajustar targets de teste Sway e quaisquer novos testes.
- Modify: `tests/tst_sway_backend.cpp` — estender cobertura fake-IPC para geometria, B1, RUN_COMMAND, injeção, restore preflight.
- Modify/Create: `tests/tst_compositor_backends.cpp` ou estender teste existente — policy A1 e regressão KWin. (Se não existir, criar pequeno QtTest.)
- Modify: docs `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`.
- Create: `docs/decisions/ADR-0014-sway-backend.md`, `docs/evidence/phase14-sway-backend.md` (ou ficheiro de evidência equivalente).

---

### Task 0: Auditoria de ambiente e referências Sway IPC

**Files:**
- Create: `docs/evidence/phase14-sway-environment.md` (ou incorporar em `docs/evidence/phase14-sway-backend.md`)

- [ ] **Step 1: Registar ambiente local**

Run:
```bash
echo "SWAYSOCK=${SWAYSOCK:-}" 
echo "XDG_SESSION_TYPE=${XDG_SESSION_TYPE:-}"
command -v sway >/dev/null && sway --version || echo "sway not installed"
command -v swaymsg >/dev/null && swaymsg -t get_version || echo "swaymsg unavailable"
```
Expected: neste ambiente, sem `sway`/`SWAYSOCK`; registar como `unverified/no real session`.

- [ ] **Step 2: Consultar documentação oficial Sway IPC**

Confirmar framing i3-ipc, tipos de mensagem (`GET_TREE`, `GET_OUTPUTS`, `GET_WORKSPACES`, `GET_VERSION`, `RUN_COMMAND` type 0), formato de resposta RUN_COMMAND e semântica de campos relevantes. Registar URLs/versão consultada nas notas de implementação/ADR.

- [ ] **Step 3: Commit evidência inicial**

```bash
git add docs/evidence/phase14-sway-environment.md
git commit -m "docs: record phase 14 sway environment audit"
```

---

### Task 1: Geometria precisa e parsing numérico Sway

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: JSON Sway `rect`/`scale`/ids/version; helpers internos existentes.
- Produces: parsing sem truncamento silencioso; regra explícita de conversão para `QRect`/int (documentada em código/teste).

- [ ] **Step 1: Escrever testes falhantes para geometria/numéricos**

Adicionar em `tests/tst_sway_backend.cpp` casos que falham com comportamento atual:
```cpp
void rejectsFractionalOrUnsafeGeometry(); // ou nomes equivalentes
```
Cobrir: `rect.x/y/width/height` como `10.5`/`-1.2` (rejeitar ou normalizar por regra explícita; o teste deve fixar a regra escolhida: fração finita => `qRound` e dimensão inválida após conversão rejeita), NaN/Inf rejeitados, valores fora de limites rejeitados, negativos legítimos aceites quando válidos, dimensões negativas rejeitadas.

- [ ] **Step 2: Executar teste para ver falha**

Run: `cmake --build --preset dev --target tst_sway_backend && ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL nos novos casos (hoje `boundedInt` trunca/silencia).

- [ ] **Step 3: Implementar parsing numérico explícito**

Em `sway_backend.cpp`, substituir `boundedInt` por helpers como `readNumber`/`readBoundedInt`/`readGeometry` (nomes à escolha) que:
- rejeitam não-número, NaN, Inf;
- aplicam limites explícitos;
- convertem para int com regra explícita (`qRound` para valores finitos dentro de limite) e **nunca** `static_cast<int>` silencioso em double arbitrário;
- rejeitam dimensões negativas/invalidas resultantes.

- [ ] **Step 4: Reexecutar testes Sway**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "fix(sway): parse geometry without silent truncation"
```

### Task 2: Mapeamento Sway GET_TREE com identidade B1 e fail-closed

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: árvore Sway `GET_TREE`; `WindowInfo` existente.
- Produces: `WindowInfo` populado por B1; `normalWindow/transient` fail-closed; `con_id`/PID não persistidos como identidade.

- [ ] **Step 1: Escrever testes falhantes**

Adicionar testes cobrindo:
- Nativo Wayland: nó com `app_id="org.kde.dolphin"`, sem `window_properties.class/instance` => `appId=="org.kde.dolphin"`, `resourceClass/resourceName=="org.kde.dolphin"` (B1), título/geometry/desktop/output mapeados.
- XWayland: `window_properties.class/instance` presentes => `resourceClass/instance` dessas propriedades; `appId` usa `app_id` se presente, senão class.
- Nó transitório/sinal insuficiente => excluído (fail-closed).
- Nó sem identidade de app útil => excluído.
- `pid` mapeado para `WindowInfo.pid` quando presente e válido; `id` de contentor permanece só como `WindowInfo.id` de sessão.

- [ ] **Step 2: Executar teste para ver falha**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL nos novos casos.

- [ ] **Step 3: Implementar mapeamento**

Em `collectWindows`/helpers:
- Extrair `app_id`, `pid`, `window_properties`, `window_type`, `transient_for`/sinais disponíveis com cuidado.
- Aplicar B1 exatamente. Não usar con_id/PID como identidade persistente.
- Fail-closed: exigir identidade de app utilizável; excluir transitórios/sinais insuficientes; campos desconhecidos não inventados.
- Manter exclusão de nós sem janela útil.

- [ ] **Step 4: Executar testes Sway**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "fix(sway): map window identity with B1 fail-closed rules"
```

### Task 3: GET_OUTPUTS/GET_WORKSPACES robustos

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: JSON Sway outputs/workspaces.
- Produces: `DisplayInfo`/contagens corretas; serial nunca inventado; validação estrita.

- [ ] **Step 1: Escrever testes falhantes**

Cobrir: output com `active`, `make/model/serial` (serial só se protocolarmente disponível; por omissão vazio conforme A1/spec atual), `rect`, `scale`, `current_workspace`; workspace com `num`, `name`, `output`, `visible`, `focused` — contagem por output correta; rejeitar campos obrigatórios inválidos/tipos errados; outputs/workspaces com valores inesperados não crasham.

- [ ] **Step 2: Executar teste para ver falha**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL onde comportamento atual insuficiente.

- [ ] **Step 3: Implementar parsing robusto**

- Manter `serialNumber` vazio a menos que haja prova/protocolo claro e seguro; nunca inventar.
- Validar escala/rect/dimensões com parser numérico da Task 1.
- Contar workspaces por output com validação estrita.

- [ ] **Step 4: Reexecutar testes**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "fix(sway): harden output and workspace parsing"
```

### Task 4: RUN_COMMAND i3-ipc + construtor tipado seguro

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.h`
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: pedidos internos tipados (con_id validado, geometria/output/workspace validados).
- Produces: frame i3-ipc `RUN_COMMAND` (type 0) com payload seguro; resposta validada; nenhuma API pública de comando arbitrário.

- [ ] **Step 1: Escrever testes falhantes para framing/payload RUN_COMMAND**

Adicionar testes fake-IPC:
- backend envia `RUN_COMMAND` com type 0 e payload esperado.
- resposta `[{"success":true}]` => ok; `[{"success":false,"error":"..."}]` => falha.
- payload inválido/resposta malformada => falha fechada.

- [ ] **Step 2: Escrever testes falhantes de injeção/validação**

Cobrir rejeição antes de enviar:
- `con_id` inválido (vazio, não numérico, fora de intervalo seguro, negativo).
- output/workspace com `;`, `"`, `'`, newline, backticks, caracteres de controlo, ou formato inválido.
- geometria inválida (NaN/Inf/fora limites/dimensões inválidas).
- nenhum caminho aceita comando arbitrário.

- [ ] **Step 3: Executar testes para ver falha**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL (RUN_COMMAND não suportado).

- [ ] **Step 4: Implementar suporte a payload em request/writeRequest**

- Adicionar `RequestType::RunCommand = 0`.
- Alterar `Request`/`request`/`writeRequest` para suportar payload opcional (GET mantém vazio).
- Validar cabeçalho de resposta por type e tamanho como já existe.

- [ ] **Step 5: Implementar construtor tipado seguro**

- Criar helper interno (ex. `SwayCommandBuilder` ou funções privadas estáticas) que devolve `std::optional<QByteArray/QString>` ou erro explícito.
- Validar `con_id` como inteiro seguro.
- Validar output/workspace contra allowlist de formato estrita e, quando usado em restore, contra inventário do preflight.
- Construir comandos mínimos necessários (move absolute position, resize set px, move container to output, move container to workspace) usando sintaxe Sway confirmada na documentação oficial durante implementação; se sintaxe não confirmável, manter operação desativada e documentar.
- Escapar/rejeitar qualquer dado não confiável; nunca construir via shell.

- [ ] **Step 6: Reexecutar testes**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 7: Commit**

```bash
git add src/infrastructure/sway/sway_backend.h src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "feat(sway): add typed safe RUN_COMMAND builder"
```

### Task 5: Capture/restore POC-gated com C1 preflight

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.h`
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: `WindowLayout`, inventário atual (windows/outputs/workspaces) via IPC fake.
- Produces: capture/restore exercitáveis em testes determinísticos; em produção permanecem não anunciados/não validados (A1).

- [ ] **Step 1: Escrever testes falhantes para capture/restore POC**

Adicionar seam de teste explícito (ex. `setWritePocEnabled(bool)` ou flag de construtor apenas para testes; nome claro com "Test"/"Poc" e comentário de que não é prova real). Testes:
- com POC desativado: `captureLayout/restoreLayout` retornam `Unsupported` com mensagem `unverified`/sem POC real.
- com POC ativado em fake IPC: `captureLayout` retorna janelas mapeadas; `restoreLayout` envia comandos RUN_COMMAND esperados para targets resolvidos.

- [ ] **Step 2: Escrever testes falhantes C1 tudo-ou-nada**

Cobrir:
- selector/target sem janela resolvida, output ausente, workspace inválido, comando inválido => **nenhum** RUN_COMMAND enviado.
- falha após primeiro envio => parar, reportar falha parcial com detalhe, sem declarar rollback.
- não movimentar janelas não pertencentes ao layout (apenas con_ids validados do layout resolvido).

- [ ] **Step 3: Executar testes para ver falha**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL.

- [ ] **Step 4: Implementar capture POC-gated**

- `captureLayout`: se POC não habilitado/validado, devolver Unsupported com mensagem honesta. Se habilitado, reutilizar listWindows e devolver `BackendResult` com janelas.
- Não persistir con_id como identidade permanente fora do id de sessão já existente.

- [ ] **Step 5: Implementar restore C1**

- Preflight completo: obter árvore/outputs/workspaces atuais; validar cada regra tem target de sessão válido já resolvido pelo fluxo existente ou validar campos necessários; verificar outputs/workspaces existem; construir todos os comandos antes de enviar.
- Se qualquer validação falhar: devolver Failed/Unsupported conforme caso, zero comandos enviados.
- Execução sequencial: enviar comandos; em falha, parar e devolver mensagem incluindo quantas operações completaram e qual falhou; não afirmar rollback.
- Limitar a janelas explicitamente identificadas por con_id validado.

- [ ] **Step 6: Reexecutar testes**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 7: Commit**

```bash
git add src/infrastructure/sway/sway_backend.h src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "feat(sway): add POC-gated capture restore with C1 preflight"
```

### Task 6: Seleção de backend e policy A1

**Files:**
- Modify: `src/infrastructure/compositor_backends.h`
- Modify: `src/infrastructure/compositor_backends.cpp`
- Modify: `src/application/activation_service.cpp`
- Modify: `src/main.cpp`
- Modify: `src/CMakeLists.txt`
- Modify: `tests/CMakeLists.txt` (se criar teste de compositor/policy)
- Test: `tests/tst_activation_service.cpp` e/ou novo teste de policy

**Interfaces:**
- Consumes: `Compositor`, `WindowManagerBackend::initialize/capabilities`.
- Produces: backend selecionado por compositor; capacidades anunciadas apenas quando validadas por policy A1; KWin inalterado.

- [ ] **Step 1: Escrever teste falhante para policy A1**

Adicionar teste que fixe:
- `PlasmaWayland` continua com as 5 capacidades anunciadas/validadas como antes.
- `Sway` sem prova real não anuncia capacidades de escrita/captura/restauro; leitura não anunciada até gate A1 satisfeito (neste ambiente => vazio).
- `Unknown/PlasmaX11/Gnome/Hyprland` continuam vazios.

Se necessário, expor um helper explícito `CompositorBackends::announcedCapabilities` ou ajustar `capabilities` com nome/documentação clara - mas manter call sites a compilar.

- [ ] **Step 2: Executar teste para ver falha/comportamento**

Run: `ctest --preset dev -R "activation-service|compositor" --output-on-failure`
Expected: FAIL no novo caso ou ausência.

- [ ] **Step 3: Implementar policy A1**

- Em `CompositorBackends` (ou helper de policy explícito), codificar capacidades anunciáveis validadas. Para `PlasmaWayland`: conjunto atual inalterado. Para `Sway`: **vazio por defeito nesta fase** (A1 conservador - sem POC real validada neste ambiente; nenhuma capacidade anunciada por inferência/deteção/init fake). Estruturar o código para que a ativação futura exija alteração explícita de policy/evidência, não apenas deteção.
- Preservar KWin exatamente.
- Ajustar `ActivationService::refreshBackendStatus/layoutBackendError` para usar a policy anunciável; não permitir que `backend->capabilities()` sozinho promova caps Sway não validadas.

- [ ] **Step 4: Integrar seleção de backend em main.cpp**

- Incluir `SwayBackend`.
- Criar backend por compositor detectado: `PlasmaWayland` -> `KWinWindowBackend`, `Sway` -> `SwayBackend`, outros -> `nullptr` (comportamento atual de indisponível).
- Passar backend e compositor para `ActivationService`. Ligar `aboutToQuit`/shutdown quando aplicável.
- Manter KWin script/protocolo sem alterações.

- [ ] **Step 5: Atualizar build**

- Adicionar `src/infrastructure/sway/sway_backend.cpp/.h` ao `src/CMakeLists.txt`.
- Adicionar `Qt6::Network` a `target_link_libraries(linux-context ...)` se ainda não estiver presente (SwayBackend usa `QLocalSocket`).
- Garantir includes/Qt modules necessários.

- [ ] **Step 6: Reexecutar testes**

Run: `ctest --preset dev -R "activation-service|sway-backend|window-protocol" --output-on-failure`
Expected: PASS.

- [ ] **Step 7: Commit**

```bash
git add src/infrastructure/compositor_backends.* src/application/activation_service.* src/main.cpp src/CMakeLists.txt tests/CMakeLists.txt tests/*compositor* tests/tst_activation_service.cpp
git commit -m "feat(sway): wire backend selection with A1 capability policy"
```

### Task 7: Documentação, ADR, matriz e evidência

**Files:**
- Modify: `README.md`
- Modify: `docs/ROADMAP.md`
- Modify: `docs/ARCHITECTURE.md`
- Modify: `docs/PLATFORM_SUPPORT.md`
- Modify: `docs/capability-matrix.md`
- Modify: `docs/TESTING.md`
- Modify: `docs/SECURITY_AUDIT.md`
- Create: `docs/decisions/ADR-0014-sway-backend.md`
- Create: `docs/evidence/phase14-sway-backend.md`

**Interfaces:**
- Consumes: comportamento real implementado, resultados de testes, ambiente local (sem Sway real).
- Produces: documentação honesta com `unverified` onde aplicável.

- [ ] **Step 1: Escrever ADR-0014**

Registar: contexto, decisões A1/B1/C1, construtor RUN_COMMAND tipado, preflight C1 sem rollback, gate de produção, limitações, evidência esperada. Incluir versão Sway/protocolo como `unverified` neste ambiente.

- [ ] **Step 2: Atualizar matriz/plataforma/arquitetura**

- `capability-matrix.md`: Sway leitura/escrita/captura/restauro com grau correto (`unit-tested` fake IPC; compositor real `unverified`; produção não anunciada).
- `PLATFORM_SUPPORT.md`: Sway passa de investigação read-only para integração POC-gated/A1, sem reivindicar suporte completo.
- `ARCHITECTURE.md`: fábrica/policy de backend, Sway IPC camada infraestrutura, sem tipos Sway no domínio/QML.

- [ ] **Step 3: Atualizar README/ROADMAP/TESTING/SECURITY_AUDIT**

- Documentar comandos de teste, limitações, e que sem sessão Sway real não há prova de compositor.
- SECURITY_AUDIT: RUN_COMMAND validation, no shell, no arbitrary commands, injection tests.

- [ ] **Step 4: Criar evidência**

`docs/evidence/phase14-sway-backend.md` com: data, ambiente, ausência de Sway/SWAYSOCK, comandos executados, resultados ctest/build/lint, lista do que ficou `unverified`.

- [ ] **Step 5: Commit**

```bash
git add README.md docs/ROADMAP.md docs/ARCHITECTURE.md docs/PLATFORM_SUPPORT.md docs/capability-matrix.md docs/TESTING.md docs/SECURITY_AUDIT.md docs/decisions/ADR-0014-sway-backend.md docs/evidence/phase14-sway-backend.md
git commit -m "docs: record phase 14 sway backend status and evidence"
```

### Task 8: Validação técnica final

**Files:**
- Modify as needed for formatting/lint fixes only.

- [ ] **Step 1: Build + testes dev**

Run: `cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure`
Expected: PASS, contagem de testes >= 24 (preservar existentes).

- [ ] **Step 2: Build + testes release**

Run: `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`
Expected: PASS.

- [ ] **Step 3: Lint/format/checks**

Run:
- `git diff --check`
- `find src tests -name '*.cpp' -o -name '*.h' | xargs clang-format --dry-run -Werror` (ou aplicar conforme workflow do repo)
- `cmake --build --preset dev --target clang-tidy` / comandos usados pelo repo, se configurados
- `find src/qml -name '*.qml' -print0 | xargs -0 /usr/lib/qt6/bin/qmllint`

Expected: clean, ou problemas pré-existentes documentados; não introduzir regressões.

- [ ] **Step 4: Smoke KWin/Plasma Wayland**

Lançar app em Plasma Wayland (ambiente atual) e confirmar backend KWin ainda reportado/pronto; sem regressão visível. Se não automatizável, registar verificação manual.

- [ ] **Step 5: Commit final de correções (se houver)**

```bash
git add -A
git commit -m "chore: finalize phase 14 validation fixes"
```


## Execution Handoff

Plan complete and saved to `docs/superpowers/plans/2026-12-02-sway-backend-phase14.md`. Please review the plan. Which execution approach would you prefer?

- **Subagent-driven** - A fresh subagent implements each task and a fresh reviewer checks it before the next one starts, then a whole-branch review at the end. Most thorough; costs a fresh context per task and per review.
- **Native** - I implement every task myself in this session, the way this harness runs work, then one fresh reviewer on the most capable model checks the whole branch. Cheapest and fastest; no independent review until the end. Runs well with a mid-tier session model, since the plan carries the design.

For this plan I recommend **Subagent-driven**, because tasks touch security-sensitive IPC parsing/command construction and cross-cutting capability gating where regressions in KWin or accidental capability announcement would be costly; independent task review catches those before they stack. Does the plan capture what you want, and which approach should we use?
