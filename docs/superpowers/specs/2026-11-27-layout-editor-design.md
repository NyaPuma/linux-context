# Design — Fase 4: layouts e regras

- Data: 2026-11-27
- Estado: aceite (utilizador delegou decisões; "continua para a fase 4")
- Relacionado: ADR-0004, ADR-0005, ADR-0006, ADR-0007, `docs/ROADMAP.md` Fase 4

## Intenção

A Fase 3.2 validou o restauro real e Quando há selectores. Falta tornar os layouts configuráveis
pelo utilizador: editar regras capturadas, guardar perfis por monitor/resolução, definir regras
explícitas de correspondência, mapear janelas para áreas de trabalho virtuais e detectar layouts
incompatíveis antes de mover qualquer janela.

## Objectivos

- Editor visual baseado em formulário (não canvas) para regras de janela: aplicação, classe, papel,
  título normalizado, monitor, desktop e geometria.
- Perfis nomeados por identidade de saída (`outputName`/`outputSerial`) e resolução.
- Regras do utilizador com critérios explícitos, validadas e com confiança alta apenas quando
  os critérios são inequívocos.
- Verificação de compatibilidade com o ambiente actual; falha explícita e modo de recuperação
  sem mover janelas não relacionadas.
- Persistência SQLite versionada e exportação versionada, sem perda de layouts antigos.

## Não objectivos

- Arrastar janelas num canvas, backends GNOME/Sway/Hyprland, execução de plugins.
- Afirmar suporte a dois monitores físicos ou escala mista sem evidência real.
- Reformular outras páginas da interface.

## Abordagens

| Opção | Vantagem | Decisão |
|---|---|---|
| Canvas drag-and-drop | Intuitivo | Rejeitado: Wayland impede manipulação arbitrária; reformulação ampla |
| Formulário estruturado + perfis + regras | Reutiliza captura/restauro, testável, QML simples | **Escolhida** |
| Edição JSON apenas | Mínimo código | Rejeitado: não é visual nem acessível |

## Decisões de arquitectura

### 1. Modelo

- Decisão do builder-check Q1: `LayoutProfile {id, workspaceId, name, outputKey, outputSerial,
  width, height, scalePercent, isDefault, rules}` pertence ao **workspace**, não à linha volátil
  de `window_layouts`. Uma recaptura actualiza o perfil da saída corrente e nunca apaga os outros.
  `window_layouts` mantém-se para o legado e para a captura bruta; o restauro legado continua intacto.
- Decisão do builder-check Q2: `LayoutProfile.rules` é uma `QList<WindowRule>` (geometria + selector);
  `UserMatchRule` é uma fonte de arestas independente com `workspaceId`, comparada por igualdade
  exacta (sem wildcards/regex). `WindowSelector.userRuleId` é apenas uma etiqueta opcional que
  associa uma regra capturada a uma regra do utilizador; não substitui o scoring automático.
- Decisão do builder-check Q5: identidade canónica da saída = `serialNumber` não vazio → `outputName`
  → índice apenas como último recurso legado. `scalePercent = round(devicePixelRatio * 100)`;
  a coluna é INTEGER. Resolução/escala são metadados de compatibilidade, não chave primária.

### 2. Correspondência com regras do utilizador

`WindowMatcher::match(selectors, windows, QList<UserMatchRule> userRules = {})` mantém o contrato
existente (quando a lista vem vazia). Uma regra activa com `desktopFileName` ou `resourceClass` mais
`windowRole`/`normalizedTitle` inequívocos produz uma aresta `High` com motivo `user-rule`; o
`userRuleId` do selector é apenas ecoado na reason para rastreabilidade. Regras desactivadas,
incompletas ou com múltiplos candidatos não produzem aresta; nunca se usa `Weak`/`Probable` para
mover. O legado `legacyWindowId` mantém prioridade `Exact`. Decisão: igualdade exacta, não padrões —
critérios explícitos são a garantia de segurança.

### 3. Perfis e compatibilidade

Decisão do builder-check Q3: novo comando `listDisplays` no protocolo `org.linuxcontext.kwin.v2`
devolve `{name, serialNumber, width, height, scale, desktopCount}` — `desktopCount` vem de
`workspace.desktops.length`, usando apenas API documentada. Um script desactualizado devolve
`unsupported` e o backend reporta compatibilidade desconhecida, nunca uma lista inventada.
`LayoutCompatibility::check(profile, displays, desktopCount)` produz razões explícitas: saída
ausente, resolução diferente, desktop fora do intervalo, regras sem aplicação.

Decisão do builder-check Q4: `restoreWorkspaceLayout(workspaceId)` auto-selecciona o perfil
por omissão compatível com as saídas correntes (ou o perfil cuja saída corresponde); em caso de
incompatibilidade falha explicitamente. `restoreWorkspaceLayoutForProfile(workspaceId, profileId)`
permite repetir depois de o utilizador escolher outro perfil no editor. A activação automática
no fim de `activateWorkspace()` usa apenas a selecção automática — nunca interrompe o fluxo com
um diálogo. Nenhuma janela é movida em aplicação parcial.

### 4. Persistência e versões

- Migração SQLite 5: tabelas `layout_profiles` e `match_rules`, com FK **apenas para `workspaces`**
  e `ON DELETE CASCADE`; transaccional com rollback. `window_layouts` mantém-se como dados brutos e
  legado, sem FK destas tabelas.
- Exportação `schemaVersion: 3` acrescenta `profiles` e `matchRules`; importação aceita 1, 2 e 3,
  migrando ausências para valores por omissão; versões futuras rejeitadas com mensagem accionável.
- Nenhum campo antigo é removido; layouts antigos continuam a restaurar pelo caminho legado.

### 5. Interface

Novo diálogo `LayoutEditor.qml` ligado ao botão existente de captura/reposição: lista de regras com
campos editáveis, lista de perfis e lista de regras do utilizador; botões Guardar, Validar e Cancelar.
Toda a validação vive em C++ (`Q_INVOKABLE` no modelo/serviço); QML apenas apresenta e reporta erros.
Estados vazio/erro/sucesso, nomes acessíveis, navegação por teclado, temas claro/escuro.

## Segurança

- Nenhuma regra do utilizador pode conter shell, `..`, newlines ou caracteres de comando.
- Nenhuma janela é movida quando a compatibilidade é desconhecida ou a correspondência é ambígua.
- Sem root, rede, plugin executado ou escrita fora do perfil do utilizador.

## Verificação

Testes unitários para perfis, regras, migração 5, esquema 3, validação e compatibilidade; integração
em sessão Plasma Wayland real com edição e restauro; dev/release 15+ alvos, estática, validadores e
capturas claro/escuro. Resultados reais entram no relatório; nada é afirmado com mock.
