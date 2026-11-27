# Design — Fase 3.1: restauro fiável de janelas

- Data: 2026-11-27
- Estado: aceite (o utilizador delegou as decisões nesta sessão)
- Relacionado: ADR-0004, ADR-0005, `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`

## Intenção

Hoje uma disposição guarda apenas `windowId` (`KWin::Window::internalId`), que é válido só para a
instância viva da janela. Depois de fechar e relançar a aplicação, o restauro não consegue encontrar
a janela nova. O objectivo é identificar janelas por atributos estáveis, esperar pelo arranque das
aplicações sem bloquear a interface, e falhar explicitamente quando a correspondência é ambígua ou
impossível.

## Objectivos

- Identidade persistente por atributos documentados do KWin 6, nunca apenas `internalId`/PID.
- Motor de correspondência determinístico, independente do KWin, com níveis de confiança.
- Várias janelas da mesma aplicação, títulos dinâmicos, papéis de janela e processos reutilizados.
- Espera limitada por janelas esperadas após lançamento, com progresso e cancelamento.
- Compatibilidade com layouts e exports antigos, via migração e versões explícitas.
- Preparação para multi-monitor com identidade de saída estável (`output.name` + `serialNumber`).

## Não objectivos

- Editor visual de layouts (Fase 4).
- Backends GNOME, Sway ou Hyprland.
- Afirmar suporte multi-monitor sem validação em sessão real com dois ecrãs.
- Alterações não relacionadas à interface ou a outros subsistemas.

## Abordagens

| Opção | Vantagem | Rejeição / escolha |
|---|---|---|
| Atributos estáveis + scoring determinístico | Funciona após reinício; testável sem compositor; recusa ambiguidade | **Escolhida** |
| UUID próprio gravado na janela | Identidade perfeita | API KWin documentada não oferece propriedade arbitrária persistente |
| PID + executável | Simples | PID muda; processo pode ser reutilizado; proibido como chave única |
| `desktopFileName` + ordem | Muito simples | Não distingue várias janelas nem títulos dinâmicos |

## Decisões de arquitectura

### 1. Modelo de identidade (`src/domain/window_identity.h`)

`WindowSelector`: `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`,
`normalizedTitle`, `normalWindow`, `transient`, `ordinal`, `outputName`, `outputSerial`,
`legacyWindowId` e `userRuleId` (reservado, sem lógica nesta fase, para futuras regras do utilizador).
`internalId`/PID ficam só em `WindowInfo` como identidade de sessão/telemetria, nunca como chave
persistida primária.

`MatchConfidence { None, Weak, Probable, High, Exact }`. Só `High`/`Exact` autorizam movimento.
`Weak`/`Probable` são reportados como ambíguos e bloqueiam a operação.

Decisão do autor (builder-check Q3 — normalização): `normalizedTitle` = `QString::normalized(NormalizationForm_KC)` → `toCaseFolded()` → `trimmed()` → colapso de sequências de whitespace para um único espaço. Não se remove texto: o sufixo dinâmico de um título continua a poder baixar a confiança. Guarda-se também `titleKey`, o segmento antes de `" — "` ou `" - "` (quando existe), usado apenas como sinal `Probable` para títulos dinâmicos.

Decisão do autor (builder-check Q5 — ordinal): no momento da captura, `ordinal` é a posição da janela dentro do grupo com o mesmo `desktopFileName` em `workspace.stackingOrder`. É persistido como pista fraca; após reinício nunca move por si só. Se vários candidatos tiverem o mesmo ordinal ou o ordinal estiver fora do intervalo, o resultado é `Ambiguous`.

### 2. Motor de correspondência (`src/application/window_matcher.h/.cpp`)

Funcão pura: `match(const QList<WindowSelector>&, const QList<WindowInfo>&) -> QList<WindowMatch>`.
Regras determinísticas, nesta ordem:

1. `legacyWindowId` igual a `WindowInfo.id` → `Exact` (sessão corrente, mantém comportamento actual).
2. `desktopFileName` + `windowRole` + `resourceClass`/`resourceName` iguais → `High`.
3. Mesmo `desktopFileName` e título normalizado igual → `High` quando o par é único.
4. Mesmo `desktopFileName` e `windowRole`, com ordinal estável dentro do grupo → `Probable`.
5. Só título normalizado igual → `Weak`.

Se mais de um candidato atinge a mesma melhor pontuação, o resultado é `Ambiguous` e nenhum é
movido. Janelas `transient`, `!normalWindow`, apagadas ou de tipos especiais são excluídas.
Após correspondência bem-sucedida, `matchedWindowId` recebe o `WindowInfo.id` corrente para a
operação KWin.

Decisão do autor (builder-check Q4 — âmbito): o restauro é **tudo-ou-nada**. Se algum selector
estiver em falta, `Weak`, `Probable` ou ambíguo no fim da espera, nenhuma janela é movida e o
resultado lista explicitamente os selectores não resolvidos. Isto satisfaz «não reportar sucesso
parcial» e «nunca mover janela não relacionada».

### 3. Captura e protocolo

O script KWin 6 passa a incluir em cada `WindowInfo` os campos documentados: `desktopFileName`,
`resourceClass`, `resourceName`, `windowRole`, `caption`, `normalWindow`, `transient`, `pid`,
`output.name`, `output.serialNumber`. Usa apenas a API documentada verificada em
`develop.kde.org/docs/plasma/kwin/api/`. O protocolo passa a `org.linuxcontext.kwin.v2`
(`kVersion = 2`); versão diferente é recusada nos dois lados.

Eventos de ciclo de vida: `workspace.windowAdded`/`windowRemoved` publicam `PushState` com
`{"kind":"windowAdded"|"windowRemoved","window":{...}}`. O agente encaminha `PushState` para um
manipulador de estado, **nunca** para a conclusão de pedidos (corrige o risco identificado na
revisão da Task 6).

Decisão do autor (builder-check Q2 — multi-monitor): a v2 acrescenta `outputName` e
`outputSerial` a `WindowTarget`. O script resolve o monitor por `serialNumber` ou `name` quando
disponíveis, com fallback para o índice legado; se o alvo não existir, devolve `unavailable` com o
nome/serial em falta e não move a janela. Nenhuma afirmação de suporte multi-monitor é feita sem
sessão real com dois ecrãs.

### 4. Acompanhamento de arranque (`src/application/window_startup_tracker.h/.cpp`)

Serviço assíncrono: recebe selectores esperados, usa `listWindows` mais eventos `windowAdded`,
aplica o matcher a cada atualização, emite progresso (`matched/total`), aceita `cancel()`, e
termina com sucesso só quando todos os selectores têm correspondência `High`/`Exact`. Timeout
central (configurável por construtor, 20 s por omissão) produz `Failed` com IDs/títulos em falta.
Nunca bloqueia a thread GUI.

### 5. Persistência e versões

- Migração SQLite 4: adiciona `identity_version INTEGER NOT NULL DEFAULT 0` a `window_layouts`,
  reescreve os JSON antigos para incluir `selector` com `legacyWindowId` e marca `identity_version=1`.
  Transaccional, com rollback.
- Exportação passa a `schemaVersion: 2` com `selector` por janela; importação aceita 1 (migrando)
  e 2; versões futuras são rejeitadas com mensagem accionável. Nada é descartado silenciosamente.

### 6. Multi-monitor

`WindowSelector` guarda `outputName` e `outputSerial`. O restauro prefere correspondência por
nome/serial; usa o índice apenas como último recurso e reporta explicitamente quando o monitor
alvo não existe. Nenhuma afirmação de suporte multi-monitor sem sessão real com dois ecrãs.

## Segurança

- Nenhum comando shell, root, serviço remoto ou plugin executado.
- Protocolo D-Bus validado nos dois sentidos; `PushState` separado de resultados.
- Todo o JSON importado e todo o estado recebido do compositor é validado por tamanho/tipo/caracteres.
- Nenhuma janela é movida quando a confiança é `None`/`Weak`/`Probable` ou ambígua.

## Verificação

Os 14 casos de aceitação exigidos (do pedido da Fase 3.1) são:

1. Restaurar uma janela depois de a instância anterior ter sido fechada.
2. Restaurar depois de a aplicação ter sido relançada.
3. Restaurar várias janelas da mesma aplicação.
4. Lidar com títulos dinâmicos.
5. Resolver correspondências determinísticas.
6. Recusar correspondências ambíguas com segurança.
7. Reportar aplicação em falta.
8. Reportar janela em falta.
9. Lidar com arranque tardio da aplicação.
10. Cancelar o restauro enquanto se espera por janelas.
11. Lidar com monitor que já não existe.
12. Importar exports antigos de esquema 1.
13. Validar migração e rollback de SQLite.
14. Preservar o comportamentoactual quando a instância original ainda existe.

Mais integração em sessão Plasma Wayland real com KWin 6, capturas claro/escuro e 100%/150%,
build dev/release, clang-format/tidy/clazy e validadores de metadados. Resultados reais entram no
relatório final; sucesso simulado é proibido.
