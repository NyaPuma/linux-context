# Testes e validação

## Camadas de teste

### Unidade C++

Usar Qt Test para entidades, regras de validação, repositórios, serialização e serviços. Cada teste deve ser independente e usar dados temporários.

O teste incluído cobre criação, listagem, validação de nome vazio e remoção de contextos através de uma base SQLite temporária.

### QML

Usar Qt Quick Test para:

- estado vazio;
- abertura/fecho de diálogos;
- validação de formulários;
- apresentação de erros;
- acessibilidade e foco de teclado;
- adaptação a diferentes dimensões.

Evitar colocar regras de negócio complexas em funções JavaScript dentro de QML; testar a camada C++ sempre que possível.

### Integração KDE/Wayland

Executar em sessão real, com diferentes configurações:

- um monitor e dois monitores;
- escalonamento 100%, 125%, 150% e 200%;
- Plasma Wayland em versão suportada;
- aplicações nativas Wayland e aplicações XWayland;
- janelas maximizada, minimizada, fullscreen e diálogo;
- mudança de monitor durante uma sessão;
- desconexão/reconexão de monitor;
- áreas de trabalho virtuais múltiplas.

A automação de janelas deve ser testada com o KWin real. Não aceitar sucesso com base apenas em mocks.

## Critérios para uma alteração visual

- [ ] Tema claro e escuro.
- [ ] Texto longo e traduções maiores.
- [ ] Escala de interface e ecrã pequeno.
- [ ] Navegação completa por teclado.
- [ ] Foco visível e ordem de tabulação coerente.
- [ ] Leitor de ecrã e nomes acessíveis.
- [ ] Estados vazio, carregamento, erro e sucesso.
- [ ] Sem clipping nem sobreposição.
- [ ] Captura de ecrã guardada para comparação quando útil.

## Execução

```bash
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

## Desempenho

Medir antes de optimizar. Usar `perf` para CPU, `heaptrack` para alocações e o profiler do Qt Creator para aplicações Qt/QML. Evitar micro-optmizações sem medição reproduzível.

## Validação da gestão completa (2026-11-26)

### Testes C++ (TDD)

Foram acrescentados testes primeiro em `tests/tst_workspace_list_model.cpp` e
`tests/tst_activation_service.cpp`, antes da implementação:

- papéis `iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder`;
- edição de aparência com rejeição de cor inválida e de nome de ícone com caminho;
- sinais `countChanged` (só quando a conta muda), `errorMessageChanged`,
  `statusMessageChanged` e `showArchivedChanged`;
- pesquisa por descrição e etiquetas, com ignorar de espaços e estado vazio;
- favorito, arquivar/restaurar, duplicar e exportação com mensagem de sucesso;
- pré-visualização com estados `empty`, `ready` e `error`, sem lançar aplicações;
- painel de capacidades com backend falso: `checking`, `supported`, `unavailable`,
  mensagem de erro e lista de capacidades reais; sem backend, nunca `supported`.

**RED** (antes da implementação): `cmake --build --preset dev` falhou com
`no matching function for call to 'WorkspaceListModel::updateWorkspace(...)'` e
`'class ActivationService' has no member named 'refreshBackendStatus'`.

**GREEN** (depois da implementação):

```text
100% tests passed out of 7
Total Test time (real) = 0.94 sec
```

### Sintaxe e formatação

- `cmake --build --preset dev` — OK, incluindo `qmlcachegen` para `Main.qml`.
- `qmllint` — indisponível neste ambiente (`command -v qmllint` não encontra o executável);
  a validação QML foi feita pelo compilador de cache e pela execução real.
- `git clang-format HEAD -- '*.cpp' '*.h'` — aplicado apenas às linhas alteradas.

### Interface em Plasma Wayland real

Sessão nativa `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3. `grim` falha com
`compositor doesn't support the screen capture protocol`; as capturas foram
obtidas com o backend `screenshot2` do MCP `kwin-mcp` (ver `docs/screenshots/`).

- [x] Tema escuro e tema claro (`BreezeLight` com `XDG_CONFIG_HOME` isolado).
- [x] Escala 150 % (`QT_SCALE_FACTOR=1.5`), sem clipping ou sobreposição.
- [x] Texto longo: nome elidido no cartão, descrição e etiquetas com quebra.
- [x] Estados vazio (sem contextos e sem acções), carregamento (sonda do backend),
      erro (cor/ícone inválidos no diálogo; falha do backend) e sucesso (edição guardada,
      capacidades suportadas).
- [x] Navegação por teclado: `Tab` avança de "Pesquisar contextos" para "Arquivados";
      botões com `activeFocusOnTab` e `Accessible.name` verificados na árvore AT-SPI.
- [x] Painel de capacidades mostrou `kwin-wayland` com as cinco capacidades reais
      devolvidas pelo backend — nenhum sucesso simulado.
- [x] Pré-visualização de contexto sem acções mantém "Executar acções" desativado.
- [ ] Leitor de ecrã completo (apenas nomes/estados AT-SPI foram inspeccionados).
- [ ] Monitor múltiplo, escala mista e várias áreas de trabalho — fora do âmbito desta alteração.

## Verificação de Release e análise estática (2026-11-26, Task 13)

Duas correcções foram fechadas nesta fase, com evidência real:

- `src/qml/Main.qml`: os botões «Capturar janelas» e «Repor janelas» chamam apenas
  `captureWorkspaceLayout()` / `restoreWorkspaceLayout()`; deixaram de abrir `activationDialog`,
  para não esconder nem substituir o rótulo acessível `activationService.layoutStatus` da página.
  A activação normal continua a abrir o diálogo de resultados.
- `src/application/automation_engine.cpp`: `saveAutomation()` rejeita agora `target` não vazio em
  acções `delay`, alinhando-se com `WorkspaceSerializer::validateAutomation()` na importação.
  O teste `delayActionRejectsTarget()` em `tests/tst_automation_engine.cpp` verifica a rejeição e
  que `delay||100` continua a guardar: `PASS`, com `Totals: 10 passed, 0 failed` no binário.

`activationService.layoutStatus` persiste até à próxima captura/restauração; a Task 13 removeu o diálogo de resultados de activação obsoleto desses botões, mas o texto de estado em si não é limpo automaticamente, de forma intencional.

Comandos e resultados (exit 0 salvo indicação):

```text
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  100% tests passed out of 11   (Total Test time (real) = 3.80 sec)
cmake --build --preset dev && ctest --preset dev --output-on-failure
  100% tests passed out of 11   (5.12 sec)
clang-tidy -p /tmp/compile-db --quiet --warnings-as-errors=   (sobre find src -name '*.cpp')
  17 ficheiros, 149 avisos, 0 erros; compile DB filtrada com -mno-direct-extern-access removido
clazy-standalone -p /tmp/compile-db                            (mesmos 17 ficheiros)
  34 avisos únicos, 0 erros de compilação; ruído -Wlogical-op (flag GCC-only)
```

`clang-tidy` e `clazy-standalone` analisaram apenas os 17 ficheiros de `src/*.cpp` (o mesmo
âmbito do CI), não `tests/*.cpp`: 149 avisos/0 erros no clang-tidy e 34 avisos únicos/0 erros
de compilação no clazy-standalone. Nenhum aviso novo veio das linhas alteradas nesse âmbito
(`src/*.cpp`); o estado de `tests/*.cpp` quanto a avisos estáticos não foi medido.

```text
appstreamcli validate --no-net ...metainfo.xml     -> «Validação bem sucedida: redundante: 1»
desktop-file-validate ...desktop                    -> sem saída
msgfmt --check --check-header -o /dev/null ...pot  -> 4 avisos de cabeçalho
python3 JSON check (CMakePresets.json)             -> OK
git clang-format --diff HEAD                        -> "clang-format did not modify any files"
```

Limitações verificadas, não presumidas: `qmllint` e `flatpak-builder` não estão instalados
(`command -v` não encontra os executáveis); o wrapper `clazy` 1.17 não aceita `-p`/`--quiet`
(`unsupported option '-p'`), tendo sido usado `clazy-standalone`; o módulo Python `yaml` não está
disponível localmente (`ModuleNotFoundError`), pelo que os ficheiros YAML não foram validados por
parser nesta máquina; GitHub Actions, build Flatpak, assinatura de artefactos e revisão de licenças
de terceiros não foram executados (exigem ambiente, decisão ou credenciais). As fases 7-8 da
roadmap mantêm-se em aberto.
