# Task 1 — Atribuição global no matcher

## Alterações

- `src/application/window_matcher.cpp`: o matching deixou de ser sequencial e passou a
  construir um grafo bipartido com **apenas arestas `Exact`/`High`**. Os selectores são
  ordenados por número de arestas (menos primeiro) e depois por índice. Uma pesquisa
  determinística com poda (limite de cardinalidade máxima por caminhos aumentantes),
  memoização e orçamento fixo de 20 000 estados escolhe a atribuição com melhor perfil
  lexicográfico (`Exact` > `High` > ausente). Quando mais de uma atribuição atinge o
  mesmo perfil óptimo, as posições com valores diferentes ficam `ambiguous` e não são
  movidas. A aresta `Exact` de `legacyWindowId` continua a existir. `Weak`/`Probable`
  nunca entram no grafo: continuam a ser devolvidos com a confiança e o motivo originais,
  apenas para selectores sem atribuição forte, usando janelas ainda livres.
- `tests/tst_window_matcher.cpp`: cinco testes adversariais — empate `High` local com
  atribuição global única, três selectores sobrepostos na mesma aplicação, dois óptimos
  distintos (ambiguidade dos selectores envolvidos), `Weak`/`Probable` não promovidos,
  e aresta `Exact` legada preservada.
- `tests/tst_activation_service.cpp`: teste de aceitação em que um empate `High` local
  impedia o restauro; o restauro agora move as duas janelas para os destinos correctos.

O contrato público `WindowMatcher::match(selectors, windows) -> QList<WindowMatch>`
mantém-se: uma entrada por selector, `ruleIndex` na ordem de entrada e os mesmos motivos
(`legacy-window-id`, `identity-triple`, `app-normalized-title`, `role-ordinal`,
`title-key`, `normalized-title`, `ambiguous`, `no-candidate`, `missing-application`).

## TDD

Escrevi os testes primeiro e confirmei a falha antes de implementar: 4 testes do matcher
e 1 de aceitação falhavam com o algoritmo sequencial (o caso de óptimos duplos também
falhava no comportamento esperado de não promoção). Após a implementação, todos passam.

## Verificação

- `cmake --preset dev` / `cmake --build --preset dev`: sucesso, sem avisos novos.
- `ctest --preset dev --output-on-failure`: **14/14 alvos verdes**.
- `clang-format -i` nos três ficheiros alterados e `git clang-format --diff HEAD`: limpo.

## Riscos e limitações

- O orçamento de pesquisa é conservador: se for esgotado, nenhuma aresta forte é
  promovida e os selectores com arestas ficam `ambiguous`. Para grafos densos até 256
  janelas isto pode reduzir o sucesso do restauro, mas nunca move janelas erradas.
- `docs/ROADMAP.md` não foi alterado neste ramo para evitar conflito com as restantes
  tarefas paralelas da fase 3.2.

## Round 1 — MEDIUM: orçamento de pesquisa

**Achado:** o limite de 20 000 estados podia ser atingido em grafos densos moderados,
produzindo `ambiguous` falso para todos os selectores com aresta forte.

**Correção:**
- `kSearchBudget` passou de 20 000 para 5 000 000 estados nessa ronda (250x), com comentário a
  documentar o limite prático e o comportamento conservador em caso de esgotamento. O valor final
  foi depois revisto para 100 000 estados na revisão whole-branch (ADR-0007 §2).
- Poda adicional: as opções de cada selector são agora visitadas por rank
  (`Exact` > `High` > ausente); assim que uma opção com melhor rank produz o melhor
  perfil, as opções com rank inferior nessa posição são descartadas, porque não podem
  igualar o perfil óptimo. Isto reduz drasticamente o número de estados em grafos densos.
- Novo teste `denseGraphWithUniqueOptimumDoesNotBecomeAmbiguous`: 16 selectores /
  16 janelas com ~37% de arestas fortes (4 grupos de `windowRole` + `legacyWindowId`
  único por selector), com óptimo único. Verifica `Exact` na janela própria para todos
  os selectores e nenhum `ambiguous` por esgotamento de orçamento.
- O teste de óptimos duplos continua a verificar a ambiguidade genuína.

**Verificação:** `cmake --build --preset dev` e `ctest --preset dev --output-on-failure`
— 14/14 alvos verdes; `git clang-format --diff HEAD` limpo.

**Limitação remanescente:** acima do limite prático documentado (grafos muito densos
com muitas dezenas de selectores) a pesquisa continua a degradar para `ambiguous`
conservador; não há medição em sessão real para esse escalonamento.

## Round 2 — MEDIUM: custo/memória em grafos simétricos

**Risco:** 5 M estados com um `QSet<QPair<int,int>>` por entrada de memo podiam
consumir memória/tempo arbitrários em grafos totalmente simétricos antes de chegar
ao falhanço seguro.

**Correção mínima:**
- Estado limitado a 100 000 entradas e, sobretudo, trabalho de poda limitado a
  1 000 000 exames de aresta por chamada. `matchingBound()` devolve `-1` quando o
  trabalho é excedido; a pesquisa entra imediatamente no ramo conservador
  (`ambiguous`, nenhuma janela movida). O comentário sobre cobertura foi removido e
  substituído por uma descrição explícita dos limites.
- Os limites são determinísticos e independentes da ordem de iteração dos contentores.
- Novo teste `symmetricHighGraphFailsFastWithoutMovingWindows`: 32 selectores /
  32 janelas com arestas `High` completas e sem `Exact`. Verifica retorno em < 2 s
  (observado ~0,4 s incluindo arranque do Qt), nenhuma janela movida e `ambiguous`
  explícito para todos os selectores.
- O teste denso 16x16 com óptimo único e o teste de óptimos duplos continuam verdes.

**Verificação:** `cmake --build --preset dev` e `ctest --preset dev --output-on-failure`
— 14/14 alvos verdes; `git clang-format --diff HEAD` limpo.

**Limitação remanescente:** não há medição de pico de RSS em sessão real; o limite de
trabalho é a garantia de tempo, e o limite de estados a garantia de memória.
