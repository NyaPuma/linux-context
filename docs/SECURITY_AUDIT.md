# Auditoria de segurança — Linux Context 0.1.0

- Data: 2026-11-27
- Âmbito: todo o código C++/QML do branch `phase3-window-identity`, incluindo a embalagem, a ronda
  de correcções finais de 2026-11-26, a Fase 3.1 (identidade persistente restauro fiável,
  `55730dc..34dfcda`) e o endurecimento D-Bus/ficheiros da Fase 3.2.
- Método: revisão estática dirigida ao código, com verificação do comportamento em tempo de
  execução já registada nas fases anteriores (sessão Plasma Wayland real com KWin 6.8.3) e nos
  testes automáticos. **Não** foi feito fuzzing, teste de intrusão, revisão por terceiros nem
  execução de Flatpak/CI nesta máquina. As afirmações abaixo distinguem "verificado" de "por
  fazer".

## Resumo

| Área | Veredito | Risco residual principal |
|---|---|---|
| Execução de processos | Sem shell; argumentos separados; `flatpak run <id>` validado | Lista negra de wrappers (excepto o caso estreito do Flatpak); timeout cobre só o arranque |
| Importação JSON | Validação estrita antes de gravar, incluindo ícone/cor e acções completas | Regras de argumento mais fracas na importação do que no lançamento |
| D-Bus / KWin script | Apenas barramento de sessão; protocolo v2 validado; `PushState` separado de resultados; chamador verificado por UID e payload ≤ 64 KiB | Processos do mesmo UID continuam autorizados; script KWin legível por todos (0644) por necessidade do compositor |
| Matching / restauro | Só `High`/`Exact` movem janelas; tudo-ou-nada; timeout e cancelamento | Ambiguidade residua em títulos dinâmicos sem papel de janela; multi-monitor por validar |
| Plugins | Apenas metadados declarativos; confiança explícita; manifestos até 256 KiB | Confiança ligada ao ID, não ao conteúdo |
| Dados locais | SQLite/KConfig do utilizador; sem rede; `0600` explícito em SQLite, `-wal`, `-shm` e KConfig após `sync()` | `-wal`/`-shm` recriados depois dependem do `umask`; directório partilhado com outros UIDs fora do controlo da aplicação |

Não há código de plugin nativo, telemetria, sincronização remota, conta, `sudo` ou serviço root.

## 1. Execução de subprocessos

**Verificado.** `ProcessLauncher::launch()` chama `QProcess::start(programa, argumentos)` com
programa e argumentos em campos distintos (`src/infrastructure/process_launcher.cpp:70`); não
existe `sh -c`, `bash -c` ou construção de linha de comando a partir de texto do utilizador.

A cadeia de entrada é validada em vários pontos:

- `XdgDesktopEntry::find()` exige um ID `.desktop` sem `..` e com carácter restrito
  (`xdg_desktop_entry.cpp:19-31`), limita o ficheiro a 1 MiB (`:11`, `:175`) e lê apenas o grupo
  `[Desktop Entry]`.
- `tokenizeExec()` rejeita `;`, `|`, `` ` ``, `$`, `>`, `<`, `&`, quebras de linha, aspas por
  fechar e códigos de campo desconhecidos (`xdg_desktop_entry.cpp:50-64`, `:88-149`).
- shells e wrappers conhecidos (`sh`, `bash`, `env`, `sudo`, `pkexec`, `xargs`, …) são recusados,
  tal como `-c`/`/c` nos tokens do `Exec` (`xdg_desktop_entry.cpp:66-100`). A única excepção é
  `flatpak run <id>`, aceite quando o identificador tem pelo menos três segmentos alfanuméricos
  válidos; `flatpak` sem `run`, com ID inválido ou com `-c` continua recusado.
- `buildLaunchCommand()` valida os argumentos da entrada (`xdg_desktop_entry.cpp:243-248`), exige
  caminhos existentes sem `..` para `%f/%F/%u/%U` (`:261-297`) e uma pasta de trabalho existente
  (`:379-386`).
- `ActivationService::openTarget()` só aceita `http`, `https`, `mailto` e `file` e confirma a
  existência de ficheiros locais (`src/application/activation_service.cpp:56-58`, `:375-389`).
- O motor de automatizações só executa acções tipadas; `safeTarget()` recusa `..`, caracteres de
  shell e nova linha (`src/application/automation_engine.cpp:18-21`, `:374-377`), atrasos são
  limitados a 5 minutos (`:16`, `:229`) e `setDesktop` falha explicitamente enquanto não há
  backend (`:283-295`).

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
`format == org.linuxcontext.workspace`, `schemaVersion` 1 **ou 2**, tipos correctos, datas ISO 8601,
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
qualquer falha, incluindo falha de `commit()` (`src/infrastructure/workspace_repository.cpp:461-505`).
IDs repetidos falham pela chave primária e anulam a transacção. Todas as escritas usam
declarações preparadas. Nenhum valor importado é executado como código.

**Riscos residuosos:**

- `safeArgument()` do serializador (`:131-134`) é mais fraco do que o validador de lançamento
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
`PushState()` (`src/infrastructure/kwin/kwin_window_backend.h:26-28`,
`kwin_window_backend.cpp:314-315`). Não há serviço TCP, socket de rede nem `--system` D-Bus. O
adaptador exige que o `id` do payload seja igual ao `requestId` recebido e rejeita JSON inválido
(`kwin_window_backend.cpp:104-116`).

O protocolo `org.linuxcontext.kwin.v2` valida envelope, nome/versão exactos (v1 é recusada),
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
incorporado a 64 KiB (`:26`, `:56-94`). Segundo `docs/capability-matrix.md:45-49`, o script usa
apenas APIs de scripting do KWin e não executa comandos externos. A matriz de capacidades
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
  (`docs/capability-matrix.md:84-87`).
- Capacidades declaradas individualmente não foram verificadas uma a uma; a sonda ao vivo não
  foi repetida na ronda de correcções da Task 6 (mas a Task 7 voltou a validar a interface em
  sessão Wayland real).
- Em Flatpak, `$XDG_DATA_HOME` é privado da aplicação, pelo que o host KWin não vê o script
  instalado: o controlo de janelas fica indisponível e é reportado como tal. Não foi concedido
  acesso de escrita a `xdg-data/kwin` — isso permitiria a código sandboxed influenciar o
  compositor. O manifesto Flatpak **não foi compilado nem executado** nesta máquina.
- A exclusividade por sessão é aplicada por `InstanceController` através de
  `org.linuxcontext.App` (`main.cpp:43-49`, `instance_controller.cpp:48-67`), antes de qualquer
  backend ser iniciado: a segunda instância **levanta a primeira** via `Raise()` e termina com
  código 0, sem registar `org.linuxcontext.Agent`. É um comportamento de instância única
  intencional, não um erro de backend — a primeira instância mantém-se funcional. Sem barramento
  de sessão o guard não consegue exclusivar e o arranque continua normalmente.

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
explicitamente e podem ser repetidas pelo utilizador. O tracker não detecta, por si só, mudanças
de topologia de monitores — isso depende da resposta `unavailable` do script e não foi validado
com dois ecrãs.

## 4. Confiança em plugins

**Verificado.** Nesta versão **nenhum código de plugin é carregado ou executado**: os manifestos
são apenas metadados (`src/domain/plugin_manifest.h:14-15`, `src/main.cpp:68-72`). O analisador
exige JSON objecto, campos obrigatórios, ID reverse-DNS com pelo menos dois rótulos (≤ 255
caracteres), `apiVersion` exactamente 1 e capacidades de uma lista fechada
(`plugin_manifest.h:35-105`). A descoberta lê só `$XDG_DATA_HOME/linuxcontext/plugins/*.json`,
ignora ficheiros inválidos com aviso e ignora IDs duplicados
(`src/infrastructure/plugin_registry.cpp:41-73`).

Um plugin começa não confiável e desactivado: `setEnabled()` recusa plugins não confiáveis,
`trust()` nunca activa automaticamente e `untrust()` desactiva (`:113-159`). O estado fica apenas
em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, sem root e sem envio para fora do dispositivo.

**Riscos residuosos:**

- `discover()` ignora manifestos com mais de 256 KiB antes de os ler; ficheiros entre o limite e
  1 MiB continuam a ser analisados. Não há exemplos nem ferramentas de desenvolvimento (Task 10).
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

- `0600` é aplicado explicitamente ao ficheiro SQLite principal e a `-wal`/`-shm` depois da
  abertura e das migrações, e aos ficheiros KConfig depois de `sync()` (`settings`, preferências e
  confiança de plugins). Testes: `databaseFilesArePrivate`, `configFilesArePrivateAfterSync`.
  O script KWin é a excepção deliberada (`0644`, ver §3) porque o compositor precisa de o ler.
- Limitação conhecida: o SQLite pode recriar `-wal`/`-shm` depois de um checkpoint ou de uma
  nova ligação. Nessas recriações as permissões voltam a depender do `umask` do processo, porque
  o `0600` só é reaplicado na abertura e no fim das migrações. Não há um ponto de aplicação
  fiável sem envolver o ciclo de vida interno do SQLite; se a pasta for partilhada, esse risco
  acrescenta-se ao da substituição de ficheiros abaixo.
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

## 6. Qualidade do processo (achados deferidos relevantes para release)

- Existe deriva de formatação pré-existente: cerca de 88 violações de
  `clang-format --dry-run -Werror` entre o estilo configurado (LLVM/Attach) e o estilo Allman
  já cometido (Task 1, deferido). `git clang-format --diff HEAD` está limpo e o CI verifica
  apenas linhas alteradas; o alinhamento global não foi feito nesta fase para evitar uma
  reformatação ampla e não relacionada.
- Manifestos descobertos têm limite de tamanho, mas continuam sem assinatura (ver §4). A remoção
  de contextos pede confirmação; os restantes diálogos não foram exercitados por clique
  automatizado.
- O relatório da Task 5 falava em "12 casos" quando existem 11 slots em
  `tst_activation_service.cpp` (deferido); nenhum documento versionado repete essa contagem.

## Conclusão

Para o âmbito 0.1.0 (protótipo local, sem plugins nativos, sem rede), as barreiras principais
estão implementadas e testadas: ausência de shell, validação de fronteira (incluindo selectores
do esquema 2), transacções, protocolo v2 fechado com canais de estado/resultado separados,
correspondência conservadora com falha explícita e confiança explícita de plugins. Os riscos
acima são conhecidos, aceites para o MVP e listados aqui para não serem confundidos com
protecções existentes. A Fase 3.2 fechou o limite de bytes e a verificação de UID no agente D-Bus
assim como as permissões `0600` de SQLite/KConfig; a exclusividade da segunda instância passou a
ser aplicada (`org.linuxcontext.App`). Antes de uma publicação ampla devem ser priorizados:
vinculação de confiança ao conteúdo dos manifestos, e validação em sessão real de multi-monitor,
escala mista e janelas GTK/XWayland.
