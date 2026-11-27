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
- [ ] Tratar alterações na topologia de monitores e no escalonamento (dois monitores físicos e escala mista continuam por validar).

**Estado:** backend, protocolo v2, instalador, matriz de capacidades e prova em sessão real concluídos (KWin 6.8.3, `build/dev/bin/linux-context` com «Backend kwin-wayland pronto»); GTK/XWayland/transitórias e alterações de topologia/escala permanecem em aberto e estão documentados em `docs/capability-matrix.md`. A Fase 3.1 acrescentou o protocolo v2, selectores persistidos (migração 4, esquema 2) e o restauro tudo-ou-nada, com progresso em `activationService.layoutProgress`. A Fase 3.2 acrescentou a atribuição global, a instância única com `Raise()` (a segunda instância levanta a primeira e sai com código 0 — não mostra «Backend indisponível»), o descarrego do script pelo caminho carregado, os limites D-Bus/`0600`, o ciclo real em sessão live e a sondagem de dois ecrãs em KWin virtual. O limite real de foco do `Raise()` é documentado em ADR-0007: o KWin pode recusar a transferência de foco. Em 2026-11-27, QA final: dev **15/15** (2,92 s na execução original, 3,76 s numa execução posterior e 2,94 s na verificação da fix wave final), release **15/15** (4,79 s originalmente e 2,59 s na verificação final), `git clang-format --diff HEAD` limpo, clang-tidy 0 erros (174 diagnósticos em 20 ficheiros), clazy 0 erros, qmllint 0 erros de sintaxe (469 avisos), validadores de metainfo/.desktop sem erros; evidência em `docs/screenshots/` e `docs/evidence/`. Quatro graus de evidência (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) são mantidos em ADR-0007 e na matriz; nenhum resultado de backend falso é apresentado como prova de compositor.

## Fase 4 — layouts e regras

- [ ] Editor visual de layouts.
- [ ] Perfis por monitor e resolução.
- [ ] Regras por classe/app ID e título, com critérios explícitos.
- [ ] Mapeamento de janelas para áreas de trabalho virtuais.
- [ ] Detecção de layouts incompatíveis e modo de recuperação.

**Estado:** não iniciada — próxima fase recomendada após a Fase 3.2 (editor visual de layouts).
`WindowSelector` já guarda `outputName`/`outputSerial` e reserva `userRuleId`, e o esquema 2 já
transporta selectores; a Fase 3.2 validou `output.name` num KWin virtual com dois ecrãs, mas não
existe editor visual, perfil, regra de utilizador com lógica, nem validação com dois monitores
físicos.

**Saída:** layouts reutilizáveis e configuráveis.

## Fase 5 — automatização

- [x] Modelo de acções tipadas (`launch`, `delay`, `setDesktop`, `openUrl`).
- [x] Editor visual de sequências com pré-visualização, gravação, execução de rascunhos e sequências guardadas, e cancelamento.
- [ ] Variáveis, condições e atrasos.
- [ ] Triggers manuais e de sessão.
- [ ] Triggers de ficheiro e temporizador, sempre com consentimento configurável.
- [ ] Histórico, logs, cancelamento e repetição segura.
- [ ] Permissões por acção e confirmação de operações destrutivas.

**Saída:** motor de automatização útil, auditável e previsível.

**Estado parcial (Task 9):** o motor executa acções por ordem sem bloquear a interface (`QTimer`), regista cada passo e persiste o histórico na migração 3 (máximo 50 execuções, com cancelamento e logs). O editor permite montar e executar sequências, escolher o gatilho e dar consentimento; gatilhos `fileAppeared`/`timer` sem consentimento são recusados. `setDesktop` exige a confirmação já configurada em Preferências e falha explicitamente enquanto não existir backend de áreas de trabalho. Atrasos funcionam; variáveis, condições, disparo automático de ficheiro/temporizador, repetição segura e permissões por acção permanecem por implementar. As sequências podem agora ser guardadas e executadas depois de guardadas; o consentimento de uma sequência guardada é decidido pelo seu próprio gatilho. O formato de exportação continua no esquema 1, mas passa a incluir `target` e `delayMs` em cada acção (aceitando também acções antigas só com `id`/`type` na importação). Na Task 13, `saveAutomation()` passou a rejeitar `target` não vazio em acções `delay`, com teste de regressão `delayActionRejectsTarget()` (`PASS`), alinhando gravação e importação.

## Fase 6 — personalização e plugins

- [x] Temas e variantes visuais: `System`/`Light`/`Dark`, densidade `Comfortable`/`Compact` e apresentação `List`/`Grid`, com preferências guardadas em KConfig.
- [x] Confirmação configurável antes de activar e atalho local configurável para o primeiro contexto.
- [ ] Atalhos globais configuráveis (o atalho local já existe; falta registo com `GlobalAccel`).
- [ ] Acções rápidas e menus contextuais.
- [x] API de plugins com versão e capacidades declaradas (metadados JSON, `apiVersion` 1).
- [ ] Ferramentas de desenvolvimento e exemplos de plugins.
- [x] Gestão de confiança e desactivação de extensões (confiança explícita, activação por plugin, persistência em KConfig do utilizador).

**Estado parcial (Task 10):** manifestos descobertos em `$XDG_DATA_HOME/linuxcontext/plugins/*.json` são limitados a 256 KiB, validados (ID reverse-DNS, `apiVersion` 1, lista fechada de capacidades) e apresentados na página **Plugins** com origem, autor e capacidades. Confiar exige diálogo de aviso; confiar não activa e retirar a confiança desactiva. O estado fica em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`. **Nenhum código nativo de plugin é carregado ou executado nesta fase** — a API é declarativa. Configuração de plugins, exemplos, ferramentas e carregamento executado permanecem por fazer.

**Saída:** ecossistema extensível sem acoplar o core aos plugins.

## Fase 7 — outros ambientes Linux

- [ ] Backend GNOME, se as APIs suportarem os casos de uso.
- [ ] Backend wlroots/Hyprland/Sway, de forma individual e documentada.
- [x] Detecção do compositor e matriz explícita de capacidades, sem anunciar suporte não validado (Task 11).
- [ ] Matriz de compatibilidade por compositor/versão/capacidade (além do Plasma Wayland já documentado).
- [ ] Testes automatizados em máquinas virtuais e sessões reais.

**Estado parcial (Task 11):** `DesktopEnvironment::detect()` identifica Plasma (Wayland/X11),
GNOME Wayland, Sway e Hyprland por variáveis de ambiente locais; `CompositorBackends::capabilities()`
só devolve capacidades para Plasma Wayland. A interface mostra o compositor detectado e
«sem backend validado — capacidades por validar» para todos os outros. Nenhum backend GNOME,
Sway ou Hyprland foi implementado ou reivindicado.

**Saída:** cobertura Linux mais ampla sem comprometer a integração KDE.

## Fase 8 — lançamento

- [x] Auditoria de segurança e privacidade (`docs/SECURITY_AUDIT.md`); revisão formal de dependências por fazer.
- [ ] Testes de upgrade de base de dados e recuperação. As migrações são testadas isoladamente; não existe upgrade a partir de uma versão publicada.
- [x] AppStream metainfo, ícone SVG e template de tradução instalados e validados; guia de utilizador dedicado por fazer.
- [ ] Flatpak e pacotes nativos para distribuições prioritárias. Existe apenas o esqueleto `flatpak/org.linuxcontext.LinuxContext.yaml`, sem build executado.
- [ ] CI, artefactos assinados e processo de release. O workflow `.github/workflows/ci.yml` foi criado, mas não foi executado localmente; não há artefactos assinados.
- [ ] Política de suporte e recolha de bugs sem telemetria obrigatória. `docs/PLATFORM_SUPPORT.md` descreve o suporte actual; falta definir o canal de bugs.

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
Actions não corre localmente; assinatura de artefactos e revisão formal de licenças de
terceiros exigem decisão/credenciais. Fases 7 e 8 permanecem por concluir — XWayland e os
backends GNOME/Sway/Hyprland exigem ambientes ou POCs não disponíveis. Ver
`docs/RELEASE_CHECKLIST.md` para os itens ainda em aberto.
