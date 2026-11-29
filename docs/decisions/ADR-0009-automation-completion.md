# ADR-0009 — Conclusão da automatização: dados, consentimento e repetição segura

- Estado: aceite
- Data: 2026-11-28
- Relacionado: design e plano da Fase 5 em `docs/superpowers/specs/2026-11-27-automation-completion-design.md`,
  `docs/ROADMAP.md`, ADR-0007, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/capability-matrix.md`
- Atualização RC (2026-11-29): decisões e desfecho da Fase 9 em `docs/decisions/ADR-0012-release-candidate.md`; o texto abaixo regista a decisão original.

## Contexto

Antes da Fase 5 o motor executava acções tipadas, gravava histórico e recusava gatilhos com
consentimento ausente, mas os gatilhos não disparavam sozinhos. Não havia variáveis, condições,
permissões por acção nem repetição auditável. A Fase 5 completa o motor sem introduzir
expressões, scripting, shell, root, rede nem execução de plugins. Toda a lógica de decisão fica em
C++; o QML continua dedicado à apresentação e à montagem de rascunhos.

## Decisão

### 1. Variáveis e condições orientadas a dados

`AutomationVariable {id, name, kind: Text|Number|Path, value}` aceita nomes
`[A-Za-z_][A-Za-z0-9_]*` e valores até 256 caracteres, sem `..`, `;`, `|`, `` ` ``, `$()` ou
nova linha. `Number` exige `toDouble()` finito; `Path` exige caminho absoluto dentro de `$HOME`
ou da pasta de dados da aplicação. `resolveVariables()` substitui apenas `${nome}` em alvos de
acção, valores de condição e `triggerPath`; placeholders desconhecidos ou mal formados falham a
acção com log, nunca ficam como texto. A entrada **e** a string resolvida são revalidadas, e um
`Path` é revalidado depois da substituição.

`AutomationCondition {id, variableName, op: Equals|NotEquals|IsSet|IsUnset, value}` não tem
regex, comparações encadeadas nem expressões. As condições são identificadas por **id** (UUID
mintido em C++ ao gravar), e `AutomationAction.conditions` guarda esses ids — não texto de
expressão nem índices. Uma condição falsa regista `acção ignorada: condição` e salta a acção;
um id, variável ou valor inválido falha fechado com log. `lc.lastRunStatus` e
`lc.lastActionIndex` são nomes reservados, fornecidos por `EngineState` apenas para leitura e
não substituíveis por variáveis do utilizador. Rejeitámos JavaScript/QML expressions: seria
execução de código do utilizador e quebraria a separação de camadas.

### 2. Gatilhos reais e consentimento por revisão

`registerTriggers()` percorre **todos** os workspaces — não existe noção de workspace activo — e
só regista automações `enabled` com `consentGiven && consentRevisionAtGrant == consentRevision`.
Cada registo é listado na interface com o seu workspace e estado explícito
(`active`, `trigger path unavailable`, `trigger path invalid`, `trigger interval invalid`).

- `SessionStart` dispara no registo e é global por decisão: não se inventa um workspace corrente.
  Só a inicialização da aplicação chama `registerTriggers(true)`; o editor chama
  `registerTriggers(false)` ao gravar, para reconstruir observadores sem relançar sessões.
- `FileAppeared` resolve `${nome}` no `triggerPath`, revalida o resultado (incluindo raiz
  permitida após substituição e canonicalização de symlinks) e vigia a **pasta-mãe** com
  `QFileSystemWatcher`, filtrando pelo nome do ficheiro. Um ficheiro já existente no registo é
  marcado como visto; só uma nova aparição dispara. Pasta inexistente ou `addPath()` falhado
  resulta em `trigger path unavailable`, sem watcher.
- `Timer` usa `QTimer` periódico e aceita apenas intervalos entre 60 000 e 86 400 000 ms; valores
  fora desse intervalo ficam `trigger interval invalid` e não criam timer (não são silenciosamente
  ajustados).
- `Manual` mantém o contrato anterior; o consentimento extra continua a ser exigido pelo motor
  para `FileAppeared`/`Timer` e pelo dispatcher para todos os gatilhos automáticos.

Qualquer alteração de gatilho, caminho, intervalo, acções, variáveis, condições ou permissões
incrementa `consentRevision` e força `consentGiven=false` e `consentRevisionAtGrant=-1`. Só um
**segundo** guardar, sem alterações, pode conceder consentimento para a nova revisão. Antes de
cada disparo automático a automatização é relida do repositório: revogação ou desactivação
posterior ao registo bloqueia o disparo. `AutomationEngine::consentValid()` é a única fonte da
regra na interface. O editor chama `registerTriggers(false)` depois de gravar para aplicar alterações
de configuração sem voltar a disparar `SessionStart`.

### 3. Permissões por acção e confirmação

`AutomationAction` passa a ter `requiredPermissions` (nomes validados: `launch`, `openUrl`,
`setDesktop`) e `confirmBeforeRun`; `Automation` passa a ter `grantedPermissions` e
`permissionsVersion`. A versão **0** é o modo legado das automações migradas: mantém o
comportamento anterior, com `setDesktop` ainda sujeito a confirmação. A versão **1** é a lista
explícita e *fail-closed*: cada permissão exigida tem de estar concedida; uma lista vazia não
exige nenhuma concessão. Novas gravações usam sempre 1. A interface mostra o aviso antes de
gravar uma acção `setDesktop` («alterar a área de trabalho exige confirmação e modifica o
ambiente»). Nenhuma acção pode elevar privilégios e `setDesktop` continua a falhar
explicitamente enquanto não existir backend de áreas de trabalho.

### 4. Repetição segura e histórico

`repeat(runId)` só aceita execuções `Completed`: recusa `Cancelled`/`Failed`/`Refused`, cria um
**novo** UUID e relê a automatização gravada para reavaliar consentimento, permissões e cooldown.
`Cancelled`/`Failed`/`Refused` não podem ser reutilizados para contornar consentimento. A chave
de reentrância é `automation.id` para execuções guardadas e `draft:<uuid>` estável para
rascunhos; o cooldown de 5 s é por chave e usa relógio monotónico. Um gatilho durante uma
execução é recusado com log, nunca acumulado. O histórico fica limitado a 50 execuções e é
persistido. Rascunhos são recusados de propósito: não existe registo gravado para releitura.

### 5. Persistência versionada

A migração SQLite **6**, transaccional com rollback, cria `automation_variables` e
`automation_conditions` (PK em `id`, `UNIQUE(automation_id, name)` para variáveis, FK
`ON DELETE CASCADE`) e acrescenta as colunas de gatilho/consentimento/permissões em
`automations`. As linhas v5 preservadas ficam com `permissions_version = 0` por omissão, para
não quebrar automações existentes. Testes: `migration6PreservesV5AutomationsAsLegacy` e
`migration6RollsBackOnFailure`.

A exportação usa `schemaVersion: 4` com `variables`, `conditions`, `triggerConfig` e
`permissions`; acções ganham `conditions`, `requiredPermissions` e `confirmBeforeRun`. A
importação aceita 1–4, migra ausências para valores legados e rejeita versões futuras com
mensagem accionável. Chaves são fechadas e tipos rígidos nas secções novas. A validação de
importação verifica referências órfãs (condição com `automationId` diferente, variável inexistente
ou id de condição referenciado por uma acção sem condição correspondente) antes de qualquer
escrita (`rejectsDanglingAutomationReferences`). Ver ADR-0006 e ADR-0008 para as versões anteriores.

## Limitações e risco aceite

- **Ids órfãos em registos legados ao regravar:** `validConditionReferences()` também corre no
  caminho de gravação do editor (`saveAutomationDraft`). Uma automatização antiga com ids de
  condição órfãos é recusada com mensagem accionável em vez de ser silenciosamente limpa; a
  migração 6 não faz esse saneamento. Não há migração de dados para esta situação — o utilizador
  tem de remover a referência ou recriar a condição. `unit-tested`; sem dados reais de uma
  versão publicada para confirmar a incidência.
- **Consentimento em rascunho recusado por desenho:** repetir uma execução de rascunho devolve
  «Não é possível repetir uma execução de rascunho. Guarde a automatização primeiro.»
  (`draftRepeatIsRefusedInProduction`); é uma decisão de segurança, não um defeito pendente.
- **Repetição após reinício do motor:** o histórico vem da base de dados, mas a fonte do run
  (`m_runSources`) vive em memória. Depois de reiniciar, `repeat()` recusa o run mesmo que
  `Completed`. Persistir a fonte do run exigiria nova coluna/migração e está fora desta fase.
  > **Superseded by ADR-0012 (B1):** migração 7 persiste a origem; `repeatWorksAfterEngineRestart()`
  > passa com o consentimento actual.
- **Aviso de consentimento impreciso para automatização nova:** a mensagem «Configuração
  alterada: consentimento revogado. Autoriza e guarda novamente.» também aparece no primeiro
  guardar de uma automatização nova com gatilho que exige consentimento, quando nada foi
  alterado. O comportamento (exigir consentimento) é correcto; o texto é enganador.
- **Leitura síncrona na interface:** `consentValid()` faz uma leitura SQLite curta a partir do
  QML na thread da interface. A consulta é local e pequena, mas não é assíncrona — se o
  repositório ficar lento, pode atrasar um frame. Não foi medida em carga.
  > **Superseded by ADR-0012 (B3):** medida em 0,115 ms/leitura; mantida síncrona de propósito.
- **Registos estáticos:** após `registerTriggers(false)`, alterar gatilho/caminho/intervalo revoga o
  consentimento e a releitura bloqueia disparos, mas só uma nova chamada a `registerTriggers(false)`
  (o editor fá-la ao guardar) aplica o novo tipo de observador. Não há hot-reload automático.
- **`SessionStart` global:** dispara todas as automações activas com consentimento válido, em
  todos os workspaces. A interface lista o workspace de cada registo para transparência; não
  existe filtro por workspace activo nesta fase.
- **Sem execução de plugins nem atalhos globais:** a API de plugins continua declarativa e o
  atalho é apenas app-local. Nenhum código de plugin é carregado (Fase 6, fora do âmbito).
  > **Superseded by ADR-0010 / Fase 10 Task 8:** atalhos globais existem e passam pelo diálogo de
  > confirmação; nenhum plugin é executado (inalterado).
- **Sem monitor físico novo:** nenhuma captura nova foi feita na Fase 5; a evidência visual é a
  da Fase 4 e a do fluxo do editor em Wayland real registada no relatório da Task 4. Nenhum
  resultado de backend falso é apresentado como prova de compositor.
- **Ferramentas de análise:** `clang-tidy` com a `compile_commands.json` original termina com
  código 1 por `unknown argument: '-mno-direct-extern-access'` (flag exclusiva do GCC), com 0
  erros de código. A compile DB filtrada, igual à do CI, termina sem erros; a contagem real está
  em `docs/TESTING.md`.

## Correcções da ronda final (2026-11-28)

- **Disparo repetido por gravação:** `registerTriggers(bool fireSessionStart)` separa a reconstrução
  dos observadores do disparo de `SessionStart`; o editor passa `false` e `main.cpp` passa `true`.
  O cooldown deixa de ser a única barreira. Teste: `savingRebuildsTriggersWithoutRefiringSessionStart`.
- **Validação de caminhos:** `AutomationPathGuard` canonicaliza symlinks numa única implementação
  usada por motor, dispatcher e serialização. O serializador resolve `${nome}` para uma raiz
  permitida antes de exigir caminho absoluto, fechando o ciclo exportar→importar de esquema 4
  (`schema4VariableTriggerPathRoundTrips`). A importação de esquema 4 exige que cada `${nome}` do
  `triggerPath` corresponda a uma variável declarada na mesma automatização
  (`triggerPathRequiresDeclaredVariables`); nomes mal formados ou reservados com ponto são recusados
  pela validação do caminho e o dispatcher continua a revalidar o valor resolvido antes de vigiar.
- **Valores de condição:** a validação de rascunho usa `safeInputText` (aceita `${`, continua a
  rejeitar `..`, caracteres de shell e nova linha), alinhada com `evaluateConditions()` e com a
  importação (`draftValidationAcceptsPlaceholderConditionValue`).
- **Codificação de acções:** mais de seis campos agora é recusado explicitamente, em vez de ser
  aceite sem as opções extra (`overlongEncodedActionIsRejected`).
- **Confirmação:** `setDesktop` pede apenas a confirmação específica, mesmo com
  `confirmBeforeRun` activo (`setDesktopAsksOnceEvenWithGenericConfirmation`).
- **Execução no editor:** com uma automatização gravada carregada, o botão primário executa a
  gravada e muda de etiqueta; o botão da lista continua disponível.
- **Intervalo de temporizador:** valores fora do intervalo são sinalizados, não clampados
  (`timerOutOfRangeIsFlaggedAndValidFires`).

## Consequências

A Fase 5 entrega variáveis/condições previsíveis, gatilhos com consentimento, permissões
explícitas, repetição auditável e persistência versionada sem aceitar código do utilizador. Os
quatro graus de evidência de ADR-0007 (`unit-tested`, `simulated backend`,
`actual compositor verification`, `unverified`) mantêm o mesmo significado: os gatilhos e o motor
são `unit-tested`, o editor foi exercitado em Wayland real, e monitor físico duplo, plugins
executados e atalhos globais permanecem `unverified`/fora do âmbito. O próximo trabalho seguro é
a Fase 6 (atalhos globais via `GlobalAccel` e execução de plugins, com decisão de segurança
explícita), sem iniciar backends GNOME/Sway/Hyprland.
> **Superseded by ADR-0012 / Fase 10:** Fase 6 fechada; `unit-tested` e evidência `virtual` de
> atalhos globais na Task 8; gatilhos executados na aplicação real na Task 7. Monitor físico
> duplo, plugins executados e outros compositores continuam `unverified`.
