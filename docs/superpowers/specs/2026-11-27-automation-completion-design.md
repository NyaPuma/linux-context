# Design — Fase 5: conclusão da automatização

- Data: 2026-11-28
- Estado: aceite (utilizador delegou decisões; "continua para a fase 5")
- Relacionado: `docs/ROADMAP.md` Fase 5, ADR-0007, `docs/SECURITY_AUDIT.md`

## Intenção

O motor actual executa acções tipadas, grava histórico, aceita cancelamento e valida consentimento
para `fileAppeared`/`timer`, mas os gatilhos nunca disparam sozinhos e não há variáveis, condições,
permissões por acção nem repetição segura. Esta fase completa o motor sem introduzir execução de
código arbitrário.

## Objectivos

- Variáveis tipadas com substituição `${nome}` em alvos de acção, validadas antes de gravar.
- Condições simples (igualdade/inesistência) avaliadas antes de cada acção, com log de salto.
- Gatilhos reais: manual, início de sessão, ficheiro e temporizador — sempre com consentimento.
- Permissões por acção e confirmação explícita para operações que alteram o ambiente.
- Repetição segura com idempotência, cooldown e histórico completo.
- Persistência versionada e exportação compatível com esquemas antigos.

## Não objectivos

- Expressões/scripting arbitrário, shell, root, rede, plugins executados.
- Fase 6 (atalhos globais/plugins executados), Fase 4 já concluída.

## Abordagens

| Opção | Decisão |
|---|---|
| Substituição/condições orientadas a dados | **Escolhida** — previsível e testável |
| JavaScript/QML expressions | Rejeitado — execução de código do utilizador |
| Lógica em QML | Rejeitado — viola separação de camadas |

## Decisões

### 1. Modelo

- `AutomationVariable {name, kind: Text|Number|Path, value}`, nomes `[A-Za-z_][A-Za-z0-9_]*`, valores ≤256 chars e sem `;`, `|`, backtick, `$()`, `..` ou newline.
- `AutomationCondition {variableName, op: Equals|NotEquals|IsSet|IsUnset, value}` — sem regex, sem comparações encadeadas.
- `AutomationAction` ganha `QList<QString> conditions` (ids) e `QHash<QString, bool> permissions` substituído por `QStringList requiredPermissions` (enum validado: `launch`, `openUrl`, `setDesktop`) e `bool confirmBeforeRun`.
- `Automation` ganha `QList<AutomationVariable> variables`, `QList<AutomationCondition> conditions`, `int triggerIntervalMs`, `QString triggerPath`, `bool consentGiven`, `quint64 consentRevision`.

### 2. Substituição e condições

`resolveVariables(target, variables)` substitui apenas `${nome}`; placeholders desconhecidos ou mal formados falham a acção com log (`variável indefinida`), nunca ficam como texto. `evaluateConditions(action, variables, engineState)` corre antes de cada acção; uma condição falsa regista "acção ignorada: condição" e não executa. Nada é avaliado como código.

### 3. Gatilhos e consentimento

- `Manual`: run() existente, sem consentimento extra.
- `SessionStart`: novo `AutomationTriggerDispatcher` regista automações activas no arranque; exige `consentGiven` e `enabled`.
- `FileAppeared`: `QFileSystemWatcher` sobre `triggerPath` (absoluto, sem `..`, dentro de `$HOME` ou da pasta de dados da app), com `consentGiven`.
- `Timer`: `QTimer` com `triggerIntervalMs` entre 60 000 e 86 400 000 ms, com `consentGiven`.
- Alterar gatilho, caminho, intervalo ou acções incrementa `consentRevision` e exige novo consentimento (o consentimento antigo deixa de valer).

### 4. Permissões e confirmação

Cada acção declara `requiredPermissions`; o motor recusa acções sem permissão concedida na automação (`grantedPermissions`). `setDesktop` mantém confirmation adicional via Preferências. Operações destrutivas (por ora `setDesktop`) mostram aviso na UI antes de gravar. Nenhuma acção pode elevar privilégios.

### 5. Repetição segura

`repeat(runId)` só funciona para execução terminada, dentro de 60 s, e cria um **novo** run com novo UUID; não existe reentrada da mesma automação (`m_activeByAutomation`), cooldown de 5 s entre runs e limite de 50 no histórico. Um gatilho disparado durante execução é ignorado com log — nunca se acumulam execuções.

### 6. Persistência e versões

- Migração SQLite 6: tabelas `automation_variables`, `automation_conditions` e colunas em `automations` para gatilho/consentimento/permissões; transaccional com rollback.
- Export `schemaVersion: 4` com `variables`, `conditions`, `triggerConfig`, `permissions`; import aceita 1–4 com migração de ausências; versões futuras rejeitadas com mensagem accionável.

### 7. UI

Extensão mínima do `AutomationEditor.qml`: abas/Secções para variáveis, condições, gatilho (com consentimento) e permissões; botão Repetir na lista de histórico. Validação em C++ invokables; estados vazio/erro/sucesso e nomes acessíveis.

## Decisões do builder-check

1. `AutomationCondition` tem `id` (UUID gerado em C++ ao gravar); `AutomationAction.conditions` guarda esses ids. A tabela `automation_conditions` usa `id` como chave.
2. `Automation` ganha `QStringList grantedPermissions` **e** `int permissionsVersion`. Versão 0 = automação legada (mantém comportamento anterior, com `setDesktop` ainda sujeito a confirmação); versão 1 = lista explícita e fail-closed. Novas gravações usam 1; migração 6 marca 0 para não quebrar automações existentes.
3. `FileAppeared` vigia a **pasta-mãe** e filtra pelo nome do ficheiro; se a pasta não existir, o estado é "trigger path unavailable" sem watcher. `triggerPath` pode conter `${...}`, é resolvido e **revalidado** contra `$HOME`/pasta de dados após substituição.
4. Consentimento: `consentRevision` (incrementado em qualquer alteração de gatilho/caminho/intervalo/acções) e `consentRevisionAtGrant` (=-1 quando inválido). Gatilhos automáticos usam o consentimento gravado; `runDraft`/`runSaved` mantêm o flag explícito, que só basta quando a revisão gravada é actual.
5. `repeat(runId)` apenas para runs `Completed`; recusa `Cancelled`/`Failed`/`Refused` (impede bypass de consentimento), reavalia consentimento, permissões e cooldown, e exige nova confirmação para `setDesktop`. Cria sempre novo UUID.
6. `SessionStart` regista **todas** as automações activas com consentimento válido, em todos os workspaces — não se introduce noção de workspace activo. Cada uma é listada na UI com o seu workspace para transparência; sem consentimento não dispara.
7. `EngineState {QString lastRunStatus; qsizetype lastActionIndex;}` expõe variáveis reservadas só de leitura `lc.lastRunStatus` e `lc.lastActionIndex` (não graváveis, não substituíveis por utilizador).
8. Chave de reentrância: `automation.id` para guardadas; `draft:<uuid>` estável para rascunhos (mesmo UUID durante a edição/execução). Cooldown de 5 s é por chave, não global.
9. `Number` deve converter com `QString::toDouble()`; `Path` deve ser absoluto e ficar dentro das raízes permitidas **após** substituição. Substituição aplica-se a alvos de acção, valores de condição e `triggerPath`; toda a string resolvida é revalidada com as regras de caracteres antes de uso.

## Verificação

Testes para substituição, condições, cada gatilho, consentimento revogado por alteração, permissões recusadas, repetição/cooldown, migração 6/rollback/esquema 4; integração real em sessão Wayland; dev/release, clang-format/tidy/clazy/qmllint/validadores. Nada é afirmado apenas com mock de backend.
