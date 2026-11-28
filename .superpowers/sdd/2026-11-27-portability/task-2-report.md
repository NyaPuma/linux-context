# Task 2 — Adaptador Hyprland (somente leitura)

## Entrega

- `src/infrastructure/hyprland/hyprland_backend.h/.cpp`: `HyprlandBackend final : QObject, WindowManagerBackend`.
- `tests/tst_hyprland_backend.cpp`: 11 slots de teste com `QLocalServer`/`QLocalSocket` falso; alvo `hyprland-backend` em `tests/CMakeLists.txt` (o QtTest reporta 13 `PASS` incluindo `initTestCase`/`cleanupTestCase`).
- Nenhuma alteração a `main.cpp`, fábrica, KWin, UI, dependências ou roadmap de suporte.

## Protocolo implementado

Fonte verificada: `hyprctl/src/main.cpp` oficial (Hyprland). Socket `AF_UNIX`/`SOCK_STREAM` em
`$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock`, com fallback
`/run/user/<uid>/hypr`; um comando por ligação, enviado como texto cru com prefixo de opções;
resposta lida até o servidor fechar (`EOF`); resposta que começa por `error:` é falha.

Comandos: `j/version`, `j/clients`, `j/monitors`, `j/workspaces`. Um pedido de cada vez
(fila + `m_current`), com timeout de 1500 ms e um `QLocalSocket` novo por pedido; a ligação é
fechada após cada resposta.

## Mapeamento e validação

- `initialize()` exige `major`/`minor` inteiros finitos e limitados (patch opcional); usa `tag`
  como versão legível ou compõe `major.minor.patch`. Versão ilegível, `error:`, timeout ou JSON
  inválido => `Unavailable` e nenhuma enumeração. `backendVersion()` devolve a versão observada
  (vazia antes da sondagem).
- `listWindows()` (`j/clients`): `address` como ID de sessão (nunca persistido), `class` em
  `resourceClass`/`appId`, `title`, `workspace.id` em `desktop`, `monitor` em `screen`,
  `monitorName` em `outputName`, `at`/`size` em `geometry`. `desktopFileName` e `outputSerial`
  ficam vazios.
- `listDisplays()` (`j/monitors` + `j/workspaces`): nome, largura/altura, escala limitada,
  `desktopCount` por correspondência do nome do monitor nas workspaces. `serialNumber` fica
  vazio (sem prova de identidade de hardware).
- `captureLayout()`/`restoreLayout()` => `Unsupported` com mensagem explícita e janelas lidas de
  `j/clients` como diagnóstico; nenhum `dispatch` é enviado.
- Capacidades do backend: `EnumerateWindows` e `IdentifyDisplays` apenas após versão válida;
  `CompositorBackends::capabilities()` continua sem anunciar capacidades para Hyprland.
- Limites: resposta até 4 MiB, texto até 4096 caracteres, até 2000 itens, inteiros e números de
  versão limitados; qualquer campo obrigatório ausente/tipo errado falha fechada.

## Verificação

- Falha confirmada antes da implementação: configure/build com o teste novo e sem o cabeçalho
  falhou em `tests/CMakeLists.txt:525` (`Cannot find source file`).
- `cmake --preset dev && cmake --build --preset dev -j 4`: limpo, sem avisos do compilador.
- `ctest --preset dev`: **21/21** aprovados em 15,09 s (inclui `hyprland-backend` com 11 slots, 13 `PASS` com `initTestCase`/`cleanupTestCase`).
- `clang-format -i` nos três ficheiros C++; `git diff --check` limpo.
- `clang-tidy -p build/dev` não concluiu: o clang local rejeita `-mno-direct-extern-access` do
  compile DB gerado pelo GCC (erro de frontend, não do código). Avisos restantes são os mesmos
  padrões do backend Sway já aceite (`QObject` com filho, trailing commas).

## Grau de evidência e limitações

- Protocolo/framing: `unit-tested` contra servidor falso; **não** executado num compositor
  Hyprland real (não instalado nesta máquina). Nenhuma captura ou afirmação de suporte real.
- Sem factory, wiring, movimentação de janelas, persistência de IDs ou shell. `serialNumber`
  vazio e nenhuma capacidade global anunciada até prova de conceito futura.

## Fix round 1

Achados da revisão (1 Medium, 4 Low) corrigidos:

1. **Medium — `resourceName`:** `parseWindows()` passa a preencher `resourceClass` e
   `resourceName` a partir de `class` (Hyprland não expõe `instance` como o Sway).
   `mapsWindowsFromClients` afirma ambos para as duas janelas.
2. **Low — limite de tamanho:** `rejectsOversizedPayload` envia 4 MiB + 1 byte (acima de
   `kMaxPayloadBytes`) e afirma `lastError()` com `demasiado grande`, exercitando o ramo
   exacto do limite em vez de um payload válido de 2 MiB.
3. **Low — `countWorkspaces()` fail-closed:** passa a devolver `bool` e a preencher `error`
   para JSON inválido, tipo não-array, array acima de 2000 itens e elemento não-objecto;
   `listDisplays()` propaga `Failed`. Novo slot `rejectsInvalidWorkspaces` cobre o JSON
   inválido e o array com 2001 workspaces (dentro do limite de bytes).
4. **Low — falha de ligação:** o handler de `errorOccurred` considera também pedidos em
   espera (`m_queue`), pelo que `ConnectionRefusedError`/`ServerNotFoundError` antes de
   `connected()` devolvem de imediato `Hyprland IPC: <errorString>` em vez de esperar o
   timeout com mensagem enganadora. Novo slot `surfacesConnectionFailures` remove o
   socket do servidor falso e afirma que o erro não é `tempo limite`.
5. **Low — contagem incorrecta:** a secção inicial passa a distinguir 11 slots de teste das
   13 linhas `PASS` do QtTest (que incluem `initTestCase`/`cleanupTestCase`). Nenhum outro
   documento repetia o número errado.

Verificação do fix: `clang-format -i` nos ficheiros C++ alterados, `git diff --check` limpo,
`cmake --build --preset dev -j 4` sem avisos e `ctest --preset dev` **21/21** aprovados
em 15,58 s; `hyprland-backend` tem agora 11 slots (13 `PASS` incluindo init/cleanup).
O grau de evidência mantém-se: servidor IPC falso, sem sessão Hyprland real.
