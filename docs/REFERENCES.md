# Referências técnicas

Fontes oficiais ou primárias consultadas em 26-11-2026. Confirmar versões e disponibilidade antes de tomar decisões dependentes de uma release específica.

## Qt

- Qt 6.12 documentation: https://doc.qt.io/qt-6/
- Qt Quick: https://doc.qt.io/qt-6/qtquick-index.html
- Qt UI technologies (Quick vs Widgets): https://doc.qt.io/qt-6/topics-ui.html
- Qt CMake manual: https://doc.qt.io/qt-6/cmake-manual.html
- Qt testing and debugging: https://doc.qt.io/qt-6/testing-and-debugging.html
- Qt Quick Test: https://doc.qt.io/qt-6/qtquicktest-index.html
- Official Qt Documentation MCP announcement: https://www.qt.io/blog/introducing-the-mcp-tool-for-qt-documentation
- Qt Documentation MCP setup: https://doc-snapshots.qt.io/agentictools/mcp/setup-manual/
- Qt Documentation MCP tool reference: https://doc-snapshots.qt.io/agentictools/mcp/tool-reference/
- Qt Creator MCP server: https://doc.qt.io/qtcreator/creator-how-to-mcp-server.html
- Qt Creator 21 release announcement (23-11-2026): https://www.qt.io/blog/qt-creator-21-released
- Qt official agent skills: https://github.com/TheQtCompanyRnD/agent-skills

## KDE

- Kirigami C++ setup: https://develop.kde.org/docs/getting-started/kirigami/setup-cpp/
- KDE Frameworks API reference: https://api.kde.org/
- KWin scripting tutorial: https://develop.kde.org/docs/plasma/kwin/
- KWin scripting API: https://develop.kde.org/docs/plasma/kwin/api/
- KDE Rust/Kirigami overview (for future comparison, not the chosen stack): https://develop.kde.org/docs/getting-started/rust/

## OpenCode

- MCP server configuration: https://opencode.ai/docs/mcp-servers/

## Ferramentas Linux / Arch

- Arch Qt 6 package group: https://archlinux.org/groups/x86_64/qt6/
- Arch Qt Creator: https://archlinux.org/packages/extra/x86_64/qtcreator/

## Decisões com incerteza

- A disponibilidade do Qt Creator MCP depende da versão do Qt Creator instalada. A documentação consultada descreve a série 21; não assumir que todos os pacotes estáveis das distribuições já a incluem.
- O Qt Documentation MCP dá acesso à documentação Qt, não à documentação completa das APIs KDE/KWin.
- Wayland não tem uma interface universal para gestão de janelas. O suporte deve ser validado compositor a compositor.
