# Relatório — Task 1: backend Sway/i3 IPC somente leitura

- Branch: `phase7-portability` (BASE `e331b39`).
- Estado: concluído. Sem factory, wiring em `main.cpp`, movimento de janelas ou POC reivindicada.

## Alterações

- `src/domain/ports/window_manager_backend.h`: `backendVersion()` virtual opcional (default vazio);
  nenhuma assinatura existente alterada.
- `src/infrastructure/sway/sway_backend.h/.cpp`: `SwayBackend` com `QLocalSocket` assíncrono,
  fila de um pedido de cada vez, timeout de 1,5 s, limites rígidos (payload ≤ 4 MiB, 5000 nós,
  profundidade 32) e validação do caminho `$SWAYSOCK` (absoluto, sem `..`).
  - `initialize()` lê `GET_VERSION=7`; JSON ilegível => `Unavailable`, sem enumeração.
  - `listWindows()` usa `GET_TREE=4` e mapeia `container.id` (somente sessão), `window_properties`,
    `rect`, workspace e output.
  - `listDisplays()` usa `GET_OUTPUTS=3` e `GET_WORKSPACES=1`; `desktopCount` por output.
  - `captureLayout()` e `restoreLayout()` devolvem `Unsupported` com diagnóstico de janelas
    observadas (via `GET_TREE`); nenhum `RUN_COMMAND`.
  - Capacidades do backend: `EnumerateWindows` e `IdentifyDisplays`; a matriz global continua vazia.
- `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`: módulo `Network` do Qt6 e
  novo alvo de teste (o backend compila também no binário da aplicação, sem ser usado).
- `tests/tst_sway_backend.cpp`: servidor `QLocalServer` falso com framing i3 documentado; 11 casos
  (versão/capacidades, janelas, outputs/workspaces, JSON inválido na versão e na árvore, versão
  fora do intervalo, ID inseguro, timeout, versão indisponível, Unsupported em captura/restauro,
  payload excessivo).

## Verificação executada

- TDD: teste falhou antes da implementação (compilação sem `SwayBackend`).
- `clang-format -i` nos quatro ficheiros C++ alterados; `git diff --check` limpo.
- `cmake --preset dev` + `cmake --build --preset dev`: 181 alvos compilados.
- `ctest --preset dev`: **20/20** (inclui `sway-backend`).
- `cmake --preset release` + `cmake --build --preset release` + `ctest --preset release`: **20/20**.
- Bug encontrado e corrigido durante os testes: `failAll()` reencaminhava pedidos falhados para a
  fila (troca de contentores em vez de esvaziamento), causando repetição infinita/segfault; e
  `closeSocket()` permitia reentrada síncrona via sinais do `QLocalSocket`.

## Riscos / não verificado

- Nenhuma sessão Sway real existe nesta máquina: apenas o protocolo contra servidor falso foi
  validado; o backend permanece `unverified` na matriz.
- IDs `container.id` acima de 2^53-1, negativos ou fraccionários são recusados com `Failed`; o
  arredondamento do `QJsonValue` é assim explícito, não silencioso.
- Não executado clang-tidy/clazy nem teste em sessão gráfica (backend não tem UI e não está ligado).

## Fix round 1 (revisão)

- MEDIUM: `DisplayInfo::serialNumber` deixou de ser preenchido com `serial` do `GET_OUTPUTS`;
  a identidade canónica é `outputName`. Teste actualizado para exigir serial vazio nas duas saídas.
- LOW: `initialize()` exige `major`/`minor`/`patch` inteiros finitos em 0..1000; valores como
  `1e30`, `1.5` ou `1001` devolvem `Unavailable` com `lastError` preenchido. Novo teste
  `rejectsInsaneVersionNumbers`.
- LOW: `idToString()` rejeita IDs fora de `[0, 2^53-1]` ou não inteiros, sinalizando falha explícita
  em `parseWindows()` (`Failed` com mensagem) em vez de perder precisão. Novo teste
  `rejectsUnsafeWindowIds`.
- LOW: contagem de casos corrigida de 10 para 11; não havia outra referência ao número no repo
  (`docs/TESTING.md` e `docs/capability-matrix.md` falam de `global-shortcuts`, não deste backend).
- Verificação: testes novos falharam antes do fix (3 falhas); após o fix, `tst_sway_backend` 11/11
  casos; `ctest --preset dev` e `ctest --preset release` 20/20; `clang-format` e `git diff --check`.
