# Linux Context

**Gestor de contextos e produtividade para Linux**  
Estado: protótipo técnico — versão `0.1.0`

Linux Context permite preparar, guardar e recuperar contextos de trabalho locais: aplicações, projectos, ficheiros, disposições de janelas e automatizações associadas a cada actividade.

> Esta é uma versão de protótipo, não uma aplicação final. Inclui gestão de contextos em SQLite, lançamento seguro com pré-visualização e confirmação, importação/exportação JSON versionada (esquema 4), editor visual de layouts com perfis por saída e regras explícitas, restauro de janelas por identidade persistente com protocolo KWin v2, instância única, personalização, motor de automatizações com variáveis/condições/gatilhos/permissões/repetição e uma API de plugins declarativa. A Fase 12 redesenhou a interface em QML modular com navegação lateral persistente, preservando contratos C++ e funcionalidades. O ciclo fechar→reabrir→restaurar foi exercitado em Plasma Wayland real com IDs/PIDs novos e geometria exacta; `listDisplays` e o restauro por perfil foram verificados em KWin real num único ecrã físico (`eDP-1`), e o protocolo foi sondado num KWin virtual com dois ecrãs. **Dois monitores físicos, escala mista e `outputSerial` não vazio não foram validados**. Os atalhos globais por contexto são gravados com `KF6::GlobalAccel` e activam sempre pelo diálogo de confirmação; cada contexto tem um menu de acções rápidas. Há uma CLI e exemplos para autores de manifestos de plugins, que continuam **declarativos** (nenhum código é executado). Não há suporte validado para outros compositores, carregamento de código nativo de plugins, sincronização remota nem telemetria. A Phase 14 integrou o Sway e a Phase 15 integrou o Hyprland com policy A1/B1/C1 e caminhos POC-gated (unit-tested com IPC falso): `main.cpp` selecciona os backends quando detectados, mas **nenhuma capacidade Sway/Hyprland é anunciada em produção** sem POC real comprovado. Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`. GNOME permanece adaptador de investigação `Unsupported`. Ver `docs/ROADMAP.md`, `docs/capability-matrix.md` e ADR-0006 a ADR-0015 (inclui ADR-0011, ADR-0014 e ADR-0015).

## Objectivos do produto

- Linux como plataforma exclusiva.
- Wayland como prioridade; integração inicial com KDE Plasma 6.
- Contextos locais, exportáveis e importáveis.
- Sem conta, subscrição, telemetria obrigatória ou serviço remoto.
- Arquitectura modular, com integrações específicas por ambiente gráfico.
- Personalização da interface, atalhos, acções e automatizações.
- Não exigir `sudo` nem executar comandos como `root`.

## Stack escolhida

| Área | Tecnologia | Motivo |
|---|---|---|
| Linguagem | C++20 | Integração directa com Qt e KDE Frameworks |
| Interface | Qt 6 Quick / QML | Interface declarativa, animações e personalização extensiva |
| Componentes visuais | KDE Kirigami | Padrões KDE adaptáveis e componentes prontos |
| Integração desktop | KDE Frameworks 6 | D-Bus, configuração, atalhos, ícones e integração KDE |
| Build | CMake 3.25+ + Ninja | Toolchain madura e suportada oficialmente por Qt/KDE |
| Dados | SQLite através de Qt SQL | Persistência local, sem servidor |
| Testes | Qt Test + CTest + Qt Quick Test | Testes C++ e QML integrados no ecossistema Qt |
| IDE | Qt Creator | Ferramentas Qt/C++ e MCP integrado nas versões que o suportam |
| Assistência IA | Qt Documentation MCP | Documentação oficial consultável pelo agente |

A escolha é explicada em `docs/TOOLING_AND_MCP.md` e nas decisões em `docs/decisions/`.

## Estado do protótipo

- [x] Estrutura CMake/ECM/KF6 e 24 alvos CTest aprovados.
- [x] Interface Kirigami modular (Fase 12): shell com barra lateral, páginas por área/contexto, componentes/tokens partilhados; editores existentes preservados.
- [x] Modelo de lista ligado a QML.
- [x] Repositório SQLite com migrações transaccionais.
- [x] Criar, listar, editar, duplicar, ordenar, pesquisar, favoritar e remover contextos (remoção com confirmação).
- [x] Editor das acções do contexto (aplicações `.desktop`, ficheiros e URLs) com pré-visualização dos comandos resolvidos.
- [x] Importação/exportação JSON com esquema versionado (esquema 4 com `profiles`/`matchRules` e variáveis/condições/permissões de automatização, aceita 1–4) e validação.
- [x] Lançamento seguro de aplicações `.desktop`, ficheiros e URLs, com pré-visualização e confirmação.
- [x] Captura/restauro de janelas no Plasma Wayland (KWin 6.8.3). Identificadores persistentes, protocolo v2 e recusa de mover janelas ambíguas validados com backend falso; o ciclo real fechar→reabrir→restaurar foi executado no compositor (sucesso com títulos estáveis, falha explícita com títulos dinâmicos/ambiguidade). Ver `docs/INTEGRATION_PROCEDURE.md` e `docs/TESTING.md`.
- [x] Migração SQLite 4 e restauro tudo-ou-nada com espera limitada, progresso e cancelamento; atribuição global única (`Exact`/`High`) sem promover `Weak`/`Probable`.
- [x] Instância única via `org.linuxcontext.App.Raise()`: a segunda instância levanta a primeira e termina sem mensagem de erro; descarrego do script KWin pelo caminho carregado no shutdown limpo; verificação de UID e limite de 64 KiB no agente D-Bus e `0600` em SQLite/KConfig. Ver `docs/decisions/ADR-0007-instance-and-hardening.md`.
- [x] Detecção local do compositor com matriz de capacidades explícita.
- [x] Personalização (tema, densidade, vista, confirmação, atalho app-local) guardada em KConfig.
- [x] Editor e motor de automatizações (Fase 5): variáveis tipadas com `${nome}`, condições por id, gatilhos manual/sessão/ficheiro/temporizador com consentimento por revisão, permissões por acção com modo legado, repetição segura de execuções concluídas e histórico de até 50 runs; migração 6 e esquema 4 (`unit-tested`; editor exercitado em Wayland real; ver ADR-0009). `SessionStart` significa arranque da aplicação, não login do sistema. Desde a Fase 9 (Task 3), a repetição de uma execução guardada sobrevive ao reinício do motor e usa sempre a automatização **actual** da BD, incluindo o consentimento corrente; rascunhos e histórico legado sem origem gravada não são repetíveis.
- [x] API de plugins declarativa com confiança explícita (nenhum código nativo é carregado), CLI de validação/geração de manifestos e dois exemplos (`docs/PLUGIN_DEVELOPMENT.md`).
- [x] Atalhos globais configuráveis por contexto (`KF6::GlobalAccel`, sem tecla por omissão nem roubo de conflitos) e menu de acções rápidas com sete acções que reutilizam os diálogos existentes (ADR-0010).
- [x] Metadados AppStream, ícone, template de tradução, manifesto Flatpak (esqueleto) e CI.
- [x] Editor visual de layouts (formulário, não canvas), perfis por saída/resolução guardados no workspace, regras do utilizador por igualdade exacta, mapeamento para áreas de trabalho virtuais e detecção de layouts incompatíveis com falha explícita (Fase 4; `unit-tested`, interface vista em Wayland real). A remoção de perfis/regras está disponível na interface e `saveLayoutDraft` grava o rascunho numa única transacção sem apagar registos ausentes do rascunho (Fase 9, Task 1). `listDisplays` e o restauro por perfil passaram a ter evidência em KWin real com um ecrã físico (Task 7). O sintoma histórico «campos escuros no tema `Light`» não se reproduziu nesta sessão; a paleta global ficou como protecção declarativa, sem mudança visual atribuível (Task 6). Ver ADR-0008 e ADR-0012.
- [ ] Validação real com dois monitores físicos, escala mista, `outputSerial` não vazio e janelas GTK/XWayland/transitórias com perfis; restauro por perfil multi-ecrã (um ecrã verificado na Fase 9, Task 7).
- [x] Sway backend integrado (Phase 14, A1/B1/C1): parsing fail-closed, identidade B1, `RUN_COMMAND` tipado sem shell/payload arbitrário, captura/restauro POC-gated com preflight C1; `unit-tested` com IPC falso. **Nenhuma capacidade Sway anunciada em produção** e compositor real `unverified` (ADR-0014).
- [x] Hyprland backend integrado (Phase 15, A1/B1/C1): transporte `.socket.sock`, parsing fail-closed, identidade B1, `dispatch hl.dsp.*` tipado sem shell/`exec_cmd`/`exec_raw`/`keyword`/Lua arbitrário, versão >=0.57.0 para escrita, captura/restauro POC-gated com preflight C1; `unit-tested` com IPC falso. **Nenhuma capacidade Hyprland anunciada em produção** e compositor real `unverified` (ADR-0015).
- [x] Adaptador **de investigação** GNOME (Fase 7): contrato `Unsupported` explícito, sem D-Bus; sem capacidades globais anunciadas (ADR-0011).
- [ ] Suporte validado a Sway, Hyprland e GNOME em sessão real — exige prova de conceito por compositor; nesta máquina só existe Plasma Wayland.
- [ ] Carregamento/execução de plugins nativos (a API continua declarativa; exige nova decisão de segurança).
- [ ] Validação de conflito real de atalho entre processos na sessão live e de alterações feitas no kcm do Plasma enquanto a app corre. Desde a Fase 11 a app espelha os sinais `yourShortcutGotChanged`/`yourShortcutsChanged` do KGlobalAccel sem polling nem escrita no daemon (ADR-0013); o espelho foi observado em KWin isolado com `setForeignShortcut` (`virtual`), mas dentro do processo GUI e no kcm da sessão live continua `unverified`.
- [ ] Artefactos assinados e pacotes nativos publicados.
- [x] Teste completo de upgrade SQLite v1→v6 com dados preservados e rollback em linha
      corrompida (fixture representativa construída no teste; não existe BD v1 publicada).
      Ver `docs/MIGRATION.md`.
- [x] Documentação de utilizador, notas de versão e política de suporte publicadas em
      `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md` e `docs/SUPPORT_POLICY.md`.

## Compilar no Arch Linux / CachyOS

Instala primeiro apenas as dependências necessárias para compilar a aplicação:

```bash
sudo pacman -S --needed \
  base-devel cmake ninja git extra-cmake-modules \
  qt6-base qt6-declarative qt6-tools \
  kirigami ki18n kcoreaddons kiconthemes kglobalaccel qqc2-desktop-style
```

As ferramentas de desenvolvimento adicionais são opcionais e devem ser instaladas separadamente:

```bash
sudo pacman -S --needed clang clang-tools-extra clazy cppcheck gdb
# IDE opcional; a versão nos repositórios pode não incluir o MCP do Qt Creator 21.
sudo pacman -S --needed qtcreator
```

Configura, compila e só executa os testes se a compilação tiver sucesso:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

Executa:

```bash
./build/dev/src/linux-context
```

Instala localmente (opcional): instala o executável, o ficheiro `.desktop`, os metadados
AppStream e o ícone SVG escalável.

```bash
cmake --install build/dev --prefix "$HOME/.local"
```

O manifesto Flatpak em `flatpak/` é um esqueleto para builds de teste: ainda não foi compilado
nem publicado, e o controlo de janelas não está disponível dentro da sandbox (ver
`docs/SECURITY_AUDIT.md`). O workflow em `.github/workflows/ci.yml` executa configure/build/test,
verificação de formatação das linhas alteradas, `clang-tidy` e validação de metadados num
contentor Arch/KF6; a execução do GitHub Actions não foi reproduzida localmente.

Se `pacman` devolver `404 Not Found`, a base de dados local e os mirrors podem estar dessincronizados. Actualiza primeiro a lista de mirrors e o sistema, seguindo a [FAQ oficial do CachyOS](https://wiki.cachyos.org/cachyos_basic/faq/):

```bash
sudo cachyos-rate-mirrors
sudo pacman -Syu
```

Depois repete a instalação. Evita misturar uma actualização parcial do Arch/CachyOS com a instalação de dependências. Se CMake não encontrar uma dependência, confirma primeiro se o respectivo pacote de desenvolvimento e o plugin QML estão instalados. Não contornes erros removendo dependências do `CMakeLists.txt` sem verificar a causa.

## Estrutura do repositório

```text
.
├── .github/workflows/ci.yml    # CI em Arch/KF6: configure, build, test, format, lint
├── docs/                       # Especificação, arquitectura, decisões e auditoria
├── flatpak/                    # Manifesto Flatpak (esqueleto, não executado)
├── icons/hicolor/scalable/apps/  # Ícone SVG da aplicação
├── po/                         # Template de tradução (POT)
├── src/
│   ├── domain/                 # Entidades independentes da interface
│   ├── infrastructure/         # Persistência e integrações externas
│   ├── presentation/           # Modelos Qt expostos a QML
│   ├── qml/                    # Interface Kirigami
│   └── main.cpp
├── tests/                      # Testes C++ (21 alvos CTest)
├── tools/plugin_tool.cpp       # CLI de validação/geração de manifestos (build-only)
├── examples/plugins/           # Dois manifestos declarativos de exemplo
├── org.linuxcontext.LinuxContext.desktop
├── org.linuxcontext.LinuxContext.metainfo.xml
├── AGENTS.md                   # Regras para agentes de programação
├── CMakeLists.txt
├── CMakePresets.json
├── opencode.jsonc              # MCP oficial da documentação Qt
└── LICENSE
```

## Documentação de trabalho

- `docs/PRODUCT_SPEC.md` — problema, utilizadores, âmbito e critérios de aceitação.
- `docs/ARCHITECTURE.md` — camadas, serviços e integrações de desktop.
- `docs/ROADMAP.md` — sequência recomendada de desenvolvimento.
- `docs/TOOLING_AND_MCP.md` — IDE, compilador, LSP, ferramentas de qualidade e MCP.
- `docs/DEVELOPMENT_SETUP.md` — instalação e fluxo de trabalho.
- `docs/BUILD_FIXES.md` — correcções aos erros identificados no primeiro build.
- `docs/TESTING.md` — testes, depuração, validação visual e QA final.
- `docs/INTEGRATION_PROCEDURE.md` — procedimento reproduzível do ciclo real em Plasma Wayland.
- `docs/CUSTOMIZATION.md` — sistema de personalização e extensões.
- `docs/SECURITY.md` — princípios de execução de aplicações, permissões e dados locais.
- `docs/SECURITY_AUDIT.md` — auditoria concreta de subprocessos, importação, D-Bus/KWin, plugins e dados, com riscos residuais.
- `docs/PLUGIN_DEVELOPMENT.md` — campos do manifesto, capacidades, CLI (`plugin_tool`) e exemplos declarativos.
- `docs/PLATFORM_SUPPORT.md` e `docs/capability-matrix.md` — Wayland, Plasma e capacidades verificadas.
- `docs/USER_GUIDE.md` — utilização da interface e limitações reais de cada capacidade.
- `docs/RELEASE_NOTES.md` — 0.1.0 como pré-visualização; capacidades validadas, por validar
  e quatro graus de evidência.
- `docs/MIGRATION.md` — migrações SQLite 1→6 e compatibilidade de exportação JSON 1–4.
- `docs/SUPPORT_POLICY.md` — Plasma 6/Wayland validado, outros ambientes `por validar`,
  canal de bugs no GitHub Issues, sem conta/telemetria.
- `docs/RELEASE_CHECKLIST.md` — estado verificado/bloqueado para uma versão pública.
- `docs/RELEASE_PROCESS.md` — comandos reproduzíveis de release, tag/checksums e o que não foi executado.
- `docs/OPENCODE_START_PROMPT.md` — prompt `/goal` para arrancar a investigação e desenvolvimento com OpenCode.
- `docs/decisions/` — decisões técnicas registadas (ADRs).

## Validação desta entrega

Verificação final da Fase 5 executada em 2026-11-28 (CachyOS, Qt 6.12.1, Plasma Wayland,
KWin 6.8.3): `cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev
--output-on-failure` (**17/17**, 6,54 s) e o equivalente `release` (**17/17**, 6,24 s).
`git clang-format --diff HEAD` e `git diff --check` limpos; `clang-tidy` com compile DB filtrada e
`clazy-standalone` sem erros; `/usr/lib/qt6/bin/qmllint -E src/qml/*.qml` sem erros de sintaxe;
validadores `appstreamcli`, `desktop-file-validate`, `msgfmt` e `node --check` sem erros. Comandos
e saídas completos em `docs/TESTING.md`. As capturas `docs/screenshots/p5-automation-*.png` mostram
o editor de automatizações, IDs de condição, selecção de gatilho, gravação e histórico com
"Repetir" em Plasma Wayland real — foram obtidas na Task 4 e copiadas para o repositório na Task 5;
nenhuma captura nova foi feita na Task 5. Nenhuma captura mostra restauro por perfil, gatilhos
automáticos a disparar ou dois monitores físicos. Decisões em ADR-0007, ADR-0008 e
`docs/decisions/ADR-0009-automation-completion.md`, disposição dos achados em
`docs/SECURITY_AUDIT.md` e graus de evidência em `docs/capability-matrix.md`. **Não** foram
executados localmente um build Flatpak nem o workflow do GitHub Actions. `listDisplays` e o
restauro por perfil correram em KWin real num ecrã (Fase 9, Task 7); os gatilhos automáticos
não correram num compositor real naquela entrega e passaram a ter evidência real na Fase 10,
Task 7. Dois monitores físicos, escala mista e janelas GTK/XWayland/transitórias permanecem por
validar.

A Fase 6 fechou em 2026-11-28 com `cmake --preset dev && cmake --build --preset dev -j 4 &&
ctest --preset dev --output-on-failure` (**19/19**, 7,06 s) e o equivalente `release` (**19/19**,
6,76 s); `git clang-format`, `clang-tidy`/`clazy-standalone` com compile DB filtrada, `qmllint -E`
e os validadores `appstreamcli`/`desktop-file-validate`/`msgfmt` sem erros. Os exemplos de plugins
foram validados com `build/dev/bin/plugin_tool --validate`. As capturas `docs/screenshots/task2-*.png`
(documentadas em `docs/screenshots/README.md`) mostram o menu de acções rápidas e os diálogos em
Plasma Wayland real; nenhuma captura nova foi feita nesta entrega, e não há prova de conflito real
de atalho entre processos nem de execução de plugins. Decisões e limitações em
`docs/decisions/ADR-0010-extensibility.md`.

A Fase 7 fechou em 2026-11-28 com código e testes de investigação, **sem POC real**: Sway/i3 e
Hyprland liam IPC documentado e o adaptador GNOME devolvia `Unsupported`. `ctest --preset dev` e
`ctest --preset release` passaram **21/21** (15,34 s e 15,15 s) naquela fase. Os testes com servidor
IPC falso são `unit-tested`, **não** prova de compositor; nenhuma sessão Sway/Hyprland/GNOME foi
executada (`unverified`). Decisões em `docs/decisions/ADR-0011-portability.md`.

A Phase 14 (2026-12-02) evoluiu o Sway para integração POC-gated A1/B1/C1: parsing fail-closed,
identidade B1, `SwayCommandBuilder` tipado sem shell/payload arbitrário, preflight C1
tudo-ou-nada e selecção em `main.cpp`. A policy A1 mantém **nenhuma capacidade Sway anunciada em
produção**; captura/restauro real em compositor Sway permanecem `unverified` nesta máquina
(`SWAYSOCK` ausente, `sway`/`swaymsg` não instalados). Validação docs-only desta task:
`ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure`
passou **4/4**. Decisão em `docs/decisions/ADR-0014-sway-backend.md`; evidência em
`docs/evidence/phase14-sway-backend.md`. Nada disto reivindica suporte Sway completo.

A Phase 15 (2026-12-03) evoluiu o Hyprland para integração POC-gated A1/B1/C1: transporte
`.socket.sock`, parsing fail-closed, identidade B1, `HyprlandCommandBuilder` tipado
(`dispatch hl.dsp.*`, sem shell/`exec_cmd`/`exec_raw`/`keyword`/Lua arbitrário), versão >= 0.57.0
para escrita, preflight C1 tudo-ou-nada e selecção em `main.cpp`. A policy A1 mantém **nenhuma
capacidade Hyprland anunciada em produção**; captura/restauro real em compositor Hyprland
permanecem `unverified` nesta máquina (`HYPRLAND_INSTANCE_SIGNATURE` ausente, `hyprland`/`hyprctl`
não instalados). Backend Hyprland implementado e unit-tested; capacidades de produção desactivadas; validação em compositor real `unverified`. Validação Task 8: `ctest --preset dev --output-on-failure`
**26/26**. Decisão em `docs/decisions/ADR-0015-hyprland-backend.md`; evidência em
`docs/evidence/phase15-hyprland-backend.md`. Nada disto reivindica suporte Hyprland completo.

A Fase 8 fechou a preparação em 2026-11-28 com QA final real: `cmake --preset dev` + build +
`ctest --preset dev --output-on-failure` (**21/21**, 16,87 s) e o equivalente `release`
(**21/21**, 18,91 s); `clang-format --dry-run --Werror`, `git clang-format --diff HEAD` e
`git diff --check` limpos; `clang-tidy` e `clazy-standalone` com compile DB filtrada (126
entradas, 26 ficheiros `src/**/*.cpp`, 0 erros); `/usr/lib/qt6/bin/qmllint -E` sem erros de
sintaxe; `appstreamcli`, `desktop-file-validate`, `msgfmt`, `node --check` e
`plugin_tool --validate examples/plugins/*.json` sem erros. **Não** foram executados assinatura
de artefactos/`git tag -s`, build Flatpak, CI remoto, validação YAML local nem testes em outras
distribuições — razões em `docs/RELEASE_PROCESS.md`. Comandos e saídas em `docs/TESTING.md`.

A Fase 9 (release candidate) fechou a preparação técnica em 2026-11-29 sem alterar identidade nem
versão: `ctest --preset dev` e `ctest --preset release` tinham **21/21** nessa data (a Fase 10
acrescentou o harness JS ao CTest e a suíte passou a **22/22** nos dois presets); o rascunho de layout
passou a gravar-se numa transacção, a pasta de dados a `0700` (symlink rejeitado) e os ficheiros
SQLite/KConfig a `0600` sem mudar o `umask`; a migração 7 permite repetir execuções guardadas após
reinício com o consentimento actual; os gatilhos foram endurecidos e as leituras síncronas de
consentimento foram medidas (0,115 ms/leitura) e mantidas. A Task 7 repetiu o ciclo real em Plasma
Wayland com IDs/PIDs novos, geometria exacta, `listDisplays` e restauro por perfil num ecrã físico.
A Task 8 acrescentou ao CI build/teste Release, `qmllint` e validação de manifestos — o workflow
não foi executado no GitHub. **Não** há evidência para dois monitores físicos, escala mista,
`outputSerial` não vazio, casos `Weak`/`Probable`/ambiguidade em sessão real, outros compositores
nem mudança visual atribuível à paleta do tema `Light`. Classificação item a item em
`docs/RELEASE_CHECKLIST.md` e `docs/RELEASE_PROCESS.md`; decisões em ADR-0012; comandos e capturas
em `docs/TESTING.md`. Nenhuma tag, assinatura ou publicação foi feita.

A Fase 10 (2026-11-29) fechou as lacunas de integração sem funcionalidades novas: inventário
`listDisplays` com duas saídas **virtuais** e restauro multi-saída (auto e por ID, com
negativos) em `docs/evidence/p10-two-output-kwin-virtual.md`; disparos `SessionStart`/
`FileAppeared`/`Timer` na aplicação real com histórico SQLite em
`docs/evidence/p10-automation-triggers.md`; conflito e persistência reais de `KGlobalAccel` com
confirmação pelo diálogo em `docs/evidence/p10t8-global-shortcuts.md`; e matriz de temas, AT-SPI
das remoções e bloqueio do QuickTest em `docs/evidence/p10-theme-a11y.md`. `ctest` passou a
**22/22** em dev e release; `qmllint` executou com 0 erros. **`verified`**: combinações de tema
amostradas em Wayland live, nomes/descrições/estados/foco dos botões de remoção (em KWin
isolado com AT-SPI), persistência e limpeza de atalhos. **`unverified`**: dois monitores físicos,
escala mista, `outputSerial` não vazio, `Weak`/`Probable`/ambiguidade em sessão real, mudança de
atalho por kcm em execução, suíte QuickTest/pixel-diff e nova execução do CI remoto. A run
`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` terminou com 19/19 passos
`success`, mas **precede os commits desta fase** e não é prova do código actual. Versão,
identidade, tag e publicação mantêm-se inalterados.

A Fase 11 (2026-11-30) fechou as três lacunas da Fase 10. Os atalhos passaram a espelhar
alterações externas em runtime pelos sinais D-Bus do `KGlobalAccel`, **sem polling e sem
escrever no daemon** (ADR-0013); o espelho foi observado com `setForeignShortcut` num KWin
isolado (`virtual`, `docs/evidence/p11-shortcut-external-change.md`), enquanto o estado dentro
do processo GUI e o `setShortcut` sem sinal permanecem `unverified`. O QuickTest entrou no
CTest como `qml-layout-editor` (3 casos, suíte **23/23** em dev e release; sem pixel-diff).
A árvore AT-SPI foi lida com `pyatspi` em KWin virtual (`virtual`, 193 nós = soma de dois
snapshots, `docs/evidence/p11-atspi.md`); diálogo de confirmação e «Remover regra» de janela
não foram exercitados. `kscreen-doctor -o` e `wayland-info` na sessão real confirmam **um**
ecrã físico `eDP-1`, `1920x1080@60`, escala 1 (`docs/evidence/p11-hardware.md`); nenhuma saída
virtual foi criada para fingir hardware. **`unverified`/`blocked`**: dois monitores físicos,
escala mista, `outputSerial` não vazio, topologia dinâmica e AT-SPI na sessão live. Verificação
final: dev **23/23** (18,06 s) e release **23/23** (17,55 s), `qmllint` 0 erros/786 avisos,
`git diff --check` e `git clang-format --diff` limpos. As runs
`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
`https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (19/19 `success` cada)
**precedem esta fase**; o CI deste branch ainda não correu. Nenhuma versão, identidade, tag,
assinatura ou publicação foi alterada.

A Fase 16 (2026-12-03) tornou os perfis de disposição multi-monitor topologia-completa: protocolo
KWin v3 com origem lógica, `DisplaySnapshot`/`LayoutProfile.displays`, migração SQLite 8, schema 5,
compatibilidade estrita/fail-closed, captura transaccional A/B, remap por delta de origem lógica
(legado sem origem mantém coordenadas absolutas) e UI com todos os monitores/razões. Evidência
`unit-tested` (dev/release 26/26). Multi-monitor físico, escala mista, `outputSerial` não vazio em
hardware real e topologia dinâmica continuam `unverified` neste host (1 saída `eDP-1`); Sway/Hyprland
permanecem POC-gated sem capacidades anunciadas.

A revisão 0.1.0 corrigiu a utilização de `signals`/`slots`/`emit` incompatível com `QT_NO_KEYWORDS`
(usar `Q_SIGNALS`, `Q_SLOTS` e `Q_EMIT`) e a inclusão explícita de `QQmlContext`. Ver `docs/BUILD_FIXES.md`.

## Princípio de desenvolvimento

Não assumir que Wayland fornece uma API universal para mover, redimensionar ou enumerar janelas de outras aplicações. Cada ambiente/compositor deve ter um adaptador com capacidades explícitas. A aplicação deve continuar utilizável mesmo quando uma capacidade não está disponível.

## Licença

MIT. Ver `LICENSE`. As dependências (Qt, KDE Frameworks, Kirigami) mantêm as suas próprias licenças; este projeto não as redistribui.

## Nome e identidade

`Linux Context` é um nome de trabalho. Antes de publicar o repositório, verificar colisões de nomes, domínio, identificador reverse-DNS e disponibilidade de marca. O identificador da aplicação incluído é igualmente provisório.
