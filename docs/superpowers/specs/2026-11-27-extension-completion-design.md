# Design — Fase 6: atalhos globais, acções rápidas e ferramentas de plugins

- Data: 2026-11-28
- Estado: aceite (utilizador delegou decisões; "continua para a fase 6")
- Relacionado: ROADMAP Fase 6, ADR-0001, ADR-0006, ADR-0007, ADR-0009

## Intenção

Completar os itens em falta da Fase 6: atalhos globais configuráveis, acções rápidas/menus
contextuais e ferramentas de desenvolvimento/exemplos para a API de plugins. Manter a fronteira
de segurança: manifestos são dados, nunca código executado.

## Objectivos

- Registar/alterar/remover atalhos globais por contexto com `KF6::GlobalAccel`, sem conflitos silenciosos.
- Oferecer menu contextual com acções rápidas já existentes (activar, capturar, repor, favorito, arquivar, duplicar, remover).
- Fornecer CLI de validação/geração de manifestos exemplos e documentação para autores.
- Sem telemetria, root, rede, plugin executado ou nova dependência.

## Não objectivos

- Carregamento/execução de plugins nativos (decisão de segurança mantida; ADR-0001/SECURITY_AUDIT).
- Fase 7 (outros compositores), reformulação da interface.

## Abordagens

| Opção | Decisão |
|---|---|
| `KGlobalAccel` (KF6) | **Escolhida** — API KDE documentada, persistência pelo utilizador, sem daemon próprio |
| Biblioteca externa de hotkeys | Rejeitada — nova dependência e comportamento Wayland inconsistente |
| Atalho apenas dentro da app | Já existe; não cobre o requisito "global" |
| Plugin tool em Python | Rejeitada — duplicaria validação; CLI C++ reutiliza `PluginManifest::parse` |

## Decisões

### 1. Atalhos globais

`GlobalShortcutManager` (Application) possui um `QAction` por contexto, com objectName estável
`linux-context-workspace-<uuid>`. Usa `KGlobalAccel::self()->setShortcut(action, {sequence})`,
`shortcut(action)` para leitura e `removeAllShortcuts(action)` para remoção. Antes de gravar,
`isShortcutAvailable()` verifica conflito com atalhos já registados pela app; conflito externo é
reportado pelo próprio KGlobalAccel (`GlobalShortcutLoading::NoAutoload` quando necessário).
Nenhum atalho global é atribuído por omissão. A Acta signal `activated` liga à activação do
contexto correspondente via `ActivationService`, sem diálogo no meio da activação.

Testes usam objectName único por teste e limpam os atalhos no destructor; quando o barramento
não permite registo global, o testo verifica apenas a lógica de gestão e marca a limitação.

Decisões do builder-check:
- Q1 — o atalho global **não** activa directamente: o manager emite `globalActivationRequested(workspaceId)` e o QML encaminha pelo mesmo diálogo de pré-visualização/confirmação da activação normal, respeitando `confirmBeforeActivate`.
- Q2 — configuração in-app por contexto numa secção de Preferências; `sync(workspaceIds)` regista acções para todos os contextos não arquivados e chama `removeAllShortcuts()` para os removidos (chamado no arranque e após criar/remover).
- Q3 — `KGlobalAccel::isGlobalShortcutAvailable(sequence, component)` é a fonte de verdade; duplicados internos e conflitos externos são recusados com mensagem, nunca "roubados"; dois contextos não partilham sequência.
- Q4 — `--template <id> <name>` valida ID/name, escreve JSON na saída padrão com `version=0.1.0`, `author=$USER` (ou `desconhecido`), `license=MIT`, `apiVersion=1`, `capabilities=["workspace.read"]`; ID inválido ou argumentos em falta => exit 1.

### 2. Acções rápidas

Menu contextual na delegação da lista de contextos com as acções já existentes no modelo/serviço.
QML apenas apresenta e chama invokables; nenhuma regra de negócio nova. Ordem estável, nomes
acessíveis, `activeFocusOnTab`, temas Kirigami. Nenhuma acção destrutiva sem a confirmação já
existente.

### 3. Plugins

- `tools/plugin-tool.cpp`: CLI com `--validate <manifest.json>` (usa `PluginManifest::parse`, imprime erros legíveis, exit 0/1) e `--template <id> <name>` (gera manifesto inicial). Nenhuma execução de código de plugin.
- `examples/plugins/*.json`: dois manifests válidos (somente leitura e automação) para autores copiarem; documentados como exemplos declarativos.
- `PluginRegistry` continua a descobrir/validar/confiar/activar metadados; a CLI reutiliza exactamente o mesmo analisador, evitando divergência.
- API versionada permanece `apiVersion: 1`; mudanças futuras exigem nova versão.

## Segurança

- Atalhos globais só são registados por acção explícita do utilizador; nunca por omissão.
- Nenhum plugin executa código; confiança continua ligada ao ID com aviso na UI; exemplos são dados.
- Sem root, rede, shell ou escrita fora do perfil do utilizador.

## Verificação

Testes C++ para o manager (registo/leitura/remoção/conflito), QML validado e exercitado em
Plasma Wayland com capturas, CLI testada com manifesto válido/inválido, dev/release 17+ alvos,
clang-format/tidy/clazy/qmllint/validadores. Documentar o que não pôde ser verificado no
compositor (ex.: conflito real com outro aplicativo).
