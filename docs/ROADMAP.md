# Roadmap proposto

As fases são marcos de produto, não estimativas de calendário. Só marcar como concluído depois de código, testes e documentação existirem.

## Fase 0 — validação técnica e de produto

- [ ] Recolher casos de utilização de utilizadores KDE, GNOME e wlroots.
- [ ] Fazer inventário de soluções existentes e definir a diferenciação.
- [ ] Criar um pequeno KWin Script de prova de conceito para enumerar e mover uma janela.
- [ ] Documentar comportamento com um monitor, dois monitores, escalonamento e várias áreas de trabalho.
- [x] Definir política para sessões Wayland sem backend compatível (detecção local e matriz explícita, Task 11).

**Saída:** relatório de capacidades realistas e decisão sobre o contrato `WindowManagerBackend`.

## Fase 1 — gestão de contextos (base incluída, falta completar)

- [x] Persistência SQLite inicial.
- [x] Criar, listar e remover contextos.
- [x] Editar e duplicar contextos.
- [x] Ordenação manual, favoritos, etiquetas e pesquisa.
- [x] Migrações de esquema e testes de migração.
- [x] Importação/exportação JSON com validação e versão.
- [x] Interface de gestão completa: editor com ícone/cor/etiquetas, confirmação antes de remover, estados vazio/carregamento/erro/sucesso, navegação por teclado, nomes acessíveis e painel com capacidades reais do compositor.

O formato `org.linuxcontext.workspace`, esquema 1, inclui o contexto, entradas de lançamento, disposição de janelas e automatizações. A importação valida tipo, versão, tamanho (máximo 1 MiB), caminhos e argumentos antes de escrever, e usa uma transacção: ficheiros inválidos não alteram a base de dados.

**Saída:** organizador de contextos útil mesmo sem controlo de janelas.

## Fase 2 — aplicações, ficheiros e URLs

- [x] Modelo `LaunchEntry` com ID `.desktop`, argumentos, pasta de trabalho e ordem.
- [x] Descoberta de aplicações através de XDG Desktop Entry.
- [x] Abrir ficheiros e pastas através das APIs adequadas.
- [x] Abrir URLs no navegador predefinido.
- [x] Pré-visualizar a sequência de acções antes de activar.
- [x] Mostrar sucesso, falha, aplicação em falta e timeout por item.
- [x] Editor das entradas de lançamento na interface (adicionar, editar, remover e ordenar), com validação e pré-visualização reutilizada.
- [x] Testes com aplicações reais e caminhos com espaços/caracteres especiais.

As entradas `.desktop` são analisadas sem shell: `Exec` com metacharacteres, shells explícitos, códigos de campo desconhecidos ou caminhos inválidos é recusado. A única excepção é
`flatpak run <id>` com identificador validado. O lançamento usa `QProcess::start(programa, argumentos)`; o timeout de 30 s e o cancelamento aplicam-se ao arranque de cada acção, não ao tempo de vida da aplicação iniciada.

**Saída:** o contexto consegue preparar aplicações e materiais de trabalho sem mexer em janelas.

## Fase 3 — KDE Plasma 6 / Wayland

- [x] Definir protocolo entre o serviço principal e o KWin Script (`org.linuxcontext.kwin.v1`, ADR-0004; substituído pela v2 na Fase 3.1, ADR-0006).
- [x] Instalar/actualizar o script por utilizador sem privilégios de root.
- [x] Enumerar janelas com IDs estáveis durante a sessão (`window.internalId`).
- [x] Capturar geometria da moldura, ecrã, desktop e permissões de movimento/redimensionamento.
- [x] Repor posições com tolerância a janelas que abrem mais tarde (janelas ausentes são reportadas, não simuladas).
- [x] Detectar janelas que não podem ser movidas/redimensionadas e devolver `Failed` explícito.
- [x] Botões de captura/reposição na interface e reposição automática no fim da activação, com estado do backend explícito e recusa segura quando o backend não está validado.
- [x] Restauro fiável por selectores persistentes: espera limitada com progresso/cancelamento, correspondência determinística e falha explícita antes de mover janelas (Fase 3.1, Tasks 1-6).
- [x] Documentação (ADR-0006), 14 casos de aceitação com testes e verificação completa dev/release, análise estática, validadores e capturas em sessão Wayland real (Fase 3.1, Task 7).
- [x] Atribuição global um-para-um no matching (`Exact`/`High`), com falha conservadoramente ambígua e `Weak`/`Probable` sem movimento (Fase 3.2, Task 1).
- [x] Instância única com `org.linuxcontext.App.Raise()`, limite de foco documentado e descarrego do script pelo caminho carregado no shutdown limpo (Task 2).
- [x] Endurecimento D-Bus (UID do peer, `NextCommand` protegido, limite de 64 KiB) e `0600` em SQLite/KConfig, com excepção documentada do script KWin (Task 3).
- [x] Ciclo real fechar→reabrir→restaurar em Plasma Wayland, com sucesso e falhas explícitas registadas e procedimento reproduzível (Task 4).
- [x] Sondagem de dois ecrãs num KWin **virtual** real: `output.name`, `unavailable` e reordenação espacial; sem afirmação de monitores físicos (Task 5).
- [x] ADR-0007, disposição dos achados de segurança, QA final dev/release e relatório (Task 6).
- [ ] Testar com aplicações Qt, GTK, XWayland e janelas transitórias.
- [ ] Tratar alterações na topologia de monitores e no escalonamento (Fase 16: modelo de topologia completa, compatibilidade estrita, captura transaccional, remapeamento por delta de origem lógica e UI implementados e `unit-tested`; validação com dois monitores físicos/escala mista continua `unverified` neste host — só 1 saída física `eDP-1`).

**Estado:** backend, protocolo v2, instalador, matriz de capacidades e prova em sessão real concluídos (KWin 6.8.3, `build/dev/bin/linux-context` com «Backend kwin-wayland pronto»); GTK/XWayland/transitórias e alterações de topologia/escala permanecem em aberto e estão documentados em `docs/capability-matrix.md`. A Fase 3.1 acrescentou o protocolo v2, selectores persistidos (migração 4, esquema 2) e o restauro tudo-ou-nada, com progresso em `activationService.layoutProgress`. A Fase 3.2 acrescentou a atribuição global, a instância única com `Raise()` (a segunda instância levanta a primeira e sai com código 0 — não mostra «Backend indisponível»), o descarrego do script pelo caminho carregado, os limites D-Bus/`0600`, o ciclo real em sessão live e a sondagem de dois ecrãs em KWin virtual. O limite real de foco do `Raise()` é documentado em ADR-0007: o KWin pode recusar a transferência de foco. Em 2026-11-27, QA final: dev **15/15** (2,92 s na execução original, 3,76 s numa execução posterior e 2,94 s na verificação da fix wave final), release **15/15** (4,79 s originalmente e 2,59 s na verificação final), `git clang-format --diff HEAD` limpo, clang-tidy 0 erros (174 diagnósticos em 20 ficheiros), clazy 0 erros, qmllint 0 erros de sintaxe (469 avisos), validadores de metainfo/.desktop sem erros; evidência em `docs/screenshots/` e `docs/evidence/`. Quatro graus de evidência (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) são mantidos em ADR-0007 e na matriz; nenhum resultado de backend falso é apresentado como prova de compositor.

## Fase 4 — layouts e regras

- [x] Editor visual de layouts (formulário Kirigami; validação em C++; interface aberta e lida por
      AT-SPI em Wayland real — `docs/screenshots/task5-*.png`; `unit-tested` + interface real).
- [x] Perfis por monitor e resolução (migração 5; `layout_profiles` pertence ao workspace; serial →
      nome → índice legado; `unit-tested`, incluindo recaptura sem apagar perfis).
- [x] Regras por classe/app ID e título, com critérios explícitos (`UserMatchRule` por igualdade
      exacta, sem wildcards/regex; reason `user-rule:<id>`; `unit-tested`).
- [x] Mapeamento de janelas para áreas de trabalho virtuais (`desktopCount` de
      `workspace.desktops.length` via `listDisplays`, argumento corrente autoritativo e desktop do
      perfil aplicado ao restauro; `unit-tested`, sem troca real entre vários desktops).
- [x] Detecção de layouts incompatíveis e modo de recuperação (`LayoutCompatibility::check()` falha
      fechada antes de mover janelas; `restoreWorkspaceLayoutForProfile()` para repetir após edição;
      `unit-tested`). O editor liga agora o botão **Restaurar este perfil** a esse invokable.
- [x] Exportação/importação preserva perfis e regras (`exportWorkspaceToFile` carrega ambos do
      repositório e passa-os explicitamente ao serializer sem valores por omissão; teste de
      round-trip ao nível do modelo — `unit-tested`).
- [x] Editor liga `userRuleId` nas regras de janela e a remoção de perfis/regras guardados; a
      remoção é limitada ao workspace da chamada (`unit-tested`; nova interação ainda não
      revalidada por AT-SPI em Wayland real).

**Estado:** implementada e fechada em 2026-11-27 (Tasks 1-6, commits `086efb4..b024551` e fecho de
documentação/QA). Exportação `schemaVersion: 3` (`profiles`/`matchRules`; importa 1/2/3) e migração
SQLite 5 transaccional com FK apenas para `workspaces`. QA final: dev **16/16** e release **16/16**,
análise estática e validadores limpos (comandos e saídas reais em `docs/TESTING.md`). A fix wave
final corrigiu a exportação de perfis/regras, ligou `userRuleId`, restauro e remoção no editor e
endureceu a remoção por workspace; 16/16 continuam verdes. Decisões e limites em
`docs/decisions/ADR-0008-layout-rules.md`.

Ainda **por verificar / por fazer** (não marcado como concluído): `listDisplays` e o restauro por
perfil passaram a ter evidência em KWin real a 2026-11-29 (Fase 9, Task 7, **um** ecrã físico);
permanecem por verificar dois monitores físicos, escala mista, `outputSerial` não vazio, janelas
GTK/XWayland/transitórias com perfis, troca real entre vários desktops e revalidação por AT-SPI em
Wayland real dos botões de remoção e do campo `userRuleId` (o botão **Restaurar este perfil** foi
revalidado na Task 7). `saveLayoutDraft` passou a ser atómico na Fase 9 (Task 1) e o sintoma
histórico de campos escuros no tema `Light` não se reproduziu na Task 6 (a paleta global ficou como
protecção declarativa, sem mudança visual atribuível). Nenhum destes é apresentado como suporte
validado a dois monitores físicos.
Uma recaptura substitui as regras do perfil corrente e agora reporta isso em `layoutStatus`
(não há flag `userEdited`).

**Saída:** layouts reutilizáveis e configuráveis, com persistência versionada e falha explícita;
próxima fase recomendada: validação real multi-monitor/escala mista e endurecimento da edição,
sem promover capacidades de produção GNOME/Sway/Hyprland nem execução de plugins.

## Fase 5 — automatização

- [x] Modelo de acções tipadas (`launch`, `delay`, `setDesktop`, `openUrl`), com variáveis tipadas,
      condições por id e atrasos limitados (`unit-tested`).
- [x] Editor visual de sequências com pré-visualização, gravação, execução de rascunhos e sequências guardadas, e cancelamento (`actual compositor verification` da interface na Task 4).
- [x] Variáveis `Text`/`Number`/`Path` com substituição `${nome}`, condições `Equals`/`NotEquals`/`IsSet`/`IsUnset` avaliadas em C++ e reservados `lc.*` só de leitura (`unit-tested`).
- [x] Gatilhos manuais e de sessão; `SessionStart` regista todas as automações activas com consentimento válido, em todos os workspaces (`unit-tested`).
- [x] Gatilhos de ficheiro (pasta-mãe com filtro pelo nome) e temporizador, com consentimento por revisão e releitura antes de cada disparo (`unit-tested`; sem disparo automático observado no compositor).
- [x] Histórico (até 50 runs), logs, cancelamento e repetição segura apenas de runs `Completed`, com novo UUID, cooldown de 5 s e reentrância bloqueada (`unit-tested`; botão "Repetir" exercitado na interface em Wayland real na Task 4).
- [x] Permissões por acção (`permissionsVersion` 0 legado / 1 explícito) e confirmação de operações destrutivas (`unit-tested`; aviso visível na Task 4).

**Saída:** motor de automatização útil, auditável e previsível.

**Estado (concluído em 2026-11-28, Tasks 1-5, código em `64da716..bbdb209`, documentação final em `ee21b49`, ronda final de correcções e números de QA em `5afdaf8`):** esquema 4 e migração
SQLite 6 transaccional com preservação de automações v5 em modo legado. QA final: dev **17/17**
alvos (6,90 s) e release **17/17** (6,54 s), com `automation-engine` 32 casos e
`automation-triggers` 12 casos; `git clang-format --diff HEAD` e `git diff --check` limpos,
`clang-tidy` com compile DB filtrada sem erros, `clazy-standalone` sem erros e validadores limpos
(comandos e saídas em `docs/TESTING.md`). Quatro graus de evidência inalterados: `unit-tested`
para motor, gatilhos, migração 6 e esquema 4; `simulated backend` nos testes com repositório e
launcher falsos; `actual compositor verification` para o editor e o fluxo de gravação/repetição em
Plasma Wayland real (capturas e transcrição no relatório da Task 4); `unverified` para gatilhos
automáticos disparados pelo compositor e quaisquer backends de outros compositores. A repetição
após reinício do motor passou a ser `unit-tested` na Fase 9 (Task 3, migração 7). Decisões e
limitações em `docs/decisions/ADR-0009-automation-completion.md` e ADR-0012: ids órfãos em
registos legados são recusados ao regravar (sem migração de saneamento), o aviso de consentimento
é impreciso para uma automatização nova, `consentValid()` lê SQLite na thread da interface —
medido em 0,115 ms/leitura e mantido de propósito —, rascunhos e runs legados sem origem não são
repetíveis, e `setDesktop` continua sem backend. Naquela data a próxima fase recomendada era a
Fase 6; **Fase 6 e Fase 7 estão fechadas** e o trabalho corrente é a Fase 10, sem iniciar
GNOME/Sway/Hyprland nem execução de plugins.

## Fase 6 — personalização e plugins

- [x] Temas e variantes visuais: `System`/`Light`/`Dark`, densidade `Comfortable`/`Compact` e apresentação `List`/`Grid`, com preferências guardadas em KConfig.
- [x] Confirmação configurável antes de activar e atalho local configurável para o primeiro contexto.
- [x] Atalhos globais configuráveis: `GlobalShortcutManager` com `KF6::GlobalAccel`, objectName estável por contexto, recusa de duplicados/conflitos externos, `sync()` no arranque e após alterações da lista, e gravação pelo mesmo diálogo de confirmação do atalho local.
- [x] Acções rápidas e menus contextuais.
- [x] API de plugins com versão e capacidades declaradas (metadados JSON, `apiVersion` 1).
- [x] Ferramentas de desenvolvimento e exemplos de plugins.
- [x] Gestão de confiança e desactivação de extensões (confiança explícita, activação por plugin, persistência em KConfig do utilizador).

**Estado (concluído em 2026-11-28, Tasks 1-4, código em `8acd690..365dc65`; decisão em
`docs/decisions/ADR-0010-extensibility.md`):** manifestos descobertos em
`$XDG_DATA_HOME/linuxcontext/plugins/*.json` são limitados a 256 KiB (limite partilhado com a CLI
em `PluginManifest::maxManifestBytes`), validados (ID reverse-DNS, `apiVersion` 1, lista fechada
de capacidades), com IDs duplicados ignorados na descoberta, e apresentados na página **Plugins**.
Confiar exige diálogo de aviso; confiar não activa e retirar a confiança desactiva. O estado fica em
`$XDG_CONFIG_HOME/linuxcontext-pluginsrc`. **Nenhum código nativo de plugin é carregado ou
executado** — a API é declarativa e a execução permanece por decidir.

**Task 1 — atalhos globais:** gravados por contexto em Preferências com `KF6::GlobalAccel` e
disparados pelo mesmo fluxo de pré-visualização/confirmação da activação normal (o manager emite
`globalActivationRequested`, o QML encaminha para `activateWorkspace`). Não há atalho por omissão;
duplicados internos e sequências ocupadas por outras aplicações são recusados sem as roubar; a
persistência é lida após registo e testada com um novo manager. `sync()` no arranque e após
`modelReset` restaura/remove acções. Conflito real entre processos, alteração no kcm em tempo real
e o nome de componente personalizado permanecem `unverified`/por testar (a seam virtual cobre a
decisão de conflito).

**Task 2 — acções rápidas:** cada contexto tem um botão «Acções rápidas» e um menu contextual por
clique direito com activar, capturar, repor, favorito, duplicar, arquivar/restaurar e remover, na
mesma ordem. As acções chamam apenas os invokables e diálogos já existentes; activar usa a
pré-visualização/confirmação e remover usa o diálogo de confirmação. QML não acrescenta regras de
negócio. `actual compositor verification` em Plasma Wayland real com capturas em
`docs/screenshots/task2-*.png`; detalhes e limitações em `.superpowers/sdd/2026-11-27-extension-completion/task-2-report.md`. Não foram exercitados tema escuro, escala 150 %, setas/Enter dentro do menu nem todas as observações AT-SPI têm artefacto cometido.

**Task 3 — ferramentas de plugins:** `tools/plugin_tool.cpp` (binário `build/dev/bin/plugin_tool`)
reutiliza `PluginManifest::parse` e o limite de 256 KiB em `--validate` e `--template`, sem
carregar código; a rejeição de IDs duplicados pertence apenas à descoberta. Dois manifestos
declarativos em `examples/plugins/` e o guia em `docs/PLUGIN_DEVELOPMENT.md` documentam campos,
`apiVersion` 1, capacidades e confiança. Verificado com `ctest --preset dev` e validação dos
exemplos pela CLI.

**QA final (Task 4):** dev **19/19** (7,06 s) e release **19/19** (6,76 s); `git clang-format` e
`git diff --check` limpos, `clang-tidy`/`clazy-standalone` com compile DB filtrada sem erros,
`qmllint -E` sem erros de sintaxe (645 avisos conhecidos) e validadores `appstreamcli`/
`desktop-file-validate`/`msgfmt`/`node --check` limpos; exemplos validados pela CLI. Nenhuma captura
nova: as evidências `task2-*.png` são as da Task 2. Comandos, saídas e graus de evidência em
`docs/TESTING.md`; decisões em `docs/decisions/ADR-0010-extensibility.md`. Nessa altura a Fase 7
não tinha sido iniciada (ver secção abaixo) e nenhum código de plugin foi executado.

**Fix wave final:** `kglobalaccel` passou a constar do README e do CI; os testes de atalhos globais
têm costura em memória e saltam (`QSKIP`) apenas os dois casos que exigem `kglobalacceld`, mantendo
19/19 em dev (7,11 s) e release (8,99 s) e 19/19 sem daemon (8,92 s; `global-shortcuts`: 8 casos
passam e 2 saltam — os `Totals: 10 passed` do Qt Test incluem `initTestCase`/`cleanupTestCase`). Graus de evidência e limitações corrigidos em `docs/capability-matrix.md`,
`docs/TESTING.md`, `docs/SECURITY_AUDIT.md`, `docs/PLATFORM_SUPPORT.md` e
`docs/decisions/ADR-0010-extensibility.md`; relatório completo no SDD da Task 4.

**Saída:** ecossistema extensível sem acoplar o core aos plugins.

## Fase 7 — outros ambientes Linux

- [ ] Backend GNOME com casos de uso provados: existe apenas um adaptador de investigação que
      reporta `Unsupported` com explicação (Task 3); sem API documentada de janelas sem extensão
      do Shell, sem D-Bus e sem POC em sessão real.
- [ ] Backends wlroots/Hyprland/Sway com suporte reivindicado: Sway tem integração POC-gated
      A1/B1/C1 (Phase 14, ADR-0014) e Hyprland tem integração POC-gated A1/B1/C1 (Phase 15,
      ADR-0015), ambas unit-tested com IPC falso e com selecção em `main.cpp`, mas **sem
      capacidades anunciadas em produção** e sem POC real; a matriz global continua sem anunciar
      capacidades Sway/Hyprland.
- [x] Detecção do compositor e matriz explícita de capacidades, sem anunciar suporte não validado (Task 11).
- [x] Matriz de compatibilidade por compositor/versão/capacidade, com quatro graus de evidência e
      próximo passo de POC por linha (Tasks 3-4; `docs/capability-matrix.md`, ADR-0011; actualizada
      por ADR-0014/ADR-0015).
- [ ] Testes automatizados em máquinas virtuais e sessões reais: apenas servidores IPC falsos em
      QtTest (`unit-tested`); nenhum compositor não-Plasma foi instalado, iniciado ou observado.

**Estado (Tasks 1-4, código `e331b39..2876ab4` + documentação/QA final):** `DesktopEnvironment::detect()`
identifica Plasma (Wayland/X11), GNOME Wayland, Sway e Hyprland por variáveis de ambiente locais;
`CompositorBackends::capabilities()` só devolve capacidades para Plasma Wayland. Os adaptadores
Sway/i3 e Hyprland lêem IPC documentado e testam framing/contratos contra `QLocalServer`; IDs de
janela são apenas de sessão. O adaptador GNOME não usa D-Bus e falha explicitamente.

**Actualização Phase 14/15:** Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`. Sway e Hyprland têm agora caminhos
POC-gated (builder tipado, dispatch/restore C1, A1 vazia em produção), mas **não há prova de
conceito real**: nenhuma sessão Sway, Hyprland ou GNOME correu nesta máquina e nenhuma linha
não-KWin saiu de `unverified`. Hyprland: `.socket.sock` apenas, versão >=0.57.0 para escrita,
sem serial inventado, nomes com espaços rejeitados pela allowlist `[A-Za-z0-9_.:-]`, sem
shell/`exec_cmd`/`exec_raw`/`keyword`/Lua arbitrário.

QA final: dev **21/21** (15,34 s) e release **21/21** (15,15 s), `git clang-format --diff HEAD` e
`git diff --check` limpos, `clang-tidy` e `clazy-standalone` com compile DB filtrada (26 ficheiros,
0 erros), `qmllint -E`, `appstreamcli`, `desktop-file-validate` e `msgfmt` sem erros; comandos e
saídas reais em `docs/TESTING.md` e `docs/evidence/phase7-final-qa.log`. Os quatro graus de
evidência (ADR-0007) mantêm-se: servidor IPC falso é `unit-tested`, nunca evidência de compositor.
Decisões e fontes em `docs/decisions/ADR-0011-portability.md`, ADR-0014 e ADR-0015.

**Saída:** investigação e contratos IPC testados, sem reivindicar cobertura Linux mais ampla;
a preparação da Fase 8 (lançamento) ficou concluída, mas a publicação depende de POC real por
compositor.

## Fase 8 — lançamento

- [x] Auditoria de segurança e privacidade (`docs/SECURITY_AUDIT.md`) e revisão das licenças **declaradas pelos pacotes instalados** com evidência real em `docs/DEPENDENCIES.md` (16 pacotes). A revisão jurídica formal e a redistribuição de dependências permanecem fora do âmbito.
- [x] Testes de upgrade de base de dados e recuperação: v1 representativa → v6 com workspaces/layouts/perfis/regras/automações preservados e rollback explícito em JSON corrompido (Migração 4). Não existe BD v1 publicada, logo não há upgrade a partir de uma release real.
- [x] Metadados validados por ferramenta: AppStream metainfo, ícone SVG e template de tradução (POT). Guia de utilizador, notas de versão e guia de migração presentes e revistos por leitura, não validados por ferramenta.
- [x] Processo de release documentado em `docs/RELEASE_PROCESS.md`, com comandos reproduzíveis de build/teste/validação, `git tag -s` e `sha256sum`, e com os itens não executados assinalados.
- [x] Política de suporte e canal de bugs sem telemetria obrigatória: `docs/SUPPORT_POLICY.md` e GitHub Issues derivado do remote real.
- [ ] **Bloqueado:** nome, identificador reverse-DNS e domínio confirmados. `org.linuxcontext.LinuxContext` e `linuxcontext.org` são provisórios; sem isso não há publicação.
- [ ] Flatpak e pacotes nativos para distribuições prioritárias. Existe apenas o esqueleto `flatpak/org.linuxcontext.LinuxContext.yaml`; `flatpak-builder` não está instalado e nenhum build correu. Só Arch/CachyOS foi testado.
- [ ] CI remoto e artefactos assinados. O workflow `.github/workflows/ci.yml` existe mas o GitHub Actions não corre localmente (validação YAML local falhou por falta do módulo `yaml`); não há chave de assinatura nem artefactos publicados.
- [ ] POCs reais em GNOME/Sway/Hyprland e Plasma X11 (Fase 7): sem sessões executadas; nenhum suporte é reivindicado.

**Estado parcial (Task 13):** metainfo validado com `appstreamcli validate --no-net`
(«Validação bem sucedida: redundante: 1»), `desktop-file-validate` limpo, `msgfmt --check
--check-header` concluído com 4 avisos de cabeçalho, `CMakePresets.json` válido como JSON,
ícone instalado via CMake e `.desktop` actualizado, POT gerado a partir das chamadas `i18n()`
do QML, manifesto Flatpak esqueleto, workflow de CI em Arch/KF6 e auditoria de segurança com
riscos residuais explícitos. Nesta task, `cmake --preset release` + build + `ctest --preset
release` passaram (11/11, 3.80 s) e o preset `dev` voltou a 11/11 (5.12 s); `clang-tidy`
(compile DB filtrada, 17 ficheiros) terminou com 149 avisos e 0 erros e `clazy-standalone`
com 34 avisos únicos e 0 erros; `git clang-format --diff HEAD` está limpo. `qmllint` e
`flatpak-builder` não estão instalados, PyYAML não está disponível localmente e GitHub
Actions não corre localmente; assinatura de artefactos exige credenciais e a revisão **jurídica**
das licenças (a revisão das licenças declaradas foi concluída na Task 2) exige decisão. Nessa
altura as Fases 7 e 8 permaneciam por concluir; a Fase 7 acrescentou depois adaptadores de
investigação (secção acima), mas **sem POC real** — XWayland e os backends GNOME/Sway/Hyprland
continuam a exigir ambientes não disponíveis.

**Estado final (Task 4, 2026-11-28):** preparação de lançamento concluída no ramo
`phase8-release`, com evidência real — `cmake --preset dev` + build + `ctest --preset dev
--output-on-failure` **21/21** (16,87 s) e `release` **21/21** (18,91 s); `clang-format
--dry-run --Werror`, `git clang-format --diff HEAD` e `git diff --check` limpos; `clang-tidy` e
`clazy-standalone` sobre 26 ficheiros `src/**/*.cpp` com compile DB filtrada (126 entradas,
0 erros); `/usr/lib/qt6/bin/qmllint -E` sem erros de sintaxe; `appstreamcli`,
`desktop-file-validate`, `msgfmt` (4 avisos de cabeçalho), `node --check` e
`plugin_tool --validate examples/plugins/*.json` sem erros. Comandos e saídas em
`docs/TESTING.md` e disposição no checklist. **Não** foram executados `git tag -s`/assinatura,
Flatpak, CI remoto, validação YAML local nem testes noutras distribuições — ver
`docs/RELEASE_PROCESS.md`. A identidade/domínio e as POCs por compositor permanecem bloqueados;
a publicação não aconteceu nesta fase.

## Fase 9 — release candidate

- [x] `saveLayoutDraft` numa única transacção SQLite, sem apagar perfis/regras ausentes do rascunho; remoção explícita já disponível na interface (Task 1; `unit-tested`).
- [x] Pasta de dados `0700` com symlink rejeitado e ficheiros SQLite/KConfig `0600`, sem alterar o `umask` global (Task 2; `unit-tested` e `strace`; risco residual dos sidecars recriados documentado).
- [x] Migração 7 com origem do run persistida: repetição após reinício do motor usa a automatização e o consentimento actuais da BD; histórico legado sem origem e rascunhos não são repetíveis (Task 3; `unit-tested`).
- [x] Gatilhos endurecidos: pasta-mãe canonicalizada, revalidação antes do disparo, dedupe, um timer por id e aviso em falha de `addPath()` (Task 4; `unit-tested`).
- [x] Medir leituras síncronas de consentimento e manter a decisão documentada (Task 5).
- [x] Paleta explícita da janela no QML, com a limitação observada registada (Task 6): o sintoma histórico não se reproduziu e nenhuma mudança visual foi atribuível à ligação.
- [x] CI com build/teste em `dev` e `release`, `qmllint` e validação de manifestos de exemplo; verificações locais, GitHub Actions não executado (Task 8).
- [x] Repetir o ciclo real fechar→reabrir→restaurar em Plasma Wayland com janelas lançadas apenas
      pelo procedimento; gravar IDs/PIDs novos, geometria antes/depois, rótulos AT-SPI, capturas e
      log D-Bus (Task 7, 2026-11-29; `actual compositor verification`, um ecrã físico).
- [x] `listDisplays` contra KWin real: `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`,
      `serialNumber:""`; perfil gravado com 5 regras (Task 7; `actual compositor verification`).
- [x] Restauro por perfil em KWin real num ecrã: por selecção automática (**Repor janelas**) e por
      ID (**Restaurar este perfil**), com geometria exacta restaurada e
      `Disposição reposta: 5 janela(s) [backend: supported]` (Task 7).
- [ ] Dois monitores **físicos**, escala mista, `outputSerial` não vazio, topologia dinâmica e
      restauro por perfil multi-ecrã: `unverified`. O `kwin-mcp` instalado não expõe
      `output_count`; o KWin virtual de dois ecrãs da Fase 3.2 continua rotulado `virtual` e não
      é prova de monitores físicos.
- [ ] `Weak`/`Probable`/ambiguidade em sessão real: nenhum promotion observado; falha fechada
      permanece `unit-tested`.

**Estado (Task 7, 2026-11-29):** documentação e evidência apenas — nenhuma alteração de código;
`cmake --build --preset dev` -> `ninja: no work to do.`. O procedimento em
`docs/INTEGRATION_PROCEDURE.md` foi repetido em sessão live com PIDs e dados isolados em
`/tmp/opencode/task7`; as duas janelas pré-existentes mantiveram ID/caption/geometria. O perfil
`5f0d1615-d40c-4f2f-9955-23b7b9afd40a` (`eDP-1`) foi criado pela captura real e restaurado pelos
dois caminhos. Evidência em `docs/evidence/p7-real-kwin-{dbus,geometry}.log` e
`docs/screenshots/p7-*.png`; detalhes e graus em `docs/TESTING.md` e `docs/capability-matrix.md`.
Nenhum suporte multi-monitor físico é reivindicado; a publicação, identidade e POCs de outros
compositores permanecem como na Fase 8.

**Estado RC (Tasks 1–8, 2026-11-29):** `ctest --preset dev` e `ctest --preset release` tinham
**21/21** nessa data; a Fase 10 (Task 5) registou o harness JS no CTest e a suíte passou a
**22/22** em dev e release. A preparação técnica está concluída, mas a classificação
honesta é **parcial**: verified para persistência/permissões/repetição/gatilhos (`unit-tested`) e
para o ciclo real num ecrã; partial para o tema `Light` e para os casos de matching em sessão real;
blocked/unverified para dois monitores físicos, escala mista, `outputSerial` não vazio, outros
compositores, CI remoto/assinatura e identidade/domínio. Decisões em ADR-0012 e classificação
item a item em `docs/RELEASE_CHECKLIST.md` e `docs/RELEASE_PROCESS.md`. Sem tag, assinatura ou
publicação; versão `0.1.0` inalterada.

## Fase 10 — integração real e fiabilidade multi-saída (2026-11-29)

- [x] Ambiente KWin isolado e reproduzível com duas saídas virtuais; `listDisplays()` real com
      duas entradas (`Virtual-0`/`Virtual-1`), rótulo **`virtual`** (Task 5).
- [x] Restauro de perfil multi-saída em KWin virtual: captura com janelas em saídas distintas,
      fecho/reabertura com novos IDs/PIDs, restauro por selecção automática e por ID, geometria
      e `outputName` antes/depois; troca de ordem das saídas resolvida por nome (Task 6).
- [x] Negativos em KWin virtual: selector em falta e ambíguo com falha explícita e tudo-ou-nada;
      saída em falta, resolução e escala incompatíveis falham fechados (Task 6).
- [x] Defecto suspeito da identidade do perfil multi-saída avaliado: observado na gravação
      (`Virtual-0`), mas **não** impeditivo do restauro — os comandos v2 usam a identidade de
      cada regra. Sem alteração de código nem novo teste, conforme a decisão 5 do desenho.
- [ ] Dois monitores **físicos**, escala mista, `outputSerial` não vazio, topologia dinâmica e
      restauro por perfil com dois ecrãs físicos: `unverified`. O rótulo `virtual` nunca é
      promovido a `actual compositor verification`; `Weak`/`Probable` não são promovidos.
- [x] `ctest --preset dev` em `2fc8f92`: **22/22** (sem alterações de código; Task 6).
      Evidência em `docs/evidence/p10-two-output-kwin-virtual.md` §7 e
      `docs/evidence/p10t6-*.png`/`p10t6-two-output-restore-virtual.log`.
- [x] Gatilhos automáticos (`SessionStart`/`FileAppeared`/`Timer`) observados na aplicação real
      com base SQLite isolada e histórico determinístico — `actual compositor verification`
      (Task 7, `docs/evidence/p10-automation-triggers.md`).
- [x] Atalhos globais reais: conflito inter-processos e duplicado rejeitados, persistência após
      reinício do daemon e activação pelo diálogo de confirmação com `confirmBeforeActivate=true`
      — `virtual`/`unit-tested`; com a preferência desligada o atalho activa directamente
      (contrato existente, sem mudança nesta fase; Task 8,
      `docs/evidence/p10t8-global-shortcuts.md`).
- [x] Matriz de temas em Plasma Wayland live (`BreezeLight`/`BreezeDark` × `System`, preferência
      explícita, mudança em runtime; estilo `org.kde.desktop`, `Fusion` só como comparação) e
      AT-SPI dos botões de remoção com `Accessible.description` acrescentado — `actual
      compositor verification` para o visual e `virtual` para AT-SPI (Task 9,
      `docs/evidence/p10-theme-a11y.md`). O sintoma histórico do tema `Light` não se reproduziu.
- [ ] QuickTest/pixel-diff: `unverified` **na Fase 10** (na Fase 11 Task 3 o QuickTest passou a
      correr no CTest como `qml-layout-editor`; pixel-diff continua `unverified`). `Qt6::QuickTest` compila, mas instanciar
      `LayoutEditor.qml` sem o wiring de `src/main.cpp` dá `ReferenceError` para `i18n`,
      `workspaceModel` e `settingsModel`; o módulo QML está dentro do executável. Bloqueio e
      comando em `docs/evidence/p10t9-quicktest/`.
- [x] CI remoto (facto observado): as runs
      `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
      `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` terminaram
      `success` com **19/19 passos** cada. Ambas precedem os commits da Fase 11; não são
      evidência do código actual deste branch, cujo CI ainda não correu. Nenhuma tag,
      assinatura ou publicação.

## Fase 11 — hardware, sincronização de atalhos e fecho documental (2026-11-30)

- [x] Task 1: `GlobalShortcutManager` subscreve `yourShortcutGotChanged`/
      `yourShortcutsChanged` do KGlobalAccel e expõe `refreshShortcuts()`; o handler apenas
      relê o valor gravado, nunca escreve no daemon e não há polling (ADR-0013). Teste de seam
      no CTest; `QDBusServiceWatcher` cobre arranque tardio do daemon.
- [x] Task 2: sinais reais `yourShortcutsChanged` observados em KWin isolado; o código de
      produto compilado no helper espelhou `setForeignShortcut` (F35 e limpeza) com
      `shortcutChanged`/`contextsChanged` — **`virtual`**. Evidência em
      `docs/evidence/p11-shortcut-external-change.md`.
- [x] Task 3: QuickTest no CTest como `qml-layout-editor` (3 casos; harness com context
      properties e `WorkspaceListModel` real sobre SQLite temporário). Suíte **23/23** em dev e
      release; sem pixel-diff e sem alteração de produto.
- [x] Task 4: árvore AT-SPI lida com `pyatspi` 1.9.0 num KWin virtual isolado (193 nós = soma
      de dois snapshots), com botões «Remover perfil» e «Remover regra do utilizador» e
      descrições/estados — **`virtual`**. Diálogo de confirmação e «Remover regra» de janela:
      **não exercitados/não alcançados**. Evidência em `docs/evidence/p11-atspi.md`.
- [x] Task 5: `kscreen-doctor -o` e `wayland-info` na sessão real confirmam **uma** saída
      física `eDP-1`, `1920x1080@60`, escala 1; nenhuma saída virtual criada. Documentação,
      roadmap e ADR-0010 reconciliados; verificação final dev/release 23/23, `qmllint` 0
      erros/786 avisos, `git diff --check` e `git clang-format --diff` limpos. Evidência em
      `docs/evidence/p11-hardware.md`.
- [ ] Dois monitores **físicos**, escala mista, `outputSerial` não vazio e topologia dinâmica:
      `unverified` / `blocked`. Nada promove as saídas `Virtual-0`/`Virtual-1` a físicas.
- [ ] AT-SPI na sessão live do utilizador, espelho no processo GUI e `setShortcut` sem sinal:
      `unverified` (o helper compila o código de produto, mas não introspecta a heap da GUI).
- [ ] CI do código actual deste branch (`phase11-hardware-api`): **não correu**. As duas runs
      com 19/19 `success` precedem esta fase e não o substituem.
- [ ] Publicação, tag assinada, artefactos, identidade/domínio e POCs noutros compositores:
      inalterados e fora do âmbito.

## Fase 12 — redesign da interface e separação funcional (2026-11-30)

- [x] `Main.qml` reduzido a shell: janela, paleta, sidebar/Drawer, `StackView`, diálogos globais
      de activação e ligações/atalhos globais (`instanceController`, `globalShortcuts`,
      `Ctrl+K`, `Alt+Left`, `Esc`, atalho configurado).
- [x] Navegação lateral persistente com `Visão geral`, `Contextos`, `Plugins`, `Preferências` e
      sub-navegação por contexto (`Resumo`, `Aplicações`, `Disposição`, `Automatizações`).
      Breakpoints: 224px, 72px compacto (620–900) e Drawer <620; `minimumWidth: 560`.
- [x] Estrutura modular: `src/qml/pages/`, `components/`, `dialogs/`, `theme/AppTheme.qml`
      (singleton, tokens derivados de `settingsModel` + acento). Editores existentes preservados
      com API/contratos e encapsulados por wrappers.
- [x] Estado único `selectedWorkspaceId` no shell; páginas recebem ids por propriedade e emitem
      sinais. Nenhuma regra de negócio movida para QML; 8 context properties C++ preservadas.
- [x] `src/CMakeLists.txt` atualizado; `qmllint` recursivo no CI; teste QuickTest `qml-navigation`
      acrescentado. Dev/release CTest **24/24**.
- [x] Correção de bloqueio descoberta na validação: parâmetros de sinal QML com o mesmo nome de
      propriedade (`workspaceId`) e sinal `backRequested` conflituoso foram renomeados
      (`contextId`, `navigateBackRequested`); app arranca em Wayland após a correção.
- [ ] Inspecção visual Wayland completa: lançamento em Plasma Wayland real verificado (processo
      activo, timeout sem erro) e captura `docs/screenshots/phase12-overview-dark.png` obtida;
      matriz completa de temas/densidades/tamanhos/estados/foco não verificada visualmente por este
      agente (modelo sem entrada de imagem; AT-SPI não expôs a árvore). **`unverified`** na matriz
      completa.

**Estado:** quatro graus de evidência de ADR-0007 preservados (`unit-tested`,
`simulated backend`, `actual compositor verification`, `unverified`); `virtual` é rótulo de
sessão isolada, não um quinto grau. A Fase 12 redesenha a UI mantendo contratos C++ e
comportamento; a validação visual completa em Wayland real fica parcialmente `unverified` neste
ambiente/agente. Versão `0.1.0` inalterada.

## Fase 13 — consolidação da experiência de utilização (2026-11-30)

- [x] `AppTheme.qml` expandido como fonte transversal de tokens (cores/severidade/densidade/tipografia/spacing/raio/ícones), com guardas para carregamento isolado em QuickTest.
- [x] `selectedWorkspaceId` autoritativo com ciclo de vida validado (`NavigationController` + `WorkspaceSelectionGuard`): seleção inválida/removida limpa e redireciona para Contextos.
- [x] Navegação com histórico leve (`NavigationHistory`): Voltar/Alt+Left/Esc previsíveis; Ctrl+K preservado.
- [x] Contextos: Lista/Grelha persistida por `settingsModel.setViewMode()`/`viewMode`; estados vazios distintos para sem contextos, pesquisa sem resultados e sem favoritos.
- [x] Editores de contexto reorganizados em secções consistentes; `AutomationEditor` decomposto em componentes (`Automation*Section.qml`); modo contexto sem ComboBox de mudança de contexto quando `workspaceId` externo é fornecido.
- [x] Responsividade/acessibilidade melhoradas em páginas/componentes (fluxo adaptável, `Accessible.name/description`, `activeFocusOnTab` onde aplicável). Cobertura a11y não exaustiva.
- [x] Validação técnica da implementação inicial: dev 24/24, release 24/24, `qmllint` recursivo 0 erros, `git diff --check` limpo (ver `docs/TESTING.md`).
- [x] Correcção de bloqueio de arranque encontrada na validação: `ContextOverviewPage.qml` usava `EmptyState.description`/`icon.name` inexistentes; corrigido para `message`.
- [~] Inspecção visual Wayland: existem capturas destas páginas/temas em Plasma Wayland de uma revisão anterior, mas são históricas e não demonstram o estado pós-correcção desta árvore. A inspecção da árvore actual e novas capturas permanecem `unverified`. Também não foram verificados visualmente: matriz responsividade 1280x800/900x700/620x600/560x480 (sem sessão Wayland disponível), runtime theme switching numa janela real, foco visível/ordem tabulação/teclado completo, auditoria AT-SPI exaustiva, erros forçados em editores, import/export/erro de importação e combinações adicionais de estados vazios/filtros (ver `docs/TESTING.md` e `docs/screenshots/README.md`).

### Revisão complementar (2026-12-01)

- [x] O tema Kirigami é aplicado na janela e herdado pelos editores, removendo overrides locais que
  divergiam dos tokens `AppTheme`.
- [x] `WorkspaceListModel` expõe `totalCount` (inclui arquivados, sem filtros) e
  `favoriteWorkspaces` (independente da pesquisa, respeita a visibilidade de arquivados), além de
  `containsWorkspace`/`workspaceInfo` fora do filtro da lista. Pesquisa/arquivo não invalidam o
  contexto aberto nem escondem o nome/ícone da navegação. Overview e Contextos distinguem base
  vazia, favoritos vazios, apenas arquivados, nenhum resultado e erro.
- [x] Limpar filtros também desactiva a inclusão de arquivados; cartões de grelha limitam a largura
  ao espaço disponível. A sequência de automatização ganhou controlos acessíveis para mover acções
  para cima/baixo e disposição compacta.
- [x] Histórico e `StackView` foram ligados por `NavigationStackController`, mantendo páginas e
  rascunhos ao voltar e reiniciando a pilha quando a selecção/contexto é invalidada.
- [x] `LayoutEditor` separa cartões de perfil/regras de janela e de regras do utilizador em
  componentes de apresentação; os modelos, drafts, validação, persistência e chamadas aos serviços
  permanecem no editor. `LaunchEditor` já tem formulário, lista e pré-visualização em secções; não
  foi fragmentado sem uma API de componente justificada.
- [x] Acrescentados testes de modelo e QuickTests para filtros/estados de Overview e navegação real
  com preservação do rascunho do editor. O teste temporizador foi tornado determinístico, validando
  destruição do timer substituído e existência de exactamente um timer activo.
- [x] Validação Dev desta revisão em container Arch Linux: build passou, CTest 24/24 (44,93 s),
  `qmllint` exit 0/0 erros (1.069 avisos com o módulo importado), `clang-format` e
  `git diff --check` passaram. A aplicação também arrancou 10 s em modo offscreen sem erros QML.
  Análise `clang-tidy` focada terminou sem erros; ver detalhes em `docs/TESTING.md`.
- [x] Cobertura QML ampliada para validar tokens `System`/`Light`/`Dark` e sincronização do controlo
  de tema das Preferências; os casos correm offscreen e não são evidência visual do compositor.
- [x] Preset Release desta revisão compilado; CTest passou **24/24** (`Total Test time = 43.67 sec`).
- [ ] Capturas pós-correcção do tema e inspecção em Plasma Wayland: `unverified`; capturas existentes
  são históricas e mostram o problema de tema misto. O container Arch não tem sessão Plasma/KWin;
  ver `docs/screenshots/README.md`.
- [x] CI da árvore final: a run
  [46671772337](https://github.com/NyaPuma/linux-context/actions/runs/46671772337) no commit
  `a323c46` terminou `success` com **19/19** passos — configure/build/test em `dev` (**24/24**,
  23,47 s) e `release` (**24/24**, 23,18 s), format check, clang-tidy, metadados de empacotamento,
  `qmllint` e manifests de plugins. A run anterior no merge `0badec1` falhou em `automation-triggers`
  (22/23) antes da correcção determinística do temporizador.

### Reverificação da Fase 13 (2026-12-01)

- [x] Auditoria independente do HEAD `a323c46` contra os 15 critérios de conclusão, sem alterar código:
  cores hex e tamanhos de fonte só em `AppTheme.qml`; `Kirigami.Theme` aplicado na janela e herdado
  pelos editores; ComboBox de contexto ocultos em modo contexto (`visible: !contextMode`) em ambos
  os editores; `NavigationController` valida o destino, limpa a selecção e purga o histórico ao
  remover o contexto; `USER_GUIDE`, `ARCHITECTURE` e `screenshots/README` já reflectem a navegação e
  as secções actuais.
- [x] Testes QuickTest de diálogos e menu, que faltavam na lista da Fase 13: menu de acções rápidas
  (14 itens injectados, abertura pelo botão, «Remover» abre o diálogo com o contexto certo, «Cancelar»
  preserva, «Remover» apaga) e diálogo de edição (criar pelo botão **Novo contexto**, editar pelo menu
  e cor inválida rejeitada pelo modelo com o diálogo aberto e o erro visível).
- [x] Responsividade dos filtros de Contextos ajustada em janelas estreitas; o alvo
  `qml-navigation` foi corrigido e passou no container Arch com Qt 6.12.1: 1/1.
- [ ] Inspecção visual e capturas pós-correcção em Plasma Wayland: `unverified`. O host é Windows
  sem sessão Plasma/KWin, o container de validação não tem compositor e as ferramentas `kwin-mcp`/
  `qt-docs` não estavam disponíveis nesta sessão. A matriz de responsividade, a mudança de tema em
  runtime, o foco visível e a auditoria AT-SPI continuam `unverified`.

**Estado:** o HEAD `a323c46` tem CI verde (dev e release **24/24**, 19/19 passos) e a única pendência
da Fase 13 é a inspecção visual em Plasma Wayland real, `unverified` por falta de compositor nesta
sessão. Não se alteraram esquema SQLite, formato de exportação, regras de negócio ou contratos
existentes do backend; a API de apresentação de `WorkspaceListModel` foi ampliada. Versão `0.1.0`
inalterada.

## Fase 14 — Sway backend (POC-gated, A1/B1/C1, 2026-12-02)

- [x] Parsing Sway fail-closed (geometria/numéricos, outputs/workspaces), identidade B1,
  `RUN_COMMAND` tipado sem shell, preflight C1 tudo-ou-nada, POC-gated por seam de teste.
- [x] Policy A1: `CompositorBackends` mantém Sway sem capacidades anunciadas; `main.cpp`
  selecciona `SwayBackend`; `ActivationService` intersecciona com policy (sem promoção por
  detecção/init/IPC falso).
- [x] Evidência `unit-tested` com IPC falso (`sway-backend`, `compositor-backends`,
  `activation-service`, `window-protocol`). Sem sessão Sway real (`SWAYSOCK` ausente,
  `sway`/`swaymsg` não instalados): compositor real `unverified`, produção não anunciada.
- [x] Documentação: ADR-0014, `docs/evidence/phase14-sway-environment.md`,
  `docs/evidence/phase14-sway-backend.md`, matriz/plataforma/arquitetura/testes/segurança
  actualizados.

**Saída:** integração Sway POC-gated testada localmente, mas **sem suporte Sway completo** e sem
anúncio de capacidades até POC real em sessão Sway.

## Fase 16 — Topologia multi-monitor completa (2026-12-03)

- [x] Contrato de topologia: `DisplaySnapshot`/`LayoutProfile.displays` como fonte de verdade,
  origem lógica em `DisplayInfo`/protocolo KWin v3 (`org.linuxcontext.kwin.v3`, bump atómico v2→v3),
  migração SQLite 8 e `schemaVersion` 5 (importa 1–5).
- [x] Compatibilidade estrita e fail-closed: topologia exacta (saída extra incompatível), matching
  por serial autoritário sem fallback por nome quando há serial, 1-para-1, resolução/escala por
  monitor, razões accionáveis; zero movimentos em incompatibilidade/ambiguidade.
- [x] Captura transaccional: inventário A/B consistente, todos os monitores activos incluídos,
  falha sem persistência parcial, recaptura por chave de topologia determinística.
- [x] Restauro: delta por origem lógica só quando origem conhecida em ambos os lados; perfis legados
  sem origem mantêm coordenadas absolutas; selecção automática segura (1 compatível; múltiplos só
  default único; ambíguo/nenhum não escolhe).
- [x] UI: editor mostra todos os monitores, estado legado/incompatível/desconhecido, razões concretas,
  restauro desactivado quando incompatível/desconhecido; sem lógica de negócio em QML.
- [x] Regressão automatizada: `ctest --preset dev` **26/26** e `ctest --preset release` **26/26**;
  `git diff --check` limpo; `clang-format --dry-run` limpo nos C++ alterados; `qmllint` sem erros
  (avisos pré-existentes); `node --check` em `src/infrastructure/kwin/script/contents/code/main.js`.
- [ ] Validação real com dois monitores físicos, escala mista, `outputSerial` não vazio e topologia
  dinâmica: `unverified` neste host (apenas `eDP-1`, `1920x1080@60`, escala 1). KWin virtual não foi
  usado como prova de hardware físico.

**Evidência:** `unit-tested` para modelo/migração/schema/compatibilidade/captura/restauro/UI. KWin
real single-monitor `eDP-1` observado neste host; multi-monitor físico/escala mista/topologia
dinâmica `unverified`. Sway/Hyprland permanecem POC-gated sem capacidades anunciadas (A1).

## Fase 17 — Identidade alternativa de janelas (2026-12-03 / 2026-12-04)

- [x] Fallback por `resourceClass` quando `desktopFileName` está ausente/inutilizável, sem criar matcher paralelo: identidade de aplicação central reutilizada por `score()`, `appPresentByRule` e ordinais (ADR-0017).
- [x] Conflito de `desktopFileName` conhecido bloqueia fallback e promoção; `High` apenas em Case A (`sameApp + windowRole + resourceClass/resourceName`) e Case B (`sameApp + normalizedTitle` exacto), com atribuição global 1-para-1 fail-closed (ADR-0006/0007).
- [x] Defeito Fase 17.1 corrigido: `UserMatchRule` não pode contornar conflito de `desktopFileName` entre selector e janela; `sameAppIdentity` aplicada antes de promoção por regra.
- [x] Cobertura unitária/integrada: matcher (fallback nos dois sentidos, conflito, classe isolada, ambiguidade, regras do utilizador), `ActivationService` (restauro com identidade alternativa e bloqueio por conflito com regra), `WindowStartupTracker` (evento tardio sem `desktopFileName`, ambiguidade, conflito).
- [x] Persistência/compatibilidade: sem migração SQLite nem bump de schema JSON/exportação; campos de `WindowSelector` já persistidos. Script KWin já expõe `desktopFileName/resourceClass/resourceName/windowRole`.
- [ ] Validação real KWin Wayland com janela GTK/XWayland sem `desktopFileName` utilizável: `unverified` (nesta sessão não foi identificada/automatizada janela adequada sem instalar aplicações).

**Evidência:** `unit-tested` e `simulated backend` nos testes Qt/C++; `actual compositor verification` para este caso específico não obtida; recuperação real GTK/XWayland sem `desktopFileName` permanece `unverified`.
