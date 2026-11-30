# Design — Fase 11: Hardware & API gaps

- Data: 2026-11-30
- Estado: aceite (o utilizador escolheu a abordagem 1: fechar os bloqueios da Fase 10 com as ferramentas disponíveis)
- Worktree: `phase11-hardware-api` a partir de `7cb38d5`
- Relacionado: ADR-0007..0012, docs/ROADMAP.md, TESTING.md, capability-matrix.md, RELEASE_CHECKLIST.md, RELEASE_PROCESS.md

## Intenção e porquê

A Fase 10 validou multi-saída virtual, gatilhos e atalhos, mas deixou três lacunas por falta de ferramentas: QuickTest automatizado, sincronização de atalhos alterados externamente e AT-SPI ao vivo (o worker morreu). A Fase 11 fecha essas lacunas usando as capacidades agora disponíveis e confirma o que continua dependente de hardware.

Factos observados no recon:

- Sessão Wayland real, mas **um único ecrã físico** `eDP-1`, 1920x1080@60; `kscreen-doctor -o` mostra uma saída.
- `kwin-mcp` oscilou de disponibilidade nesta sessão; não é tratado como dependência. `pyatspi`, `org.a11y.Bus`, `wtype`, `ydotool`, `grim`, `qdbus6`, `busctl` e `Qt6QuickTest` (`/usr/lib/cmake/Qt6QuickTest`) existem.
- Introspecção real: `org.kde.KGlobalAccel` expõe `yourShortcutGotChanged(QStringList, int[])` e `yourShortcutsChanged(QStringList, ...)` — há API de notificação, logo a Fase 10 pode ser superada sem polling.
- `qmllint` não está em PATH mas existe em `/usr/lib/qt6/bin/qmllint`.
- CI da Fase 10 (`https://github.com/NyaPuma/linux-context/actions/runs/46306674576`) terminou `success` com 19/19 passos; os documentos ainda o descrevem como `unverified`.

## Objectivos

1. Subscrever os sinais de alteração externa do KGlobalAccel e actualizar o estado da app em runtime, sem polling, com testes de seam e um teste real via D-Bus.
2. Integrar `Qt6::QuickTest` no CTest com um harness que forneça os context properties (`settingsModel`, `workspaceModel`, `activationService`, `i18n`) e teste comportamento estável do editor (validação, remoção, erro), sem pixel-diff nem mudanças de produção.
3. Validar AT-SPI num Plasma Wayland live usando `pyatspi`, com dados/config isolados; registar nomes, descrições, estados e foco dos botões de remoção e diálogos.
4. Confirmar e documentar o bloqueio de hardware (dois monitores físicos, escala mista, serial, topologia dinâmica) sem promover evidência virtual.
5. Reconciliar documentação/roadmap/ADRs com a evidência real da Fase 10 e desta fase, incluindo o CI verde e a nova decisão de sincronização de atalhos.

## Não objectivos

Publicar/tag/assinar; mudar identidade ou versão; activar GNOME/Sway/Hyprland; plugins nativos; root/telemetria/rede/contas; redesenho visual; repetir Fases 9/10; migração de esquema; promover `Weak`/`Probable`; alterar limites de timer ou semântica de `SessionStart`.

## Abordagens

| Área | Escolha | Alternativa rejeitada |
|---|---|---|
| Atalhos externos | Subscrever `yourShortcutGotChanged`/`yourShortcutsChanged` via `QDBusConnection::sessionBus()`, mais `refreshShortcuts()` público para actualização explícita | Polling — sem evidência de necessidade e proibido pelo utilizador |
| QuickTest | Harness de teste com context properties e modelo real apoiado em SQLite temporário; testes de validação/remoção | Stub completo do modelo (menos valor) e pixel-diff (brittle) |
| AT-SPI live | Script `pyatspi` versionado, ligado ao `org.a11y.Bus`, com app isolada | Depender de `kwin-mcp` (indisponível de forma estável) |
| Hardware | Confirmar uma saída física e manter `unverified`; não simular monitor físico | Classificar saídas virtuais como físicas |

## Decisões de implementação

1. **Sincronização de atalhos:** `GlobalShortcutManager` passa a ligar os dois sinais D-Bus do KGlobalAccel ao mesmo caminho de leitura usado por `sync()` — reler o valor gravado por acção, actualizar `m_sequences`, emitir `shortcutChanged`/`contextsChanged` e limpar erros obsoletos. Nunca escreve no KGlobalAccel em resposta ao sinal; apenas reage. Testes: seam para simular valor externo e um teste real que altera a tecla via D-Bus e verifica a actualização.
2. **Refrescamento explícito:** `refreshShortcuts()` é público e idempotente; útil quando a app não recebe o sinal (ex.: daemon iniciado depois). A activação continua a passar por `Main.qml:activateWorkspace()` e pela preferência de confirmação.
3. **QuickTest:** os testes usam `WorkspaceListModel` real sobre base temporária e stubs mínimos apenas para `settingsModel`/`activationService`/`i18n`. Nenhuma lógica de negócio é duplicada no QML de teste. Se um teste não puder ser estável, é documentado como bloqueio, não forçado.
4. **AT-SPI:** o script de teste é versionado em `tests/qml/` ou `docs/evidence/` com comandos e saídas brutas; falha do worker é reportada como `blocked`, não disfarçada.
5. **ADR-0013** regista a decisão de sincronização por sinal D-Bus e a rejeição de polling.
6. **Evidência:** os quatro níveis mantêm-se; hardware físico de dois ecrãs permanece `unverified`/`blocked`; o CI da Fase 10 passa a ser citado como `success` com URL e 19/19.

## Decisões do builder-check

1. **AT-SPI live vs virtual:** usar `dbus-run-session` + `kwin_wayland --virtual` com `XDG_RUNTIME_DIR` e XDG dirs isolados, e classificar como `virtual`. Nunca parar a instância real do utilizador: o `InstanceController` levantaria a janela existente e a app isolada terminaria. Antes de repetir, verificar se `org.a11y.Bus`/`at-spi-bus-laun` partilham ainda o mesmo `at-spi/bus_0`; com `XDG_RUNTIME_DIR` isolado o socket muda. Custo: AT-SPI na sessão do utilizador continua `unverified`.
2. **Handler de alteração externa:** espelhar apenas o valor gravado pelo daemon — nunca escrever no KGlobalAccel em resposta ao sinal. Se o daemon limpar a tecla, remover o valor local e emitir `shortcutChanged(id, "")`; se o novo valor duplicar outro contexto local, manter o espelho (o daemon é a verdade) e sinalizar erro informativo sem apagar a entrada do daemon. Não limpar `m_errorMessage` global no handler (pode pertencer a outra operação). Custo: dois contextos podem temporariamente mostrar a mesma tecla, mas o estado é truthful e não destrutivo.
3. **Quem chama `refreshShortcuts()`:** API pública + `QDBusServiceWatcher` em `org.kde.kglobalaccel`, ligado a `refreshShortcuts()` quando o daemon aparece; sem novo controlo QML. Custo: pequeno watcher e gestão de corrida, sem superfície de UI nova.
4. **Teste real de alteração externa:** evidência manual em `docs/evidence/` com `dbus-run-session`, KWin isolado e `org.kde.KGlobalAccel.setShortcut` chamado por processo independente; no CTest fica apenas o teste de seam do handler, com `QSKIP` sem daemon. Custo: o teste real não corre no CI, explicitamente documentado.
5. **Script `pyatspi`:** evidência manual versionada, não registada no CTest (evita falha em CI headless). Regra de paragem: uma tentativa; se o worker morrer (`-6`) ou o bus não for acessível, repetir no máximo uma vez com `XDG_RUNTIME_DIR` novo e depois classificar `blocked`. Custo: sem cobertura AT-SPI no CI.

## Verificação planeada

- Debug/Release: configure + build + `ctest` antes e depois; QuickTest registado no CTest e logo em ambos os presets e no CI.
- clang-format nos C++ alterados, `qmllint` em todo o QML, `clang-tidy` quando aplicável.
- Teste real de atalho: `dbus-run-session` com KWin isolado, alterar sequência via `org.kde.KGlobalAccel.setShortcut` desde processo independente e observar a app actualizar-se.
- AT-SPI live: `pyatspi` com app isolada, sem matar janelas alheias; capturas se possível.
- Documentação: ROADMAP Fase 11, TESTING, capability-matrix, SECURITY_AUDIT, RELEASE_CHECKLIST/PROCESS, USER_GUIDE, README e ADR-0013; sem claim de publicação.

## Riscos conhecidos

- O sinal D-Bus pode chegar com um action id de outro componente; o handler filtra pelo nome da acção da app.
- QuickTest com Kirigami pode precisar de `QQmlApplicationEngine` ou estilos; se o harness ficar instável, o bloqueio é documentado com o comando exacto.
- AT-SPI ao vivo já falhou uma vez com worker `-6`; nova tentativa é limitada e honesta.
