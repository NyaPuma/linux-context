# Auditoria de segurança — Linux Context 0.1.0

- Data: 2026-11-28 (Fases 5 e 6 acrescentadas; auditoria base de 2026-11-27 mantida abaixo)
- Âmbito: todo o código C++/QML do branch `phase6-extensibility` (sucede ao branch
  `phase32-real-validation` e ao branch `phase5-automation`), incluindo a embalagem, a ronda
  de correcções finais de 2026-11-26, a Fase 3.1 (identidade persistente e restauro fiável,
  `55730dc..34dfcda`) e toda a Fase 3.2 (`ca75f00..25ee669`): matching global, instância única,
  endurecimento D-Bus/`0600`, ciclo real e validação de dois ecrãs em KWin virtual. Acrescenta a
  Fase 4 neste branch (`086efb4..b024551` + fecho de QA): perfis, regras do utilizador, editor,
  migração 5 e esquema 3; decisões em ADR-0008. Acrescenta a Fase 5 em `phase5-automation`
  (`64da716..bbdb209`, documentação final em `ee21b49`, ronda final de correcções em
  `5afdaf8`): variáveis/condições orientadas a dados, gatilhos com consentimento,
  permissões por acção, repetição segura, migração 6 e esquema 4; decisões em ADR-0009.
  Acrescenta a Fase 6 neste branch (`8acd690..365dc65`): atalhos globais com `KF6::GlobalAccel`,
  menu de acções rápidas e ferramentas/exemplos declarativos de plugins; decisões em ADR-0010.
  Acrescenta a Fase 7 neste worktree (`e331b39..2876ab4` + QA final): adaptadores de investigação
  para Sway/i3 e Hyprland (IPC local) e um adaptador GNOME explicitamente `Unsupported`; decisões
  em `docs/decisions/ADR-0011-portability.md`. Nenhum é registado em `main.cpp` e nenhum move janelas.
  Acrescenta a Fase 9 neste worktree (Tasks 1–8): gravação atómica do rascunho, pasta de dados
  `0700` com symlink rejeitado, migração 7 para repetição após reinício com consentimento actual,
  gatilhos endurecidos, paleta QML declarativa e CI completo; decisões em ADR-0012.
  Acrescenta a Fase 10 neste worktree (Tasks 1–9): cooldown de recusas, revalidação de cache de
  atalho, validação de `userRuleId`, `DELETE` escopado por workspace, `listDisplays` real em
  KWin virtual, gatilhos executados em sessão real e duas `Accessible.description` a11y-only nos
  botões de remoção. Sem nova dependência, privilégio, root, rede, telemetria, identidade ou
  comportamento de confirmação; decisões em
  `docs/superpowers/specs/2026-11-29-desktop-integration-design.md`. Acrescenta a Fase 11
  (Tasks 1–5): o `GlobalShortcutManager` passou a espelhar os sinais D-Bus do `KGlobalAccel`
  em runtime (handler **só lê**, sem polling e sem escrita no daemon; ADR-0013), QuickTest entrou
  no CTest, a árvore AT-SPI foi lida com `pyatspi` em KWin isolado e foi confirmada uma única
  saída física. Sem nova dependência, privilégio, root, rede, telemetria, identidade, versão ou
  publicação; decisões em `docs/superpowers/specs/2026-11-30-hardware-and-api-design.md`.
- Método: revisão estática dirigida ao código, com verificação do comportamento em tempo de
  execução já registada nas fases anteriores (sessão Plasma Wayland real com KWin 6.8.3, incluindo
  KWin virtual com dois ecrãs) e nos testes automáticos (16/16 em dev e release na QA da Fase 4).
  A Fase 4 é `unit-tested` e a interface do editor foi vista em Wayland real; `listDisplays` e o
  restauro por perfil não foram exercitados num compositor real até Fase 9 (ver §Fase 9: um ecrã
  físico, `eDP-1`, serial vazio). A Fase 5 é `unit-tested`
  (17/17 alvos em dev e release; `automation-engine` 32 casos e `automation-triggers` 12 casos;
  15 slots após a Fase 9 Task 5)
  e o editor foi exercitado em Plasma Wayland real na Task 4; os gatilhos automáticos não foram
  observados a disparar no compositor **até Fase 10**. Na Fase 10 Task 7, `SessionStart`,
  `FileAppeared` e `Timer` dispararam na aplicação real em Plasma Wayland live, com linhas brutas
  de `automation_history` em `docs/evidence/p10-automation-triggers.md` — `actual compositor
  verification` para esses casos; rótulos de estado na UI, reentrância < 60 s e alguns sub-casos
  permanecem `unverified`/`unit-tested`.
  A Fase 7 é `unit-tested` contra servidores IPC falsos (21/21 alvos em dev e release) e revista
  estaticamente; **nenhuma** sessão Sway/Hyprland/GNOME real foi executada e nenhuma ausência de
  D-Bus foi observada com barramento espião. **Não** foi feito fuzzing, teste de intrusão, revisão
  por terceiros nem execução de Flatpak/CI nesta máquina. As afirmações abaixo distinguem "verificado" de "por fazer"; as secções de
  disposição final atribuem um estado a cada achado em aberto.

## Resumo

| Área | Veredito | Risco residual principal |
|---|---|---|
| Execução de processos | Sem shell; argumentos separados; `flatpak run <id>` validado | Lista negra de wrappers (excepto o caso estreito do Flatpak); timeout cobre só o arranque |
| Importação JSON | Validação estrita antes de gravar, incluindo ícone/cor e acções completas | Regras de argumento mais fracas na importação do que no lançamento |
| D-Bus / KWin script | Apenas barramento de sessão; protocolo v3 validado (v1/v2 recusados); `PushState` separado de resultados; chamador verificado por UID e payload ≤ 64 KiB | Processos do mesmo UID continuam autorizados; script KWin legível por todos (0644) por necessidade do compositor |
| Matching / restauro | Atribuição global um-para-um com só `High`/`Exact` a mover janelas; tudo-ou-nada; timeout e cancelamento | Ambiguidade residua em títulos dinâmicos sem papel de janela; dois monitores físicos por validar |
| Plugins | Apenas metadados declarativos; confiança explícita; manifestos até 256 KiB | Confiança ligada ao ID, não ao conteúdo |
| Dados locais | SQLite/KConfig do utilizador; sem rede; pasta da aplicação `0700` com symlink rejeitado; `0600` em SQLite, `-wal`, `-shm` e KConfig após `sync()`, sem alterar o `umask` global | `-wal`/`-shm` recriados depois da última reaplicação dependem do `umask`; directório partilhado com outros UIDs fora do controlo da aplicação; script KWin `0644` por necessidade do compositor |
| Perfis/regras (Fase 4 + RC) | Validação em C++, `safeRuleText`, igualdade exacta, compatibilidade falha fechada, FK só para `workspaces`; remoção ligada na UI e limitada ao workspace; `saveLayoutDraft` numa única transacção sem apagar omissos | `userRuleId` em selector não passa por `safeRuleText` (é id de ligação validado em C++); razão `user-rule:<id>` é contrato de facto; botões de remoção não revalidados por AT-SPI |
| Automatização (Fase 5 + RC) | Dados orientados a dados (sem expressões), revalidação após substituição, condições por id, consentimento por revisão, permissões v1 *fail-closed*, repetição só de `Completed` com novo UUID, migrações 6/7 e esquema 4 transaccionais; repetição após reinício usa a automatização e o consentimento actuais da BD | Ids órfãos em registos legados recusados ao regravar; aviso de consentimento impreciso para automatização nova; `consentValid()` lê SQLite na thread da interface (medido: 0,115 ms/leitura, mantido); rascunhos e histórico legado sem origem não repetíveis; `setDesktop` sem backend (`Weak`/`Probable` e rótulos de UI permanecem `unverified`) |
| Atalhos globais (Fase 6) | Sem atalho por omissão; registo explícito em Preferências; duplicados internos e sequências ocupadas recusados sem roubo; leitura após registo; activação com `confirmBeforeActivate=true` pelo diálogo de confirmação existente | Persistência depende do `kglobalacceld`; conflito inter-processos, duplicado rejeitado, idempotência e limpeza observados em KWin `virtual` (Fase 10 Task 8), não em dois monitores físicos; com a preferência desligada o atalho activa directamente (contrato existente, sem mudança nesta fase); desde a Fase 11 os sinais do daemon são espelhados sem polling (ADR-0013), observado em `virtual` no helper; kcm dentro do processo GUI e `setShortcut` sem sinal permanecem `unverified` |
| Acções rápidas (Fase 6) | Reutilizam invokables/diálogos existentes; remoção e activação mantêm confirmação; nomes acessíveis e foco por tab; nenhuma regra de negócio nova em QML | Tema escuro, escala 150 % e navegação por setas dentro do menu não exercitados; algumas observações AT-SPI sem artefacto cometido |
| Adaptadores IPC (Fase 7 / Phase 14-15) | Sway/Hyprland usam sockets locais validados, payload ≤ 4 MiB, limites de nós/itens, timeout/cancelamento e JSON fail-closed. Sway Phase 14: `RUN_COMMAND` apenas por `SwayCommandBuilder` tipado (allowlist, IDs `1..2^53-1`, inventário pré-validado), sem shell/payload arbitrário; POC-gated, A1 vazia, C1 tudo-ou-nada sem rollback. Hyprland Phase 15: `dispatch hl.dsp.*` apenas por `HyprlandCommandBuilder` tipado (allowlist `[A-Za-z0-9_.:-]`, `address:0x...`, versão >=0.57.0 para escrita), sem shell/`exec_cmd`/`exec_raw`/`keyword`/Lua arbitrário; POC-gated, A1 vazia, C1 tudo-ou-nada sem rollback; sem serial inventado. IDs só de sessão. | Compositores Sway/Hyprland reais `unverified` nesta máquina; fake IPC não prova compositor. Sway rejeita IDs/nomes/campos inválidos em bloco; Hyprland rejeita nomes com espaços e ids voláteis por validação/builder; workspaces/outputs falham fechados. Chamador deve manter adaptador vivo até callbacks terminarem. |
| GNOME (Fase 7) | `Unsupported` síncrono em todas as operações, sem `QtDBus`, sem chamadas assíncronas | Nenhuma API de Shell ou D-Bus foi confirmada em sessão real; ausência de D-Bus provada por código/teste, não por spy |

Não há código de plugin nativo, telemetria, sincronização remota, conta, `sudo` ou serviço root.

## 1. Execução de subprocessos

**Verificado.** `ProcessLauncher::launch()` chama `QProcess::start(programa, argumentos)` com
programa e argumentos em campos distintos (`src/infrastructure/process_launcher.cpp:70`); não
existe `sh -c`, `bash -c` ou construção de linha de comando a partir de texto do utilizador.

A cadeia de entrada é validada em vários pontos:

- `XdgDesktopEntry::find()` exige um ID `.desktop` sem `..` e com carácter restrito
  (`xdg_desktop_entry.cpp:20-31`), limita o ficheiro a 1 MiB (`:12`, `:201`) e lê apenas o grupo
  `[Desktop Entry]`.
- `tokenizeExec()` rejeita `;`, `|`, `` ` ``, `$`, `>`, `<`, `&`, quebras de linha, aspas por
  fechar e códigos de campo desconhecidos (`xdg_desktop_entry.cpp:50-64`, `:127-176`).
- shells e wrappers conhecidos (`sh`, `bash`, `env`, `sudo`, `pkexec`, `xargs`, …) são recusados,
  tal como `-c`/`/c` nos tokens do `Exec` (`xdg_desktop_entry.cpp:66-113`). A única excepção é
  `flatpak run <id>`, aceite quando o identificador tem pelo menos três segmentos alfanuméricos
  válidos; `flatpak` sem `run`, com ID inválido ou com `-c` continua recusado.
- `buildLaunchCommand()` valida os argumentos da entrada (`xdg_desktop_entry.cpp:257-271`), exige
  caminhos existentes sem `..` para `%f/%F/%u/%U` (`:281-399`) e uma pasta de trabalho existente
  (`:404-410`).
- `ActivationService::openTarget()` só aceita `http`, `https`, `mailto` e `file` e confirma a
  existência de ficheiros locais (`src/application/activation_service.cpp:688-712`).
- O motor de automatizações só executa acções tipadas; `safeTarget()` recusa `..`, caracteres de
  shell e nova linha (`src/application/automation_engine.cpp:16-20`, `:444-447`), atrasos são
  limitados a 5 minutos (`:203`, `:299`; constante em `src/domain/automation_action.h:10`) e
  `setDesktop` falha explicitamente enquanto não há backend (`:353-368`).

O timeout de 30 s e o cancelamento aplicam-se ao **arranque**, não ao tempo de vida da aplicação
iniciada — limitação conhecida e aceite para o MVP.

**Riscos residuosos (deixados em aberto, não corrigidos nesta fase):**

- A protecção contra wrappers continua a ser uma lista negra; variantes não listadas não são
  detectadas. A excepção Flatpak cobre apenas `flatpak run <id>` com ID validado.
- `-c`/`/c` são recusados apenas nos tokens do `.desktop`; argumentos fornecidos pelo utilizador
  são passados como valores separados (sem shell), mas podem ser interpretados pela aplicação
  de destino. Isto pode bloquear entradas legítimas e não foi testado por clique automatizado.
- O teste de timeout real de 30 s não foi executado; apenas os caminhos de timeout/cancelamento
  simulados.
- O índice por item não é apresentado na UI e a conclusão da activação não distingue
  visualmente sucesso de erro (achados de UI das Tasks 5/7, deferidos).

## 2. Validação de importação

**Verificado.** `WorkspaceSerializer::validate()` (`src/application/workspace_serializer.cpp`)
limita a entrada a 1 MiB, exige JSON com objecto raiz, chaves exactas (sem desconhecidas),
`format == org.linuxcontext.workspace`, `schemaVersion` 1, 2 **ou 3** (Fase 4), tipos correctos,
datas ISO 8601,
identificador e nome não vazios, e valida cada entrada, layout e automatização. Caminhos com `..`
e argumentos com `;`, `|`, `` ` `` ou `$(` são recusados. Versões futuras são rejeitadas com
mensagem accionável; nenhum campo é descartado silenciosamente.

No esquema 2, cada regra de janela pode trazer um objecto `selector` com chaves fechadas e tipos
verificados (`desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `normalizedTitle`,
`titleKey`, `outputName`, `outputSerial`, `legacyWindowId`, `userRuleId`, `normalWindow`,
`transient`, `ordinal`). Selectores com chaves desconhecidas, tipos errados ou `ordinal` não inteiro
são recusados antes de qualquer escrita. Na importação de esquema 1, o `windowId` antigo é copiado
para `legacyWindowId` — é dados, não código: nenhum valor de selector é executado nem usado como
comando. A migração SQLite 4 aplica a mesma reescrita em transacção, com rollback em qualquer
falha (testes `migration4AddsSelectorsAndRollsBack`, `migration4RollsBackOnFailure`).

`importWorkspace()` valida antes de tocar na base de dados e
`WorkspaceRepository::importWorkspaceData()` faz toda a escrita numa transacção com rollback em
qualquer falha, incluindo falha de `commit()` (`src/infrastructure/workspace_repository.cpp:466-505`).
IDs repetidos falham pela chave primária e anulam a transacção. Todas as escritas usam
declarações preparadas. Nenhum valor importado é executado como código.

**Riscos residuosos:**

- `safeArgument()` do serializador (`workspace_serializer.cpp:146-153`) é mais fraco do que o validador de lançamento
  (`xdg_desktop_entry.cpp:57-64`): aceita `>`, `<`, `&` e `$` simples. Esses valores não se
  tornam execução — são revalidados no lançamento — mas uma importação pode aceitar uma entrada
  que depois falha ao activar. Não há fuzzing do validador.
- O teste `importWorkspace(data, nullptr, &error)` não prova a rejeição por si só (retorno
  antecipado); a cobertura real vem do teste de `validate()` (Task 4, deferido).
- Os ramos de `commit()` em `duplicate()` e `reorder()` passaram a fazer rollback antes de
  reportar o erro, por simetria com a importação; a falha de `commit()` em SQLite não é
  reproduzível de forma determinística nos testes (cobertura apenas dos caminhos de erro
  normais).
- `reorder()` rejeita agora listas vazias e IDs repetidos antes de abrir a transacção. A validação
  da lista completa não é aplicada porque as vistas arquivadas submetem legitimamente um subconjunto.

## 3. D-Bus e script KWin

**Verificado.** O agente é registado apenas no barramento de sessão, como
`org.linuxcontext.Agent`, objecto `/linuxcontext`, com `NextCommand()`, `PushResult()` e
`PushState()` (`src/infrastructure/kwin/kwin_window_backend.h:27-30`,
`kwin_window_backend.cpp:312-315`). Não há serviço TCP, socket de rede nem `--system` D-Bus. O
adaptador exige que o `id` do payload seja igual ao `requestId` recebido e rejeita JSON inválido
(`kwin_window_backend.cpp:104-116`).

O protocolo `org.linuxcontext.kwin.v3` valida envelope, nome/versão exactos (versões anteriores recusadas),
comandos permitidos, alvos, geometria (máx. 100000 por coordenada), até 256 itens, IDs até 256
caracteres, títulos até 512 e mensagens até 1024 caracteres nos dois sentidos
(`src/infrastructure/window_protocol.cpp`). Comandos inválidos não chegam ao script. Nenhum
payload pode pedir execução de programa. Cada `WindowInfo` e cada `WindowTarget` v2 tem os seus
campos limitados por tamanho (`MAX_STRING = 256`), incluindo `outputName`/`outputSerial`.

**Separação de canais (correcção da revisão da Task 6):** `PushResult(id, json)` é o único canal
que conclui pedidos e exige `id` igual ao `requestId`. `PushState(id, json)` só publica eventos
`windowAdded`/`windowRemoved`; o agente valida o `kind` e a estrutura do evento e o encaminha para
`WindowStartupTracker`. Um `PushState` com ID de pedido válido **não** pode completar, falsificar
ou cancelar esse pedido (teste `pushStateEmitsWindowEventWithoutCompleting`; eventos malformados
em `pushStateRejectsMalformedEvents`).

**Verificação de peer e limite (Fase 3.2):** `PushState`/`PushResult` rejeitam strings de payload
acima de 64 KiB **antes** de `QJsonDocument::fromJson` e respondem `InvalidArgs` quando a chamada
vem do barramento. `NextCommand()` passa pelo **mesmo** controlo de UID antes de consumir a fila:
um chamador com UID diferente não pode ler IDs/geometria de janelas nem esvaziar a fila. Para
chamadas D-Bus, o adaptador consulta o `QDBusContext` do objecto exportado (o agente, não o
adaptador — exigência da Qt), resolve o proprietário com
`QDBusConnectionInterface::serviceOwner()/serviceUid()` e recusa (`AccessDenied` + aviso) UID
diferente do UID do processo ou falha na consulta. Chamadas directas em processo (testes) não têm
contexto D-Bus e continuam permitidas. Não há polkit nem rede; ver testes
`oversizedPushPayloadsAreRejected`, `dbusPushFromOwnUidIsAccepted`,
`peerUidIsComparedWithProcessUid` e `nextCommandChecksPeerUid`.

**Exclusão documentada:** o script KWin instalado em
`$XDG_DATA_HOME/kwin/scripts/linux-context/` permanece com `0644` (`ReadOwner|WriteOwner|
ReadGroup|ReadOther`) porque o compositor KWin, a correr noutro contexto, precisa de o ler. Não é
aplicado `0600` a esse ficheiro; em contrapartida a instalação recusa alvos symlink e limita o
recurso incorporado a 64 KiB.

O arranque só instala o script quando `XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP` contém
KDE, `WAYLAND_DISPLAY` existe, `org.kde.KWin` está registado e a versão é ≥ 6
(`kwin_window_backend.cpp:259-296`). O script é escrito por utilizador em
`$XDG_DATA_HOME/kwin/scripts/linux-context/`, sem root, recusa alvos symlink e limita o recurso
incorporado a 64 KiB (`:26`, `:56-94`). Segundo a secção «Protocolo» de
`docs/capability-matrix.md`, o script usa apenas APIs de scripting do KWin e não executa comandos
externos. A matriz de capacidades
(`src/infrastructure/compositor_backends.cpp:3-19`) anuncia operações de janela apenas para
Plasma Wayland; GNOME, Sway, Hyprland e X11 recebem conjunto vazio e a interface diz
«sem backend validado — capacidades por validar».

**Riscos residuosos:**

- Processos **com o mesmo UID** e acesso ao barramento de sessão podem continuar a chamar
  `NextCommand()` e `PushResult()`/`PushState()`. O UID é verificado, mas não há polkit, segredo
  partilhado nem distinção entre processos do mesmo utilizador. O impacto é limitado: é possível
  espiar comandos (IDs de janela e geometria, sem segredos), falsificar estados/resultados na
  interface ou provocar timeouts ao consumir a fila. Não permite executar código nem afectar
  outros utilizadores. Aceite como limite do MVP.
- O limite de 64 KiB é aplicado à string UTF-8 recebida; a simulação de um chamador com UID
  estranho real não foi possível nesta máquina (utilizador sem CAP_SETUID). O teste
  `nextCommandChecksPeerUid` exercita o ramo de recusa com um UID esperado sintético injectado no
  adaptador, e `dbusPushFromOwnUidIsAccepted` cobre o fluxo D-Bus real com o UID próprio.
- `org.kde.kwin.Scripting.start()` inicia todos os scripts carregados, não apenas este; se o
  agente terminar abruptamente, o script pode ficar carregado a fazer polling sem efeito
  (secção «Limitações documentadas» de `docs/capability-matrix.md`).
- Capacidades declaradas individualmente não foram verificadas uma a uma; a sonda ao vivo foi
  repetida nas Tasks 4 e 5 (sessão live com 1 ecrã e KWin virtual com 2 ecrãs) e a interface foi
  validada em sessão Wayland real. `MoveWindowBetweenDesktops` continua sem verificação em sessão
  múltipla; ver a disposição final e `docs/capability-matrix.md`.
- Em Flatpak, `$XDG_DATA_HOME` é privado da aplicação, pelo que o host KWin não vê o script
  instalado: o controlo de janelas fica indisponível e é reportado como tal. Não foi concedido
  acesso de escrita a `xdg-data/kwin` — isso permitiria a código sandboxed influenciar o
  compositor. O manifesto Flatpak **não foi compilado nem executado** nesta máquina.
- **Resolvido:** a exclusividade por sessão é aplicada por `InstanceController` através de
  `org.linuxcontext.App` (`main.cpp:43-49`, `instance_controller.cpp:48-67`), antes de qualquer
  backend ser iniciado: a segunda instância **levanta a primeira** via `Raise()` e termina com
  código 0, sem registar `org.linuxcontext.Agent`. É um comportamento de instância única
  intencional, não um erro de backend — a primeira instância mantém-se funcional. Sem barramento
  de sessão o guard não consegue exclusivar e o arranque continua normalmente. O `Raise()` não
  garante mudança de janela activa (política de foco do KWin) e, por decisão explícita, não verifica UID do peer: só pede `show`/`raise` da própria janela (ADR-0007 §1.6). Transcrição live em `docs/evidence/p32-single-instance.md`.

### 3.1 Correspondência e confiança de restauro

**Verificado.** `WindowMatcher::match()` é uma função pura: não toca em D-Bus, SQLite nem no
compositor. O movimento só é autorizado com `High` ou `Exact`; `Weak`, `Probable`, `None`,
empate no melhor nível, janelas transitórias e não normais bloqueiam a operação. O restauro é
tudo-ou-nada: se algum selector não resolve, nenhuma janela é movida e a mensagem nomeia os
selectores em falta (`allOrNothingWhenSelectorMissing`, `ambiguousMatchIsRejectedWithoutMovingWindows`,
`tieAtBestLevelIsAmbiguous`, `transientAndNonNormalWindowsAreExcluded`). Os IDs de sessão
(`internalId`/PID) nunca são gravados como chave primária: o `legacyWindowId` só preserva o
comportamento anterior quando a instância original ainda existe (`originalInstanceKeepsLegacyBehaviour`).
Depois da correspondência, o `matchedWindowId` é validado contra o índice da regra antes de
substituir o alvo (`correspondência incompleta` falha em vez de mover a janela errada).

**Riscos residuosos:** a correspondência por título normalizado continua dependente de um
`desktopFileName`/`windowRole` estável; títulos dinâmicos sem papel de janela podem descer para
`Probable` e, correctamente, bloquear o restauro. Isto é uma falha explícita, não um movimento silencioso.
A validação com GTK, XWayland e diálogos transitórios reais permanece por fazer.

### 3.2 Acompanhamento de arranque

**Verificado.** `WindowStartupTracker` é assíncrono e usa `QTimer` mais os eventos v2; não bloqueia
a thread GUI. O timeout é central (20 s por omissão, configurável), o cancelamento pára o
acompanhamento e limpa o progresso, e `finished` reporta IDs/títulos em falta em vez de sucesso
(`timeoutReportsMissingSelector`, `cancelWhileWaitingClearsReasonAndProgress`, `cancelIgnoresLateCallbacks`).
Callbacks de `listWindows` e de eventos usam guardas de destruição para não tocar num objecto já
libertado (`destroyedTrackerIgnoresWindowEvents`, correcção da Task 6). O progresso é monótono
(`progressIsMonotonic`) e as remoções observadas antes da snapshot são honradas
(`removalBeforeListSnapshotIsHonoured`).

**Riscos residuosos:** o timeout de 20 s é uma heurística; aplicações que demorem mais falham
explicitamente e podem ser repetidas pelo utilizador (observado nos ciclos A/B/E em sessão real).
O tracker não detecta, por si só, mudanças de topologia de monitores — isso depende da resposta
`unavailable` do script; o caminho de nome de ecrã ausente foi exercitado num KWin virtual com dois
ecrãs, mas desconexão/reconexão real continua por verificar.

### 3.3 Perfis, regras do utilizador e editor (Fase 4)

**Verificado.** As regras do utilizador são comparadas por igualdade exacta: só activas, completas
e com um único candidato produzem aresta `High`; desactivadas, incompletas ou ambíguas não geram
aresta. `userRuleId` do selector é uma etiqueta e não uma fonte de confiança — o teste
`userRuleIdLabelIsNotATrustSignal` confirma que um rótulo não promove uma correspondência fraca.
O motivo devolvido é `user-rule` ou `user-rule:<id>`; consumidores devem usar `startsWith` porque
o sufixo é dados (contrato de facto, ADR-0008).

`LayoutCompatibility::check()` é puro e falha fechada: inventário vazio, saída ausente,
resolução/escala diferentes, desktop fora do intervalo, regra sem aplicação ou perfil sem regras impedem
qualquer movimento. `restoreWorkspaceLayoutForProfile()` reaplica a validação antes de mover.
`listDisplays` usa apenas `workspace.screens`, `output.name`/`serialNumber`, geometria,
`devicePixelRatio` e `workspace.desktops.length`; um script desactualizado devolve `unsupported`
e nunca produz um inventário inventado.

No editor, `validateLayoutDraft()` valida todos os rascunhos em C++ antes de qualquer escrita;
`saveProfile()`/`saveUserRule()` usam `resolvedRecordId()`, que regenera ids que não pertençam ao
workspace pedido (incluindo `../`, `;`, newlines e UUID de outro contexto) e forçam o
`workspaceId` da chamada. Campos de perfil/regra passam por `safeRuleText` (sem `..`, newlines,
`;`, `|`, `` ` ``, `$(`; limite de tamanho). Exportação `schemaVersion: 3` com `profiles`/
`matchRules`; importação aceita 1/2/3 e rejeita versões futuras. Migração 5 cria as tabelas com
FK apenas para `workspaces` e `ON DELETE CASCADE`, em transacção com rollback.

**Riscos residuosos:**

- **Resolvido na RC:** `saveLayoutDraft()` grava agora todos os DELETE/INSERT numa única transacção
  com rollback em qualquer falha, sem apagar perfis/regras ausentes do rascunho; o teste de rollback
  usa um gatilho SQLite (`saveLayoutDraftRollsBackWholeDraftOnFailure`). A remoção explícita continua
  limitada ao workspace por `WHERE id = :id AND workspace_id = :workspace_id` (ADR-0012 §A1).
- Em `validSelector()`/`WindowSelectorJson`, `userRuleId` é verificado apenas como string de
  tamanho limitado, não por `safeRuleText`. Na prática é um id de ligação copiado para o motivo da
  correspondência; não é executado, não é chave de confiança e a regra apontada é validada em C++
  antes de gerar aresta.
- `WorkspaceRepository::removeProfile()`/`removeUserRule()` são agora ligados por botões no editor
  e recebem `workspaceId`: a cláusula `WHERE id = :id AND workspace_id = :workspace_id` impede que
  um id válido de outro contexto apague dados. A interação dos botões não foi revalidada por AT-SPI
  em Wayland real após esta alteração (`unverified`).
- `listDisplays` e o restauro por perfil passaram a ter `actual compositor verification` na Fase 9
  (Task 7), mas **apenas num ecrã físico** (`eDP-1`, serial vazio, escala 1). Dois monitores físicos,
  escala mista, `outputSerial` não vazio, GTK/XWayland/transitórias com perfis e a troca real entre
  desktops permanecem `unverified`.
- Tema `Light`: o sintoma histórico de campos escuros (`task5-editor-light.png`) **não se reproduziu**
  com o binário actual na sessão da Task 6. Foi acrescentada uma ligação global de paleta no QML como
  protecção declarativa; com o estilo `org.kde.desktop` não foi observada mudança visual atribuível
  a essa ligação. Não é uma falha da validação C++, nem se afirma que o bug foi corrigido.

## 4. Confiança em plugins

**Verificado.** Nesta versão **nenhum código de plugin é carregado ou executado**: os manifestos
são apenas metadados (`src/domain/plugin_manifest.h:14-15`, `src/main.cpp:78-83`). O analisador
exige JSON objecto, campos obrigatórios, ID reverse-DNS com pelo menos dois rótulos (≤ 255
caracteres), `apiVersion` exactamente 1 e capacidades de uma lista fechada
(`plugin_manifest.h:36-107`). A descoberta lê só `$XDG_DATA_HOME/linuxcontext/plugins/*.json`,
ignora ficheiros inválidos com aviso e ignora IDs duplicados
(`src/infrastructure/plugin_registry.cpp:48-84`).

Um plugin começa não confiável e desactivado: `setEnabled()` recusa plugins não confiáveis,
`trust()` nunca activa automaticamente e `untrust()` desactiva (`:132-173`). O estado fica apenas
em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, sem root e sem envio para fora do dispositivo.

**Riscos residuosos:**

- `discover()` ignora manifestos com mais de 256 KiB antes de os ler; a CLI `plugin_tool` partilha
  agora o mesmo limite (`PluginManifest::maxManifestBytes`). Exemplos declarativos e ferramentas de
  validação/geração existem e estão documentados em `docs/PLUGIN_DEVELOPMENT.md` (Task 3).
- A confiança está ligada apenas à *string* do ID: substituir o ficheiro por outro com o mesmo ID
  mantém a confiança, mesmo que as capacidades declaradas mudem. Hoje o impacto é apenas
  informação errada na interface; tornar-se-ia grave quando existisse carregamento nativo — o que
  exigirá uma nova decisão de segurança e revisão desta secção.
- O diálogo de confiança mostra capacidades e origem, mas a "confirmação por clique automatizado"
  não foi exercitada (achado deferido da Task 5, aplicável ao padrão de diálogos).

## 5. Armazenamento de dados e privacidade

**Verificado.** A base de dados fica em
`QStandardPaths::AppDataLocation/linux-context.sqlite3` (`src/main.cpp:51-52`), dentro da pasta
de dados do utilizador; não é exigido root. `Database::open()` activa `PRAGMA foreign_keys = ON`
e `journal_mode = WAL` (`src/infrastructure/database.cpp:70-106`); as migrações correm dentro de
uma transacção (`database.cpp:128-190`). Preferências e confiança de plugins usam KConfig
(`main.cpp:70-82`).
Não foram encontradas chamadas de rede (`QNetwork*`, sockets, HTTP) no código; não há tokens,
palavras-passe ou segredos em SQLite.

**Riscos residuosos:**

- A pasta específica da aplicação é ajustada para `0700` e um symlink nela é rejeitado com erro de
  inicialização; os pais controlados pelo utilizador (por exemplo `XDG_DATA_HOME`) não são tocados.
  `0600` é aplicado ao ficheiro SQLite principal e a `-wal`/`-shm` (pré-criados quando possível)
  depois da abertura e das migrações, e aos ficheiros KConfig depois de `sync()` (`settings`,
  preferências e confiança de plugins). Testes da RC: `databaseFilesAreOwnerOnly` (que suja a
  permissiva da pasta antes de `initialize()`) e `symlinkedDataDirectoryIsRejected`; traço `strace`
  confirma `chmod` apenas na pasta da aplicação. O script KWin é a excepção deliberada (`0644`,
  ver §3) porque o compositor precisa de o ler. A umask global do processo não é alterada.
- Limitação conhecida e aceite (A2): o SQLite pode recriar `-wal`/`-shm` depois de um checkpoint ou
  de uma nova ligação. Nessas recriações **posteriores à última reaplicação** as permissões voltam a
  depender do `umask` do processo. Não há um ponto de aplicação fiável sem envolver o ciclo de vida
  interno do SQLite, e alterar a umask global afectaria outros componentes; se a pasta for
  partilhada, esse risco acrescenta-se ao da substituição de ficheiros abaixo.
- Se a pasta de dados for partilhada com outros UIDs, a permissão do ficheiro não protege contra
  eliminação/substituição por quem tem permissão de escrita na pasta; essa configuração não é
  criada pela aplicação.
- A segunda ligação SQLite usada para o histórico de automatizações não tem teste de concorrência
  (Task 9, deferido).
- `Database::open()/initialize()/applyMigrations()` aceitam `error == nullptr` (alargamento
  inofensivo da interface). As falhas de migração propagam agora o erro da consulta que falhou,
  com teste dedicado que bloqueia a inserção em `schema_migrations`.
- As migrações são testadas isoladamente (`schema-migrations`); não existe ainda actualização a
  partir de uma versão publicada, porque 0.1.0 ainda não foi lançada.

## 5.1 Automatização (Fase 5, 2026-11-28)

**Verificado.** `resolveVariables()` (`src/application/automation_engine.cpp`) aceita apenas
`${nome}` com `[A-Za-z_][A-Za-z0-9_]*` ou os reservados `lc.lastRunStatus`/`lc.lastActionIndex`
(estes últimos fornecidos por `EngineState`, não graváveis). Placeholders desconhecidos/mal
formados falham com log. A entrada e a string resolvida são revalidadas (≤256 caracteres, sem
`..`, `;`, `|`, `` ` ``, `$()` ou newline, e sem `${` por resolver); variáveis `Path` são
absolutas e ficam dentro de `$HOME`/pasta de dados da aplicação **depois** da substituição, e
`Number` exige `toDouble()` finito. O backend de lançamento volta a validar o valor resolvido
(`tst_activation_service.cpp`), pelo que uma variável não pode introduzir um argumento de shell.
Condições (`Equals`/`NotEquals`/`IsSet`/`IsUnset`) são avaliadas por id antes de cada acção: uma
condição falsa regista `acção ignorada: condição`; id/variável/valor ausente falha fechado.
Nada é avaliado como código; não há expressões, regex ou QML com lógica de negócio.

Permissões: `permissionsVersion == 0` preserva as automações migradas (comportamento anterior,
com `setDesktop` ainda sujeito a confirmação); a versão 1 exige que cada `requiredPermissions`
seja um nome válido e esteja em `grantedPermissions` — uma lista vazia não exige concessão.
Novas gravações usam 1. `setDesktop` exige confirmação em ambos os modos e falha explicitamente
enquanto não existir backend de áreas de trabalho; nenhuma acção eleva privilégios. O editor mostra
o aviso antes de gravar uma acção `setDesktop`.

Consentimento: qualquer alteração de gatilho/caminho/intervalo/acções/variáveis/condições/permissões
incrementa `consentRevision` e força `consentGiven=false`/`consentRevisionAtGrant=-1`. O editor
mostra o estado gravado via `consentValid()`, a única fonte da regra. O dispatcher regista apenas
automações activas com consentimento válido, em todos os workspaces, e relê cada automatização
antes de disparar — revogação ou desactivação posterior bloqueia o disparo. `FileAppeared` vigia a
pasta-mãe com `QFileSystemWatcher`, filtra pelo nome do ficheiro e canonicaliza symlinks para
impedir alvos fora das raízes permitidas; sem pasta, o estado é `trigger path unavailable` e não
há watcher. `Timer` limita o intervalo a 60 000–86 400 000 ms.

Repetição: `repeat(runId)` exige `Completed`, recusa `Cancelled`/`Failed`/`Refused`, cria novo
UUID, relê a automatização gravada e reavalia consentimento/permissões/cooldown. Reentrância é
impedida por chave estável (`automation.id` ou `draft:<uuid>`) com cooldown de 5 s em relógio
monotónico; o histórico é limitado a 50 runs. Persistência: migração 6 transaccional com rollback
(migra v5 para `permissionsVersion = 0`) e exportação `schemaVersion: 4` que aceita 1–4, rejeita
versões futuras e verifica referências de condição órfãs antes de gravar
(`migration6PreservesV5AutomationsAsLegacy`, `migration6RollsBackOnFailure`,
`rejectsDanglingAutomationReferences`, `draftRepeatIsRefusedInProduction`).

**Riscos residuosos (disposição na tabela abaixo):** registos legados com ids de condição órfãos
são recusados ao regravar (sem saneamento na migração 6); a mensagem de consentimento é imprecisa
numa automatização nova; `consentValid()` lê SQLite na thread da interface, mas a medição da Fase 9
(0,115 ms/leitura) não justificou torná-la assíncrona — a leitura síncrona preserva a revogação
imediata; **resolvido na RC:** a migração 7 persiste a origem do run e `repeat()` passou a reler a
automatização actual da BD (consentimento incluído), pelo que funciona após reinício; rascunhos e
histórico legado sem origem não são repetíveis por decisão de segurança; os gatilhos automáticos
careciam de observação em compositor real **até Fase 10** (Task 7: `SessionStart`, `FileAppeared` e
`Timer` dispararam na aplicação real em Plasma Wayland — `actual compositor verification`).

## 5.2 Atalhos globais, acções rápidas e ferramentas de plugins (Fase 6, 2026-11-28)

**Verificado.** `GlobalShortcutManager` mantém um `QAction` por contexto com objectName estável
`linux-context-workspace-<uuid>` e regista sequências apenas por acção explícita do utilizador em
Preferências — nenhum atalho é criado por omissão. Sequências inválidas ou não canónicas e
duplicados internos são recusados; um atalho ocupado por outra aplicação é recusado por
`KGlobalAccel::isGlobalShortcutAvailable(sequence, component)`, sem roubo. Após registar, a
sequência devolvida por `KGlobalAccel::shortcut(action)` é a fonte de verdade; se o daemon não
mantiver nenhuma, a gravação falha com erro. `sync()` restaura as sequências gravadas com
`Autoloading` e remove as acções de contextos ausentes/arquivados; o destructor não apaga a
configuração (desliga apenas as ligações `triggered` e elimina os `QAction`). `unregisterAll()` é
usado apenas nos testes e limpa sequências sem remover os `QAction`. O componente é
`QCoreApplication::applicationName()`; o teste de persistência com daemon vivo usa esse nome por
omissão, sem sessão Plasma Wayland.

O atalho global **não** activa directamente: o manager emite `globalActivationRequested(id)` e
`Main.qml` chama `root.activateWorkspace()`, o mesmo caminho do botão — pré-visualização e
confirmação continuam a respeitar `confirmBeforeActivate`. O despacho real do KGlobalAccel foi
exercitado via `getComponent`/`invokeShortcut` num teste D-Bus **unitário com `kglobalacceld` vivo**
(sem Plasma Wayland; sem o serviço, o caso é `QSKIP`). Não há root,
rede, script de plugin nem comando de shell no caminho do atalho.

As acções rápidas chamam apenas invokables e diálogos já existentes: activar e remover passam
pelas confirmações; favorito/duplicar/arquivar/capturar/repor usam os mesmos caminhos dos botões.
A ordem é estável, os itens têm `Accessible.name` e `activeFocusOnTab`, e nenhuma regra de negócio
foi acrescentada em QML.

`tools/plugin_tool.cpp` reutiliza `PluginManifest::parse` e a constante
`PluginManifest::maxManifestBytes` (256 KiB), partilhada com `PluginRegistry::discover()`.
`--validate` verifica o tamanho antes de `readAll()` e falha com exit 1; `--template` valida o
resultado com o mesmo analisador antes de escrever. Nenhum manifesto é executado: os exemplos em
`examples/plugins/` são dados. A rejeição de IDs duplicados continua exclusiva da descoberta,
que compara vários ficheiros.

**Riscos residuosos (disposição na tabela abaixo):** a persistência depende do `kglobalacceld`;
um conflito real entre processos foi observado em KWin `virtual` na Fase 10 Task 8 (barramento e
sequências isoladas reais; sem dois monitores físicos); uma alteração feita no kcm não era
relecta até à Fase 11, que passou a espelhar os sinais `yourShortcutGotChanged`/
`yourShortcutsChanged` num handler **só de leitura**, sem polling, timers ou escrita no daemon
(ADR-0013); o espelho foi observado no código de produto compilado num helper (`virtual`), mas
dentro do processo GUI continua `unverified`; regravar a sequência igual é idempotente; o menu não foi exercitado em tema
escuro, escala 150 %
nem com setas/Enter dentro dele, e algumas observações AT-SPI não têm artefacto cometido.

## 6. Qualidade do processo (achados deferidos relevantes para release)

- Existe deriva de formatação pré-existente: 74 violações em 8 ficheiros de
  `clang-format --dry-run -Werror` entre o estilo configurado (LLVM/Attach) e o estilo Allman
  já cometido (Task 1, deferido). `git clang-format --diff HEAD` está limpo e o CI verifica
  apenas linhas alteradas; o alinhamento global não foi feito nesta fase para evitar uma
  reformatação ampla e não relacionada.
- Manifestos descobertos têm limite de tamanho, mas continuam sem assinatura (ver §4). A remoção
  de contextos pede confirmação; os restantes diálogos não foram exercitados por clique
  automatizado.
- O relatório da Task 5 falava em "12 casos" quando existem 11 slots em
  `tst_activation_service.cpp` (deferido); nenhum documento versionado repete essa contagem.

## Disposição final dos riscos residuais (Fase 3.2, 2026-11-27)

Todos os achados em aberto nas secções acima têm agora um estado explícito. `Corrigido`/`Verificado`
significa evidência observada; `Aceite` é uma decisão de MVP, não uma confirmação de segurança;
`Não verificado` pertence ao grau `unverified` de ADR-0007 e não deve ser lido como sucesso.

| § | Achado residual | Estado | Disposição e evidência |
|---|---|---|---|
| 1 | Lista negra de wrappers | Aceite (MVP) | Sem shell: `QProcess::start(programa, argumentos)`; shells/`-c` e `flatpak run <id>` cobertos por testes de `xdg_desktop_entry`. Variantes não listadas permanecem fora do âmbito. |
| 1 | `-c`/`/c` rejeitados só nos tokens `.desktop`; args do utilizador; sem clique UI | Aceite / Não verificado (UI) | Argumentos são revalidados em `buildLaunchCommand` e passados separadamente; interpretação pela app de destino depende dessa app. Sem prova por clique automatizado. |
| 1 | Timeout real de 30 s não executado | Não verificado | Cobertura por caminhos de timeout/cancelamento simulados; execução real de 30 s não repetida. |
| 1 | Índice por item ausente; conclusão não distingue sucesso/erro visualmente | Parcialmente verificado / Diferido (Fase 4) | `p32c-08-restore-success.png`, `p32d-09-missing-application.png` e `p32e-10-ambiguous-same-app.png` mostram mensagens distintas; índice por item continua sem UI dedicada. |
| 2 | `safeArgument()` do serializador mais fraco que o lançamento | Aceite / Não verificado (fuzzing) | Valores revalidados no lançamento; nenhum fuzzing do validador. |
| 2 | Teste `importWorkspace(data, nullptr, &error)` não prova rejeição | Verificado por outro teste | Cobertura real nos testes de `validate()`; limitação do teste declarada, sem alteração de contrato. |
| 2 | Falha de `commit()` em `duplicate()`/`reorder()` não reproduzível | Aceite | Rollback simétrico implementado; falha de `commit()` do SQLite não é reproduzível de forma determinística. |
| 2 | `reorder()` não valida a lista completa | Aceite | Lista vazia e IDs repetidos rejeitados; subconjuntos das vistas arquivadas são legítimos. |
| 3 | Processos com o mesmo UID autorizados | Aceite (decisão) | ADR-0007: sem polkit, segredo ou rede; impacto limitado a comandos de janela sem segredos. |
| 3 | Chamador com UID estrangeiro real não exercitado (sem `CAP_SETUID`); limite de 64 KiB na string UTF-8 | Parcialmente verificado / Não verificado | `nextCommandChecksPeerUid` exerce o ramo de recusa com UID sintético e não consome a fila; `dbusPushFromOwnUidIsAccepted` cobre o fluxo D-Bus real com o UID próprio; `oversizedPushPayloadsAreRejected` cobre o limite. Nenhum chamador estrangeiro real nesta máquina. |
| 3 | `start()` inicia todos os scripts; script fica carregado após saída abrupta | Corrigido (limpo) / Aceite (abrupto) | `dbus-monitor` capturou `unloadScript(<caminho completo>)` e `isScriptLoaded` passou a `false` no shutdown limpo; scripts alheios intactos. Com `SIGTERM` o script permanece carregado (documentado). |
| 3 | Capacidades não verificadas uma a uma | Verificado em parte | Tasks 4/5: sonda em sessão live e KWin virtual; `MoveWindowBetweenDesktops` e troca entre vários desktops continuam `unverified`. |
| 3 | Flatpak com `$XDG_DATA_HOME` privado; manifesto não compilado | Não verificado / Aceite | Nenhum build Flatpak local; sem permissão de escrita em `xdg-data/kwin`; `docs/PLATFORM_SUPPORT.md` e `docs/RELEASE_CHECKLIST.md` registam a limitação. |
| 3 | Segunda instância mostrava «Backend indisponível» | **Corrigido** | `InstanceController` + `org.linuxcontext.App.Raise()`; teste de conflito de nome e verificação ao vivo com `busctl`; segunda instância sai com código 0. Evidência live em `docs/evidence/p32-single-instance.md`. `Raise()` não garante foco e não verifica UID (decisão em ADR-0007 §1.6). |
| 3.1 | Títulos dinâmicos sem papel estável; GTK/XWayland/transitórias | Verificado (falha segura) / Não verificado (GTK…) | Ciclos A/B falharam explicitamente sem mover janelas; ciclo C teve sucesso com título estável; capturas e logs em `docs/screenshots/`. GTK/XWayland/transitórias reais continuam `unverified`. |
| 3.1 | Custo do matcher em grafos densos/simétricos (achado da Fase 3.2) | Aceite com limite documentado | 100 000 estados, memoização até 100 000 entradas e 1 000 000 exames de aresta; testes denso 16×16 e simétrico 32×32 (falha rápida, limiar de teste 4 s para CI carregado). Acima do limite, `ambiguous` conservador; pico de RSS não medido. |
| 3.2 | Timeout de 20 s é heurístico | Verificado (comportamento explícito) | Ciclos A e E mostraram `tempo esgotado (20000 ms)` e não moveram janelas; no ciclo B a mesma falha foi inferida da mensagem/estado, sem texto cronometrado guardado. Arranque real acima de 20 s não exercitado. |
| 3.2 | Tracker não detecta mudança de topologia | Verificado em parte | `unavailable` com `outputName` inexistente exercitado em KWin virtual com dois ecrãs; desconexão/reconexão física permanece `unverified`. |
| 4 | Manifesto entre 256 KiB e 1 MiB ainda analisado; sem exemplos/ferramentas | **Corrigido** (Fase 6) | Limite de 256 KiB aplicado em `discover()` e na CLI via `PluginManifest::maxManifestBytes`; exemplos em `examples/plugins/` e guia em `docs/PLUGIN_DEVELOPMENT.md`; nenhum código é executado. |
| 4 | Confiança ligada apenas ao ID | Aceite enquanto declarativo | Nenhum plugin nativo é carregado; troca de conteúdo só mostra informação errada na UI. Nova decisão obrigatória antes de executar plugins. |
| 4 | Diálogo de confiança sem clique automatizado | Não verificado | Estado testado em `tst_plugin_registry`; clique automatizado não exercitado. |
| 5 | `-wal`/`-shm` recriados depois dependem do `umask` | Aceite / Verificado em parte | `0600` aplicado em `open()`/migrações e testado (`databaseFilesArePrivate`, `configFilesArePrivateAfterSync`); recriação pós-checkpoint depende do `umask`, sem ponto de aplicação fiável sem interferir no SQLite. |
| 5 | Directório de dados partilhado permite substituição de ficheiros | Aceite (fora do controlo da app) | A aplicação não cria directórios partilhados e não exige root; risco depende da configuração do sistema. |
| 5 | Segunda ligação SQLite sem teste de concorrência | Não verificado / Diferido | Sem teste determinístico de concorrência nesta fase. |
| 5 | `error == nullptr` aceite; erros de migração propagam | Corrigido / Verificado | Teste dedicado bloqueia a inserção em `schema_migrations` e verifica a mensagem propagada. |
| 5 | Migrações isoladas; sem upgrade de versão publicada | Diferido (Fase 8) | 0.1.0 ainda não foi publicada; migração 4 testada com rollback. |
| 6 | Deriva de formatação | Verificado e aceite | `clang-format` 23.1.5 mediu 74 violações preexistentes em 8 ficheiros; `git clang-format --diff HEAD` limpo; reformatação ampla e não relacionada evitada. |
| 6 | Manifestos sem assinatura; diálogos sem clique automatizado | Aceite / Não verificado | Assinatura depende de decisão de release (Fase 8); clique automatizado não exercitado (ver §4). |
| 6 | Relatório da Task 5 dizia «12 casos» quando existem 11 slots | Corrigido | Nenhum documento versionado repete a contagem. |
| 3.3 | `saveLayoutDraft` não transaccional | **Corrigido na RC (Fase 9, Task 1)** | Validação completa antes da escrita e todos os DELETE/INSERT numa transacção com rollback (`saveLayoutDraftRollsBackWholeDraftOnFailure`, gatilho SQLite no teste). Perfis/regras ausentes do rascunho não são apagados (ADR-0012 §A1). |
| 3.3 | `userRuleId` em selector sem `safeRuleText` | Aceite / Verificado como etiqueta | `validSelector()` só verifica tipo/tamanho; o valor é ecoado no motivo `user-rule:<id>` e nunca executa nem pontua. Consumidores devem usar `startsWith`. |
| 3.3 | Motivo `user-rule:<id>` como contrato de facto | Aceite / Documentado | Testes de reason no matcher; ADR-0008 e `docs/ARCHITECTURE.md` registam o formato e a exigência de `startsWith`. |
| 3.3 | Remoção de perfis/regras na UI | Corrigido na fix wave / Não verificado (UI) | O editor liga `removeProfile`/`removeUserRule` com `workspaceId` na cláusula SQL; cobertura `unit-tested` (`editorDraftValidationAndWorkspaceIsolation`), sem revalidação AT-SPI em Wayland real. |
| 3.3 | `listDisplays` e restauro por perfil | **Verificado na RC, 1 ecrã** | Task 7: KWin real, `eDP-1`, serial vazio, 5 regras, auto-selecção e restauro por ID com geometria exacta (`docs/evidence/p7-real-kwin-*.log`). |
| 3.3 | Dois monitores físicos, escala mista, `outputSerial` não vazio, GTK/XWayland | Não verificado (`unverified`) | O KWin virtual de dois ecrãs continua rotulado `virtual`; nenhum ciclo multi-ecrã com monitores físicos; ver `docs/capability-matrix.md`. |
| 3.3 | Campos escuros no tema `Light` | Parcial / `unverified` | Na sessão da Task 6 o sintoma histórico não se reproduziu; ligação global de paleta acrescentada como protecção declarativa, sem mudança visual atribuível com `org.kde.desktop`. |

## Disposição dos riscos residuais da Fase 5 (2026-11-28)

| § | Achado residual | Estado | Disposição e evidência |
|---|---|---|---|
| 5.1 | Ids de condição órfãos em automatização legada ao regravar | Aceite / Documentado | `validConditionReferences()` recusa a gravação com mensagem accionável; a migração 6 não faz saneamento de dados e não existe migração de limpeza. A importação de esquema 4 já verifica as referências antes de gravar (`rejectsDanglingAutomationReferences`). Sem dados de uma versão publicada para medir incidência; ADR-0009. |
| 5.1 | Aviso de consentimento impreciso para automatização nova | Aceite / Documentado | A mensagem «Configuração alterada: consentimento revogado…» também aparece no primeiro guardar com gatilho que exige consentimento. O comportamento de revogação/exigência está correcto; apenas o texto é enganador. ADR-0009. |
| 5.1 | `consentValid()` faz leitura SQLite síncrona na thread da interface | Aceite / **Medido na RC** | `synchronousConsentChecksStayCheap()`: 0,115 ms/leitura (50 `consentValid` + 50 leituras da BD). Mantida síncrona para revogação imediata; não há chamada de rede nem I/O longo; ADR-0009 e ADR-0012 §B3. |
| 5.1 | `repeat()` não funciona para runs de sessões anteriores do motor | **Corrigido na RC (Fase 9, Task 3)** | Migração 7 persiste `source_workspace_id`/`source_automation_id`; `repeatWorksAfterEngineRestart()` passa com novo UUID. Consentimento e `enabled` são sempre lidos da automatização actual da BD; histórico legado sem origem falha fechada (ADR-0012 §B1). |
| 5.1 | Repetição de rascunho recusada | Decisão de segurança | Sem registo gravado não há como reavaliar consentimento/permissões; mensagem «Guarde a automatização primeiro.» (`draftRepeatIsRefusedInProduction`). |
| 5.1 | `setDesktop` sem backend; sem execução de plugins | Fora do âmbito / Verificado como falha explícita | A acção pede confirmação e falha com «troca de área de trabalho indisponível». Plugins continuam declarativos; os atalhos globais da Fase 6 existem mas não executam automatizações directamente — passam pelo mesmo diálogo de confirmação (§5.2). |
| 5.1 | Gatilhos automáticos não observados no compositor | **`verified` na Fase 10 Task 7** (o texto `unverified` é histórico da Task 5) | `unit-tested` (12 casos na Fase 5, 15 slots após a Task 5 da Fase 9) e lista de registos visível na interface em Wayland real (`p5-automation-*.png`); na Fase 10 foram observados `SessionStart`/`FileAppeared`/`Timer` na aplicação real com histórico SQLite (`docs/evidence/p10-automation-triggers.md`). |
| 5.1 | `clang-tidy` com compile DB original | Ferramenta / sem erro de código | Termina com código 1 apenas por `unknown argument: '-mno-direct-extern-access'` (flag GCC). Com a compile DB filtrada usada no CI, 0 erros; saídas reais em `docs/TESTING.md`. |

Referências de linha desactualizadas foram corrigidas nesta secção (`activation_service.cpp`,
`automation_engine.cpp`, `xdg_desktop_entry.cpp`, `workspace_serializer.cpp`,
`workspace_repository.cpp`, `plugin_registry.cpp`, `main.cpp`, `kwin_window_backend.h`) e as
referências a `docs/capability-matrix.md` passaram a citar secções em vez de números de linha.
Comandos, saídas e capturas da QA final em `docs/TESTING.md`.

## Disposição dos riscos residuais da Fase 6 (2026-11-28)

| § | Achado residual | Estado | Disposição e evidência |
|---|---|---|---|
| 5.2 | Conflito real de atalho entre processos | `unverified` | `isGlobalShortcutAvailable` é o contrato usado; o teste substitui esse virtual por uma seam, sem segundo processo a disputar a tecla. Nenhum atalho é roubado por desenho; ADR-0010. |
| 5.2 | Persistência dependente do `kglobalacceld` | Aceite / Verificado em parte | `unit-tested` com daemon vivo (sem sessão Plasma Wayland): leitura após gravação e restauro num novo manager com o mesmo `applicationName`; sem o serviço o caso é `QSKIP`. `KGlobalAccel` usa o daemon do KDE e não há ficheiro próprio nem fallback documentado fora do KDE. |
| 5.2 | Alteração no kcm enquanto a app corre | **Superseded by ADR-0013** (Fase 11) | Antes: `sync()` só no arranque/`modelReset`, sem escuta. Desde ADR-0013: handler ligado aos sinais D-Bus do KGlobalAccel, só leitura, sem polling nem escrita no daemon; `refreshShortcuts()` público e `QDBusServiceWatcher` para daemon tardio. Espelho observado em `virtual` no helper (`docs/evidence/p11-shortcut-external-change.md`); o estado interno do processo GUI e o kcm da sessão live permanecem `unverified`. |
| 5.2 | Regravar a sequência igual é idempotente | Aceite | Evita confundir o próprio atalho com conflito externo; se outro processo mudou a tecla, é preciso um valor diferente. |
| 5.2 | Teste D-Bus com `applicationName` por omissão | Verificado em parte | `getComponent`/`invokeShortcut` chega ao manager pelo ID de acção único; o nome do componente é o da aplicação, sem teste com nome explicitamente personalizado. |
| 5.2 | Menu: tema escuro, escala 150 %, setas/Enter, AT-SPI sem artefacto | `unverified` / Parcialmente verificado | Capturas `task2-*.png` em Wayland real cobrem abertura por botão/clique direito e as confirmações; `activeFocusOnTab` e nomes acessíveis observados na árvore AT-SPI, sem captura para todas as observações. |
| 5.2 | CLI `--validate` com `readAll()` sem limite | **Corrigido** | `PluginManifest::maxManifestBytes` partilhado com a descoberta; tamanho verificado antes da leitura e teste `validateRejectsOversizedManifest`. |
| 5.2 | Rejeição de IDs duplicados não aplicada pela CLI | Documentado | Um ID duplicado só existe entre vários ficheiros; a CLI valida um de cada vez. A descoberta continua a rejeitar duplicados. |

## Fase 7 — adaptadores de investigação (2026-11-28)

Os adaptadores Sway/i3 e Hyprland ligam-se apenas a sockets locais cujo caminho é validado
(`$SWAYSOCK` absoluto sem `..`; `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock`).
Não há `QProcess`, `sh -c`, comandos de shell, `RUN_COMMAND` ou `dispatch`: `captureLayout()` e
`restoreLayout()` devolvem `Unsupported`, mesmo quando devolvem janelas observadas como
diagnóstico. O contrato de dados é tratado como não fiável: payload até 4 MiB, travessia limitada
da árvore Sway (5000 nós, profundidade 32), até 2000 itens no Hyprland, timeouts de 1500 ms,
fila de um pedido e fecho do socket por pedido. Um ID ilegível, versão inválida, JSON inválido ou
tipo errado falham em vez de produzir inventário parcial.

A identidade de janela nestes adaptadores é **apenas de sessão**: `container.id` (Sway) e
`address` (Hyprland) viram strings para o `WindowInfo` corrente e nunca são gravados como chave
persistida — o matching/restauro continuará a depender de `WindowSelector` quando e se uma POC
autorizar capacidades. `resourceClass`/`resourceName` vêm de `class`/`instance` (Sway); o
Hyprland não publica `instance`, pelo que `resourceName` é deliberadamente igual a `resourceClass`
e não deve ser lido como dois sinais independentes. `desktopFileName` e números de série ficam
vazios quando o IPC não os fornece.

Carry-forwards da revisão, com disposição explícita:

| Achado | Estado | Disposição |
|---|---|---|
| Sway `boundedInt()` usa `static_cast<int>` | Aceite / documentado | Componentes fraccionários de geometria e `num` são truncados; não há evidência de que o IPC devolva fracções. Upgrade: validar na POC e só então considerar arredondamento explícito. |
| Sway IDs ausentes, não-numéricos, > 4096 caracteres ou fora de `[0, 2^53-1]` | Corrigido / fail-closed | `parseWindows()` devolve vazio e erro (`tudo-ou-nada`); nenhuma janela parcial é exposta (teste `rejectsUnsafeWindowIds`). |
| Hyprland `resourceName == resourceClass` | Aceite / documentado | Único campo de classe disponível em `clients`; não é interpretado como identidade persistente. |
| Hyprland parsing de workspaces | Corrigido / fail-closed | `countWorkspaces()` devolve `bool` + erro para JSON inválido, não-array, > 2000 itens ou elemento não-objecto; `listDisplays()` propaga `Failed`. |
| Sway parsing de outputs/workspaces | Corrigido / fail-closed | `countWorkspaces()` devolve `bool` + erro; nomes de output e elementos inválidos falham; `listDisplays()` propaga `Failed` (testes `rejectsInvalidOutputsJson`/`rejectsInvalidWorkspacesJson`). |
| GNOME sem verificação de D-Bus espião | `unverified` / documentado | Código sem `QtDBus` e teste que exige callbacks síncronos; nenhum barramento foi monitorizado e nenhuma extensão do Shell foi escrita. |
| Nenhuma sessão real nos três compositores | `unverified` | Servidores `QLocalServer` falsos são `unit-tested`: provam protocolo e validação, não comportamento de compositor. Matriz global permanece vazia para não-Plasma. |
| Task 3 sem `clang-tidy`/release | **Corrigido na Task 4** | Build release e `clang-tidy`/`clazy-standalone` com compile DB filtrada executados; 0 erros; saídas em `docs/TESTING.md`. |

## Fase 9 — alterações de segurança e estado RC (2026-11-29)

- **A1:** `saveLayoutDraft()` passou a gravar todos os perfis/regras numa única transacção com
  rollback, sem apagar omissos; a remoção explícita já existia e continua limitada ao workspace.
- **A2:** a pasta de dados da aplicação passou a `0700` com rejeição de symlink; BD/sidecars/KConfig
  `0600`, sem `umask` global. O risco residual dos sidecars recriados depois da última reaplicação
  permanece documentado acima.
- **B1/B2:** migração 7 persiste a origem do run; `repeat()` usa a automatização actual da BD,
  incluindo consentimento corrente, após reinício. Histórico legado sem origem e rascunhos não são
  repetíveis. `SessionStart` é arranque da aplicação, não login do sistema. `FileAppeared`
  canonicaliza e revalida a pasta antes de disparar; `Timer` substitui timers antigos pelo mesmo id.
- **B3:** leituras de consentimento medidas em 0,115 ms/leitura e mantidas síncronas (revogação
  imediata).
- **D/E:** ligação global de paleta no QML, sem mudança visual atribuível no estilo
  `org.kde.desktop`; CI com dev + release, `qmllint` e validação de manifestos, sem suprimir avisos.

Nada disto acrescenta rede, root, plugins nativos, telemetria, novos compositores nem suporte a
dois monitores físicos. Decisões em ADR-0012; classificação em `docs/RELEASE_CHECKLIST.md` e
`docs/RELEASE_PROCESS.md`; comandos, saídas e capturas em `docs/TESTING.md`.

## Phase 14 — Sway backend (A1/B1/C1, 2026-12-02)

- **Superfície IPC:** Sway usa apenas socket local `$SWAYSOCK` com framing i3-ipc, payload ≤ 4 MiB,
  fila de um pedido, timeout e validação fail-closed. Sem shell, sem `sh -c`, sem `QProcess`, sem
  API pública de payload arbitrário.
- **`RUN_COMMAND` tipado:** `SwayCommandBuilder` só produz as quatro formas confirmadas
  (`move absolute position`, `resize set`, `move container to output`, `move container to workspace`)
  a partir de inputs validados. `con_id` é decimal estrito em `1..2^53-1` (sem zero à esquerda,
  sem injectáveis); nomes de output/workspace usam allowlist estrita `[A-Za-z0-9_\-.:]`, rejeitam
  `; " ' \n \r \t`, backticks, control chars, `..`, `/` e formatos inválidos; coordenadas/dimensões
  são limitadas. Os overloads de restauro exigem nome presente no inventário pré-validado.
- **Validação de resposta:** resposta `RUN_COMMAND` deve ser array JSON não vazio; cada elemento
  deve ser objecto com `success` booleano; `success:false` ou malformed falha fechada. Testes cobrem
  não-JSON, não-array, `success` ausente, array vazio e falhas por comando.
- **A1/B1/C1:** A1 mantém capacidades Sway não anunciadas em produção; detecção/init/fake IPC não
  promovem. B1 mapeia identidade fail-closed (`app_id` primário; XWayland `class/instance`;
  `con_id`/PID só sessão, nunca persistidos). C1 faz preflight tudo-ou-nada antes do primeiro
  `RUN_COMMAND`; falha de preflight envia zero comandos; falha após envio reporta parcial com
  detalhe e declara explicitamente **sem rollback**.
- **Testes de injecção/segurança (IPC falso, `unit-tested`):** rejeição de con_id malformado/
  injectado, nomes com metacaracteres/control chars/path traversal, geometria fora de limites,
  respostas RUN_COMMAND malformadas, IDs/nomes ausentes do inventário. Nenhum teste é prova de
  compositor Sway real.
- **Limitações:** compositor Sway real `unverified` nesta máquina (`SWAYSOCK` ausente,
  `sway`/`swaymsg` não instalados); nenhum suporte Sway completo reivindicado; POC seam é apenas de
  teste. Workspaces com espaços permanecem rejeitados por allowlist até sintaxe segura confirmada.

## Phase 15 — Hyprland backend (A1/B1/C1, 2026-12-03)

- **Superfície IPC:** Hyprland usa apenas socket local `.socket.sock` sob
  `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/` (nunca `.socket2.sock`), um comando por
  ligação, timeout 1500 ms, payload ≤ 4 MiB, 2000 itens, texto 4096, path 4096 e assinatura
  1..128 com allowlist `[A-Za-z0-9_.-]`. Sem shell, sem `sh -c`, sem `QProcess`, sem `exec_cmd`,
  `exec_raw`, `keyword`, Lua arbitrário ou API pública de payload arbitrário.
- **Dispatch tipado:** `HyprlandCommandBuilder` só produz as quatro formas confirmadas
  (`dispatch hl.dsp.window.move/resize` com `address:0x...`, `relative=false`, e movimentos para
  monitor/workspace nomeado). Endereços são hex estritos, geometria é limitada, nomes de
  monitor/workspace usam allowlist `[A-Za-z0-9_.:-]`; nomes com espaços, metacaracteres e formatos
  inválidos são rejeitados. Respostas `ok`/erro malformadas falham fechadas.
- **A1/B1/C1:** A1 mantém capacidades Hyprland não anunciadas em produção; detecção/init/fake IPC
  não promovem. B1 mantém ids temporários (`address`, PID, índice de monitor) fora da identidade
  persistente. C1 faz preflight tudo-ou-nada antes do primeiro dispatch; falha de preflight envia
  zero comandos; falha após envio reporta parcial com detalhe e declara explicitamente **sem
  rollback**. Escrita exige versão documentada >= 0.57.0.
- **Follow-up Task 5 (persistência de identidade):** `ActivationService::captureWorkspaceLayout()`
  deixou de persistir `windowId`/`legacyWindowId` de sessão quando há sinais estáveis ou quando o
  id é volátil (`0x...`), fechando o caminho de persistência de endereços Hyprland por captura.
  Regras legacy-only sem sinais estáveis e com id não volátil mantêm comportamento legado. Dados
  legados já persistidos podem ainda conter ids de sessão; leituras/backfill mantêm compatibilidade,
  mas esses valores são tratados como pistas de sessão, não identidade estável.
- **Limitações:** compositor Hyprland real `unverified` nesta máquina (`HYPRLAND_INSTANCE_SIGNATURE`
  ausente, `hyprland`/`hyprctl` não instalados); nenhum suporte Hyprland completo reivindicado;
  seam POC é apenas de teste. Sem serial de monitor fiável (`serialNumber` vazio). Nomes com
  espaços permanecem rejeitados por allowlist até sintaxe segura confirmada.

## Conclusão

Para o âmbito 0.1.0 (protótipo local, sem plugins nativos, sem rede), as barreiras principais
estão implementadas e testadas: ausência de shell, validação de fronteira (incluindo selectores
do esquema 2), transacções, protocolo KWin v3 fechado com canais de estado/resultado separados,
atribuição global conservadora com falha explícita, verificação de UID e limite de bytes no agente,
`0600` em dados locais, instância única e confiança explícita de plugins. A Fase 3.2 fechou os
achados que podiam ser fechados e deu estado aos restantes na tabela acima; nenhum risco
`Não verificado` é apresentado como protecção existente. A Fase 4 acrescentou validação em C++ para
perfis/regras, igualdade exacta, compatibilidade falha fechada e esquema/migração versionados, com
os riscos próprios registados em §3.3 e na tabela final. A Fase 5 acrescentou dados orientados a
dados (sem expressões), condições por id, consentimento por revisão, permissões v1 *fail-closed*,
repetição só de `Completed` e migração 6/esquema 4 versionados, com os riscos dispostos na tabela
da Fase 5 e em ADR-0009. A Fase 6 acrescentou atalhos globais sob confirmação, acções rápidas que
reutilizam os diálogos existentes e ferramentas/exemplos declarativos, com a fronteira "manifestos
são dados" intacta; os riscos estão em §5.2, na tabela da Fase 6 e em ADR-0010.

Antes de uma publicação ampla devem ser priorizados: vinculação da confiança ao conteúdo dos
manifestos (antes de qualquer plugin nativo), validação com dois monitores físicos, escala mista,
`outputSerial` não vazio e janelas GTK/XWayland/transitórias, um ponto de reaplicação de permissões
para `-wal`/`-shm` recriados, o saneamento de ids órfãos e o texto do aviso de consentimento da
Fase 5 e, na Fase 6, a releitura de alterações do kcm em tempo real — **resolvida na Fase 11
por ADR-0013** para alterações que chegam pelos sinais D-Bus (sem polling), com o limite de que
o kcm da sessão live e o estado interno da GUI permanecem `unverified`; o conflito inter-processos
tem evidência `virtual` na Fase 10, Task 8. A gravação composta transaccional, `listDisplays` em
KWin real (um ecrã) e a repetição após reinício do motor ficaram resolvidas na Fase 9 (ADR-0012),
sem reivindicar por isso dois monitores
físicos. A Fase 7 acrescentou adaptadores de investigação com sockets locais validados, limites rígidos,
falha explícita e IDs de sessão. A Phase 14 endureceu o Sway com A1/B1/C1 e `RUN_COMMAND` tipado
POC-gated (sem shell/payload arbitrário), e a Phase 15 endureceu o Hyprland com A1/B1/C1 e
`dispatch hl.dsp.*` tipado POC-gated, mas ambas mantêm **nenhuma capacidade anunciada em produção**
e compositor real `unverified`; riscos próprios em ADR-0011/ADR-0014/ADR-0015. Nenhum suporte
Sway/Hyprland completo é reivindicado. A publicação continua dependente de POCs reais por
compositor, identidade/domínio e decisões de release já registadas — sem iniciar execução de
plugins nativos sem uma nova decisão de segurança.

## Fase 11 — sincronização de atalhos, testes e hardware (2026-11-30)

- **Superfície de ataque:** o handler dos sinais `yourShortcutGotChanged`/
  `yourShortcutsChanged` filtra pelo prefixo `linux-context-workspace-` e **só lê** o valor
  gravado; não chama `setShortcut`, `registerShortcut`, `removeStoredShortcuts` nem
  `isGlobalShortcutAvailable`, não apaga entradas do daemon e não limpa `m_errorMessage` de outras
  operações (ADR-0013). Não há polling, timers nem daemon próprio; o watcher cobre apenas o
  arranque tardio do serviço. Um duplicado local é mantido como espelho truthful com erro
  informativo, sem destruir a configuração do KGlobalAccel.
- **Evidência e limites:** `setForeignShortcut` de uma ligação D-Bus independente espelhou no
  código de produto compilado num helper (`virtual`, `docs/evidence/p11-shortcut-external-change.md`);
  o estado interno do processo GUI e o espelho por `setShortcut` são `unverified`. A árvore
  AT-SPI lida com `pyatspi` em KWin isolado (`virtual`) não revalida a sessão live do utilizador;
  diálogo de confirmação e «Remover regra» de janela não foram exercitados
  (`docs/evidence/p11-atspi.md`). O QuickTest entrou no CTest (`qml-layout-editor`, 3 casos;
  suíte 23/23 em dev e release), sem pixel-diff nem nova superfície de UI.
- **Hardware e privacidade:** `kscreen-doctor -o`/`wayland-info` na sessão real observaram apenas
  `eDP-1` (`1920x1080@60`, escala 1); nenhuma saída virtual foi criada e nenhum dado do
  utilizador foi lido ou alterado. Dois monitores físicos, escala mista, serial e topologia
  dinâmica permanecem `unverified`/`blocked`; os quatro graus de ADR-0007 e o rótulo `virtual`
  mantêm-se sem promoção.
- **Processo:** sem tag, assinatura, publicação, telemetria, rede, root, mudança de identidade ou
  versão. As runs de CI com 19/19 passos
  (`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
  `https://github.com/NyaPuma/linux-context/actions/runs/46306674576`) precedem esta fase; o CI
  do código actual não correu.
