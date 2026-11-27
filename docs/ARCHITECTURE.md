# Arquitectura

## 1. Direcção

Adoptar uma arquitectura modular em camadas, sem criar um sistema de microserviços. É uma aplicação desktop local; a comunicação entre módulos deve ser simples e observável.

```text
┌──────────────────────────────────────────────────────────┐
│                    UI — Qt Quick / Kirigami               │
│          Pages · Dialogs · Views · Theme · Shortcuts       │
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
igualdade exacta. Decisão em `docs/decisions/ADR-0008-layout-rules.md`.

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

### Ports / interfaces

Contratos como `ApplicationLauncher`, `WindowManagerBackend`, `VirtualDesktopBackend` e `DisplayBackend`. Não devolver classes específicas de KWin ou GNOME através destas interfaces.
`WindowManagerBackend::listDisplays()` devolve `DisplayInfo {name, serialNumber, width, height,
scale, desktopCount}` com omissão explícita `Unavailable`; `desktopCount` vem de
`workspace.desktops.length` e não é inventado pelo cliente.

### Infrastructure

Implementações concretas: SQLite, descoberta de aplicações `.desktop`, D-Bus, KWin Script, XDG Desktop Portal e integrações futuras. O agente D-Bus verifica o UID do chamador em `NextCommand`/`PushState`/`PushResult` e rejeita payloads com mais de 64 KiB antes de os analisar; SQLite/KConfig recebem `0600` explícito. O script KWin permanece `0644` porque o compositor o lê; falhas de aplicação de permissões são avisadas.

### Presentation

Modelos Qt e propriedades apresentadas ao QML. Não deve conter SQL, comandos de sistema ou regras centrais de activação. O editor de layouts (`LayoutEditor.qml`) usa invokables de `WorkspaceListModel` para listar, validar (`validateLayoutDraft`) e gravar (`saveLayoutDraft`) perfis/regras; os ids recebidos são regenerados quando não pertencem ao workspace pedido e o `workspaceId` da chamada é sempre autoritativo. `saveLayoutDraft` valida antes de escrever, mas não é transaccional: uma falha a meio pode deixar escrita parcial (limitação em ADR-0008).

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

## 4. Integração com o ambiente gráfico

A integração deve ser feita por adaptadores. A aplicação identifica sessão, compositor, versão e capacidades disponíveis. Para o MVP, implementar primeiro KDE Plasma 6/Wayland.

O controlo de janelas deve ser mediado pelo KWin, através do KWin Script versionado
`org.linuxcontext.kwin.v2` e de uma interface D-Bus controlada. O processo principal não deve
tentar contornar as restrições de Wayland. O protocolo v2 acrescenta atributos de identidade e
`output.name`/`serialNumber` a cada janela, e separa dois canais: `PushResult` conclui pedidos;
`PushState` (`windowAdded`/`windowRemoved`) alimenta apenas o acompanhamento de estado, nunca a
conclusão de um comando. Versão diferente é recusada nos dois lados. O comando `listDisplays`
devolve o inventário real de saídas e `desktopCount`; um script desactualizado devolve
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

O sistema de plugins deve ser acrescentado apenas depois de estabilizar os contratos internos. Preferir uma API versionada, metadados declarativos e permissões explícitas. Plugins nativos são código executável com os privilégios do utilizador: devem ser tratados como software de confiança, não como scripts inofensivos.

## 7. Concorrência

- A thread GUI nunca espera por processos, I/O de disco prolongado ou operações D-Bus lentas.
- Serviços de activação comunicam progresso (`activationService.layoutProgress`) e resultados.
- Operações de base de dados são curtas e transaccionais.
- Cancelamento e timeout fazem parte dos contratos das operações demoradas; o restauro de janelas
  usa um timeout central de 20 s por omissão e é tudo-ou-nada: nenhuma janela é movida se algum
  selector ficar não resolvido, fraco ou ambíguo.

## 8. Estado do código incluído

Domain, Application, Presentation e Infrastructure estão implementados: `Workspace` com
`iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder` e `updatedAt`; `Database`
com migrações versionadas em transacção (`schema_migrations`, agora até à versão 5);
`ActivationService`, `WindowMatcher` com atribuição global e regras do utilizador,
`WindowStartupTracker`, `InstanceController`, `LayoutCompatibility`, serialização de esquema 3,
repositório SQLite e backend KWin v2 com `listDisplays`. A Fase 4 acrescenta o editor de formulário
e o restauro por perfil compatível; as decisões estão em ADR-0008. No shutdown
limpo, `main.cpp` desregista os serviços e descarrega o script pelo caminho completo usado no
carregamento, sem afectar scripts alheios. O QML continua dedicado à apresentação: o estado do
backend, o progresso do restauro e `raiseRequested` chegam por propriedades/sinais expostos por
C++, sem regras de negócio em QML.

A evidência é mantida em quatro graus distintos — `unit-tested`, `simulated backend`,
`actual compositor verification` e `unverified` — definidos em
`docs/decisions/ADR-0007-instance-and-hardening.md` e aplicados em
`docs/capability-matrix.md`. O ciclo real fechar→reabrir→restaurar correu em Plasma Wayland com
um ecrã físico; a sondagem de dois ecrãs correu num KWin **virtual** real. A interface do editor
foi exercitada em Wayland real; perfis, regras e `listDisplays` são `unit-tested` e permanecem
`unverified` em KWin real com dois monitores físicos ou escala mista. Limitações e comandos
em `docs/TESTING.md`, `docs/SECURITY_AUDIT.md` e ADR-0008.
