# Prompt de arranque para OpenCode

Usa este texto como primeiro `/goal` depois de abrir o repositório.

```text
Assume o papel de engenheiro principal responsável por Linux Context, uma aplicação open-source de produtividade exclusivamente para Linux.

Antes de implementar funcionalidades:
1. Lê AGENTS.md, README.md e todos os documentos em docs/ relevantes para a tarefa.
2. Inspecciona a estrutura e o código existente. Não assumes que uma funcionalidade descrita na roadmap já está implementada.
3. Verifica as versões instaladas de Qt, Kirigami, KDE Frameworks, CMake e Qt Creator.
4. Confirma que o MCP qt-docs está ligado e utiliza-o para confirmar APIs Qt/QML. Para KWin e KDE Frameworks, usa a documentação oficial KDE.
5. Executa a configuração CMake, build e testes. Regista exactamente os bloqueios encontrados; não os contornes removendo dependências ou reduzindo a qualidade.

Objectivo inicial:
Concluir a Fase 0 e preparar uma implementação vertical da Fase 1, sem antecipar trabalho de fases posteriores.

Fase 0 — investigação técnica:
- Investiga as APIs actuais do KWin 6 em Plasma Wayland para enumerar janelas, ler geometria, identificar monitor/desktop e mover/redimensionar janelas.
- Cria uma prova de conceito mínima de KWin Script, separada do processo principal, que possa ser instalada ao nível do utilizador.
- Investiga uma comunicação D-Bus segura e versionada entre a aplicação e o script.
- Testa janelas Qt, GTK e XWayland; regista limites, comportamentos inconsistentes e APIs indisponíveis.
- Não declares suporte para GNOME, Sway ou Hyprland sem uma prova de conceito real.
- Produz uma matriz de capacidades e uma recomendação fundamentada para o contrato WindowManagerBackend.

Fase 1 — gestão de contextos:
- Revê o modelo Workspace e a persistência SQLite incluídos.
- Implementa edição, duplicação, favoritos, etiquetas e pesquisa apenas depois de propor o modelo de dados e as migrações.
- Define um formato JSON versionado para importação/exportação, valida todos os campos e implementa importação transaccional.
- Acrescenta testes de unidade, migração, serialização, validação e falhas de persistência.
- Mantém o QML dedicado à apresentação; lógica de negócio e persistência ficam em C++.

Requisitos transversais:
- C++20, Qt 6, QML, Kirigami, KDE Frameworks 6, CMake e Ninja.
- Interface personalizável, acessível, responsiva e adaptada a tema claro/escuro.
- Nenhuma dependência obrigatória de cloud, conta ou telemetria.
- Não exigir root, sudo ou serviços privilegiados.
- Nunca construir comandos `sh -c` com entradas do utilizador; usar QProcess com executável e argumentos separados.
- Operações lentas não podem bloquear a thread da interface.
- Wayland não tem API universal de gestão de janelas. Cada backend declara capacidades e resultados reais; não simular sucesso.
- Não criar plugins até os contratos internos estabilizarem.

Qualidade e validação:
- Antes de alterar código, apresenta um plano técnico curto e riscos.
- Implementa por incrementos pequenos e verificáveis.
- Executa cmake --build --preset dev e ctest --preset dev após cada incremento relevante.
- Usa clang-format, clang-tidy, clazy e qmllint quando disponíveis.
- Valida a interface numa sessão KDE Plasma Wayland real. Para alterações visuais, verifica estados vazio/erro/sucesso, teclado, acessibilidade, escala e temas claro/escuro.
- Não declares a tarefa concluída se só compilar. Verifica runtime, logs e testes.
- Actualiza docs/ROADMAP.md, docs/ARCHITECTURE.md e os ADRs quando a decisão o justificar.
- Não alteres fases futuras só para marcar trabalho como concluído.

No fim, entrega um relatório com: decisões, ficheiros alterados, testes executados e resultados, limitações observadas, riscos restantes e próximo incremento recomendado.
```

## Modo de utilização

1. Abre o repositório em OpenCode.
2. Confirma `/mcps` e a ligação `qt-docs`.
3. Cola o prompt acima como `/goal`.
4. Revê o plano proposto antes de permitir uma alteração de arquitectura ou uma integração que afecte o compositor.
5. Mantém cada fase numa branch própria ou num conjunto de commits pequeno e fácil de rever.
