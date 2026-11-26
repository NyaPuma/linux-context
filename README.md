# Linux Context

**Gestor de contextos e produtividade para Linux**  
Estado: protótipo técnico inicial — versão `0.1.0`

Linux Context pretende permitir que uma pessoa prepare, guarde e recupere ambientes de trabalho completos: aplicações, projectos, ficheiros, janelas, monitores e automatizações associadas a cada actividade.

> Este repositório é uma base de arranque, não uma aplicação final. A versão incluída já tem uma janela Kirigami, criação/listagem/remoção de contextos e persistência SQLite. Ainda não inicia aplicações nem captura/restaura janelas.

## Objectivos do produto

- Linux como plataforma exclusiva.
- Wayland como prioridade; integração inicial com KDE Plasma 6.
- Contextos locais, exportáveis e importáveis.
- Sem conta, subscrição, telemetria obrigatória ou serviço remoto.
- Arquitectura modular, com integrações específicas por ambiente gráfico.
- Personalização da interface, atalhos, acções e automatizações.
- Não exigir `sudo` nem executar comandos como `root`.

## Stack escolhida

| Área | Tecnologia | Motivo |
|---|---|---|
| Linguagem | C++20 | Integração directa com Qt e KDE Frameworks |
| Interface | Qt 6 Quick / QML | Interface declarativa, animações e personalização extensiva |
| Componentes visuais | KDE Kirigami | Padrões KDE adaptáveis e componentes prontos |
| Integração desktop | KDE Frameworks 6 | D-Bus, configuração, atalhos, ícones e integração KDE |
| Build | CMake 3.25+ + Ninja | Toolchain madura e suportada oficialmente por Qt/KDE |
| Dados | SQLite através de Qt SQL | Persistência local, sem servidor |
| Testes | Qt Test + CTest + Qt Quick Test | Testes C++ e QML integrados no ecossistema Qt |
| IDE | Qt Creator | Ferramentas Qt/C++ e MCP integrado nas versões que o suportam |
| Assistência IA | Qt Documentation MCP | Documentação oficial consultável pelo agente |

A escolha é explicada em `docs/TOOLING_AND_MCP.md` e nas decisões em `docs/decisions/`.

## Estado do protótipo

- [x] Estrutura CMake/ECM/KF6.
- [x] Interface Kirigami inicial.
- [x] Modelo de lista ligado a QML.
- [x] Repositório SQLite.
- [x] Criar, listar e remover contextos.
- [x] Testes unitários da persistência escritos (ainda sem execução validada neste ambiente).
- [ ] Captura de aplicações abertas.
- [ ] Lançamento seguro de aplicações e ficheiros.
- [ ] Captura/restauro de janelas no Plasma Wayland.
- [ ] Disposições por monitor e área de trabalho virtual.
- [ ] Editor de automatizações.
- [ ] Sistema de extensões.
- [ ] Importação/exportação de contextos.

## Compilar no Arch Linux / CachyOS

Instala primeiro apenas as dependências necessárias para compilar a aplicação:

```bash
sudo pacman -S --needed \
  base-devel cmake ninja git extra-cmake-modules \
  qt6-base qt6-declarative qt6-tools \
  kirigami ki18n kcoreaddons kiconthemes qqc2-desktop-style
```

As ferramentas de desenvolvimento adicionais são opcionais e devem ser instaladas separadamente:

```bash
sudo pacman -S --needed clang clang-tools-extra clazy cppcheck gdb
# IDE opcional; a versão nos repositórios pode não incluir o MCP do Qt Creator 21.
sudo pacman -S --needed qtcreator
```

Configura, compila e só executa os testes se a compilação tiver sucesso:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

Executa:

```bash
./build/dev/src/linux-context
```

Instala localmente (opcional):

```bash
cmake --install build/dev --prefix "$HOME/.local"
```

Se `pacman` devolver `404 Not Found`, a base de dados local e os mirrors podem estar dessincronizados. Actualiza primeiro a lista de mirrors e o sistema, seguindo a [FAQ oficial do CachyOS](https://wiki.cachyos.org/cachyos_basic/faq/):

```bash
sudo cachyos-rate-mirrors
sudo pacman -Syu
```

Depois repete a instalação. Evita misturar uma actualização parcial do Arch/CachyOS com a instalação de dependências. Se CMake não encontrar uma dependência, confirma primeiro se o respectivo pacote de desenvolvimento e o plugin QML estão instalados. Não contornes erros removendo dependências do `CMakeLists.txt` sem verificar a causa.

## Estrutura do repositório

```text
.
├── docs/                       # Especificação, arquitectura, plano e decisões
├── src/
│   ├── domain/                 # Entidades independentes da interface
│   ├── infrastructure/         # Persistência e integrações externas
│   ├── presentation/           # Modelos Qt expostos a QML
│   ├── qml/                    # Interface Kirigami
│   └── main.cpp
├── tests/                      # Testes C++ e, futuramente, QML
├── AGENTS.md                   # Regras para agentes de programação
├── CMakeLists.txt
├── CMakePresets.json
├── opencode.jsonc             # MCP oficial da documentação Qt
└── LICENSE
```

## Documentação de trabalho

- `docs/PRODUCT_SPEC.md` — problema, utilizadores, âmbito e critérios de aceitação.
- `docs/ARCHITECTURE.md` — camadas, serviços e integrações de desktop.
- `docs/ROADMAP.md` — sequência recomendada de desenvolvimento.
- `docs/TOOLING_AND_MCP.md` — IDE, compilador, LSP, ferramentas de qualidade e MCP.
- `docs/DEVELOPMENT_SETUP.md` — instalação e fluxo de trabalho.
- `docs/BUILD_FIXES.md` — correcções aos erros identificados no primeiro build.
- `docs/TESTING.md` — testes, depuração e validação visual.
- `docs/CUSTOMIZATION.md` — sistema de personalização e extensões.
- `docs/SECURITY.md` — execução de aplicações, permissões e dados locais.
- `docs/PLATFORM_SUPPORT.md` — Wayland, Plasma e futuras integrações.
- `docs/OPENCODE_START_PROMPT.md` — prompt `/goal` para arrancar a investigação e desenvolvimento com OpenCode.
- `docs/decisions/` — decisões técnicas registadas (ADRs).

## Validação desta entrega

Os ficheiros e configurações foram revistos estaticamente e os ficheiros JSON foram validados. Não foi possível compilar nem executar os testes neste ambiente de criação do ZIP: falta o pacote ECM/KDE e o conjunto de desenvolvimento Qt. A primeira verificação a fazer após instalar as dependências é `cmake --preset dev`.

A revisão 0.1.0 corrigiu a utilização de `signals`/`slots`/`emit` incompatível com `QT_NO_KEYWORDS` (usar `Q_SIGNALS`, `Q_SLOTS` e `Q_EMIT`) e a inclusão explícita de `QQmlContext`. Ver `docs/BUILD_FIXES.md`.

## Princípio de desenvolvimento

Não assumir que Wayland fornece uma API universal para mover, redimensionar ou enumerar janelas de outras aplicações. Cada ambiente/compositor deve ter um adaptador com capacidades explícitas. A aplicação deve continuar utilizável mesmo quando uma capacidade não está disponível.

## Licença

GPL-3.0-or-later. Ver `LICENSE`.

## Nome e identidade

`Linux Context` é um nome de trabalho. Antes de publicar o repositório, verificar colisões de nomes, domínio, identificador reverse-DNS e disponibilidade de marca. O identificador da aplicação incluído é igualmente provisório.
