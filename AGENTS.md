# Instruções para agentes de programação

## Missão

Desenvolver Linux Context como uma aplicação de produtividade Linux-first, local, fiável e extensível. A qualidade funcional e a integração correcta com o ambiente gráfico têm prioridade sobre a quantidade de funcionalidades.

## Antes de alterar código

1. Ler `README.md`, `docs/PRODUCT_SPEC.md`, `docs/ARCHITECTURE.md` e o ADR relevante.
2. Identificar a camada correcta para a alteração. Não colocar lógica de negócio dentro de QML.
3. Consultar a documentação oficial Qt através do MCP `qt-docs` quando a tarefa envolver APIs Qt/QML.
4. Para KDE Frameworks e KWin, consultar a documentação oficial KDE ligada em `docs/REFERENCES.md`.
5. Confirmar versões e APIs efectivamente instaladas. Não presumir que exemplos para Qt 5 ou Plasma 5 continuam válidos.

## Regras técnicas

- C++20; Qt 6; QML; Kirigami; KDE Frameworks 6.
- Usar CMake e Ninja. Manter as dependências explícitas.
- Manter QML dedicado à apresentação e interacções visuais. Regras de negócio, persistência e integração com o sistema pertencem ao C++ ou a adaptadores próprios.
- Não introduzir dependências para resolver problemas que Qt/KDE já resolvem.
- Não criar abstrações genéricas sem pelo menos um caso de uso concreto.
- Não bloquear a thread da interface com I/O, processos ou chamadas D-Bus demoradas.
- Usar sinais/slots, tarefas assíncronas ou workers de forma adequada.
- Todas as operações persistentes devem ter tratamento de erro e testes.
- Preservar compatibilidade do formato de exportação através de versões explícitas de esquema.
- Não executar comandos construindo strings para `sh -c`. Usar processos com executável e argumentos separados.
- Nunca exigir `sudo`, privilégios de root ou alterações globais ao sistema para as funções normais.
- Não assumir que Wayland permite controlar janelas arbitrárias. Usar adaptadores específicos e capacidades detectáveis.
- Nunca fingir que uma função está implementada: manter os estados da roadmap actualizados.

## Qualidade obrigatória

Antes de considerar uma tarefa concluída:

1. Compilar com `cmake --build --preset dev`.
2. Executar `ctest --preset dev`.
3. Executar `clang-format` nos ficheiros C++ alterados.
4. Executar `clang-tidy`/`clazy` quando aplicável.
5. Validar QML com `qmllint` e testar a interface numa sessão KDE Plasma Wayland real.
6. Verificar os logs e erros de runtime; não aceitar apenas uma compilação bem-sucedida.
7. Actualizar a documentação e a roadmap.

Para alterações de interface, validar estados vazios, carregamento, erro, conteúdo longo, escalonamento, teclado, acessibilidade e temas claro/escuro. Guardar capturas de ecrã em artefactos de CI ou na descrição do pull request quando a infra-estrutura o permitir.

## Segurança

- Tratar nomes de aplicações, caminhos, ficheiros importados e configurações como dados não fiáveis.
- Pedir confirmação antes de executar acções destrutivas ou comandos definidos pelo utilizador.
- Separar permissões por capacidade. Não conceder acesso geral ao sistema a plugins.
- Não adicionar telemetria, serviços externos ou sincronização remota sem uma decisão explícita documentada.

## Processo de trabalho

- Uma alteração por objectivo; evitar refactorizações não relacionadas.
- Criar ou actualizar testes antes de alterar contratos relevantes.
- Registar decisões arquitecturais em `docs/decisions/`.
- Actualizar `docs/ROADMAP.md` apenas com trabalho realmente concluído.
- Se uma API do compositor não estiver disponível, documentar a limitação e oferecer um comportamento alternativo seguro.
