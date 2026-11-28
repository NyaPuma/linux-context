# Task 3 — Adaptador GNOME e matriz de compatibilidade

## Entrega

- `src/infrastructure/gnome/gnome_backend.h/.cpp`: `GnomeBackend final : WindowManagerBackend`.
  - `backendId()` = `gnome-unsupported`; `capabilities()` vazio.
  - `backendVersion()` não é sobrescrita — herda o valor por omissão, vazio (nenhuma sondagem).
  - `initialize()` e todas as listagens/captura/restauro devolvem `Unsupported` de forma
    síncrona, com mensagem: não existe API documentada sem extensão do Shell e nenhuma prova
    de conceito (POC) foi realizada. `initialize()` expõe a mesma explicação em `lastError()`.
  - Nenhum cabeçalho, registo ou chamada D-Bus: o adaptador não tem dependência de `QtDBus`
    e nunca inicia operação assíncrona.
  - Não há factory nem wiring em `main.cpp`; o adaptador é compilado no alvo de teste, como
    os adaptadores de investigação Hyprland (Task 2). Nenhuma fábrica foi necessária nos testes.
- `tests/tst_desktop_environment.cpp`: novo slot `gnomeBackendIsExplicitlyUnsupported()`
  (id, versão vazia, capacidades vazias, `Unsupported` + mensagem nos cinco pontos de entrada,
  callbacks invocados de imediato e sem resultados). Reforço de comentário no teste
  `unprovenCompositorsHaveNoCapabilities()`, que já percorria **todos** os valores de
  `Compositor`, incluindo Sway e Hyprland, e continua a exigir conjunto vazio.
- `tests/CMakeLists.txt`: fontes GNOME ligadas ao alvo existente `tst_desktop_environment`.
  Nenhum novo alvo CTest: o total mantém-se em **21** — 20 testes C++ registados em
  `tests/CMakeLists.txt` + `appstreamtest`, registado pelo ECM no `CMakeLists.txt` raiz.
- `src/infrastructure/compositor_backends.cpp`: comentário a explicitar que os adaptadores
  de investigação não activam capacidades; comportamento inalterado (já devolvia `{}` para
  todos os não-Plasma).
- `docs/capability-matrix.md`: nova secção «Matriz Fase 7 — compositor / versão / capacidade»
  com linhas por compositor/versão observada/capacidade, grau de evidência e próximo passo
  de POC. KWin = `actual compositor verification` (com limites existentes); Sway/Hyprland =
  protocolo `unit-tested` contra IPC falso, compositor real `unverified`; GNOME = `unverified`
  e `Unsupported`. A secção usa os quatro graus definidos no próprio ficheiro e em ADR-0007
  (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) e
  esclarece que nenhuma linha nova usa `simulated backend`.

## Verificação

- Falha confirmada antes da implementação: ao adicionar as fontes GNOME ao alvo de teste sem
  o cabeçalho, `cmake --build --preset dev` falhou em `tests/CMakeLists.txt:305`
  (`Cannot find source file: ../src/infrastructure/gnome/gnome_backend.cpp`).
- `clang-format -i` nos quatro ficheiros C++ alterados; `git diff --check` limpo.
- `cmake --build --preset dev -j 4`: limpo, sem avisos.
- `ctest --preset dev`: **21/21 aprovados** em 15,51 s (20 testes C++ + `appstreamtest` =
  21 alvos CTest); `desktop-environment` aprovado e
  `gnomeBackendIsExplicitlyUnsupported()` com 3 `PASS` (init, slot, cleanup).
- Nenhuma alteração a `main.cpp`, fábrica, KWin, QML, dependências ou roadmap.

## Grau de evidência e limitações

- `unit-tested`: contrato do backend GNOME e matriz vazia. **Não** executado em sessão GNOME
  real (compositor ausente nesta máquina) — `unverified` na matriz.
- A ausência de D-Bus é garantida pelo código (sem `QtDBus`, sem chamadas assíncronas) e pelo
  teste que exige callbacks síncronos; não foi observada com um barramento D-Bus espião.
- `clang-tidy` não foi executado: o clang local rejeita `-mno-direct-extern-access` do
  compile DB gerado pelo GCC (limitação já registada no relatório da Task 2).
- O adaptador não é compilado no executável `linux-context` (segundo o padrão do adaptador
  Hyprland); a documentação/QA final (Task 4) decide se deve ser incluído como código de
  investigação no binário.
