# Preparação do ambiente de desenvolvimento

## 1. Dependências

Em CachyOS/Arch Linux, instalar primeiro os pacotes obrigatórios descritos no README. IDEs e ferramentas de análise estática são opcionais. É necessário ter os componentes de desenvolvimento Qt e KDE, não apenas as bibliotecas de runtime. Em particular, `kglobalaccel` é obrigatório: `CMakeLists.txt` usa `find_package(KF6 COMPONENTS GlobalAccel)` e a configuração falha sem esse pacote (o CI instala o mesmo pacote).

Se o `pacman` devolver `404 Not Found`, sincroniza os mirrors e faz uma actualização completa antes de repetir a instalação:

```bash
sudo cachyos-rate-mirrors
sudo pacman -Syu
```

Consulta a [FAQ oficial do CachyOS](https://wiki.cachyos.org/cachyos_basic/faq/) para outros erros de mirrors.

Verificar:

```bash
cmake --version
ninja --version
c++ --version
clangd --version
qtpaths6 --query QT_VERSION 2>/dev/null || qmake6 -query QT_VERSION
```

Se `qtpaths6` não existir no PATH, localizar a ferramenta fornecida pelo pacote Qt instalado. O objectivo é confirmar a versão Qt, não depender de um executável específico.

## 2. Primeiro build

A partir da raiz do repositório:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

Executar a aplicação:

```bash
./build/dev/bin/linux-context
```

A base de dados fica na localização de dados de utilizador definida por `QStandardPaths::AppDataLocation`. Para a localizar, consultar a documentação de Qt ou adicionar temporariamente logging no arranque; não codificar um caminho absoluto de utilizador.

## 3. Instalação local

```bash
cmake --install build/dev --prefix "$HOME/.local"
```

Confirmar que `$HOME/.local/bin` está no PATH e que o ficheiro `.desktop` foi instalado na pasta de aplicações do utilizador.

## 4. Qt Creator

1. Abrir `CMakeLists.txt` como projecto.
2. Seleccionar o kit Qt 6 e o compilador C++ correcto.
3. Seleccionar os presets `dev` e `release`.
4. Confirmar que os ficheiros QML são reconhecidos pelo editor.
5. Definir o executável e argumentos de execução apenas se a configuração CMake não o detectar automaticamente.

## 5. OpenCode

Na raiz do projecto, adicionar o MCP oficial Qt:

```bash
opencode mcp add --url https://qt-docs-mcp.qt.io/mcp qt-docs
opencode mcp list
```

O repositório inclui `opencode.jsonc` com o MCP remoto oficial da documentação Qt. É configuração ao nível deste projecto; não substitui a configuração global do utilizador. Se já existir um `opencode.jsonc`, fundir a secção `mcp.servers.qt-docs` em vez de substituir o ficheiro.

## 6. Regras importantes de C++/Qt

A configuração KDE activa `QT_NO_KEYWORDS`. Por isso, não usar as palavras-chave Qt `signals:`, `slots:` ou `emit`. Usar sempre as formas compatíveis com esta definição:

- `Q_SIGNALS:` em vez de `signals:`;
- `Q_SLOTS:` em vez de `slots:`;
- `Q_EMIT` em vez de `emit`.

Incluir explicitamente os cabeçalhos das classes Qt utilizadas. Por exemplo, código que chama `engine.rootContext()->...` deve incluir `<QQmlContext>`; não depender de inclusões transitivas.

## 7. Loop de desenvolvimento

Para cada alteração:

```bash
cmake --build --preset dev
ctest --preset dev
```

Antes de abrir um pull request:

```bash
clang-format -i <ficheiros-cpp-alterados>
clang-tidy -p build/dev <ficheiros-cpp-alterados>
qmllint <ficheiros-qml-alterados>
```

Os nomes e parâmetros exactos das ferramentas QML podem variar ligeiramente com a versão Qt instalada. Consultar `--help` e a documentação Qt da versão usada.

## 8. Diagnóstico de problemas

- CMake não encontra ECM: confirmar `extra-cmake-modules`.
- CMake não encontra Kirigami: confirmar `kirigami` e o pacote de desenvolvimento correspondente.
- QML não encontra `org.kde.kirigami`: confirmar instalação do plugin QML Kirigami e `ecm_find_qmlmodule`.
- Qt SQL não encontra QSQLITE: confirmar que o plugin SQLite do Qt está instalado.
- Janela sem ícone no Wayland: verificar a instalação do `.desktop` e o identificador reverse-DNS.
- Erros de composição/escala: testar dentro da sessão real Plasma Wayland, não apenas em ambiente offscreen.
