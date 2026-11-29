# Design — Fase 10: Real Desktop Integration & Multi-Output Reliability

- Data: 2026-11-29
- Estado: aceite para execução autónoma (o utilizador aprovou o avanço após o resumo da abordagem)
- Relacionado: ADR-0007..0012, docs/ROADMAP.md, TESTING.md, INTEGRATION_PROCEDURE.md, capability-matrix.md, RELEASE_CHECKLIST.md

## Intenção e porquê

Tornar previsíveis as integrações já implementadas em condições reais: múltiplas saídas KWin, gatilhos automáticos, atalhos globais, temas/acessibilidade e o próprio CI. Não é uma fase de funcionalidades novas. A Fase 9 deixou RC técnico com evidência real de um ecrã; a Fase 10 deve fechar as lacunas que ainda impedem confiar no comportamento quando janelas, ecrãs, atalhos e gatilhos interagem.

## Auditoria prévia (factos observados)

- `main` em `e8e2268`, limpo; baseline Debug 21/21 e Release 21/21; CI do commit `46283717225` concluído com 19/19 passos `success` (`https://github.com/NyaPuma/linux-context/actions/runs/46283717225`).
- KWin 6.8.3 aceita `--virtual` e `--output-count <count>`; há um único ecrã físico `eDP-1` 1920x1080@60. `kwin-mcp` voltou a estar disponível após a mudança de sessão.
- Defeitos confirmados por leitura de código: execuções `Refused` consomem o cooldown de 5 s (`automation_engine.cpp:247-263`); `setShortcut()` aceita a sequência cacheada sem reler KGlobalAccel (`global_shortcut_manager.cpp:90-94`); `userRuleId` é texto livre não validado; a remoção no editor recarrega e descarta edições por gravar; `saveProfile`/`saveUserRule`/`saveAutomation` apagam por ID sem filtrar workspace.
- Lacunas de evidência: nenhum `listDisplays()` real em teste; harness JS de atomicidade fora do CTest; nenhum disparo automático em sessão real; conflitos reais de atalho e mudanças externas por kcm por verificar; combinações de tema/AT-SPI sem matriz conclusiva.
- Rastreio desactualizado: os 47 checkbox do plano da Fase 9 estão por marcar apesar de todo o trabalho cometido; `TESTING.md` não tem secção Task 8 e diz que `qmllint` está indisponível; `README.md:191-193` contradiz a evidência real de `listDisplays`/perfil.

## Objectivos

1. Ambiente KWin isolado e reproduzível com duas saídas virtuais; `listDisplays()` com múltiplas saídas; restauro de perfil multi-saída (auto e por ID) com geometria/output observados.
2. Disparos SessionStart/FileAppeared/Timer executados na aplicação real com dados isolados e resultado determinístico (histórico SQLite), incluindo revogação, dedupe e re-registo.
3. Registo/conflito real de `KGlobalAccel`, idempotência, limpeza ao remover workspace e ativação sempre pelo diálogo de confirmação.
4. Matriz de temas (KDE global × preferência da app × runtime × estilo) e verificação AT-SPI/teclado das remoções e confirmações.
5. Corrigir os defeitos confirmados com testes de regressão e acrescentar cobertura `listDisplays`/JS ao CTest quando possível.
6. Reconciliar rastreio/documentação sem reescrever evidência histórica.

## Não objectivos

Publicar/tag/assinar; mudar identidade/versão; activar GNOME/Sway/Hyprland; plugins nativos; root/rede/telemetria; redesenho visual; migrar esquema SQLite salvo necessidade concreta; promover `Weak`/`Probable`; repetir trabalho da Fase 9 que esteja correcto.

## Abordagens consideradas

| Área | Escolha | Alternativa rejeitada |
|---|---|---|
| A1 ambiente | `dbus-run-session` + `kwin_wayland --virtual --output-count 2`, evidência `virtual`; sessão live de um ecrã como verificação de não-regressão | Usar `kwin-mcp session_start(output_count)` sem confirmar o parâmetro (já falhou na Fase 9) |
| A2/A3 inventário e perfil | Invocar `listDisplays()` no backend real; observar geometria/output via logs e D-Bus; tests C++ para validação de campos/ordem | Aceitar que o backend compila e inferir comportamento |
| A4 hardware | Um ecrã físico real; dois ecrãs físicos permanecem `blocked`/`unverified` | Classificar ecrãs virtuais como físicos |
| B gatilhos | Histórico SQLite como marcador determinístico; acções `delay`/`launch` inofensivas com dados isolados | Lançar aplicações arbitrárias do utilizador |
| C atalhos | Dados KConfig isolados e sequência única; D-Bus `invokeShortcut` para verificação; kcm externo ficará `unverified` se não houver API fiável | Alterar atalhos reais do utilizador |
| D QML | AT-SPI primeiro, capturas como complemento; corrigir apenas defeitos de validação/a11y observados | Pixel-diff ou novo framework de UI testing |
| E/CI | Adicionar testes ao CTest apenas se as dependências existirem; caso contrário documentar o comando manual | Suprimir avisos ou enfraquecer checks |

## Decisões de implementação

1. **Cooldown:** `createPending(..., countAsStart)` só conta como início quando a execução é realmente iniciada; recusas por `enabled`/consentimento não consomem cooldown. Teste de regressão com cooldown não nulo.
2. **Atalhos:** `setShortcut()` deixa de confiar no cache para aceitar uma sequência igual; volta a consultar `KGlobalAccel::isGlobalShortcutAvailable()` e a ler o valor gravado. Mudanças externas enquanto a app corre continuam sem notificação: registrar como `unverified`/requer refresh ou restart, sem polling.
3. **Editor:** validar `userRuleId` contra as regras do mesmo workspace em `saveLayoutDraft()`; manter `validateLayoutDraft()` como validação de forma. Botões de remoção passam a ter `Accessible.description`. A remoção de registo gravado continuará a recarregar a lista (comportamento existente); o risco de perder edições por gravar será documentado, não red desenhado nesta fase.
4. **Repositório:** `saveProfile`, `saveUserRule` e `saveAutomation` passam a limitar o `DELETE` por `workspace_id`, usando o workspace da entidade; mesma direcção já usada por `saveLayoutDraft()`.
5. **Multi-saída:** não alterar o esquema de perfis. Se a validação mostrar que um perfil com regras de várias saídas é interpretado como pertença a uma única saída, ajustar a compatibilidade para considerar todas as identidades presentes nas regras, sem promover correspondências fracas nem inventar informação.
6. **Evidência:** manter os quatro níveis (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`). KWin virtual com duas saídas é sempre `virtual`; apenas o ecrã físico actual dá `actual compositor verification`.
7. **Rastreio:** marcar os 47 passos do plano da Fase 9 com base nos commits existentes; acrescentar uma nota de que os checkboxes foram sincronizados em 2026-11-29, sem alterar o conteúdo histórico.

## Decisões do builder-check

1. **Matriz de temas:** eixos = (a) esquema global KDE em `kdeglobals` isolado (`BreezeLight`/`BreezeDark`), (b) preferência da app (`System`/`Light`/`Dark`), (c) `runtime` = mudar a preferência na interface com a aplicação aberta, (d) `estilo` = estilo Qt Quick Controls, por omissão `org.kde.desktop`, com `Fusion` apenas como comparação se estiver instalado. Cobertura real obrigatória: um par por esquema global com preferência `System`, um com preferência explícita clara/escura e uma mudança em runtime; capturas reais desses casos, não as nove combinações. O esquema global é alterado **apenas** em `XDG_CONFIG_HOME` isolado antes de lançar a app, nunca na configuração do utilizador — custo: combinações não amostradas ficam `unverified`.
2. **Confirmação por atalho global:** é condição de verificação, não mudança de comportamento. Configurar `confirmBeforeActivate=true` no perfil isolado e observar o diálogo ao disparar o atalho. `Main.qml` continua a honrar a preferência do utilizador; quando ela é falsa o atalho activa directamente, como contrato existente — custo: nenhuma alteração de produto; o comportamento com preferência falsa permanece documentado.
3. **Conflito real de `KGlobalAccel`:** demonstrar (a) conflito com outro processo independente usando uma sequência descartável dentro de `dbus-run-session` com `kglobalacceld` isolado, e (b) duplicado entre workspaces da própria app (já `unit-tested`). Na sessão live só se invoca o atalho da própria app com config isolada; não se alteram atalhos reais do utilizador. Mudanças externas via kcm enquanto a app corre ficam `unverified`/requerem refresh ou restart — custo: necessário harness extra para o processo independente; sem ele, o conflito inter-processos é reportado como `blocked`.

## Verificação planeada

- Debug/Release: configure + build + `ctest` antes e depois das alterações.
- Testes novos: cooldown de recusa, cache de atalho, `userRuleId` inválido, delete escopado por workspace, `listDisplays` real (com skip em CI), harness JS no CTest se `node` existir.
- Sessão virtual KWin de duas saídas: `listDisplays`, captura/restauro com duas janelas, auto e por ID, negativos (output em falta, resolução/escala incompatíveis, ordem trocada, selector ausente/ambíguo).
- Sessão live de um ecrã: ciclo da Fase 9 como verificação de não-regressão; gatilhos automáticos; atalho global.
- QML: matriz de temas com capturas reais; AT-SPI para remoção/confirmação; `qmllint`.
- CI: executar os passos localmente e confirmar a última run remota; URL e contagens no relatório final.
