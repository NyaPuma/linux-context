# Lista de verificação para uma versão pública

Estado em 2026-11-28 (versão `0.1.0`, branch `phase8-release`). Só está marcado o que tem código,
teste ou evidência real produzida neste repositório; as secções de evidência registam os comandos
executados na Task 13 e nas Tasks 1–3 da Fase 8. Itens em aberto mantêm-se por fazer ou **bloqueados**.

## Produto

- [ ] **Bloqueado:** nome e identificador reverse-DNS verificados. O ID `org.linuxcontext.LinuxContext`, o domínio `linuxcontext.org` em `src/main.cpp` e a identidade no metainfo são provisórios; confirmar domínio/marca/colisão antes de publicar.
- [x] Âmbito e limitações de suporte descritos em `docs/ROADMAP.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md` e `docs/SUPPORT_POLICY.md` (Plasma 6/Wayland validado; X11/GNOME/Sway/Hyprland `por validar`; sem garantias para compositores não verificados).
- [x] Funcionalidades anunciadas correspondem a código existente: o README e a roadmap foram actualizados para não anunciar suporte não validado.
- [x] Guia de utilizador, notas da versão e guia de migração preparados: `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`. As notas explicam explicitamente os quatro graus de evidência e a identidade provisória.
- [x] Canal de bugs definido sem telemetria obrigatória: `https://github.com/NyaPuma/linux-context/issues` (remote real do repositório) e instruções de reporte em `docs/SUPPORT_POLICY.md`.

## Qualidade

- [x] Build limpo em Debug e Release. `cmake --preset dev`/`cmake --build --preset dev` e `cmake --preset release`/`cmake --build --preset release` concluídos sem erros na Task 13.
- [x] CTest aprovados: **21/21** em `ctest --preset dev --output-on-failure` (Fase 8, Tasks 1 e 2) e 21/21 em dev/release no fecho da Fase 7; os 11/11 da Task 13 e os 19/19 da Fase 6 ficam apenas na secção histórica de evidência abaixo. Sem suíte QML automatizada: a interface foi verificada em sessão Wayland real.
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
- [ ] Checksums e assinatura dos artefactos publicados. Requer decisão e credenciais de assinatura; nenhum artefacto publicado até agora.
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
- **Não executados / indisponíveis (sem sucesso inventado):** `qmllint` e `flatpak-builder` não estão instalados (`command -v` não encontra); a validação YAML com PyYAML falhou localmente com `ModuleNotFoundError: No module named 'yaml'` (o CI instala `python-yaml`), pelo que os dois ficheiros YAML não foram validados por parser nesta máquina; GitHub Actions não é executável localmente; build Flatpak não executado; assinatura de artefactos e revisão de licenças de terceiros exigem decisão/credenciais; XWayland e backends GNOME/Sway/Hyprland exigem ambientes ou POCs não disponíveis. As fases 7 e 8 da roadmap permanecem por concluir.

## Evidência produzida nas Tasks 1–3 da Fase 8 (2026-11-28)

- `cmake --build --preset dev -j 4` — sucesso; `clang-format -i tests/tst_schema_migrations.cpp` e `clang-format --dry-run --Werror` limpos (Task 1).
- `./build/dev/bin/tst_schema_migrations` — `22 passed, 0 failed` (18 slots antigos + 2 novos + `initTestCase`/`cleanupTestCase`), incluindo `upgradesRepresentativeV1DatabaseThroughV6()` e `recoversFromCorruptLayoutRowWithRollback()` (Task 1).
- `ctest --preset dev` — `100% tests passed out of 21` (16,25 s na Task 2; 16,36 s na verificação da Task 3, sem alterações de código). Nenhum alvo CTest novo: os slots foram acrescentados ao alvo existente `schema-migrations`.
- `LC_ALL=C pacman -Qi <pacote>` para 16 pacotes — todos instalados, versões/licenças reais em `docs/DEPENDENCIES.md`; `qtpaths6 --query QT_VERSION` ficou `unverified` (executável ausente), versão de Qt confirmada pelo pacote `qt6-base` (Task 2).
- Task 3: apenas documentação (`docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `README.md`, este checklist); sem código C++/QML, sem rebuild necessário. O remote real `origin https://github.com/NyaPuma/linux-context.git` fundamenta o canal de bugs. Identidade/reverse-DNS/domínio permanecem **bloqueados**; Flatpak/CI/assinatura e compositores não validados permanecem `unverified`.
