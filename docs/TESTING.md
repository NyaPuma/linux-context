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
