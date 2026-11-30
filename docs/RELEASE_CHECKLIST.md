# Lista de verificação para uma versão pública

Estado em 2026-11-29 (release candidate, versão `0.1.0`, worktree `phase9-rc`), com reconciliação
da Fase 11 em 2026-11-30 (worktree `phase11-hardware-api`). Só está marcado o
que tem código, teste ou evidência real produzida neste repositório; as secções de evidência registam
os comandos executados na Task 13, nas Tasks 1–4 da Fase 8 e nas Tasks 1–8 da Fase 9. Itens em aberto
mantêm-se por fazer ou **bloqueados**. Identidade, domínio e versão não foram alterados; nenhuma tag,
assinatura ou publicação foi criada.

## Classificação RC (2026-11-29)

Os bloqueios e critérios de aceitação abaixo são classificados como `verified`, `partial` ou
`blocked`. `verified` significa evidência real observada no âmbito indicado — nunca generalizada
para hardware ou compositores não exercitados. Os quatro graus de evidência mantêm o significado de
ADR-0007; detalhes em `docs/TESTING.md` e `docs/RELEASE_PROCESS.md`.

| Bloqueio / critério | Classificação | Evidência e limite |
|---|---|---|
| Build e testes em Debug e Release | `verified` | Configure/build/ctest nos dois presets executados **localmente**, **21/21** na RC, **22/22** após a Fase 10 registar o harness JS e **23/23** após a Fase 11 registar `qml-layout-editor`; a Task 8 acrescentou ao workflow do GitHub Actions os passos de Release, `qmllint` e validação de manifestos. As runs remotas `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` terminaram 19/19 `success`, mas **precedem a Fase 11**; o CI deste branch ainda não correu e não substitui a verificação local actual. |
| Transacção do rascunho, permissões `0700`/`0600`, migração 7, gatilhos e medição de consentimento | `verified` (`unit-tested`) | Tasks 1–5: rollback por gatilho SQLite, teste de symlink + `strace`, repetição após reinício com consentimento actual, symlink-swap de gatilho, 0,115 ms/leitura. Não prova comportamento de compositor. |
| Ciclo real fechar→reabrir→restaurar | `verified` (`actual compositor verification`) | Task 7: Plasma Wayland live, janelas lançadas pelo procedimento, novos IDs `{6111fa0a…}`/`{ec28fc1f…}` (PIDs 21697/21700), geometria exacta `(80,80 740x560)` e `(1000,420 760x520)`, `windowAdded` real em `docs/evidence/p7-real-kwin-dbus.log` e `...geometry.log`. |
| `listDisplays` e restauro por perfil em KWin real | `partial` | Task 7: `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`, `serialNumber:""`; perfil `5f0d1615-…` com 5 regras restaurado por auto-selecção e por ID. **Um único ecrã físico**; não cobre dois monitores nem serial não vazio. |
| Dois monitores físicos, escala mista, `outputSerial` não vazio, topologia dinâmica, restauro multi-ecrã | `blocked` (`unverified`) | O `kwin-mcp` instalado não expõe `output_count`; o KWin virtual de dois ecrãs da Fase 3.2 é `virtual`, não prova de monitores físicos. |
| `Weak`/`Probable`/ambiguidade em sessão real | `partial` | Falha fechada é `unit-tested`; nenhum caso foi promovido nem observado em KWin real na Task 7. |
| Gatilhos automáticos a disparar no compositor | **`verified` na Fase 10 Task 7** (o `blocked` era o estado da RC) | `SessionStart`, `FileAppeared` e `Timer` dispararam na aplicação real com dados isolados e histórico SQLite determinístico (`docs/evidence/p10-automation-triggers.md`); cooldown, dedupe, revogação e symlink também observados. |
| Tema `Light` no editor | `partial` | Task 6: sintoma histórico não se reproduziu; paleta global acrescentada como protecção declarativa; nenhuma mudança visual atribuível com `org.kde.desktop`. Task 9: matriz amostrada em Plasma live confirma legibilidade, mas os fundos dos campos não mudam; **não se afirma que o bug foi corrigido**. |
| Matriz de temas e AT-SPI das remoções (Fase 10 Task 9) | `verified` nos casos amostrados; `unverified` no resto | Capturas em Wayland live com esquemas `BreezeLight`/`BreezeDark`, preferência explícita e mudança em runtime (`docs/evidence/p10-theme-a11y.md`); nomes/descrições/estados/foco e diálogos lidos por AT-SPI em KWin isolado (`p10t9-a11y-transcript.log`). Sem leitor de ecrã real, pixel-diff, traduções ou escala 150 %; o worker AT-SPI falhou na sessão live. |
| QuickTest / pixel-diff | **QuickTest `verified` na Fase 11 Task 3; pixel-diff `unverified`** | O bloqueio histórico (`i18n`/`workspaceModel`/`settingsModel` sem wiring, `docs/evidence/p10t9-quicktest/`) foi superado com context properties antes de `create()` e modelo real sobre SQLite temporário. Alvo `qml-layout-editor` no CTest: 3 casos, suíte **23/23** em dev e release. Sem pixel-diff e sem prova de renderização em ecrã físico. |
| Espelho de atalhos externos e AT-SPI (Fase 11) | `verified` no código de produto compilado no helper (`virtual`); `unverified` na GUI/live | `yourShortcutsChanged` via `setForeignShortcut` espelhado sem polling nem escrita no daemon (ADR-0013, `docs/evidence/p11-shortcut-external-change.md`); árvore `pyatspi` em KWin isolado (`docs/evidence/p11-atspi.md`). Estado interno do processo GUI, `setShortcut` sem sinal, kcm em live e AT-SPI em live permanecem `unverified`. |
| Nome, identificador reverse-DNS e domínio | `blocked` | `org.linuxcontext.LinuxContext` e `linuxcontext.org` permanecem provisórios; sem confirmação não há publicação. |
| Tag assinada, checksums e artefactos publicados | `blocked` | Sem chave/identidade decidida e sem artefactos; comandos documentados, não executados. |
| Flatpak, pacotes nativos, CI remoto, outras distribuições e POCs em GNOME/Sway/Hyprland | `blocked` (`unverified`) | `flatpak-builder` ausente, GitHub Actions só corre no GitHub, apenas Arch/CachyOS disponível, nenhuma sessão de outro compositor. |
| Versão mínima/suportada do Plasma, XWayland e logs sistemáticos | `partial` | Só KWin 6.8.3 / Plasma actual e Wayland nativo foram exercitados; os itens correspondentes da secção «Qualidade» continuam desmarcados. |

## Produto

- [ ] **Bloqueado:** nome e identificador reverse-DNS verificados. O ID `org.linuxcontext.LinuxContext`, o domínio `linuxcontext.org` em `src/main.cpp` e a identidade no metainfo são provisórios; confirmar domínio/marca/colisão antes de publicar.
- [x] Âmbito e limitações de suporte descritos em `docs/ROADMAP.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md` e `docs/SUPPORT_POLICY.md` (Plasma 6/Wayland validado; X11/GNOME/Sway/Hyprland `por validar`; sem garantias para compositores não verificados).
- [x] Funcionalidades anunciadas correspondem a código existente: o README e a roadmap foram actualizados para não anunciar suporte não validado.
- [x] Guia de utilizador, notas da versão e guia de migração preparados: `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`. As notas explicam explicitamente os quatro graus de evidência e a identidade provisória.
- [x] Canal de bugs definido sem telemetria obrigatória: `https://github.com/NyaPuma/linux-context/issues` (remote real do repositório) e instruções de reporte em `docs/SUPPORT_POLICY.md`.

## Qualidade

- [x] Build limpo em Debug e Release. `cmake --preset dev`/`cmake --build --preset dev` e `cmake --preset release`/`cmake --build --preset release` concluídos sem erros na Task 13 e repetidos com sucesso na Task 4.
- [x] CTest aprovados: **21/21** em `ctest --preset dev --output-on-failure` e **21/21** em `ctest --preset release --output-on-failure` na QA final da Fase 8 (16,87 s e 18,91 s; Tasks 1 e 2 também registaram 21/21 em dev). Os 11/11 da Task 13 e os 19/19 da Fase 6 ficam apenas na secção histórica de evidência abaixo. A Fase 10 registou o harness JS (**22/22**) e a Fase 11 registou `qml-layout-editor` (**23/23** em dev, 18,06 s, e release, 17,55 s). O bloqueio histórico do QuickTest está em `docs/evidence/p10t9-quicktest/`; não há pixel-diff e a interface foi verificada em sessão Wayland real.
- [ ] Testes na versão mínima e versão actual de Plasma suportadas. Só KWin 6.8.3 / Plasma actual foi exercitado.
- [ ] Testes em Wayland e XWayland. Só Wayland nativo foi testado; XWayland serve apenas como comparação, nunca como base de conclusão.
- [x] Validação de importação/exportação e actualização da base de dados: testes do serializador e das migrações, exportação exercitada em sessão real. Upgrade completo v1→v6 com fixture representativa e rollback em JSON corrompido/Migração 4 (Task 1); detalhes em `docs/MIGRATION.md`. Sem upgrade a partir de uma versão já publicada (0.1.0 é a primeira; não existe BD v1 publicada).
- [x] Revisão das dependências e licenças de terceiros com evidência real em `docs/DEPENDENCIES.md`: 16 pacotes consultados com `LC_ALL=C pacman -Qi`, todos instalados; Qt 6.12.1 (GPL-3.0-only/LGPL-3.0-only/Qt-GPL-exception-1.0 + `LicenseRef-Qt-Commercial`), Kirigami/KF6 6.32.0 e Breeze 6.8.3 (LGPL), CMake 4.5.1 (BSD-3-Clause/MIT), Ninja 1.13.2 (Apache-2.0), GCC 16.2.1 (GPL-3.0-or-later com GCC-exception-3.1). Não se afirma «GPL para Qt/KF6». Redistribuição de dependências está fora do âmbito. Na Task 13, `clang-tidy` e `clazy-standalone` analisaram apenas `src/*.cpp` (17 ficheiros, o mesmo âmbito do CI), não `tests/*.cpp`: 149 avisos/0 erros no clang-tidy e 34 avisos únicos/0 erros de compilação no clazy-standalone. Nenhum aviso novo veio das linhas alteradas nesse âmbito (`src/*.cpp`); `tests/*.cpp` não foi analisado estaticamente.
- [ ] Nenhum erro crítico nos logs. Verificado informalmente nas fases de UI/backend; não repetido como verificação sistemática nesta fase.
- [x] Dependência KDE declarada: `kglobalaccel` está no README e na lista de pacotes do CI, porque `CMakeLists.txt` exige `find_package(KF6 COMPONENTS GlobalAccel)`; nome do pacote confirmado em Arch/CachyOS com `pacman -Qi kglobalaccel`. Sem o daemon, os dois casos de D-Bus/persistência real saltam com `QSKIP` e os restantes correm com a costura de registo em memória.

## Segurança e privacidade

- [x] Auditoria de caminhos, argumentos e processos lançados — `docs/SECURITY_AUDIT.md`, secções 1 e 2.
- [x] Nenhum comando shell construído com dados do utilizador — `QProcess::start(programa, argumentos)`; sem `sh -c` no código.
- [x] Nenhuma elevação de privilégios desnecessária — funções normais correm como utilizador; o script KWin é instalado em `$XDG_DATA_HOME`.
- [x] Nenhum endpoint remoto ou telemetria obrigatória — sem chamadas de rede no código.
- [x] Plugins e extensões apresentam origem e capacidades — página **Plugins** mostra manifesto, autor e capacidades; confiança explícita.

## Distribuição

- [x] Metadados AppStream e ícone instalados — `appstreamcli validate --no-net` terminou com «Validação bem sucedida» (`redundante: 1`, sem erros); `desktop-file-validate` limpo; `msgfmt --check --check-header` concluído com 4 avisos de cabeçalho do template; `CMakePresets.json` válido como JSON; instalação ligada no CMake e verificada em prefixo temporário. A validação YAML local não foi possível (ver secção final).
- [ ] Pacote Flatpak verificado. O manifesto em `flatpak/` é um esqueleto; `command -v flatpak-builder` não encontra o executável e nenhum build foi executado.
- [ ] Pacotes nativos testados em distribuições suportadas. Apenas Arch/CachyOS (Qt 6.12.1, KF6 6.32) foi usado.
- [ ] Checksums e assinatura dos artefactos publicados. `git tag -s` e `sha256sum` estão documentados em `docs/RELEASE_PROCESS.md`, mas não foram executados: não há chave/identidade de assinatura decidida nem artefactos publicados.
- [x] Licenças de dependências verificadas para os pacotes instalados — `docs/DEPENDENCIES.md` regista versão, licenças declaradas e comando de evidência por pacote. Projecto = MIT (`LICENSE`, `NOTICE.md`). `qtpaths6 --query QT_VERSION` ficou `unverified` (executável ausente); a versão de Qt foi confirmada pelo pacote `qt6-base`. Redistribuição de dependências: fora do âmbito (nenhum artefacto publicado).

## Evidência produzida na Task 13 (2026-11-26)

Comandos executados de verdade, com os respectivos resultados:

- `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure` — exit 0; 115 alvos de compilação; `100% tests passed out of 11` (`Total Test time (real) = 3.80 sec`). Ambiente: GCC 16.2.1, Qt 6.12.1, KF6 6.32.0.
- `cmake --build --preset dev && ctest --preset dev --output-on-failure` — exit 0; `100% tests passed out of 11` (`5.12 sec`).
- `./build/release/bin/tst_automation_engine -v2` — novo caso `delayActionRejectsTarget()` com `PASS`; `Totals: 10 passed, 0 failed`. Confirma que `delay` com `target` não vazio é recusado e que `delay||100` continua a guardar.
- `clang-tidy` com compile database filtrada (mesma abordagem de `.github/workflows/ci.yml`: remover `-mno-direct-extern-access` de 77 entradas) sobre `find src -name '*.cpp'` — exit 0, 17 ficheiros processados, **149 avisos, 0 erros**. Categorias mais frequentes: `readability-trailing-comma` (37), `cppcoreguidelines-pro-bounds-array-to-pointer-decay` (23), `performance-implicit-conversion-in-loop` (17). Nenhum aviso aponta para as linhas alteradas nesta task nos 17 ficheiros de `src/*.cpp` analisados (mesmo âmbito do CI); `tests/*.cpp` não foi analisado estaticamente.
- `clazy`: o wrapper `clazy` 1.17 falha com `unsupported option '-p'`/`unknown argument '--quiet'` neste ambiente; `clazy-standalone -p /tmp/compile-db` sobre os mesmos 17 ficheiros correu com exit 0, **34 avisos únicos, 0 erros de compilação** (principalmente `range-loop-detach` e `empty-qstringliteral`), com ruído de `-Wlogical-op` (flag só do GCC) sem impacto.
- `appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml` — exit 0, «Validação bem sucedida: redundante: 1». `desktop-file-validate org.linuxcontext.LinuxContext.desktop` — exit 0, sem saída. `msgfmt --check --check-header -o /dev/null po/linux-context.pot` — exit 0, 4 avisos de cabeçalho ainda com valores iniciais (`PO-Revision-Date`, `Last-Translator`, `Language-Team`, `Language`). `python3 -c 'import json; json.load(open("CMakePresets.json"))'` — exit 0.
- `git clang-format --diff HEAD` — «clang-format did not modify any files», exit 0 (diff de formatação limpo).
- **Não executados / indisponíveis (sem sucesso inventado):** `qmllint` não está no `PATH` mas existe em `/usr/lib/qt6/bin/qmllint` e correu na verificação final da Fase 8 (ver secção abaixo); `flatpak-builder` não está instalado (`command -v` não encontra); a validação YAML com PyYAML falhou localmente com `ModuleNotFoundError: No module named 'yaml'` (o CI instala `python-yaml`), pelo que os dois ficheiros YAML não foram validados por parser nesta máquina; GitHub Actions não é executável localmente; build Flatpak não executado; assinatura de artefactos exige chave/credenciais, e a revisão **jurídica formal** das licenças (incluindo a redistribuição de dependências) exige decisão — a revisão com evidência das licenças declaradas já foi concluída (item «Qualidade» acima); XWayland e backends GNOME/Sway/Hyprland exigem ambientes ou POCs não disponíveis. Nessa altura as fases 7 e 8 da roadmap permaneciam por concluir.

## Evidência produzida nas Tasks 1–3 da Fase 8 (2026-11-28)

- `cmake --build --preset dev -j 4` — sucesso; `clang-format -i tests/tst_schema_migrations.cpp` e `clang-format --dry-run --Werror` limpos (Task 1).
- `./build/dev/bin/tst_schema_migrations` — `22 passed, 0 failed` (18 slots antigos + 2 novos + `initTestCase`/`cleanupTestCase`), incluindo `upgradesRepresentativeV1DatabaseThroughV6()` e `recoversFromCorruptLayoutRowWithRollback()` (Task 1).
- `ctest --preset dev` — `100% tests passed out of 21` (16,25 s na Task 2; 16,36 s na verificação da Task 3, sem alterações de código). Nenhum alvo CTest novo: os slots foram acrescentados ao alvo existente `schema-migrations`.
- `LC_ALL=C pacman -Qi <pacote>` para 16 pacotes — todos instalados, versões/licenças reais em `docs/DEPENDENCIES.md`; `qtpaths6 --query QT_VERSION` ficou `unverified` (executável ausente), versão de Qt confirmada pelo pacote `qt6-base` (Task 2).
- Task 3: apenas documentação (`docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `README.md`, este checklist); sem código C++/QML, sem rebuild necessário. O remote real `origin https://github.com/NyaPuma/linux-context.git` fundamenta o canal de bugs. Identidade/reverse-DNS/domínio permanecem **bloqueados**; Flatpak/CI/assinatura e compositores não validados permanecem `unverified`.

## Evidência produzida na Task 4 — QA final (2026-11-28)

Apenas documentação alterada nesta task: `docs/RELEASE_PROCESS.md` (novo), `README.md`,
`docs/ROADMAP.md` (Fase 8), `docs/TESTING.md`, este checklist e correcções pontuais em
`docs/DEPENDENCIES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `docs/RELEASE_NOTES.md`,
no design da Fase 8 e no relatório da Task 2. Sem código C++/QML novo. Logs completos em
`/tmp/opencode/phase8qa/` (locais, não versionados); contagens em `docs/TESTING.md`.

- `cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure`
  — exit 0, **21/21**, `Total Test time (real) = 16.87 sec`.
- `cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release
  --output-on-failure` — exit 0, **21/21**, `18.91 sec`.
- `clang-format --dry-run --Werror tests/tst_schema_migrations.cpp`, `git clang-format --diff HEAD`
  (`no modified files to format`) e `git diff --check` — exit 0.
- `clang-tidy` e `clazy-standalone` com compile DB filtrada (126 entradas; flag GCC
  `-mno-direct-extern-access` removida) sobre os 26 ficheiros `src/**/*.cpp`: todos exit 0,
  **0 erros** (283 linhas de aviso no clang-tidy; 418 no clazy, todos pré-existentes).
- `/usr/lib/qt6/bin/qmllint -E src/qml/*.qml` — exit 0, **0 erros**, 774 avisos `unqualified`
  e afins. O executável não está no `PATH`; a afirmação antiga de que `qmllint` não estava
  instalado estava desactualizada.
- `appstreamcli validate --no-net` → «✔ Validação bem sucedida: redundante: 1»;
  `desktop-file-validate` → sem saída; `msgfmt --check --check-header` → 4 avisos de cabeçalho;
  `node --check` e JSON de `CMakePresets.json` → OK.
- `build/dev/bin/plugin_tool --validate examples/plugins/*.json` — exit 0 para os dois
  manifestos (`org.linuxcontext.exemplo.automacao` e `org.linuxcontext.exemplo.leitura`).
- `LC_ALL=C pacman --version` → `Pacman v7.1.0 - libalpm v16.0.1` (transcrição acrescentada ao
  relatório da Task 2); `kwin_wayland --version` → `kwin 6.8.3` (`kwin_x11` não existe nesta
  máquina); a revisão das licenças declaradas foi concluída na Task 2 — o que falta é a
  revisão jurídica formal e a decisão sobre redistribuição.
- **Não executados nesta task, com razão factual:** `git tag -s`/assinatura (sem chave e sem
  identidade decidida), `sha256sum` de artefactos (não existem), build Flatpak
  (`flatpak-builder` ausente), GitHub Actions (só corre no GitHub), validação YAML local
  (módulo `yaml` ausente), outras distribuições/compositores (sem ambiente). Ver
  `docs/RELEASE_PROCESS.md`.
