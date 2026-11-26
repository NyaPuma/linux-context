# Especificação do produto

## 1. Visão

Linux Context é um gestor de contextos de trabalho para Linux. Um contexto descreve como o utilizador pretende organizar o computador para uma actividade: aplicações, projectos, ficheiros, URLs, terminais, disposição de janelas, monitores, áreas de trabalho virtuais e automatizações.

A aplicação não deve substituir o gestor de janelas nem o ambiente de trabalho. Deve coordenar capacidades que já existem e acrescentar uma camada coerente de perfis reutilizáveis.

## 2. Problema

Os utilizadores podem ter de reconstruir manualmente o mesmo ambiente de trabalho sempre que mudam de tarefa. As soluções existentes tendem a resolver apenas uma parte: lançar aplicações, guardar disposições de janelas ou gerir áreas de trabalho. O produto deve juntar estes elementos sem prometer capacidades que o compositor não oferece.

## 3. Utilizadores prioritários

- Programadores com vários projectos activos.
- Pessoas que alternam entre trabalho, estudo, comunicação e tarefas pessoais.
- Utilizadores com vários monitores.
- Utilizadores avançados que pretendem automatizar rotinas sem escrever scripts.

## 4. Casos de utilização principais

1. Criar um contexto chamado «Desenvolvimento».
2. Associar-lhe aplicações, projectos, pastas e URLs.
3. Guardar um layout de janelas e monitores.
4. Activar o contexto e executar o conjunto de acções configuradas.
5. Reabrir o contexto mais tarde e recuperar tanto quanto o ambiente gráfico permitir.
6. Exportar o contexto para partilhar ou usar noutra máquina Linux.
7. Automatizar uma rotina através de um trigger e de uma sequência de acções.

## 5. Âmbito do MVP

O MVP só deve ser considerado concluído quando:

- O utilizador consegue criar, editar, duplicar, arquivar e remover contextos.
- Os dados persistem localmente e sobrevivem a reinícios.
- É possível associar aplicações através de identificadores `.desktop`, caminhos e argumentos estruturados.
- É possível associar pastas, ficheiros e URLs.
- A aplicação apresenta claramente quais as capacidades de janela suportadas no compositor actual.
- É possível guardar e repor um layout de janelas no KDE Plasma Wayland, com limites e resultados comunicados ao utilizador.
- O utilizador pode exportar/importar contextos com validação e versão de esquema.
- Há testes automatizados para persistência, validação, importação/exportação e serviços centrais.

## 6. Não objectivos iniciais

- Substituir KWin, GNOME Shell ou outro compositor.
- Ser um gestor de janelas completo.
- Controlar aplicações de terceiros através de injecção de código.
- Automatizar indiscriminadamente qualquer interface gráfica.
- Sincronizar dados com uma cloud.
- Exigir serviços privilegiados ou daemon root.
- Suportar todos os compositores na primeira versão.

## 7. Princípios de UX

- Uma acção principal clara: activar um contexto.
- Mostrar antecipadamente o que vai ser iniciado, fechado ou alterado.
- Distinguir acções concluídas, ignoradas e falhadas.
- Explicar limitações do compositor sem mensagens técnicas indecifráveis.
- Suportar teclado, leitores de ecrã, escalonamento e temas claro/escuro.
- Permitir personalizar atalhos, cores, ícones, etiquetas, disposição e comportamento.
- Não esconder funcionalidades essenciais atrás de subscrições ou contas.

## 8. Métricas de qualidade

- Tempo de arranque e consumo de memória medidos em hardware real.
- Percentagem de acções de activação bem-sucedidas por backend.
- Nenhuma perda de dados em falhas normais ou encerramentos inesperados.
- Importações inválidas rejeitadas sem modificar os dados existentes.
- Zero comandos shell construídos a partir de texto não validado.
- Interface sem bloqueios durante operações demoradas.
