# ADR-0013 — Sincronização em runtime de atalhos alterados externamente

- Estado: aceite
- Data: 2026-11-30
- Relacionado: design e plano em `docs/superpowers/specs/2026-11-30-hardware-and-api-design.md`
  (decisões de implementação 1–2 e builder-check 2–3), ADR-0010, ADR-0012, `docs/ROADMAP.md`

## Contexto

ADR-0010 registava que uma alteração feita no kcm enquanto a app corria não era relecta: era
necessário reiniciar ou gravar um valor diferente. A introspecção real da sessão confirmou que
`org.kde.KGlobalAccel` emite `yourShortcutGotChanged(QStringList, int[])` e
`yourShortcutsChanged(QStringList, a(ai))`, pelo que a informação existe sem sondagem.

## Decisão

`GlobalShortcutManager` subscreve, no construtor, os dois sinais na ligação
`QDBusConnection::sessionBus()` para o serviço `org.kde.kglobalaccel`, objecto `/kglobalaccel`,
interface `org.kde.KGlobalAccel`. Ambos são encaminhados para o mesmo handler, que ignora action
ids que não começam por `linux-context-workspace-`. A API pública `refreshShortcuts()` é
idempotente e reutilizável; um `QDBusServiceWatcher` em modo `WatchForRegistration` liga
`serviceRegistered` a `refreshShortcuts()` para cobrir um daemon iniciado depois da app (na API
Qt 6 estes são os nomes reais de `WatchForNameCreated`/`serviceCreated`).

O handler **só lê**: para cada acção conhecida relê `storedShortcut(action)` e actualiza
`m_sequences`, emitindo `shortcutChanged(id, sequência)` e `contextsChanged()` apenas quando o
valor muda. Se o daemon limpou a tecla, o valor local passa a `""`. Se o novo valor duplicar outro
contexto local, o espelho é mantido (o daemon é a verdade) e é reportada uma mensagem de erro em
português; a entrada do daemon **nunca** é apagada. Não são chamados `removeStoredShortcuts`,
`registerShortcut` nem `isGlobalShortcutAvailable` a partir do handler, e `m_errorMessage` não é
limpo globalmente — pode pertencer a um `setShortcut` em curso.

**Polling rejeitado:** não existe sondagem periódica do daemon nem timer; os sinais e o watcher
cobrem os dois casos (alteração e arranque tardio), sem custo em idle e sem exigir nova superfície
de UI.

## Consequências e limitações

- Dois contextos podem temporariamente mostrar a mesma tecla; o estado é truthful e não
  destrutivo. O erro informativo permanece até uma operação seguinte limpar `m_errorMessage`.
- O nome do serviço é injectável no construtor apenas para testes; a produção usa sempre
  `org.kde.kglobalaccel`. Os testes de seam verificam remoção externa, duplicado e — através de
  um serviço D-Bus com nome único na sessão real — a recepção dos dois sinais e o filtro por
  action id.
- A confirmação de activação continua em `Main.qml:activateWorkspace()`; o handler nunca activa
  um workspace.
- A verificação manual com `kglobalacceld` real e `setShortcut` desde processo independente fica
  fora do CTest (builder-check 4, diferido para a Task 2), por risco de interferir com atalhos do
  utilizador.
