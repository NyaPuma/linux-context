# Design — Fase 9: Release Candidate

- Data: 2026-11-29
- Estado: aceite (goal detalhado; decisões delegadas ao engenheiro)
- Relacionado: docs/ROADMAP, TESTING, INTEGRATION_PROCEDURE, SECURITY_AUDIT, RELEASE_CHECKLIST, RELEASE_PROCESS, capability-matrix, ADR-0007..0011

## Intenção

Levar o projecto a um estado técnico de Release Candidate para Plasma 6/Wayland, corrigindo
problemas de integridade, repetição de automatizações, permissões, validação real, QML e CI.
Não publicar release, tag, assinatura nem mudar identidade.

## Objectivos

1. Persistência atómica de rascunhos de layout, com workspace isolado e erros SQLite úteis.
2. Repetição de automatizações após reinício, lendo sempre a automatização actual da BD.
3. Modelo de permissões testado para diretório/ficheiros SQLite/KConfig, sem umask global.
4. Revalidar restauro real KWin e perfis de ecrã; manter backend fronteiro e fail-closed.
5. Corrigir tema `Light` no editor e cobrir interações QML com testes práticos.
6. CI completo: Debug + Release, format, tidy, qmllint, metadados, manifests.
7. Documentação coerente com o código e checklist com bloqueios classificados.

## Não objectivos

Publicar, criar tag, assinar artefactos, mudar `Linux Context`/`org.linuxcontext.LinuxContext`/`linuxcontext.org`,
ativar backends Sway/Hyprland/GNOME em produção, plugins nativos, root/shell/rede.

## Abordagens

| Área | Escolha | Alternativa rejeitada |
|---|---|---|
| A1 | Método transaccional único no repositório; upsert de todos os itens do rascunho, sem apagar omissos | Várias chamadas transaccionais independentes (não atómicas) |
| A1 falha | Gatilho SQLite no teste para abortar a segunda escrita | Flag production-only de failure injection |
| A2 | Diretório de dados 0700, ficheiros 0600, checagem de symlinks; sidecars pré-criados quando possível; umask global inalterado | Mudar umask do processo (afeta outros componentes) |
| B1 | Migração 7 com colunas de origem em `automation_history`; repetição carrega automatização actual da BD | Guardar payload executável no histórico |
| B3 | Medir custo das leituras; só mudar se houver latência demonstrável | Tornar tudo assíncrono sem evidência |
| C | Executar procedimento real com janelas lançadas pelo teste; KWin virtual para casos reproduzíveis | Usar backend falso como prova |
| D | Corrigir paleta dos controles via `palette` QML + validar em Wayland; Qt Quick Test apenas para lógica estável | Testes de pixel/coordenadas |
| E | Workflow com dois jobs (Debug/Release) e validações explícitas | "Preset release" configurado mas sem build/test |

## Decisões detalhadas

### A1 — Transacção de rascunho
`WorkspaceRepository::saveLayoutDraft(workspaceId, profiles, userRules)` executa DELETE+INSERT
de cada registo numa única transacção com rollback em qualquer falha. IDs fornecidos são validados
contra o workspace ( UUID novo se inválido/pertencer a outro ); `workspaceId` é sempre o da chamada.
A remoção explícita continua em `removeProfile`/`removeUserRule` — perfis ausentes do rascunho
**não** são apagados, preservando o contrato actual.

### A2 — Permissões
`Database::open()` valida que o diretório de dados não é symlink, cria diretório com 0700 e
aplica 0600 ao ficheiro principal e a `-wal`/`-shm` após abrir em modo WAL. `Settings` aplica 0600
após `sync()`. Falhas são reportadas por `qWarning` e via erro de inicialização quando impossibilitam
a abertura. Se SQLite recriar sidecars mais tarde, o limite é documentado — não se altera o umask global.

### B1 — Repetição persistente
Migração 7 adiciona `source_workspace_id` e `source_automation_id` a `automation_history` (DEFAULT '').
`saveRun()` grava esses ids para execuções de automatizações guardadas. `repeat(runId)` exige estado
`Completed`, fontes gravadas, automatização existente na BD, `enabled`, consentimento actual,
permissões e acções válidas; falha fechada com mensagem. Rascunhos continuam não repetíveis.
Novo run recebe UUID próprio.Histórico antigo sem fonte não é repetível (explicação explícita).

### B2 — Gatilhos
`SessionStart` continua a significar "arranque da aplicação Linux Context", nunca login do sistema.
`FileAppeared` usa a pasta-mãe canonicalizada, deduplica eventos,reporta falha de `addPath()`;
`Timer` valida limites e substitui timers antigos no registo. Consentimento revogado impede disparo.

### B3 — GUI thread
Medir `consentValid()`/`allowedNow()` com QElapsedTimer em teste; se <1 ms típico, manter síncrono
(e aspecto crítico de revogação imediata) e documentar medição.

### C — Restauro real
Usar `session_connect`, janelas lançadas apenas pelo procedimento, XDG isolation, `window_geometry`
antes/depois, capturas reais. Para `listDisplays`/perfis, usar KWin virtual de dois ecrãs se a
sessão live não puder ser reiniciada; rotular `virtual`, nunca físico.

### D — QML
Aplicar `palette` explícito aos controles do editor a partir das cores de `SettingsModel`,
garantindo contraste no tema `Light`. Qt Quick Test: integrar apenas se `Qt6::QuickTest` existir
e os testes forem estáveis; focar validação/remoção/confirmação, não pixels.

### E — CI
Adicionar configure/build/ctest Release, `qmllint` com fallback de caminho, validação de todos os
manifestos de exemplo via `plugin_tool --validate`, e checagens de JSON/YAML já presentes. Sem
suprimir avisos novos.

## Decisões do builder-check

1. **Consentimento na repetição após reinício:** DECISÃO — `repeat()` usa SEMPRE o estado actual da
   automatização gravada (`enabled` + `consentValid()`), ignorando o booleano da execução original.
   Isto permite repetir depois de revogar e voltar a consentir explicitamente, e é coerente com
   "carregar a automatização actual, não uma cópia antiga". Actualizará também o caminho em sessão.
2. **Barreira de aceitação C:** DECISÃO — procurar pelo menos UM restauro por perfil com geometria
   exacta antes/depois num KWin virtual de dois ecrãs. Se a sessão não o permitir, registar
   `listDisplays` + recusa fail-closed como evidência parcial e manter "restauro por perfil em KWin
   real" como `unverified`, sem declarar RC completo nesse ponto.
3. **Diretório de dados pré-existente:** DECISÃO — apertar para 0700 o diretório específico da
   aplicação (`AppDataLocation`), nunca os pais controlados pelo utilizador (`XDG_DATA_HOME`), e
   rejeitar symlink nesse diretório. Falha de `setPermissions` é reportada.
4. **Alcance do tema `Light`:** DECISÃO — investigar no compositor real; corrigir primeiro
   `LayoutEditor.qml` (sintoma documentado), alargar a outras páginas apenas se o mesmo sintoma for
   observado. Preferir correção global via paleta/QML compartilhado a duplicar bindings, sem
   reformulação ampla.
5. **Decisões:** DECISÃO — novo `ADR-0012-release-candidate.md` para A1/A2/B1 e referências
   cruzadas nos ADR-0007/0008/0009, sem reescrever decisões anteriores.

## Verificação

Todos os comandos e saídas reais entram em `docs/TESTING.md`; capturas apenas de sessão real;
bloqueios (hardware, credenciais) permanecem explícitos.
