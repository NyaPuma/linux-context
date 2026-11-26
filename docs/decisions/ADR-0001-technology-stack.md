# ADR-0001 — Stack tecnológica

- Estado: aceite para o protótipo
- Data: 2026-11-26

## Contexto

O produto é Linux-only e depende de integração profunda com Plasma, KWin, Wayland, D-Bus e APIs KDE. A interface precisa de permitir personalização significativa sem recorrer a uma runtime web.

## Decisão

- C++20 para o código nativo.
- Qt 6 Quick/QML para a interface.
- Kirigami e KDE Frameworks 6 para integração e componentes KDE.
- CMake + ECM + Ninja para build.
- SQLite através de Qt SQL para os dados do utilizador.
- Qt Test, Qt Quick Test e CTest para testes.

## Alternativas consideradas

- Slint: boa opção multiplataforma, mas menos integrada com o ecossistema KDE.
- Tauri/Electron: boas opções para aplicações web-based, mas introduzem runtime web e uma integração nativa adicional.
- GTK4/libadwaita: excelente stack Linux, especialmente GNOME, mas menos alinhada com a primeira integração KDE/KWin.
- Rust com bindings Qt: tecnicamente viável, mas acrescenta uma camada de interoperabilidade sem benefício suficiente para o primeiro MVP.

## Consequências

- Melhor acesso directo às APIs Qt/KDE e ferramentas oficiais.
- QML permite customização visual e componentes reutilizáveis.
- C++ exige disciplina de memória, ownership e análise estática.
- A interface fica mais alinhada com KDE; outros ambientes devem ser testados e podem precisar de adaptações.
