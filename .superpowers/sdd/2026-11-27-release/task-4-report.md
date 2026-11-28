# Task 4 — Processo de release e QA final (relatório)

- Data: 2026-11-28
- Ramo: `phase8-release`, HEAD de partida `8145dd1`
- Sem dependências novas, sem subagentes, sem sudo, sem chaves/credenciais, sem Flatpak,
  sem Phase 9. Nenhum código C++/QML alterado nesta task.

## Ficheiros alterados

Criados:
- `docs/RELEASE_PROCESS.md` — comandos reproduzíveis de release (dev/release, análise estática,
  validadores, `git tag -s`, `sha256sum`) e secção explícita do que não foi executado e porquê.
- `docs/evidence/phase8-final-qa.log` — extracto real das saídas desta verificação.

Modificados:
- `README.md` — Fase 8 reformulada (preparação concluída; publicação bloqueada), parágrafo de
  QA final e ponteiro para `docs/RELEASE_PROCESS.md`.
- `docs/ROADMAP.md` — Fase 8 reescrita com itens verificados/bloqueados e estado final.
- `docs/TESTING.md` — secção «Fase 8 — conclusão do processo de release» com comandos e saídas reais.
- `docs/RELEASE_CHECKLIST.md` — evidência final da Task 4; CTest 21/21 em dev e release; correcção
  da contradição sobre licenças e do `qmllint`.
- Correcções carry-forward: `docs/DEPENDENCIES.md` (`qt6-tools`), `docs/MIGRATION.md` e
  `docs/RELEASE_NOTES.md` (`0600` best-effort), `docs/SUPPORT_POLICY.md` (`kwin_wayland --version`),
  design (`LicenseRef-Qt-Commercial` no exemplo), relatório da Task 2 (transcrição do `pacman --version`).
- Fora do git (workspace SDD, ignored): este relatório, `task-2-report.md` e `progress.md`.

## Decisões

1. **Publicação não aconteceu**: `0.1.0` continua pré-visualização técnica; o número não foi
   mudado (design da Fase 8). Assinatura, Flatpak, CI remoto, outras distros e revisão jurídica
   formal são registados como bloqueios, nunca como sucesso.
2. **Identidade/domínio permanecem bloqueados**: `org.linuxcontext.LinuxContext` e
   `linuxcontext.org` são provisórios; o processo documenta o `git tag -s` como procedimento
   future, sem o executar.
3. **Evidência**: só itens com comando executado nesta máquina foram marcados `[x]`. Os avisos de
   análise estática são pré-existentes; nenhum erro de código foi introduzido.
4. **`0600` é best-effort**: o código aplica `QFile::setPermissions` e regista
   `Falha ao aplicar 0600: <caminho>` quando falha; a documentação deixou de afirmar garantia absoluta.
5. **Correcção da contradição de licenças**: a revisão das licenças *declaradas* está concluída
   (Task 2); o que falta é a revisão jurídica formal e a redistribuição de dependências.

## Comandos e saídas reais (2026-11-28)

| Comando | Resultado |
|---|---|
| `cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure` | exit 0; **100% tests passed out of 21**; `Total Test time (real) = 16.87 sec` |
| `cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure` | exit 0; **100% tests passed out of 21**; `18.91 sec` |
| `clang-format --dry-run --Werror tests/tst_schema_migrations.cpp` | exit 0 |
| `git clang-format --diff HEAD` / `git diff --check` | `no modified files to format`; exit 0 |
| compile DB filtrada (`build/dev/compile_commands.json`, 126 entradas) | `-mno-direct-extern-access` removido em 126 (flag GCC não aceite pelo clang, como no CI) |
| `clang-tidy -p <db> --quiet --warnings-as-errors= $(find src -name '*.cpp' \| sort)` | 26 ficheiros, todos exit 0; 283 linhas `warning:`; **0 diagnósticos de erro** |
| `clazy-standalone -p <db> $(find src -name '*.cpp' \| sort)` | exit 0; 418 linhas `warning:`; **0 erros** |
| `/usr/lib/qt6/bin/qmllint -E src/qml/*.qml` | exit 0; **0** `Error:`; **774** `Warning:` |
| `appstreamcli validate --no-net ...metainfo.xml` | exit 0; «✔ Validação bem sucedida: redundante: 1» |
| `desktop-file-validate ...desktop` | exit 0, sem saída |
| `msgfmt --check --check-header -o /dev/null po/linux-context.pot` | exit 0; 4 avisos de cabeçalho |
| `node --check .../main.js`, JSON de `CMakePresets.json` | OK |
| `build/dev/bin/plugin_tool --validate examples/plugins/*.json` | exit 0 para os dois manifestos |
| `LC_ALL=C pacman --version`, `kwin_wayland --version` | `Pacman v7.1.0 - libalpm v16.0.1`; `kwin 6.8.3` |

Logs completos locais em `/tmp/opencode/phase8qa/`; extracto versionado em
`docs/evidence/phase8-final-qa.log`. A execução inicial de `clang-tidy` com os 26 ficheiros
numa só invocação foi interrompida por ser excessivamente lenta nesta máquina (2/26 em 10 min);
foi repetida em quatro grupos paralelos para cobrir os mesmos 26 ficheiros.

## Bloqueios (não executados, com razão factual)

- `git tag -s` / assinatura e `sha256sum` de artefactos: sem chave/identidade decidida e sem
  artefactos publicados; o comando está documentado apenas como procedimento de publicação.
- Flatpak: `flatpak-builder` ausente; manifesto é esqueleto e a sandbox não permite controlo de janelas.
- GitHub Actions: só corre no GitHub; validação YAML local falhou por falta do módulo `yaml`.
- Outras distribuições e compositores: apenas Arch/CachyOS + Plasma Wayland disponíveis; as POCs
  de GNOME/Sway/Hyprland da Fase 7 não existem.
- Revisão jurídica formal das licenças e redistribuição de dependências: decisão separada.
- Identidade/reverse-DNS/domínio: provisórios; publicação formal bloqueada.

## Próxima fase

A próxima fase (fora do âmbito desta entrega) é a **Fase 9 / publicação**: confirmar domínio,
marca e colisão de nomes; decidir chave de assinatura; executar POC real por compositor; construir
Flatpak e pacotes nativos; rodar CI remoto e publicar artefactos com tag assinada e `SHA256SUMS`.
Nada disto foi iniciado nesta task.

## Correcções da revisão final (2026-11-28, docs apenas)

| Achado | Alteração | Evidência |
|---|---|---|
| `SUPPORT_POLICY.md:75` — «customiza» truncado | «customização» | leitura de `docs/SUPPORT_POLICY.md` |
| `RELEASE_PROCESS.md:63-65` — comando único de 26 ficheiros exclui a execução real | acrescentada variante reproduzível por ficheiro em 4 grupos paralelos, com repetição isolada dos interrompidos | `docs/evidence/phase8-final-qa.log` (linhas 59-65) |
| `RELEASE_NOTES.md:20` — «se a aplicação falhar» ambíguo | «se `QFile::setPermissions` falhar, regista o aviso e continua», como em `docs/MIGRATION.md` | leitura comparada dos dois documentos |
| `MIGRATION.md:12-18` — fixture v1 sem distinção de versão registada | uma frase: fixture v1 sem linha em `schema_migrations`, prova v1-shaped→v6 e reaplicação da migração 1; retoma com versão registada nos slots v3/v4; sem BD v1 publicada | `tests/tst_schema_migrations.cpp` (`createHandMadeV1Database`, `createV3LayoutDatabase`) |
| `docs/evidence/phase8-final-qa.log` órfão | citado como transcrição em `docs/TESTING.md` e `docs/RELEASE_PROCESS.md`; logs crus em `/tmp/opencode/phase8qa/` não versionados | leitura dos três ficheiros |
| `ROADMAP.md:239` — «presentes e validados» sobrestima os docs | metadados (AppStream/ícone/POT) separados como validados por ferramenta; guias/notas/migração apenas revistos por leitura | `docs/TESTING.md`, secção da Fase 8 |
| `RELEASE_CHECKLIST.md:53` — histórico em presente | «Nessa altura ... permaneciam por concluir» | secção histórica da Task 13 |
| `RELEASE_CHECKLIST.md:5` e `:17` — Task 4 omitida | evidência inclui Tasks 1–4; builds dev/release também repetidos na Task 4 | `docs/evidence/phase8-final-qa.log` |
| `ROADMAP.md:233` — Fase 8 «apenas após POC» contradiz o estado actual | preparação da Fase 8 concluída; publicação depende de POCs | `docs/ROADMAP.md`, estado final da Fase 8 |

Sem código C++/QML alterado. `ctest --preset dev` e `ctest --preset release`: **21/21** em ambos;
`git diff --check` limpo.
