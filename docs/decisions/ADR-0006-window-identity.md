# ADR-0006 — Identidade persistente de janelas e restauro tudo-ou-nada

- Estado: aceite
- Data: 2026-11-27
- Relacionado: ADR-0004, ADR-0005,
  `docs/superpowers/specs/2026-11-27-persistent-window-restoration-design.md`,
  `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`

## Contexto

As disposições guardadas guardavam apenas `windowId` (`KWin::Window::internalId`), que é válido
exclusivamente para a instância viva da janela. Depois de fechar e relançar a aplicação, o restauro
não encontrava a janela nova. PID e ordem de lançamento também não são identificadores estáveis:
o PID muda, pode ser reutilizado e a ordem não distingue janelas de uma mesma aplicação.

Era necessário identificar janelas por atributos documentados do KWin 6, esperar pelo arranque
sem bloquear a interface, e falhar explicitamente em vez de reportar sucesso parcial ou mover
uma janela não relacionada. O utilizador delegou as decisões de desenho nesta sessão; as escolhas
abaixo seguem o design aceite.

## Decisão

### 1. Atributos estáveis e scoring determinístico

`WindowSelector` (`src/domain/window_identity.h`) persiste `desktopFileName`, `resourceClass`,
`resourceName`, `windowRole`, `normalizedTitle`, `titleKey`, `normalWindow`, `transient`, `ordinal`,
`outputName`, `outputSerial` e `legacyWindowId`. `userRuleId` fica reservado, sem lógica nesta fase,
para regras futuras do utilizador. `internalId`/PID continuam apenas em `WindowInfo` como identidade
de sessão/telemetria, nunca como chave persistida primária.

Normalização: NFKC → `toCaseFolded()` → `trimmed()` → colapso de whitespace para um único espaço,
sem remover texto (o sufixo dinâmico de um título continua a baixar a confiança). `titleKey` é o
segmento antes de `" — "` ou `" - "`.

O motor puro `WindowMatcher::match()` (`src/application/window_matcher.cpp`) aplica, por ordem:

1. `legacyWindowId` igual ao ID actual → `Exact` (comportamento da sessão corrente preservado).
2. `desktopFileName` + `windowRole` + classe → `High`.
3. `desktopFileName` + título normalizado, par único → `High`.
4. `desktopFileName` + `windowRole` + ordinal estável no grupo → `Probable`.
5. Título normalizado igual, sem outro sinal → `Weak`.

`MatchConfidence` é `{None, Weak, Probable, High, Exact}`. Só `High` e `Exact` autorizam
movimento. O ordinal é uma pista fraca capturada em `workspace.stackingOrder`: nunca promove por
si só, e ordinais repetidos ou fora do intervalo produzem ambiguidade. Empate no melhor nível
produz `Ambiguous`. Janelas transitórias, não normais, apagadas ou de tipos especiais são
excluídas. Após correspondência, `matchedWindowId` recebe o ID corrente para a operação KWin.

### 2. Restauro tudo-ou-nada

Se, no fim da espera, algum selector estiver em falta, ambíguo ou apenas `Weak`/`Probable`,
**nenhuma** janela é movida e o resultado nomeia os selectores não resolvidos. O progresso
(`matched/total`) é exposto em `activationService.layoutProgress`; o timeout é central (20 s por
omissão, configurável) e o cancelamento é explícito. O serviço assíncrono
`WindowStartupTracker` usa `listWindows` mais eventos `windowAdded`/`windowRemoved`, com guardas
contra callbacks após destruição, e nunca bloqueia a thread da interface.

### 3. Protocolo v2

O contrato passa de `org.linuxcontext.kwin.v1` para `org.linuxcontext.kwin.v2` (`kVersion = 2`);
versões diferentes são recusadas nos dois lados, sem degrade silencioso. Cada `WindowInfo` passa
a incluir `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`,
`normalWindow`, `transient`, `pid`, `output.name` e `output.serialNumber`, todos limitados por
tamanho. `workspace.windowAdded`/`windowRemoved` publicam `PushState` com
`{"kind":"windowAdded"|"windowRemoved","window":{...}}`; o agente encaminha `PushState` para o
rastreador de estado, **nunca** para a conclusão de pedidos — resultados e eventos são canais
separados, para impedir que um evento falsificado complete um comando.

### 4. Monitor por serial/nome

`WindowTarget` transporta `outputName` e `outputSerial`. O script resolve o ecrã por
`serialNumber` ou `name` quando disponíveis, com fallback para o índice legado; se o alvo não
existir, devolve `unavailable` com o nome/serial em falta e não move a janela. Índices são
último recurso porque mudam com a topologia.

### 5. Persistência e versões

- Migração SQLite 4: `ALTER TABLE window_layouts ADD COLUMN identity_version INTEGER NOT NULL
  DEFAULT 0`, reescrita transaccional dos JSON antigos para incluir `selector` com
  `legacyWindowId`, e marcação `identity_version = 1`. Qualquer falha faz rollback. Assim, uma
  única disposição corrompida aborta a migração de todas: optou-se por falhar em vez de ignorar
  a linha e perder selectors recuperáveis apenas parcialmente. Recuperação por linha exigiria
  uma nova decisão; o comportamento actual está coberto por
  `tst_schema_migrations.cpp::migration4RollsBackOnFailure`.
- Exportação `schemaVersion: 2` com `selector` por janela; importação aceita 1 (com migração do
  selector) e 2. Versões futuras são rejeitadas com mensagem accionável. Nada é descartado
  silenciosamente; chaves desconhecidas e tipos errados são recusados.

## Alternativas consideradas

| Alternativa | Motivo de rejeição |
|---|---|
| UUID próprio gravado na janela | A API documentada do KWin não oferece propriedade arbitrária persistente. |
| PID + executável como chave | PID muda e pode ser reutilizado; proibido como chave única. |
| `desktopFileName` + ordem | Não distingue várias janelas nem títulos dinâmicos. |
| Mover janelas com confiança `Weak`/`Probable` | Risco de mover janela não relacionada; rejeitado. |
| Completar pedidos com `PushState` | Evento não é resultado; permitiria spoofing do canal de resultados. |
| índice de ecrã como chave primária | A topologia muda; usar serial/nome primeiro. |

## Consequências

- Captura, matcher, tracker e serialização são testáveis sem compositor; a integração real continua
  limitada ao backend KWin validado (ADR-0004/0005).
- Layouts antigos continuam a restaurar pelo caminho directo legado quando **todos** os selectors
  são apenas `legacyWindowId` (caso de aceitação 14).
- A v2 não é retrocompatível no fio: agente e script têm de ser actualizados em conjunto. A
  instalação do script é por utilizador e não exige root.
- `userRuleId` está reservado: regras do utilizador e editor visual de layouts (Fase 4) **não**
  foram implementados nesta decisão.
- Nenhuma afirmação de suporte multi-monitor é feita sem sessão real com dois ecrãs; o mesmo vale
  para janelas GTK/XWayland/transitórias.

## Verificação

14 alvos CTest aprovados nos presets `dev` (2,56 s) e `release` (4,46 s) em 2026-11-27, incluindo
`window-identity`, `window-matcher`, `window-startup-tracker`, `window-protocol`,
`workspace-serializer` e `schema-migrations`. Sessão Plasma Wayland real com KWin 6.8.3: script v2
instalado em `$XDG_DATA_HOME/kwin/scripts/linux-context/`, `org.linuxcontext.Agent` registado,
interface carregada com «Backend kwin-wayland pronto», temas escuro/claro e escala 150 % capturados
em `docs/screenshots/p3-*.png`. Limitações e comandos completos em `docs/TESTING.md`.
