# Arquitectura

## 1. Direcção

Adoptar uma arquitectura modular em camadas, sem criar um sistema de microserviços. É uma aplicação desktop local; a comunicação entre módulos deve ser simples e observável.

```text
┌──────────────────────────────────────────────────────────┐
│                    UI — Qt Quick / Kirigami               │
│  Main shell · AppSidebar · Pages · Dialogs · Components   │
│             AppTheme tokens · Shortcuts · StackView       │
└───────────────────────────┬──────────────────────────────┘
                            │ QAbstractItemModel / invokables
┌───────────────────────────▼──────────────────────────────┐
│                    Application Services                   │
│  ActivationService · Importer · WindowMatcher · Tracker   │
└──────────────┬───────────────────────────────┬─────────────┘
               │                               │
┌──────────────▼─────────────┐   ┌─────────────▼─────────────┐
│        Domain Model        │   │       Port Interfaces     │
│ Workspace · Layout · Selector│ Launch · Window · Display  │
└────────────────────────────┘   └─────────────┬─────────────┘
                                               │
                                ┌──────────────▼─────────────┐
                                │       Infrastructure       │
                                │ SQLite · D-Bus · KWin      │
                                │ XDG Desktop · Portals      │
                                └────────────────────────────┘
```

## 2. Camadas

### Domain

Entidades e regras independentes de Qt Widgets/QML, D-Bus e SQLite. Exemplos: `Workspace`,
`LaunchEntry`, `WindowLayout`, `Automation`. `WindowSelector` (`window_identity.h`) é a identidade
persistente da janela: atributos documentados do KWin, `legacyWindowId` para compatibilidade e
`userRuleId` como etiqueta opcional (não fonte de confiança). `normalizeTitle()`/`titleKeyFor()`
também vivem aqui. `internalId` e PID ficam apenas em `WindowInfo` como identidade de sessão.
`LayoutProfile` (`layout_profile.h`) pertence ao workspace e contém geometria/escala/regras por
saída; `UserMatchRule` (`user_match_rule.h`) é uma fonte de arestas independente, comparada por
igualdade exacta. Decisão em `docs/decisions/ADR-0008-layout-rules.md`. A Fase 5 acrescenta
`AutomationVariable {id,name,kind,value}` (`automation_variable.h`),
`AutomationCondition {id,automationId,variableName,op,value}` (`automation_condition.h`) e os
campos de acção `conditions` (ids), `requiredPermissions` e `confirmBeforeRun`
(`automation_action.h`). `Automation` (`automation.h`) passa a transportar variáveis, condições,
configuração de gatilho, `grantedPermissions`, `permissionsVersion` (0 legado / 1 explícito),
`consentGiven`, `consentRevision` e `consentRevisionAtGrant`. Nenhuma destas estruturas guarda
expressões ou código: decisão em `docs/decisions/ADR-0009-automation-completion.md`.

### Application

Coordena casos de utilização. `ActivationService` valida o contexto, calcula o plano de execução,
pede confirmação quando necessário e executa acções através de interfaces. Para janelas,
`WindowMatcher::match()` é uma função pura e determinística que pontua selectores contra janelas
observadas (`None`/`Weak`/`Probable`/`High`/`Exact`); só `High`/`Exact` autorizam movimento e
empates no melhor nível são ambíguos. O matching usa agora uma **atribuição global um-para-um**
sobre arestas `Exact`/`High`: dois óptimos com o mesmo perfil são `ambiguous` e nada é movido;
`Weak`/`Probable` nunca entram no grafo. O contrato público continua a ser um `WindowMatch` por
selector, na ordem de entrada, para preservar progresso e restauro tudo-ou-nada
(`docs/decisions/ADR-0007-instance-and-hardening.md`). `WindowStartupTracker` espera por janelas
esperadas usando `listWindows` e eventos `windowAdded`/`windowRemoved`, com progresso, timeout e
cancelamento — sem bloquear a thread GUI e com guardas contra callbacks após destruição.
`InstanceController` aplica a instância única (`org.linuxcontext.App.Raise()`) antes da
inicialização do backend e emite `raiseRequested` para a apresentação. A Fase 4 acrescenta
`LayoutCompatibility::check()` (função pura que falha fechada), as regras do utilizador no
`WindowMatcher` e o restauro por perfil: `restoreWorkspaceLayout()` auto-selecciona um perfil
compatível e `restoreWorkspaceLayoutForProfile()` permite repetir depois de editar. Nenhuma janela
é movida quando o inventário é desconhecido ou a compatibilidade falha.

`AutomationEngine` executa acções tipadas em `QTimer` (sem bloquear a interface), resolve
`${nome}` com variáveis validadas (`Text`/`Number`/`Path`), avalia condições por id antes de cada
acção, aplica permissões (`permissionsVersion` 0 legado / 1 *fail-closed*), pede confirmação para
`confirmBeforeRun`/`setDesktop`, guarda até 50 runs e implementa `repeat(runId)` apenas para runs
`Completed`, com novo UUID, releitura da automatização, cooldown de 5 s e reentrância bloqueada
por chave (`automation.id` ou `draft:<uuid>`). `EngineState` fornece os reservados só de leitura
`lc.lastRunStatus`/`lc.lastActionIndex`. `AutomationTriggerDispatcher` regista no arranque todas
as automações activas com consentimento válido, em todos os workspaces: `SessionStart` dispara
imediatamente, `FileAppeared` usa `QFileSystemWatcher` na pasta-mãe com filtro pelo nome do
ficheiro e `Timer` usa `QTimer` com intervalo limitado. Antes de cada disparo automático a
automatização é relida para detectar revogação de consentimento; os estados de registo são
explícitos e expostos ao QML. Qualquer alteração de configuração incrementa `consentRevision` e
revoga o consentimento gravado, que só pode ser renovado por um novo guardar sem alterações.

`GlobalShortcutManager` (Fase 6) detém um `QAction` por contexto (`linux-context-workspace-<uuid>`)
e usa `KF6::GlobalAccel` para gravar, ler e remover sequências; `sync(ids)` restaura as sequências
gravadas e remove acções de contextos ausentes. Não chama `ActivationService`: emite
`globalActivationRequested(id)`, que a apresentação encaminha pelo fluxo de confirmação existente.
`isGlobalShortcutAvailable()` é o contrato de conflito (sem roubo de tecla); os testes substituem
esse virtual. Decisão em `docs/decisions/ADR-0010-extensibility.md`.

### Ports / interfaces

Contratos como `ApplicationLauncher`, `WindowManagerBackend`, `VirtualDesktopBackend` e `DisplayBackend`. Não devolver classes específicas de KWin ou GNOME através destas interfaces.
`WindowManagerBackend::listDisplays()` devolve `DisplayInfo {name, serialNumber, width, height,
scale, desktopCount}` com omissão explícita `Unavailable`; `desktopCount` vem de
`workspace.desktops.length` e não é inventado pelo cliente.

### Infrastructure

Implementações concretas: SQLite, descoberta de aplicações `.desktop`, D-Bus, KWin Script, XDG Desktop Portal e integrações futuras. O agente D-Bus verifica o UID do chamador em `NextCommand`/`PushState`/`PushResult` e rejeita payloads com mais de 64 KiB antes de os analisar; SQLite/KConfig recebem `0600` explícito. O script KWin permanece `0644` porque o compositor o lê; falhas de aplicação de permissões são avisadas.

A Fase 7 acrescentou três adaptadores **de investigação**. Na Phase 14 o `SwayBackend` evoluiu para
integração POC-gated: `main.cpp` selecciona-o quando `DesktopEnvironment::detect()` devolve
`Compositor::Sway`, mas a policy A1 em `CompositorBackends::capabilities()` mantém conjunto vazio
para Sway por omissão e `ActivationService` só anuncia/intersecciona capacidades validadas pela
policy — deteção, init ou IPC falso nunca promovem capacidades. O Sway fala `i3-ipc` em `$SWAYSOCK`
(`GET_VERSION`/`GET_TREE`/`GET_OUTPUTS`/`GET_WORKSPACES`, `RUN_COMMAND` tipado apenas no caminho
POC-gated), com parsing fail-closed, identidade B1 e preflight C1 tudo-ou-nada; sem shell nem
payload arbitrário. `HyprlandBackend` e `GnomeBackend` mantêm-se como investigação (sem registo
produtivo com capacidades anunciadas). Todos os adaptadores usam `QLocalSocket`/Qt Core assíncronos
onde aplicável, com fila de um pedido, timeout, limites e validação fail-closed; nenhum bloca a
thread da interface. Tipos/protocolo Sway ficam na camada de infraestrutura; domínio e QML não
importam tipos Sway. IDs do Sway (`con_id`) e do Hyprland (`address`) são apenas de sessão e nunca
servem como chave persistida. Decisões em `docs/decisions/ADR-0011-portability.md` e
`docs/decisions/ADR-0014-sway-backend.md`.

### Presentation

Modelos Qt e propriedades apresentadas ao QML. `SettingsModel` expõe `globalShortcutContexts`,
`setGlobalShortcut` e `clearGlobalShortcut` como fachada do `GlobalShortcutManager`; o menu de
acções rápidas em `Main.qml` apenas encaminha para invokables e diálogos existentes — nenhuma
regra de negócio foi acrescentada em QML. Não deve conter SQL, comandos de sistema ou regras centrais de activação.

A navegação do shell é coordenada por `NavigationController`/`NavigationHistory` (histórico leve,
back/Alt+Left/Esc previsíveis) e por `WorkspaceSelectionGuard`, que invalida seleções removidas ou
inexistentes e redireciona para Contextos. `selectedWorkspaceId` no `Main.qml` é a fonte
autoritativa; páginas recebem ids por propriedade e emitem sinais. Os editores de contexto
(`LaunchEditor`/`LayoutEditor`/`AutomationEditor`, via wrappers/páginas) operam em modo contexto
quando recebem `workspaceId` externo, sem permitir troca silenciosa de contexto.

`NavigationController.applied` identifica as transições `push`, `pop` e `reset`. O componente
`NavigationStackController` aplica essas transições ao `StackView` e conserva as instâncias das
páginas enquanto estão no histórico, preservando rascunhos e posição de scroll ao voltar; quando a
selecção deixa de ser válida, a pilha é reiniciada. `Main.qml` resolve rotas por componentes, sem
duplicar a política de histórico.

`WorkspaceListModel.totalCount` conta todos os contextos persistidos, incluindo arquivados,
independentemente da pesquisa e dos filtros da página. `containsWorkspace()` e `workspaceInfo()`
resolvem a identidade/metadados de um contexto fora do modelo filtrado, para que pesquisa ou arquivo
não invalidem a selecção nem ocultem o nome/ícone da navegação. `favoriteWorkspaces` fornece ao
Overview os favoritos visíveis segundo `showArchived`, sem herdar o filtro de pesquisa da página
Contextos. Estes dados de apresentação permitem estados vazios correctos para base vazia, apenas
arquivados, filtros sem correspondências e erros de leitura, mantendo consultas e persistência em
C++.

O editor de layouts (`LayoutEditor.qml`) usa invokables de `WorkspaceListModel` para listar, validar (`validateLayoutDraft`) e gravar (`saveLayoutDraft`) perfis/regras; os ids recebidos são regenerados quando não pertencem ao workspace pedido e o `workspaceId` da chamada é sempre autoritativo. `saveLayoutDraft` valida antes de escrever e, desde a Fase 9, grava numa única transacção com rollback, sem apagar perfis/regras ausentes do rascunho (ADR-0012). O editor de automatizações (`AutomationEditor.qml`) usa invokables de `AutomationEngine` (`createId`, `buildDraft`, `validateAutomationDraft`, `saveAutomationDraft`, `consentValid`, `repeat`, `runDraft`) e a context property `automationTriggers`; o QML monta mapas/listas e mostra estados vazio/erro/sucesso, mas toda a validação de nomes, operadores, permissões, caminho, intervalo e referências de condição vive em C++. A UI de automatizações foi decomposta em secções/componentes (`Automation*Section.qml`) sem mover validação para QML. `consentValid()` faz uma leitura SQLite curta na thread da interface — medida em 0,115 ms/leitura e mantida de propósito para revogação imediata (ADR-0009 e ADR-0012).

## 3. Persistência

- SQLite é a fonte de verdade local.
- Usar migrações versionadas; não alterar tabelas existentes sem migração.
- Preferir transacções para importação e operações compostas.
- Guardar datas em UTC, em formato ISO 8601.
- Usar identificadores estáveis UUID.
- Separar dados de utilizador, preferências e estado transitório.
- Preferências globais futuras podem usar KConfig; os contextos e as relações entre entidades ficam em SQLite.
- Migração 4 acrescenta `window_layouts.identity_version` e reescreve, em transacção, os JSON
  antigos para incluir `selector` com `legacyWindowId`. Exportação usa `schemaVersion: 2` com
  `selector` por janela; a importação aceita 1 (migrando) e 2 e rejeita versões futuras com
  mensagem accionável. Decisão em `docs/decisions/ADR-0006-window-identity.md`.
- Migração 5 acrescenta `layout_profiles` e `match_rules`, com FK **apenas para `workspaces`** e
  `ON DELETE CASCADE`, na mesma transacção de migração com rollback. Exportação usa
  `schemaVersion: 3` com `profiles`/`matchRules`; importação aceita 1, 2 e 3. O reason
  `user-rule:<id>` é um contrato de facto (consumidores usam `startsWith`); `userRuleId` em
  selectores importados é validado como string limitada, não por `safeRuleText` — é apenas uma
  etiqueta. Decisão em `docs/decisions/ADR-0008-layout-rules.md`.
- Migração 6 acrescenta colunas de gatilho/consentimento/permissões em `automations` e cria
  `automation_variables`/`automation_conditions` (PK em `id`, FK `ON DELETE CASCADE`), na mesma
  transacção com rollback. Linhas v5 mantêm `permissions_version = 0` (modo legado). Exportação
  usa `schemaVersion: 4` com `variables`/`conditions`/`triggerConfig`/`permissions`; importação
  aceita 1–4, rejeita versões futuras e verifica referências órfãs antes de gravar. Decisão em
  `docs/decisions/ADR-0009-automation-completion.md`.
- Atalhos globais não vivem em SQLite: `KGlobalAccel` guarda as sequências no `kglobalacceld` do
  KDE, por componente e objectName estável; a aplicação só lê o que o daemon devolve e não escreve
  um ficheiro próprio. Dependência e limitação em ADR-0010.

## 4. Integração com o ambiente gráfico

A integração deve ser feita por adaptadores. A aplicação identifica sessão, compositor, versão e capacidades disponíveis. Para o MVP, implementar primeiro KDE Plasma 6/Wayland.

O controlo de janelas deve ser mediado pelo KWin, através do KWin Script versionado
`org.linuxcontext.kwin.v3` e de uma interface D-Bus controlada. O processo principal não deve
tentar contornar as restrições de Wayland. O protocolo v3 inclui atributos de identidade e
`output.name`/`serialNumber` nas janelas, `x/y/hasLogicalOrigin` em `listDisplays`, e separa dois canais:
`PushResult` conclui pedidos; `PushState` (`windowAdded`/`windowRemoved`) alimenta apenas o
acompanhamento de estado, nunca a conclusão de um comando. Versão diferente é recusada nos dois lados.
`listDisplays` devolve inventário real de saídas e `desktopCount`; script desactualizado devolve
`unsupported` e a compatibilidade falha fechada, sem inventar ecrãs.

Cada backend declara capacidades como:

- listar janelas visíveis;
- obter identificadores e metadados de janela;
- mover/redimensionar janelas;
- alternar área de trabalho virtual;
- mover uma janela entre áreas de trabalho;
- identificar e direccionar monitores;
- detectar mudanças de sessão;
- listar ecrãs com geometria, escala e número de áreas de trabalho (`listDisplays`).

A ausência de uma capacidade deve produzir um estado explícito (`Unsupported`, `Unavailable`, `PermissionRequired` ou `Failed`) e nunca um sucesso simulado.

## 5. Execução de aplicações

Representar um lançamento como dados estruturados:

```json
{
  "desktopId": "org.kde.konsole.desktop",
  "arguments": ["--workdir", "/home/user/Projects/example"],
  "workingDirectory": "/home/user/Projects/example"
}
```

Resolver aplicações através de ficheiros `.desktop` e usar `QProcess` com executável e argumentos separados. Não concatenar argumentos numa linha de shell nem executar `sh -c`.

## 6. Plugins

A API é versionada (`apiVersion` 1), declarativa e com permissões/capacidades explícitas.
`PluginManifest::parse` é o único analisador: é usado por `PluginRegistry::discover()` e por
`tools/plugin_tool.cpp` (`--validate`/`--template`), que partilham também o limite de 256 KiB
(`PluginManifest::maxManifestBytes`). `PluginRegistry` guarda confiança/activação em KConfig do
utilizador; a descoberta rejeita IDs duplicados e a CLI valida um ficheiro de cada vez.
`examples/plugins/*.json` são manifestos de exemplo. **Nenhum código de plugin é carregado ou
executado**: plugins nativos executariam código com os privilégios do utilizador e exigiriam uma
nova decisão de segurança e versão de API (ADR-0001, ADR-0010).

## 7. Concorrência

- A thread GUI nunca espera por processos, I/O de disco prolongado ou operações D-Bus lentas.
- Serviços de activação comunicam progresso (`activationService.layoutProgress`) e resultados.
- Operações de base de dados são curtas e transaccionais.
- Cancelamento e timeout fazem parte dos contratos das operações demoradas; o restauro de janelas
  usa um timeout central de 20 s por omissão e é tudo-ou-nada: nenhuma janela é movida se algum
  selector ficar não resolvido, fraco ou ambíguo.
- O motor de automatizações encadeia acções com `QTimer::singleShot`, nunca com espera síncrona;
  o dispatcher usa `QFileSystemWatcher`/`QTimer` e releitura do repositório antes de disparar.
  Reentrância e cooldown por chave impedem acumulação de execuções. `consentValid()` é a excepção
  conhecida: uma leitura SQLite curta na thread da interface (ADR-0009).

## 8. Estado do código incluído

Domain, Application, Presentation e Infrastructure estão implementados: `Workspace` com
`iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder` e `updatedAt`; `Database`
com migrações versionadas em transacção (`schema_migrations`, agora até à versão 5);
`ActivationService`, `WindowMatcher` com atribuição global e regras do utilizador,
`WindowStartupTracker`, `InstanceController`, `LayoutCompatibility`, serialização de esquema 4 (importa 1–4),
repositório SQLite e backend KWin v2 com `listDisplays`. A Fase 4 acrescenta o editor de formulário
e o restauro por perfil compatível (ADR-0008); a Fase 5 acrescenta variáveis, condições,
`AutomationEngine`, `AutomationTriggerDispatcher`, permissões por acção, consentimento por revisão
e repetição segura, com migração SQLite 6 (ADR-0009). A Fase 6 acrescenta
`GlobalShortcutManager` (KF6::GlobalAccel), a fachada em `SettingsModel`, o menu de acções rápidas
em `Main.qml` e a CLI `plugin_tool` com exemplos — todos os metadados, sem execução de plugins
(ADR-0010). No shutdown
limpo, `main.cpp` desregista os serviços e descarrega o script pelo caminho completo usado no
carregamento, sem afectar scripts alheios.

A Fase 12 modularizou o QML: `Main.qml` ficou limitado ao shell (janela, paleta, sidebar, StackView,
diálogos globais e ligações/atalhos globais); as áreas funcionais vivem em `src/qml/pages/`, os
diálogos em `src/qml/dialogs/`, os componentes reutilizáveis em `src/qml/components/` e os tokens
visuais em `src/qml/theme/AppTheme.qml` (singleton). Os editores existentes foram preservados com a
sua API e encapsulados por páginas wrapper. O estado `selectedWorkspaceId` é mantido no shell e
passado por propriedades; nenhuma regra de negócio foi movida para QML.

A Fase 13 consolidou a UX sobre essa estrutura: `AppTheme` passou a expor tokens transversais com
fallback seguro para testes e o `Kirigami.Theme` da janela passa a ser a fonte de tema herdada pelas
páginas; `NavigationController`/`NavigationHistory`/`NavigationStackController`/
`WorkspaceSelectionGuard` tornam navegação e selecção previsíveis mesmo durante pesquisa/arquivo,
Lista/Grelha usa `settingsModel.viewMode` como fonte única, e `WorkspaceListModel` fornece contagem
global, identidade e favoritos independentes da pesquisa. Os editores de contexto foram
reorganizados em secções: `AutomationEditor` usa `Automation*Section.qml`; `LayoutEditor` mantém
modelos/drafts/validação no page e delega cartões de perfil e regras do utilizador a
`LayoutProfileCard.qml`/`LayoutUserRuleCard.qml`; a sequência permite reordenar acções. Há melhorias
de responsividade/acessibilidade. A superfície do modelo de apresentação C++ foi ampliada; esquema
SQLite, formato de exportação, regras de negócio e contratos existentes do backend não foram
alterados. Os quatro graus de evidência de ADR-0007 foram preservados.

O QML continua dedicado à apresentação: o estado do
backend, o progresso do restauro e `raiseRequested` chegam por propriedades/sinais expostos por
C++, sem regras de negócio em QML.

A evidência é mantida em quatro graus distintos — `unit-tested`, `simulated backend`,
`actual compositor verification` e `unverified` — definidos em
`docs/decisions/ADR-0007-instance-and-hardening.md` e aplicados em
`docs/capability-matrix.md`. O ciclo real fechar→reabrir→restaurar correu em Plasma Wayland com
um ecrã físico; a sondagem de dois ecrãs correu num KWin **virtual** real. A interface do editor
foi exercitada em Wayland real; perfis, regras e `listDisplays` são `unit-tested` e permanecem
`unverified` em KWin real com dois monitores físicos ou escala mista. A Fase 5 mantém os mesmos
graus: motor, gatilhos, migração 6 e esquema 4 são `unit-tested` (17/17 alvos em dev e release);
a interface do editor de automatizações, incluindo gravação e "Repetir", foi exercitada em
Plasma Wayland real nas capturas `p5-automation-*.png` (obtidas na Task 4, não nesta task de QA);
os gatilhos automáticos não foram observados a disparar no compositor (`unverified`). A Fase 6
mantém os mesmos graus: gestor de atalhos e CLI são `unit-tested` (persistência e despacho D-Bus
incluídos), o menu e os diálogos são `actual compositor verification` (`task2-*.png` em Plasma
Wayland real); conflito real entre processos, leitura de alterações do kcm em tempo real, plugins
executados e tema escuro/escala 150 % no menu permanecem `unverified`. Limitações e comandos em
`docs/TESTING.md`, `docs/SECURITY_AUDIT.md`, ADR-0008, ADR-0009 e ADR-0010. A Fase 7 mantém os
mesmos quatro graus: os adaptadores Sway/Hyprland são `unit-tested` contra servidor IPC falso
(21/21 alvos em dev e release) e o contrato GNOME é `unit-tested`; os três permanecem `unverified`
como compositores reais — nenhum foi executado nesta máquina, nenhum é seleccionado em produção e
nenhum resultado de IPC falso é apresentado como evidência de compositor. `simulated backend`
continua a designar apenas os simuladores já existentes; `actual compositor verification` continua
a designar apenas Plasma Wayland/prova KWin real. Comandos e limitações em `docs/TESTING.md` e
ADR-0011.
