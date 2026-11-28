# Migração e compatibilidade — Linux Context 0.1.0

## Âmbito

Dois formatos versionados são distintos e **não** devem ser confundidos:

1. **Base de dados SQLite local** — ficheiro `linux-context.sqlite3` no directório
   devolvido por `QStandardPaths::AppDataLocation`; migrações numeradas **1 a 6**.
2. **Ficheiros de exportação JSON** — formato `org.linuxcontext.workspace`, com
   `schemaVersion` **1 a 4**; a exportação actual escreve sempre **4**.

Nenhuma versão pública anterior existe: 0.1.0 é a primeira. Não há, portanto, uma
base de dados v1 "oficial" da qual se possa extrair uma migração real. O teste de
upgrade constrói uma base de dados v1 **representativa**, à mão, com três workspaces
(incluindo descrição vazia e acentuação/Unicode), aplica todas as migrações até v6 e
verifica os dados. Ver `tests/tst_schema_migrations.cpp`, slots
`upgradesRepresentativeV1DatabaseThroughV6()` e
`recoversFromCorruptLayoutRowWithRollback()`. A fixture v1 é sem versão registada (nenhuma linha
em `schema_migrations`), pelo que o slot prova a transição de uma estrutura em forma v1 até v6 e
a reaplicação da migração 1; os percursos de retoma com versão já registada são exercitados pelas
fixtures v3/v4 nos slots de rollback; não existe BD v1 publicada.

## Migrações SQLite 1 → 6

Todas correm dentro de **uma transacção**; a versão aplicada fica registada na tabela
`schema_migrations` com timestamp UTC. A migração é idempotente: versões já registadas
são ignoradas e os timestamps não mudam.

| Versão | Alteração | Preservação |
|---|---|---|
| 1 | Cria `workspaces` (`id`, `name`, `description`, `created_at`) | Estrutura inicial. |
| 2 | Acrescenta a `workspaces` as colunas `icon_name`, `accent_color`, `tags`, `favorite`, `archived`, `sort_order`, `updated_at` com valores por omissão; cria `launch_entries`, `window_layouts` e `automations` com chave estrangeira para `workspaces` (`ON DELETE CASCADE`) | Linhas existentes mantêm id, nome, descrição e `created_at`; colunas novas recebem `''`, `''`, `'[]'`, 0, 0, 0, `''`. |
| 3 | Cria `automation_history` | Histórico novo, sem alterar dados antigos. |
| 4 | Acrescenta `window_layouts.identity_version` (INTEGER, default 0, NOT NULL) e reescreve cada linha `windows` legada acrescentando um `selector` com `legacyWindowId` a partir do antigo `windowId` | Campos antigos de cada janela, incluindo extras, são conservados; `identity_version` passa a 1 nas linhas reescritas. |
| 5 | Cria `layout_profiles` e `match_rules`, com chave estrangeira para `workspaces` (`ON DELETE CASCADE`) | Perfis e regras passam a pertencer ao workspace, não à linha volátil de `window_layouts`; nada é apagado numa recaptura. |
| 6 | Acrescenta a `automations` as colunas `trigger_path`, `trigger_interval_ms`, `consent_given`, `consent_revision`, `consent_revision_at_grant`, `granted_permissions` e `permissions_version`; cria `automation_variables` e `automation_conditions` (FK para `automations`, `ON DELETE CASCADE`, nomes únicos por automatização) | Automatizações v5 são preservadas em modo legado: `permissions_version = 0`, `consent_given = 0`, `consent_revision_at_grant = -1`, `granted_permissions = '[]'`. |

O arranque aplica as migrações pendentes antes de abrir a interface; se falhar, a
aplicação regista `Falha ao inicializar a base de dados: <motivo>` e termina com
código 1. Os ficheiros SQLite e de configuração são criados com permissões `0600` **em modo
best-effort**: se `QFile::setPermissions` falhar, a aplicação regista o aviso
`Falha ao aplicar 0600: <caminho>` e continua (não há garantia absoluta da permissão).

### Rollback em caso de falha

- Qualquer erro numa migração aborta a transacção inteira: nenhuma coluna, tabela ou
  linha fica parcialmente escrita e a lista de versões aplicadas volta ao estado
  anterior. Não existe um botão "desfazer migração" na interface.
- Caso de erro verificado: uma linha `window_layouts.windows` com JSON corrompido
  aborta a migração 4 com `Migração 4: JSON inválido`; `schema_migrations` fica em
  `{1,2,3}`, a coluna `identity_version` não é criada, o texto corrompido e os
  workspaces permanecem intactos. O mesmo padrão é testado com triggers que bloqueiam
  as migrações 4, 5 e 6 (`migration4RollsBackOnFailure`,
  `migration5RollsBackOnFailure`, `migration6RollsBackOnFailure`).
- Recuperação manual: pare a aplicação, reponha a cópia de segurança da base de dados
  (incluindo os ficheiros `-wal`/`-shm`, se existirem) e tente de novo. Se o erro
  persistir, reporte a mensagem exacta no canal de bugs; não edite a base de dados
  com comandos arbitrários sem uma cópia de segurança.

## Exportação JSON — esquemas 1 a 4

| Esquema | Conteúdo acrescentado | Compatibilidade |
|---|---|---|
| 1 | Contexto, entradas de lançamento, disposição de janelas e automatizações | Aceite na importação. |
| 2 | `selector` por janela (identidade persistente: `legacyWindowId`, appId/classe/papel/título) | Aceite; layouts antigos são migrados na importação e pela migração SQLite 4. |
| 3 | `profiles` e `matchRules` no contexto | Aceite; exportação/importação preserva perfis e regras. |
| 4 | Variáveis, condições, gatilhos e permissões de automatização | Aceite; é a versão escrita pela exportação actual. |

A importação rejeita `schemaVersion` fora de `1..4` com mensagem explícita, exige o
campo `format` igual a `org.linuxcontext.workspace`, valida chaves exactas e tipos,
limita o ficheiro a 1 MiB e usa uma transacção: um ficheiro inválido não altera a base
de dados. Campos `desktop`/`screen` por janela são opcionais para aceitar exports
antigos; valores inválidos falham em vez de serem ignorados.

## Antes de actualizar

1. Feche a aplicação (o descarrego do script KWin ocorre no shutdown limpo).
2. Para cada contexto importante, use **Exportar** no cartão e guarde o JSON.
3. Faça também uma cópia do ficheiro `linux-context.sqlite3` e dos ficheiros
   `-wal`/`-shm` do directório `AppDataLocation`.
4. Actualize a aplicação e abra-a: as migrações pendentes aplicam-se sozinhas.
   Confira os contextos, as acções e, se existirem, perfis/regras e automatizações.
5. Se algo falhar, restaure a cópia e reporte o erro com a mensagem exacta.

## Estado da verificação

- `ctest --preset dev`: **21/21**, incluindo `schema-migrations` com os dois slots
  novos de upgrade e recuperação (o número de alvos CTest não mudou).
- `unit-tested`: upgrade v1→v6 com dados preservados, defaults das colunas novas,
  rollback em JSON corrompido e em migrações bloqueadas, migração de layouts legados
  para v4, preservação v4→v5 e v5→v6, e round-trip de exportação/importação.
- **Não verificado:** upgrade a partir de uma base de dados publicada por uma versão
  anterior (essa versão não existe), restauro por perfil em KWin real e migrações
  executadas noutros compositores. Ver `docs/capability-matrix.md` e os quatro graus
  de evidência em `docs/RELEASE_NOTES.md`.
