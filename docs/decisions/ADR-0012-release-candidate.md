# ADR-0012 — Release candidate: persistência, permissões, repetição e evidência

- Estado: aceite como decisão técnica de RC; publicação permanece bloqueada
- Data: 2026-11-29
- Relacionado: ADR-0007, ADR-0008, ADR-0009, `docs/superpowers/specs/2026-11-29-release-candidate-design.md`,
  `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`

## Contexto

A Fase 9 levou o projecto a um estado técnico de release candidate para Plasma 6/Wayland sem
publicar artefactos, criar tag, assinar, mudar identidade (`Linux Context`,
`org.linuxcontext.LinuxContext`, `linuxcontext.org`) ou versão (`0.1.0`, pré-visualização técnica).
Os ADR-0007/0008/0009 registam as decisões originais das fases anteriores; este ADR regista apenas
as decisões novas e o seu desfecho verificado, sem reescrever as anteriores. Todos os comandos,
saídas e capturas estão em `docs/TESTING.md`.

## Decisão

### A1 — Rascunho de layout numa única transacção

`WorkspaceRepository::saveLayoutDraft(workspaceId, profiles, rules)` executa todos os DELETE/INSERT
numa única transacção SQLite, com rollback em qualquer falha (incluindo `commit()`) e erro
devolvido ao chamador. IDs inválidos ou pertencentes a outro workspace são regenerados no modelo
antes da chamada, e o `workspaceId` da chamada é sempre autoritativo. **Perfis/regras ausentes do
rascunho não são apagados**: a remoção explícita já existia (`removeProfile`/`removeUserRule`) e
continua limitada ao workspace da chamada. A prova de atomicidade usa um gatilho SQLite num teste
para abortar a segunda escrita — não uma flag de failure injection em produção (`unit-tested`).
Decisão alternativa rejeitada: várias transacções independentes, que não seriam atómicas.

### A2 — Permissões apertadas sem alterar o `umask`

A pasta de dados da aplicação (`AppDataLocation`, e não os pais controlados pelo utilizador) é
criada/ajustada para `0700` e um symlink nessa pasta é rejeitado com erro de inicialização. O ficheiro
SQLite principal, `-wal`/`-shm` e os ficheiros KConfig após `sync()` ficam com `0600`; falhas ao
aplicar permissões são reportadas. Os sidecars são pré-criados quando possível. **Não se altera a
umask global do processo** (decisão A2 do design): o risco residual é que sidecars recriados pelo
SQLite depois da última reaplicação voltem a depender da umask corrente. Essa limitação é
documentada em `docs/SECURITY_AUDIT.md` e não é apresentada como protecção existente. Verificação:
testes de permissão/symlink e traço `strace` mostrando `chmod` apenas na pasta da aplicação.

### B1 — Repetição persistente com a automatização actual

A migração 7 acrescenta `source_workspace_id` e `source_automation_id` a `automation_history`
(`DEFAULT ''`). `saveRun()` persiste esses ids para execuções de automatizações guardadas; rascunhos
ficam com origem vazia. `repeat(runId)` exige `Completed`, origem gravada, automatização existente
na BD, `enabled`, consentimento **actual**, permissões e acções válidos — falha fechada com mensagem
em português e novo UUID no run criado.

Decisão do builder-check: `repeat()` usa sempre o estado gravado corrente da automatização
(`enabled` + `consentValid()`), **ignorando o booleano da execução original**. Assim é possível
repetir depois de revogar e voltar a consentir explicitamente. O mesmo vale no caminho em sessão.
Histórico legado sem origem e rascunhos não são repetíveis (`repeatable: false`). Dados guardados
são a automatização e as origens do run; um rascunho é apenas uma proposta de edição, sem registo
para releitura nem repetição. `SessionStart` continua a significar **arranque da aplicação Linux
Context**, nunca login do sistema (ADR-0009 §2 inalterado).

### B2 e B3 — Gatilhos e leitura de consentimento

`FileAppeared` usa a pasta-mãe canonicalizada, revalida caminho e symlinks antes de disparar
(inclusive trocas de pasta por symlink), deduplica eventos e avisa quando `addPath()` falha.
`Timer` valida limites e substitui timers antigos com o mesmo id. Consentimento revogado impede o
disparo (`unit-tested`; nenhum disparo automático foi provocado no compositor).

Decisão B3: `consentValid()`/`allowedNow()` foram medidos com `QElapsedTimer` em teste
(0,115 ms/leitura, 50 leituras de consentimento + 50 da BD). Como o custo é muito inferior a
1 ms, **mantêm-se leituras síncronas** para preservar a revogação imediata; não foi introduzida
assincronicidade sem evidência.

### C — Restauro real: âmbito da evidência

O procedimento real em Plasma Wayland (Task 7) repetiu fechar→reabrir→restaurar com janelas
lançadas apenas pelo procedimento: novos IDs/PIDs, geometria exacta antes/depois, `windowAdded`
no D-Bus e capturas. `listDisplays` devolveu `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`,
`serialNumber:""`; o restauro por perfil foi exercitado por auto-selecção (**Repor janelas**) e
por ID (**Restaurar este perfil**) num único ecrã físico. É `actual compositor verification`
apenas para esse âmbito.

Decisão do builder-check sobre a barreira C: procurar restauro por perfil com geometria exacta num
KWin virtual de dois ecrãs; como a sessão live não permitiu reiniciar e o `kwin-mcp` instalado não
expõe `output_count`, ficou registada a evidência parcial real acima e **dois monitores físicos,
escala mista, `outputSerial` não vazio e restauro multi-ecrã permanecem `unverified`**. Não se
declara RC completo nesse ponto. Os casos `Weak`/`Probable`/ambiguidade continuam `unit-tested`.

### D — Tema `Light`: alcance limitado

Decisão do builder-check: investigar no compositor real e corrigir primeiro o sintoma documentado,
alargando a outras páginas apenas se o mesmo sintoma for observado. Na sessão desta Fase 9 o
sintoma histórico («campos escuros no tema `Light`») **não se reproduziu** com o binário actual;
com `org.kde.desktop` os campos já eram legíveis antes da alteração. Foi declarado `palette`
explícito e global na `ApplicationWindow` (uma ligação, não uma repetição por campo) como
**protecção declarativa** da paleta, sem reformulação ampla. Não foi observada qualquer mudança
visual atribuível a essa ligação: as capturas provam legibilidade nos dois temas, não a causa.
Não se afirma, portanto, que o bug do tema `Light` foi corrigido.

### E — CI completo

O workflow passou a configurar, compilar e testar **dev e release**, acrescentou `qmllint` com
fallback de caminho (`/usr/lib/qt6/bin/qmllint`) e validação de todos os manifestos de exemplo com
`plugin_tool --validate`. Formatação, `clang-tidy`, metadados e checagens JSON/YAML existentes
foram mantidos sem suprimir avisos novos. Verificado localmente (21/21 em ambos os presets e
saídas dos passos do workflow); a execução do GitHub Actions continua `unverified`.

## Graus de evidência e bloqueios

Os quatro graus de ADR-0007 mantêm o mesmo significado. Nesta fase: `unit-tested` para A1/A2/B1/B2,
B3 e E local; `actual compositor verification` para C num ecrã físico; `unverified` para dois
monitores físicos, escala mista, `outputSerial` não vazio, topologia dinâmica, casos
`Weak`/`Probable`/ambiguidade em sessão real, gatilhos automáticos no compositor, outros
compositores e CI remoto. A mudança visual do tema `Light` não foi observada (D).

A classificação completa de cada bloqueio como `verified`, `partial` ou `blocked` está em
`docs/RELEASE_CHECKLIST.md` e `docs/RELEASE_PROCESS.md`. A publicação continua bloqueada por
identidade/domínio, POCs reais por compositor, Flatpak/CI remoto/assinatura e pelos itens
`unverified` acima — nenhuma tag, assinatura ou release foi criada nesta fase.

## Consequências

A RC reúne correcções verificadas por teste e uma evidência real limitada a um ecrã do Plasma
Wayland. As decisões antigas não são revogadas: A1 substitui apenas a limitação de escrita parcial
registada em ADR-0008, A2 detalha o limite de `umask` de ADR-0007, B1 encerra a limitação de
repetição após reinício de ADR-0009, e B2/B3/E acrescentam endurecimento, medição e CI sem
alterar contratos. Os próximos passos seguros são a validação em dois monitores físicos/escala
mista e a prova de conceito por compositor, antes de qualquer publicação ou execução de plugins
nativos.
