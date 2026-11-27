# Task 7 — Relatório final: documentação e verificação da Fase 3.1

- Data: 2026-11-27
- Branch: `phase3-window-identity`, HEAD inicial `34dfcda` (`fix: propagate monitor identity and
  report real restore failures`)
- Âmbito: **apenas documentação, capturas e verificação**. Nenhum código C++/QML foi alterado nesta
  task; não foi iniciada a Fase 4 (editor visual) nem adicionado qualquer backend GNOME/Sway/Hyprland.

## Ficheiros alterados / acrescentados

| Ficheiro | Alteração |
|---|---|
| `docs/decisions/ADR-0006-window-identity.md` | **Novo.** Decisões: atributos + scoring, normalização/ordinal, restauro tudo-ou-nada, protocolo v2, monitor por serial/nome, migração 4/esquema 2, alternativas rejeitadas, limitações e verificação. |
| `README.md` | Estado do protótipo actualizado (protocolo v2, esquema 2, migração 4, restauro fiável), 14 alvos CTest, validação de 2026-11-27 e limitações explícitas. |
| `docs/ROADMAP.md` | Fase 3.1 Tasks 1-7 marcadas como concluídas com evidência; Fase 4 marcada explicitamente como **não iniciada** (selectores/`userRuleId` preparados, sem editor/regras). Mantidos por fazer: GTK/Qt/XWayland/transitórias e topologia/escala. |
| `docs/ARCHITECTURE.md` | Selector, matcher, tracker e canais `PushResult`/`PushState` nas camadas; migração 4/esquema 2 na persistência; secção 8 actualizada (camadas implementadas, sem lógica em QML). |
| `docs/capability-matrix.md` | Protocolo v2, campos novos de `WindowInfo`/`WindowTarget`, eventos de ciclo de vida, limites reais (3 s por pedido, 20 s de espera, tudo-ou-nada), `IdentifyDisplays` com honestidade multi-monitor e limitação da segunda instância. |
| `docs/PLATFORM_SUPPORT.md` | `org.linuxcontext.kwin.v2`, identidade persistente e limitações concretas (D-Bus exclusivo, multi-monitor/GTK/XWayland por validar). |
| `docs/SECURITY_AUDIT.md` | Data/âmbito actualizados; validação de selectores no esquema 2; separação `PushState` vs `PushResult`; novas secções 3.1 (matching/confiança) e 3.2 (acompanhamento de arranque); riscos residuosos e conclusão revistos. |
| `docs/TESTING.md` | 14 casos de aceitação mapeados para testes concretos, resultados reais de dev/release/estática/validadores, evidência visual e lista de não verificado. |
| `docs/screenshots/README.md` | Três capturas `p3-*` descritas, incluindo o estado «Backend indisponível» da segunda instância; nota corrigida sobre `qmllint`/`qmlcachegen`. |
| `docs/screenshots/p3-dark-main.png`, `p3-light-preferences.png`, `p3-light-150-scale.png` | Capturas já recolhidas na sessão real, agora versionadas e referenciadas. |

## Comandos executados e resultados reais

```text
cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure
  Configure OK (5,2 s); ninja: no work to do; 14/14 testes PASS; 2,56 s.
  Novos alvos: window-identity, window-matcher, window-startup-tracker (window-protocol já existia).

cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  Configure OK (3,5 s); build completo 136/136 passos; 14/14 testes PASS; 4,46 s.

git clang-format --diff HEAD
  "no modified files to format" (sem alterações C++ pendentes; commits já formatados).

clang-tidy -p /tmp/opencode/compile-db --quiet --warnings-as-errors=   (find src -name '*.cpp')
  Compile DB de 92 entradas filtrada para remover -mno-direct-extern-access, como no CI.
  19 ficheiros analisados; exit 0; 154 avisos; 0 erros.
  Avisos novos dos ficheiros da Fase 3.1: window_matcher.cpp:79 complexidade cognitiva 30;
  window_startup_tracker.cpp:88 e :94 performance-unnecessary-value-param. Sem erros.

clazy-standalone -p /tmp/opencode/compile-db   (mesmos 19 ficheiros)
  Primeira execução com --quiet falhou (opção não suportada, exit 123); repetida sem --quiet:
  exit 0, 0 erros. 239 linhas de aviso, 9 mensagens distintas (range-loop-detach,
  qgetenv, empty-qstringliteral, detaching-temporary, etc.) e ruído -Wlogical-op do GCC.

qmllint 6.12.1: /usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 erros de sintaxe; 468 avisos (466 unqualified access de propriedades injectadas
  por QQmlContext, 1 missing-property, 1 Quick.layout-positioning).
qmlcachegen: /usr/lib/qt6/qmlcachegen (via Qt6 QmlTools no CMake)
  Cache gerada para Main/Preferences/LaunchEditor/AutomationEditor/Plugins em dev e release;
  build sem erros. Nota: nenhum dos dois executáveis está no PATH; a documentação antiga dizia
  incorrectamente que qmllint não estava instalado — corrigida.

appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  "Validação bem sucedida: redundante: 1" (exit 0).
desktop-file-validate org.linuxcontext.LinuxContext.desktop  -> sem saída (exit 0).
msgfmt --check --check-header -o /dev/null po/linux-context.pot -> exit 0, 4 avisos de cabeçalho.
python3 -c 'import json; json.load(open("CMakePresets.json"))' -> OK.
```

Não executados nesta task (ambiente/decisão/credenciais): Flatpak/`flatpak-builder`, GitHub Actions,
assinatura de artefactos, revisão formal de licenças de terceiros e validação de YAML por parser
Python (`yaml` indisponível localmente). Nada disto é apresentado como sucesso.

## Sessão Plasma Wayland real

- `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3.
- Com nenhuma instância a correr, `build/dev/bin/linux-context` registou `org.linuxcontext.Agent`
  no barramento de sessão (confirmado por `org.freedesktop.DBus.ListNames`) e o script v2 está
  instalado em `$XDG_DATA_HOME/kwin/scripts/linux-context/contents/code/main.js`, com
  `const PROTOCOL = "org.linuxcontext.kwin.v2"` e `const VERSION = 2`. Processo terminado no fim.
- `grim` falha nesta sessão (`compositor doesn't support the screen capture protocol`); as
  capturas foram obtidas com `screenshot2` do MCP `kwin-mcp` e têm cobertura completa.

### Capturas

| Ficheiro | Evidência |
|---|---|
| `p3-dark-main.png` | Tema escuro; «Capacidades do compositor: Backend kwin-wayland pronto»; contexto com nome longo elidido e botões de acções/captura/reposição. |
| `p3-light-preferences.png` | Tema `Light` seleccionado em Preferências e aplicado sem sobreposição; densidade `Comfortable`, apresentação `List`. Tema reposto para `System` depois. |
| `p3-light-150-scale.png` | `QT_SCALE_FACTOR=1.5`, layout legível e sem clipping; barra «Backend indisponível» porque era uma **segunda instância simultânea** e o nome D-Bus do agente é exclusivo. Limitação conhecida — não é prova de restauro. |

## Limitações que não devem ser lidas como sucesso

1. **Multi-monitor não verificado.** `outputName`/`outputSerial` são transportados, persistidos e
   testados por unidade, mas não houve sessão com dois ecrãs, escala mista ou mudança de topologia.
2. **GTK, XWayland, janelas transitórias e estados maximizado/minimizado/fullscreen não exercitados**
   em sessão real; o matcher exclude transitórias/não normais por segurança.
3. **Restauro real com aplicação relançada no compositor não repetido.** Os 14 casos de aceitação
   passam com backend falso e compositor simulado; a sessão real cobre o estado do backend e a UI.
4. **Segunda instância simultânea**: D-Bus reporta «Backend indisponível». Documentada como
   limitação, não corrigida nesta fase.
5. **Avisos estáticos permanecem** (clang-tidy 154, clazy 239 linhas, qmllint 468 avisos de
   contexto); 0 erros em todas as ferramentas. Não foi feita limpeza não relacionada.
6. **Fase 4 não iniciada**: sem editor visual, perfis, regras de utilizador com lógica ou
   mapeamento para áreas de trabalho; `userRuleId` é apenas reservado.

## Próxima fase recomendada

Fase 4 — layouts e regras, começando pelo menor passo que fecha uma limitação real: validar o
restauro com **dois ecrãs** e escala mista em sessão Plasma Wayland, usando o par
`output.name`/`serialNumber` já transportado; só depois decidir o editor visual e as regras de
utilizador (`userRuleId`). Em paralelo, manter a Fase 7 (GTK/XWayland/transitórias) como
investigação separada e não anunciar suporte sem prova de conceito. Antes de publicação, tratar
autenticação/limite do agente D-Bus, a exclusividade da segunda instância e permissões `0600` da
base de dados.

---

# Wave final de correções — revisão de `fbc3f3c` (2026-11-27)

Âmbito: todos os achados da revisão final da branch mais três notas documentais da Task 7.
Sem subagentes, sem dependências novas, sem Fase 4. C++20/Qt6, `QT_NO_KEYWORDS` inalterado.
Commits de código: `dbd428d` (script KWin + harness) e `d14cfc9` (C++/testes/ADR);
o commit seguinte deste wave contém apenas documentação e este relatório.

## 1. IMPORTANTE — `applyTargets` podia mover janelas e devolver falha

**Achado:** `src/infrastructure/kwin/script/contents/code/main.js:187-214` resolvia e aplicava
cada alvo no mesmo loop; se o segundo alvo desaparecia, o primeiro era movido apesar de
`status: failed`.

**Alteração:** `applyTargets` passa a fazer uma primeira passagem só de validação
(`resolveScreen`, `findWindow`, `moveable`/`resizeable`), acumula
`unavailableMonitors`/`missingWindows`/`immutableWindows` e regressa **antes** de qualquer
mutação. A segunda passagem só corre quando tudo é válido. `handle()` inclui as listas de
janelas também no ramo `unavailable`, para não perder detalhe.

**Cobertura:** `tests/js/kwin-restore-atomicity.cjs` — harness Node com `vm` e `workspace`,
`callDBus`, `QTimer` e `print` simulados; 5 cenários (janela ausente, janela imutável, monitor
ausente, sucesso, retry com janela tardia). Não é alvo CTest (dev/release continuam 14/14).

```text
node --check src/infrastructure/kwin/script/contents/code/main.js
  exit 0
node tests/js/kwin-restore-atomicity.cjs
  kwin restore atomicity: 5/5 cenários PASS (main.js: .../src/infrastructure/kwin/script/contents/code/main.js)
# Verificação de que o teste apanha a regressão: main.js reposto à versão pré-correcção
  AssertionError: janela presente não pode ser movida  111 !== 0  (exit 1)
```

## 2. MINOR — nome de teste inexistente em `docs/TESTING.md`

**Achado:** linha 186 citava `tst_activation_service.cpp::cancel`.

**Alteração:** passa a citar `cancelStopsSequence` e
`cancelWhileWaitingClearsReasonAndProgress`, que são os slots reais.

**Cobertura:** verificação directa dos nomes no executável:

```text
./build/dev/bin/tst_activation_service -functions | grep -i cancel
  relaysTimeoutAndCancel()
  cancelStopsSequence()
  cancelWhileWaitingClearsReasonAndProgress()
  reentrantRestoreDoesNotReportPreviousCancellation()
```

Não existe um slot `cancel()` — o nome antigo em `docs/TESTING.md` não correspondia a nada.

## 3. MINOR — fixtures de monitor com `status: ok`

**Achado:** `tst_window_protocol.cpp` e `tst_activation_service.cpp` sintetizavam
`status: Supported` com `unavailableMonitors`, enquanto o script envia `unavailable`; o comentário
«resposta real do script» exagerava.

**Alteração:** ambos os fixtures passam a `CapabilityStatus::Unavailable` e afirmam que o JSON
resultante contém `"status": "unavailable"`. A lógica de `toBackendResult` já devolvia
`Unavailable`; a verificação passou a ser fiel ao fio.

**Cobertura:**

```text
./build/dev/bin/tst_window_protocol unavailableMonitorIsNeverSuccess
  PASS : WindowProtocolTest::unavailableMonitorIsNeverSuccess()    Totals: 3 passed, 0 failed
./build/dev/bin/tst_activation_service missingMonitorIsReportedExplicitly
  PASS : ActivationServiceTest::missingMonitorIsReportedExplicitly()  Totals: 3 passed, 0 failed
```

## 4. MINOR — de-dup de monitores só verificava `first()`

**Achado:** `window_protocol.cpp:444` suprimia o detalhe de todos os monitores em falta quando
o primeiro já aparecia na mensagem.

**Alteração:** `toBackendResult` percorre `unavailableMonitors` inteiro e só acrescenta ao
detalhe os nomes/seriais ainda ausentes da mensagem; um único `detail` reúne todos os restantes.

**Cobertura:** novo slot `allUnavailableMonitorsAreReported` (dois monitores; segundo caso com o
primeiro já nomeado na mensagem).

```text
./build/dev/bin/tst_window_protocol allUnavailableMonitorsAreReported
  PASS : WindowProtocolTest::allUnavailableMonitorsAreReported()   Totals: 3 passed, 0 failed
# Pré-correcção (window_protocol.cpp reposto à versão anterior):
  FAIL! 'backend.message.contains(QStringLiteral("HDMI-2"))' returned FALSE. (serial-1 desligado)
```

## 5. MINOR — restauro reentrante reportava cancelamento espúrio

**Achado:** `activation_service.cpp:577-608` ligava o novo `finished` antes de `start()`;
`start()` cancela o tracker anterior, pelo que `finished(false, "cancelado")` caía no novo
manipulador e a interface dizia «Falha ao repor janelas: restauro cancelado».

**Alteração:** `stopRestoreTracking(false)` desliga primeiro todos os sinais do tracker e só
depois chama `cancel()`, sem manipulador. `cancelActivation()` mantém o caminho com
`reportCancellation=true`, em que o cancelamento é entregue ao manipulador antigo (comportamento
existente preservado).

**Cobertura:** novo slot `reentrantRestoreDoesNotReportPreviousCancellation` — primeiro pedido
em espera com progresso, segundo pedido, exige ausência de «cancelado»/«Falha ao repor», exige
dois `listWindows`, e só então completa com sucesso.

```text
./build/dev/bin/tst_activation_service reentrantRestoreDoesNotReportPreviousCancellation
  PASS : ActivationServiceTest::reentrantRestoreDoesNotReportPreviousCancellation()  Totals: 3 passed, 0 failed
# Pré-correcção (activation_service.cpp reposto à versão anterior):
  FAIL! '!layoutStatus().contains("cancelado")' returned FALSE. (Falha ao repor janelas: restauro cancelado)
```

`cancelStopsSequence` e `cancelWhileWaitingClearsReasonAndProgress` continuam PASS na suite
completa (ver secção de verificação final).

## 6. MINOR (cobertura load-bearing) — teste de ordinal vacuo

**Achado:** `tst_window_matcher.cpp:163-185` usava o mesmo título nas duas janelas, que já
dava `High` por `app-normalized-title` antes de chegar ao ramo do ordinal.

**Alteração/cobertura:** `ordinalNeverPromotesToHigh` passa a usar títulos distintos e
`windowRole` partilhado, verificando explicitamente `Probable`/`role-ordinal` para os ordinais 0
e 1 e `no-candidate` quando o ordinal falta. Novo teste de aceitação
`weakAndProbableMatchesDoNotMoveWindows` (backend falso) com um candidato `Probable`
(função+ordinal) e outro `Weak` (título sem aplicação): exige falha, nenhuma chamada a
`restoreLayout` e progresso limpo.

```text
./build/dev/bin/tst_window_matcher ordinalNeverPromotesToHigh
  PASS : WindowMatcherTest::ordinalNeverPromotesToHigh()   Totals: 3 passed, 0 failed
./build/dev/bin/tst_activation_service weakAndProbableMatchesDoNotMoveWindows
  PASS : ActivationServiceTest::weakAndProbableMatchesDoNotMoveWindows()  Totals: 3 passed, 0 failed
```

## 7. MINOR — conversão JSON de selector duplicada

**Achado:** cópias idênticas em `workspace_serializer.cpp:365-399` e
`workspace_repository.cpp:50-84`.

**Alteração:** novo `src/domain/window_selector_json.h` com `WindowSelectorJson::toJson/fromJson`
(`inline`, sem novo `.cpp`, sem nova dependência); ambos os call sites usam o helper. Os campos
e defaults são os mesmos — nenhuma alteração de formato, portanto sem risco de perda de dados.

**Cobertura:** as suites que escrevem/leem os dois formatos continuam verdes:

```text
ctest --preset dev -R "workspace-serializer|workspace-repository|workspace-list-model|activation-service"
  100% tests passed out of 4 — Total Test time (real) = 0.84 sec
```

## 8. MINOR — uma disposição corrompida aborta a migração 4

**Achado:** `database.cpp:22-49,245-249` devolve falha na primeira linha inválida e a
transacção faz rollback de todas.

**Decisão documentada, sem alteração de semântica:** comentário no loop da migração e
registo em `docs/decisions/ADR-0006-window-identity.md` §5 — falhar é preferível a descartar
linhas com selectors parcialmente recuperáveis; recuperação por linha exigiria nova decisão.

**Cobertura:** `ctest --preset dev -R "schema-migrations"` →
`100% tests passed out of 1` (a suite `schema-migrations` contém
`migration4RollsBackOnFailure` e `migratesLegacyLayoutToV4WithoutDataLoss`).

## 9. MINOR — `resolveOutputIndex` sem chamador de produção

**Achado:** `window_protocol.cpp:465-483` parecia resolver ecrãs no C++.

**Alteração:** comentários no `.h` e no `.cpp` esclarecem que o backend apenas transporta
`outputName`/`outputSerial`; quem resolve em produção é `resolveScreen` no `main.js`. A função
fica apenas como verificação da regra nos testes.

**Cobertura:** `./build/dev/bin/tst_window_protocol outputResolutionPrefersIdentityThenIndex`
→ `PASS`, `Totals: 3 passed, 0 failed`.

## 10-12. Notas documentais da Task 7

- `README.md:38`: «11 alvos CTest» → «14 alvos CTest».
- `README.md` estado do protótipo: a frase «sessão real» ficava a cobrir identificadores
  persistentes e recusa de movimentos ambíguos; agora diz explicitamente que esses pontos
  foram validados com backend falso e que não houve relançamento real de aplicações.
- `docs/screenshots/README.md:23`: as `dark-*`/`light-*` são recortes de janela; as `p3-*`
  são capturas completas de 1920x1080 (confirmado por `file docs/screenshots/*.png`). Nenhuma
  é prova de restauro.

**Cobertura:** verificação textual e `ctest --preset dev/release` (secção abaixo).

## Verificação final (após todos os códigos alterados)

```text
clang-format -i <ficheiros C++ alterados>
clang-format --dry-run --Werror <ficheiros C++ alterados>
  clang-format OK

cmake --build --preset dev
  [65/65] Linking CXX executable bin/linux-context  (sem erros)
ctest --preset dev
  100% tests passed out of 14 — Total Test time (real) = 2.51 sec

cmake --build --preset release
  [65/65] Linking CXX executable bin/linux-context  (sem erros)
ctest --preset release
  100% tests passed out of 14 — Total Test time (real) = 7.24 sec

node tests/js/kwin-restore-atomicity.cjs
  5/5 cenários PASS
```

Não executados neste wave: nova sessão Wayland com dois monitores, relançamento real de
aplicações, `clang-tidy`/`clazy` completos (o relatório da Task 7 regista 0 erros e os avisos
conhecidos; este wave não os repetiu) e Fase 4. Nenhuma alegação nova de validação em sessão
real é feita.
