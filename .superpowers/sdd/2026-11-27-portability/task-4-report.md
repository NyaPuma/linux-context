# Relatório — Task 4: documentação e QA final (Fase 7)

- Branch: `phase7-portability`; HEAD de partida `2876ab4`; worktree
  `/home/puma/.local/share/opencode/worktree/c6eb2c/phase7-portability`.
- Estado: concluído. Nenhum factory/wiring em produção, nenhum POC reivindicado, nenhuma Fase 8
  iniciada, nenhuma dependência nova, nenhum compositor instalado.

## Ficheiros alterados

Novos:
- `docs/decisions/ADR-0011-portability.md` — decisão de portabilidade investigatória, fontes IPC
  confirmadas nesta sessão, GNOME `Unsupported`, matriz global vazia, IDs apenas de sessão, quatro
  graus de evidência, dispose dos carry-forwards, próximos passos de POC.
- `docs/evidence/phase7-final-qa.log` — saídas reais redireccionadas dos comandos abaixo.

Modificados:
- `README.md` — 21 alvos CTest; adaptadores de investigação marcados como concluídos e suporte
  validado como pendente; parágrafo de QA da Fase 7 com limites e ADR-0011.
- `docs/ROADMAP.md` — Fase 7 com apenas código/teste marcados como feitos; POC real em aberto;
  recomendação explícita de Fase 8 só após POCs; histórias das fases 6/8 ajustadas para não
  contradizerem o estado actual.
- `docs/ARCHITECTURE.md` — camada Infrastructure com os três adaptadores, `backendVersion()`
  opcional, IDs de sessão, ausência de factory, evidência da Fase 7.
- `docs/PLATFORM_SUPPORT.md` — estados por ambiente com adaptador de investigação, fontes primárias
  e matriz por compositor/versão/capacidade.
- `docs/SECURITY_AUDIT.md` — âmbito e resumo da Fase 7, nova secção com sockets locais validados,
  limites, IDs de sessão e tabela de carry-forwards; conclusão actualizada.
- `docs/TESTING.md` — secção final com configure/build/ctest dev+release, formatação, análise
  estática, validadores, fontes confirmadas e graus de evidência da Fase 7.
- `docs/capability-matrix.md` — aviso de leitura das linhas Fase 7 (`unit-tested` ≠ compositor),
  limitações conhecidas e actualização das quatro linhas de graus de evidência.

## Decisões e dispose dos carry-forwards

1. Adaptadores Sway/i3 e Hyprland continuam somente leitura (`GET_TREE`/`GET_OUTPUTS`/
   `GET_WORKSPACES`/`GET_VERSION`; `j/clients`/`j/monitors`/`j/workspaces`/`j/version`). Nenhum
   `RUN_COMMAND`/`dispatch`, nenhuma captura/restauro `Supported`, nenhuma capacidade global.
2. GNOME é explicitamente `Unsupported` em todas as operações; sem `QtDBus`, sem chamada
   assíncrona e sem extensão inventada. A ausência de D-Bus não foi observada com spy.
3. IDs `container.id`/`address` são de sessão, nunca persistidos; Hyprland usa
   `resourceName == resourceClass` por não haver `instance` no IPC.
4. Sway: `boundedInt()` trunca fracções (aceite/documentado); IDs fora de `[0, 2^53-1]`,
   negativos ou fraccionários são recusados em bloco (`parseWindows()` falha fechada).
5. Hyprland: `countWorkspaces()` fail-closed com erro propagado para `listDisplays()`.
6. Quatro graus de evidência inalterados. Servidor IPC falso é `unit-tested`; nenhuma sessão
   real Sway/Hyprland/GNOME correu; nenhuma captura é reivindicada.
7. `clang-tidy` e build release, ausentes na Task 3, executados nesta Task 4 com 0 erros.

## Comandos e saídas reais

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; configure 0.9s / generate 0.2s; aviso: pacote OPCIONAL
  Qt6QmlCompilerPlusPrivateTools >= 6.12.1 não encontrado
  build dev: ninja: no work to do. (directório já compilado)
  100% tests passed out of 21; Total Test time (real) =  15.34 sec
  (sway-backend 3.93 s; hyprland-backend 4.29 s)
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; configure 0.9s / generate 0.2s; build "ninja: no work to do."
  ctest executado sem recompilação
  100% tests passed out of 21; Total Test time (real) =  15.15 sec
  (sway-backend 4.13 s; hyprland-backend 4.29 s)
git clang-format --diff HEAD -> "no modified files to format"; git diff --check -> exit 0
compile DB filtrada /tmp/opencode/p7qa/compile-db (127 entradas, 127 remoções de -mno-direct-extern-access)
clang-tidy -p <db> --quiet --warnings-as-errors= $(find src -name '*.cpp' | sort)
  26 ficheiros; exit 0; 282 linhas "warning:"; 0 erros
clazy-standalone -p <db> $(find src -name '*.cpp' | sort)
  26 ficheiros; exit 0; 426 linhas "warning:"; 0 erros
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml -> exit 0; 0 "Error:"; 774 "Warning:"
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot -> exit 0; 4 avisos de cabeçalho
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
```

Ferramentas: LLVM/Clang 23.1.5, CMake 4.5.1, Qt 6.12.1. A compile DB original do GCC falha no
clang por `-mno-direct-extern-access`; a filtragem reproduce o procedimento do CI.

Fontes IPC confirmadas **nesta sessão**: `https://i3wm.org/docs/ipc.html` (HTTP 200) e, no
repositório `hyprwm/Hyprland`, `https://raw.githubusercontent.com/hyprwm/Hyprland/main/hyprctl/src/main.cpp`
e `.../main/docs/hyprctl.1.rst`. Confirmam o framing `i3-ipc`, os tipos de mensagem, o socket
`AF_UNIX` do `hyprctl`, o prefixo `j/` e a sintaxe Lua de `dispatch`.

## Limitações

- Nenhuma sessão Sway/Hyprland/GNOME real, nenhum POC, nenhuma captura; os adaptadores são
  `unverified` como compositores e não são seleccionados em produção.
- GNOME sem observação de D-Bus com barramento espião; ausência provada por código/teste.
- Sway trunca fracções em `boundedInt()`; rejeição de IDs é tudo-ou-nada.
- Hyprland não distingue `resourceName` de `resourceClass`; workspaces fail-closed.
- Ambos os builds não recompilaram nesta execução (`ninja: no work to do`); o ctest correu sem
  recompilação.
- Não executados: Flatpak, GitHub Actions, assinatura de artefactos, fuzzing, revisão de
  licenças de terceiros, leitor de ecrã completo, dois monitores físicos, escala mista,
  GTK/XWayland/transitórias (limitações herdadas das fases anteriores).

## Próxima fase recomendada

Fase 8 (lançamento) **apenas após** provas de conceito reais por compositor: sessão Sway com
verificação de `window_properties`/outputs; sessão Hyprland com esquema actual de
`clients`/`monitors` e sintaxe Lua de `dispatch`; sessão GNOME com extensão documentada e
consentimento explícito. Sem isso, a matriz global permanece vazia para não-Plasma.

# Wave final de correcções (revisão de `2876ab4..497caf7`)

Base `497caf7`, branch `phase7-portability`. Nenhuma dependência nova, nenhum wiring em produção,
nenhuma Fase 8, nenhuma alegação de suporte. Os números de QA historicamente cometidos em
`docs/evidence/phase7-final-qa.log` não foram reescritos; as secções anteriores deste relatório e
os documentos que os citavam foram alinhados com esse log. A verificação abaixo é nova e distinta.

## Achado → alteração → evidência

1. **Important — Sway fail-open nos parsers.** `countWorkspaces()` devolvia `void` e ignorava JSON
   inválido/não-array; `listDisplays()` devolvia `Supported` com zero workspaces; `parseDisplays()`
   saltava outputs inválidos; IDs em texto aceitavam qualquer comprimento e IDs ausentes/não
   numéricos eram silenciosamente ignorados. Alteração: `countWorkspaces()` devolve `bool` + erro e
   `listDisplays()` propaga `Failed`; elementos inválidos e nomes de output ilegíveis falham;
   `parseDisplays()` limita a 2000 itens; `idToString()` aceita apenas dígitos decimais ou número
   inteiro em `[0, 2^53-1]`, com limite de 4096 caracteres; qualquer ID ausente/inválido aborta a
   árvore (`tudo-ou-nada`). Evidência: `rejectsInvalidOutputsJson`, `rejectsInvalidWorkspacesJson`
   e `rejectsUnsafeWindowIds` (número > 2^53-1, string de 4097 caracteres, string não-numérica,
   `null` e ID omitido). ADR-0011 §6 e `docs/SECURITY_AUDIT.md` mantêm "JSON e tipos obrigatórios
   verificados" como afirmação verdadeira.
2. **Important — dependência de produção contra ADR-0011.** `src/CMakeLists.txt` compilava
   `sway_backend.*` em `linux-context` e ligava `Qt6::Network`. Alteração: esses fontes e a ligação
   explícita saíram do alvo de produção; os alvos de teste `sway-backend`/`hyprland-backend`
   mantêm fontes e `Qt6::Network`; `find_package(Qt6 ... Network)` permanece no topo. Consequência
   no ADR corrigida para descrever a situação real (Network pode aparecer transitivamente via
   Qt/KF6, mas não é declarado nem usado pelo alvo de produção).
3. **Medium — números de QA contradiziam o log cometido.** `docs/TESTING.md`, `README.md`,
   `docs/ROADMAP.md` e este relatório passam a dizer dev 15,34 s (sway 3,93; hyprland 4,29),
   release 15,15 s (sway 4,13; hyprland 4,29), configure release 0,9 s e **ambos** os builds
   `ninja: no work to do.` — "ctest executado sem recompilação" substitui a afirmação de
   `[34/34] recompilação real`. Evidência: texto integral em `docs/evidence/phase7-final-qa.log`,
   inalterado.
4. **Minor — task-2-report** corrigido de 9 slots/11 `PASS` para **11 slots/13 `PASS`**.
5. **Minor — evidência de formatação:** `clang-format --dry-run --Werror` nos ficheiros alterados
   substitui `git clang-format --diff HEAD` na verificação da wave; a menção antiga permanece apenas
   como registo histórico do log cometido.
6. **Minor — ciclo de vida:** ADR-0011 §6 documenta explicitamente que o chamador mantém o
   adaptador vivo enquanto existirem callbacks, que `failAll()` cancela/notifica pendentes e que
   a destruição do QObject não invoca callbacks. Não foi acrescentado teste de destruição.
7. **Minor — GNOME:** `reportUnsupported()` passou a método de `GnomeBackend` e grava
   `m_lastError`, como `initialize()` já fazia.
8. **Minor — progress.md:** checkbox da Task 4 marcado como concluído após esta wave.

## Comandos e saídas reais desta wave

```text
$ clang-format -i src/infrastructure/sway/sway_backend.cpp \
    src/infrastructure/gnome/gnome_backend.h src/infrastructure/gnome/gnome_backend.cpp \
    tests/tst_sway_backend.cpp
$ clang-format --dry-run --Werror <esses 4 ficheiros>
(exit 0, sem saída)
$ git diff --check
(exit 0, sem saída)

$ cmake --preset dev && cmake --build --preset dev -j 4
-- Configuring done (0.9s); -- Generating done (0.2s)
[1/29] Automatic MOC for target linux-context
...
[5/11] Linking CXX executable bin/linux-context
[7/11] Building CXX object tests/CMakeFiles/tst_sway_backend.dir/__/src/infrastructure/sway/sway_backend.cpp.o
[9/11] Linking CXX executable bin/tst_sway_backend
(exit 0; sem avisos do compilador)

$ ctest --preset dev --output-on-failure
100% tests passed out of 21
Total Test time (real) =  16.15 sec
  sway-backend 4.90 sec; hyprland-backend 4.13 sec

$ cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
-- Configuring done (1.0s); -- Generating done (0.2s)
[5/11] Linking CXX executable bin/linux-context
[9/11] Linking CXX executable bin/tst_sway_backend
100% tests passed out of 21
Total Test time (real) =  15.83 sec
  sway-backend 4.69 sec; hyprland-backend 4.39 sec

$ grep -n 'sway_backend.cpp.o' build/dev/build.ninja
  apenas em tests/CMakeFiles/tst_sway_backend.dir/... (nenhuma entrada em src/CMakeFiles/linux-context.dir)
```

Durante a wave, uma primeira execução de `ctest --preset dev` falhou em
`rejectsUnsafeWindowIds` porque strings não-numéricas ainda eram aceites como ID; a causa foi
corrigida em `idToString()` e as duas execuções finais (dev e release) estão verdes acima. Nenhuma
sessão Sway/Hyprland/GNOME real foi executada; `qmllint`, `clang-tidy`, `clazy-standalone` e
validadores não foram repetidos nesta wave (resultados anteriores permanecem no log cometido).
