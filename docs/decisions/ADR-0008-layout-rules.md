# ADR-0008 — Perfis de disposição, regras explícitas e editor de layouts

- Estado: aceite
- Data: 2026-11-27
- Relacionado: ADR-0004, ADR-0006, ADR-0007, design e plano da Fase 4 em
  `docs/superpowers/specs/2026-11-27-layout-editor-design.md`, `docs/ROADMAP.md`,
  `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`
- Atualização RC (2026-11-29): decisões e desfecho da Fase 9 em `docs/decisions/ADR-0012-release-candidate.md`; o texto abaixo regista a decisão original.

## Contexto

A Fase 3.2 podia capturar e restaurar janelas com selectores persistentes num KWin virtual com
dois ecrãs, mas a disposição era uma linha volátil de `window_layouts`: não havia perfis por saída,
nem regras escritas pelo utilizador, nem uma forma de detectar incompatibilidade antes de mover
janelas. A Fase 4 acrescenta edição visual, perfis, regras de correspondência, inventário de ecrãs
e versionação de dados sem alterar o caminho legado de restauro. Este ADR regista as decisões e,
em especial, os limites de evidência — nenhum resultado com backend falso é apresentado como prova
de compositor real.

## Decisão

### 1. Editor de formulário, não canvas

O editor (`src/qml/LayoutEditor.qml`) é uma página Kirigami com listas estruturadas de perfis,
regras de janela e regras do utilizador, e botões **Validar**, **Guardar**, **Cancelar**,
**Restaurar este perfil**, **Adicionar**/**Remover** por linha. Rejeitado
canvas drag-and-drop: Wayland não permite manipulação arbitrária de janelas alheias e a mudança
seria uma reformulação ampla da interface. Toda a validação vive em C++ (`validateLayoutDraft`,
`saveProfile`, `saveUserRule` em `WorkspaceListModel`); o QML apenas monta mapas e apresenta o
resultado. Nomes acessíveis, foco por tabulação e estados vazio/erro foram verificados na árvore
AT-SPI em sessão Plasma Wayland real (capturas `task5-*.png`).

### 2. Perfis pertencem ao workspace

`LayoutProfile {id, workspaceId, name, outputKey, outputSerial, width, height, scalePercent,
isDefault, rules}` é filho do workspace, não da linha volátil de `window_layouts`. Uma recaptura
da disposição bruta cria/atualiza o perfil da saída corrente e preserva os restantes
(teste `captureUpdatesCurrentProfileWithoutDeletingOthers`). A identidade canónica da saída é
`serialNumber` não vazio → `outputName` → índice legado; `scalePercent = round(ratio * 100)`.
Recapturar um perfil existente substitui as suas regras; como não existe flag `userEdited`, a
substituição é anunciada explicitamente em `layoutStatus` («regras existentes substituídas pela
recaptura») antes de gravar (`captureUpdatesCurrentProfileWithoutDeletingOthers`).
Resolução e escala são metadados de compatibilidade, não chave primária. O restauro legado via
`window_layouts` permanece intacto quando não há perfis.

### 3. Regras do utilizador por igualdade exacta

`UserMatchRule` exige uma identidade de aplicação (`desktopFileName` **ou** `resourceClass`) e
pelo menos um critério distintivo (`windowRole` **ou** `normalizedTitle`). Só produz aresta `High`
quando a regra está activa,
completa e resolve exactamente um candidato; regras desactivadas, incompletas ou ambíguas não geram
aresta. Não há wildcards nem regex: critérios explícitos são a garantia de segurança. O mesmo
matching global um-para-um da ADR-0007 continua a valer — `Weak`/`Probable` nunca movem janelas.
`WindowSelector.userRuleId` é um campo editável no editor que liga a regra de janela a uma
`UserMatchRule` guardada; o id por si só não é fonte de confiança — a regra é que tem de existir,
estar activa e ser completa (`userRuleIdLabelIsNotATrustSignal` e
`savedUserRuleIdIsConsumedByMatcher`). O motivo devolvido é `user-rule` quando o id está vazio
e `user-rule:<id>` caso contrário; este formato é um **contrato de facto**: consumidores devem
usar `startsWith("user-rule:")` (ou aceitar o valor exacto `user-rule`), não comparar por igualdade
com um id conhecido.

### 4. Inventário de ecrãs e compatibilidade falha fechada

Novo comando `listDisplays` em `org.linuxcontext.kwin.v2` devolve
`{name, serialNumber, width, height, scale, desktopCount}`; `desktopCount` vem de
`workspace.desktops.length`, usando apenas API documentada do KWin. Um script desactualizado
devolve `unsupported` e o backend reporta inventário indisponível — nunca inventa uma lista.
`LayoutCompatibility::check(profile, displays, desktopCount)` produz razões explícitas: saída
ausente, resolução diferente, desktop fora do intervalo, regras sem aplicação, escala diferente,
perfil sem identidade ou inventário vazio. Nenhuma janela é movida quando a compatibilidade é
desconhecida, o perfil não tem regras ou a correspondência é ambígua. O argumento `desktopCount`
corrente é autoritativo, não a cópia guardada no inventário.

### 5. Restauro com perfil automático e recuperação manual

`restoreWorkspaceLayout(workspaceId)` auto-selecciona o perfil por omissão compatível com as
saídas correntes (ou o único perfil cuja saída corresponde); ambiguidade ou incompatibilidade
falham explicitamente. A activação normal usa apenas esta selecção automática e não interrompe o
fluxo com diálogos. `restoreWorkspaceLayoutForProfile(workspaceId, profileId)` permite repetir
depois de o utilizador editar ou escolher outro perfil no editor, e também valida compatibilidade
antes de mover janelas. O editor expõe esse invokable como botão **Restaurar este perfil** por
linha (desactivado para rascunhos ainda sem id). Sem perfis, o caminho legado continua a operar.

### 6. Persistência versionada

- Migração SQLite 5 cria `layout_profiles` e `match_rules` com FK **apenas para `workspaces`** e
  `ON DELETE CASCADE`, dentro da transacção de migração com rollback. `window_layouts` não é
  referenciada por estas tabelas: é dados brutos e legado.
- Exportação `schemaVersion: 3` acrescenta `profiles` e `matchRules`; a importação aceita 1, 2 e 3,
  migrando omissões para valores por omissão, e rejeita versões futuras com mensagem accionável.
  Nenhum campo antigo é removido. `WorkspaceSerializer::exportWorkspace` não tem valores por
  omissão nos dois parâmetros novos: `WorkspaceListModel::exportWorkspaceToFile` carrega perfis e
  regras do repositório e passa-os explicitamente, evitando exportar um esquema 3 vazio
  (`exportsAndImportsProfilesAndRules`).
- Campos de perfil e regra do utilizador passam por `safeRuleText` (sem `..`, newlines, `;`,
  `|`, `` ` ``, `$(`; limite de tamanho). **Limitação conhecida:** em
  `WindowSelectorJson`/`validSelector()`, `userRuleId` é verificado apenas como string de tamanho
  limitado, não por `safeRuleText`. É um id de ligação usado no motivo de correspondência, nunca
  executado nem usado como chave de confiança; a regra apontada é validada em C++ antes de gerar
  aresta. Consumidores devem tratar o motivo como dados e usar `startsWith`.

## Limitações e risco aceite

- **Dois monitores físicos e escala mista:** não verificados. A evidência real de dois ecrãs vem
  de um KWin 6.8.3 **virtual** isolado (Fase 3.2) e `output.serialNumber` veio vazio; os perfis e
  a compatibilidade têm cobertura `unit-tested`, não de compositor com dois monitores físicos.
- **`listDisplays` em KWin real:** comando, payload e script validados por testes C++ e
  `node --check`; não foi corrido contra um compositor real nesta fase (`unverified`).
  > **Superseded by ADR-0012 / Fase 10:** corrido em KWin real num ecrã (Task 7) e com duas
  > saídas **virtuais** (Task 5); continua `unverified` para dois monitores físicos.
- **GTK / XWayland / janelas transitórias:** não validados em restauro com perfis; a política
  existente de excluir janelas transitórias e não normais mantém-se (`unverified`).
- **Apagar registos persistidos:** o editor liga botões **Remover perfil** e **Remover regra do
  utilizador** aos invokables do modelo, e recarrega a página após sucesso. `removeProfile` e
  `removeUserRule` recebem `workspaceId` e usam `WHERE id = :id AND workspace_id = :workspace_id`,
  pelo que um id válido de outro contexto não apaga nada (`editorDraftValidationAndWorkspaceIsolation`).
  `saveLayoutDraft` continua a não apagar nada. A remoção na interface foi ligada em C++/QML, mas
  não foi revalidada com navegação AT-SPI em Wayland real após esta alteração (`unverified`).
  > **Verificado na Fase 10 Task 9:** nomes, descrições, estados, foco e diálogos lidos por AT-SPI
  > (em KWin isolado); os botões de remoção passaram a ter `Accessible.description`.
- **`saveLayoutDraft` não é transaccional:** valida todos os rascunhos antes de escrever, mas
  grava perfis e regras num ciclo de chamadas `saveProfile`/`saveUserRule` separadas. Uma falha
  de SQLite a meio pode deixar escrita parcial (`partial-write`). Aceite nesta iteração; se a
  gravação composta se tornar requisito, deve passar a uma transacção no repositório com rollback.
  > **Superseded by ADR-0012 (A1):** a gravação do rascunho passou a ser atómica na Fase 9.
- **Tema Light:** a página do editor segue os tokens da aplicação, mas os campos mantêm a paleta
  escura do estilo KDE. Comportamento pré-existente nas outras páginas, visível em
  `task5-editor-light.png`; não é uma falha da validação C++, mas uma limitação visual por corrigir.
  > **Superseded by ADR-0012 (D) / Fase 10 Task 9:** paleta declarada na janela; o sintoma não se
  > reproduziu e o bug **não é afirmado como corrigido**. Matriz em `docs/evidence/p10-theme-a11y.md`.
- Os quatro graus de evidência de ADR-0007 (`unit-tested`, `simulated backend`,
  `actual compositor verification`, `unverified`) continuam a aplicar-se sem alteração de
  significado. Em particular, a execução do editor em Wayland real prova a interface, não o
  restauro com perfis nem o inventário de ecrãs no compositor.

## Consequências

A Fase 4 entrega edição, ligação a regras do utilizador, remoção na interface e persistência
configurável sem alterar a compatibilidade do formato antigo. O próximo trabalho seguro é tornar a
gravação composta transaccional e validar perfis/`listDisplays` num KWin com dois monitores físicos
e em janelas GTK/XWayland — antes de qualquer backend de outro compositor ou execução de plugins.
