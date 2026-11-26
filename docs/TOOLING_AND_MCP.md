# Ferramentas de desenvolvimento e MCP

A selecção é orientada pela maturidade do ecossistema Qt/KDE e pela qualidade das ferramentas de C++/QML, não pela experiência prévia do programador.

## 1. Stack principal

### Qt 6 + QML + Kirigami

- Qt Quick/QML para interface declarativa e personalização visual.
- Qt Quick Controls para controlos, diálogos e acessibilidade.
- Kirigami para navegação, páginas, padrões adaptáveis e integração KDE.
- Qt SQL/SQLite para armazenamento local.
- Qt D-Bus para comunicação com serviços do desktop.

Não usar Qt Widgets como tecnologia principal da interface. É excelente para aplicações desktop clássicas, mas Qt Quick/QML oferece uma base mais adequada a uma interface moderna, dinâmica e configurável. Widgets continuam disponíveis se um componente clássico justificar a utilização.

### C++20

Escolha inicial para o core. A integração Qt/KDE é directa, sem camada de binding. Rust pode ser reavaliado para componentes isolados no futuro, caso exista uma necessidade concreta.

A 26-11-2026, o Qt Bridge for Rust estava em Technology Preview. O CXX-Qt é uma opção mantida para interoperabilidade C++/Rust, mas introduz uma camada adicional. Para esta aplicação KDE-first, o caminho mais previsível é C++/Qt nativo.

### Build e dependências

- CMake 3.25 ou superior: sistema de build e integração Qt/KDE.
- Ninja: execução rápida do build.
- ECM (Extra CMake Modules): macros e convenções de construção KDE.
- CMake Presets: configurações reproduzíveis de Debug e Release.

## 2. IDE recomendada: Qt Creator

É a primeira escolha para este projecto porque entende projectos CMake, C++, Qt e QML e disponibiliza depuração e profiling especializados. O Qt Creator 21 foi lançado a 23-11-2026 e passou a disponibilizar integração MCP activada por defeito, com autenticação Bearer por defeito.

Confirmar a versão instalada com `qtcreator --version`. Em Arch, a versão do repositório estável pode ainda estar atrasada relativamente à release 21; nesse caso, usar o IDE disponível sem MCP ou obter a versão Linux 21 através dos canais oficiais da Qt. Não misturar pacotes de testing com o sistema estável sem avaliar a compatibilidade.

Activar/verificar o MCP integrado quando a versão instalada o suportar (Qt Creator 21 ou posterior):

1. Abrir Preferences → AI → Qt Creator MCP Server.
2. Activar o servidor.
3. Manter o endereço de escuta em `127.0.0.1`/localhost.
4. Activar autenticação por token.
5. Expor apenas os grupos de ferramentas necessários: project/build, C++ navigation, diagnostics e debugging.
6. Activar as ferramentas de UI apenas quando forem necessárias para testar o próprio Qt Creator.

**Limite importante:** as ferramentas UI do Qt Creator MCP destinam-se a conduzir a interface do Qt Creator. Não são, por si só, uma solução universal de testes end-to-end da aplicação Linux Context.

Se a versão da distribuição ainda não disponibilizar Qt Creator 21 ou a extensão MCP, usar o IDE normalmente e manter o Qt Documentation MCP activo. Não é necessário bloquear o desenvolvimento por causa do MCP do IDE.

## 3. MCP oficial da documentação Qt

Este é o MCP prioritário. A Qt Company disponibiliza um serviço remoto com pesquisa e leitura estruturadas da documentação oficial Qt, incluindo referências de API e guias.

Para o OpenCode:

```bash
opencode mcp add --url https://qt-docs-mcp.qt.io/mcp qt-docs
opencode mcp list
```

Depois, abrir o OpenCode no repositório e confirmar que `qt-docs` aparece como ligado. O comando oficial configura o endpoint remoto; não é necessário inventar um servidor local.

Usar este MCP para:

- consultar APIs Qt 6 e assinaturas exactas;
- encontrar exemplos oficiais de Qt Quick/QML;
- confirmar propriedades, sinais, slots e comportamento de componentes;
- consultar Qt Test, Qt Quick Test, Qt DBus e Qt SQL;
- evitar exemplos antigos de Qt 5.

O MCP oficial é focado em Qt. Para APIs KDE/KWin, continuar a consultar as fontes oficiais KDE indicadas em `REFERENCES.md`.

## 4. Skills oficiais Qt para agentes

Consultar o repositório da equipa Qt:

`https://github.com/TheQtCompanyRnD/agent-skills`

Skills particularmente úteis:

- `qt-cpp-docs` e `qt-cpp-review`;
- `qt-qml` e `qt-qml-docs`;
- `qt-qml-review`;
- `qt-qml-test` e `qt-qml-test-run`;
- `qt-qml-profiler`;
- `qt-ui-design`;
- `qt-cmake-project`.

Verificar a compatibilidade das skills com a versão do agente antes de as instalar. Não copiar cegamente regras destinadas a outro IDE/agente.

## 5. LSP, análise e formatação

| Ferramenta | Utilização |
|---|---|
| `clangd` | LSP para C++: navegação, referências, diagnósticos e refactoring |
| `qmlls` | Language Server para QML, quando disponibilizado pelo pacote Qt instalado |
| `qmllint` | Diagnósticos estáticos QML |
| `qmlformat` | Formatação consistente de QML |
| `clang-format` | Formatação C++ |
| `clang-tidy` | Análise estática C++ |
| `clazy` | Analisador estático especializado em Qt |
| `cppcheck` | Análise estática complementar |
| `gdb` | Depuração nativa |
| `heaptrack` | Análise de alocações e memória |
| `perf` | Profiling de CPU e sistema |

Não executar todos os analisadores em cada tecla. Usar clangd durante o desenvolvimento, clang-format antes de commits e análises mais pesadas em CI ou antes de releases.

## 6. Testes

- Qt Test para unidades C++ e integração de serviços.
- Qt Quick Test para componentes e lógica QML.
- CTest como agregador e interface de execução dos testes.
- Testes de integração numa sessão KDE Plasma Wayland real para as operações KWin.
- Registos e capturas de ecrã para validação de regressões visuais.

Não usar Playwright como ferramenta central para QML desktop: é excelente para aplicações web, mas não conduz directamente uma janela Qt Quick nativa.

## 7. MCPs adicionais

Manter a lista curta. Recomendações:

- Qt Documentation MCP: obrigatório/recomendado para APIs Qt.
- Qt Creator MCP: recomendado se a versão instalada suportar a funcionalidade.
- GitHub MCP: útil para issues, pull requests, releases e revisão do repositório.
- Context7: manter como ferramenta genérica para dependências externas; não duplicar pesquisas Qt quando o MCP oficial as cobre.

Um MCP aumenta a quantidade de ferramentas/contexto disponível ao modelo. Activar apenas o que é necessário para a tarefa actual.

## 8. Instalação no Arch/CachyOS

Separar dependências obrigatórias de ferramentas opcionais evita que a indisponibilidade temporária de um pacote de IDE bloqueie a instalação da toolchain necessária para compilar.

Dependências de build:

```bash
sudo pacman -S --needed \
  base-devel cmake ninja git extra-cmake-modules \
  qt6-base qt6-declarative qt6-tools \
  kirigami ki18n kcoreaddons kiconthemes qqc2-desktop-style
```

Ferramentas adicionais:

```bash
sudo pacman -S --needed clang clang-tools-extra clazy cppcheck gdb
sudo pacman -S --needed qtcreator
```

No registo de instalação usado para esta revisão, o repositório CachyOS tentou instalar Qt Creator 20.0.2, enquanto a integração MCP descrita acima exige Qt Creator 21 ou posterior. Não assumir que instalar `qtcreator` através do repositório disponibiliza o MCP. Confirmar sempre com `qtcreator --version`.

Se `pacman` devolver `404 Not Found`, executar `sudo cachyos-rate-mirrors` e `sudo pacman -Syu`, conforme a [FAQ oficial do CachyOS](https://wiki.cachyos.org/cachyos_basic/faq/).

Confirmar os nomes e versões dos pacotes nos repositórios da distribuição antes de instalar. `heaptrack` e `perf` podem ser instalados separadamente quando forem necessários.
