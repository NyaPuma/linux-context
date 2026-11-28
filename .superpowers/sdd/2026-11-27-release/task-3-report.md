# Task 3 — Documentação de utilizador e versão (relatório)

- Data: 2026-11-28
- Ramo: `phase8-release`, HEAD de partida `97bb239`
- Ficheiros criados: `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`,
  `docs/SUPPORT_POLICY.md`, este relatório.
- Ficheiros alterados: `README.md`, `docs/RELEASE_CHECKLIST.md`.
- Sem dependências novas; nenhum código C++/QML alterado; nenhum subagente.

## O que foi feito

1. **`docs/USER_GUIDE.md`** — fluxos reais com os termos da interface (confirmados nos
   ficheiros `src/qml/*.qml`): **Novo contexto**, **Editar contexto**, **Duplicar**,
   **Arquivar**/**Restaurar**, **Adicionar aos favoritos**, **Pesquisar contextos...**,
   **Subir**/**Descer**, **Importar**/**Exportar**, **Remover** com confirmação;
   **Acções do contexto** (`Aplicação (.desktop)`, `Ficheiro ou pasta`, `URL`,
   argumentos/pasta de trabalho, **Pré-visualização (comandos resolvidos)**);
   captura/reposição com **Capacidades do compositor**, restauro tudo-ou-nada,
   recusa de ambiguidades, `Exact`/`High` vs `Weak`/`Probable`, espera de 20 s,
   geometria da moldura apenas, limitações de multi-monitor/GTK/XWayland/transitórias,
   `listDisplays` e restauro por perfil `unit-tested`; **Preferências** com tema,
   densidade, apresentação, confirmação e atalho local; **Atalhos globais por contexto**
   (`KF6::GlobalAccel`, sem roubo de conflitos, confirmation preservada pelo mesmo
   fluxo **Confirmar acções** → **Executar acções**); plugins declarativos com confiança
   explícita e nenhum código executado; automatizações (gatilhos, consentimento por
   revisão, variáveis `${nome}`, condições por id, permissões, repetição de `Completed`,
   histórico de 50 runs); resolução de problemas para backend indisponível, aplicação
   em falta, janela ambígua e monitor em falta.
2. **`docs/RELEASE_NOTES.md`** — 0.1.0 como pré-visualização técnica, capacidades
   validadas vs por validar, os quatro graus de evidência
   (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`)
   com o que cada um prova e não prova, ausência de conta/telemetria, e
   identidade/reverse-DNS/domínio **provisórios/bloqueados**.
3. **`docs/MIGRATION.md`** — migrações SQLite 1→6 a partir de `database.cpp` e do teste
   de upgrade; compatibilidade de exportação JSON `org.linuxcontext.workspace` esquemas
   1–4; preservação de workspaces/acentuação, entradas, layouts/selectors, perfis/regras
   e automatizações em modo legado; transacção única e rollback (ex.: `Migração 4:
   JSON inválido` mantém `{1,2,3}`); procedimento de exportação antes de actualizar;
   explicação explícita de que **não existe BD v1 publicada** — o upgrade usa fixture
   representativa construída no teste.
4. **`docs/SUPPORT_POLICY.md`** — Plasma 6/Wayland (KWin 6.8.3) validado; Plasma X11,
   GNOME, Sway/i3, Hyprland, `Unknown` e cenários não exercitados marcados
   `por validar`/`unverified`; canal de bugs `https://github.com/NyaPuma/linux-context/issues`,
   derivado de `git remote -v` (`origin https://github.com/NyaPuma/linux-context.git`);
   sem conta/telemetria; guião de reporte com logs e aviso de dados sensíveis; sem
   garantias para compositores não verificados; identidade provisória.
5. **`README.md`** — dois itens verificados (teste de upgrade; documentação) e ponteiros
   para os quatro documentos novos. **`docs/RELEASE_CHECKLIST.md`** — data/Ramo
   actualizados; identidade marcada **bloqueada**; guia/notas/migração e canal de bugs
   marcados `[x]` com ficheiros; contagem CTest corrigida para **21/21** (com o
   histórico 11/11 e 19/19 mantido como tal); upgrade v1→v6 registado com a ressalva de
   não existir BD publicada; nova secção de evidência das Tasks 1–3.

## Comandos e resultados

| Comando | Resultado |
|---|---|
| `git remote -v` | `origin https://github.com/NyaPuma/linux-context.git` (fetch/push) — base do canal de bugs |
| `ctest --preset dev` | `100% tests passed out of 21`, `Total Test time (real) = 16.36 sec` |
| `git diff --check` | limpo |
| Leitura de `src/qml/*.qml`, `src/infrastructure/database.cpp`, `src/application/workspace_serializer.cpp`, `tests/tst_schema_migrations.cpp`, ADRs, matriz de capacidades e relatórios das Tasks 1–2 | terminada antes de escrever; todos os factos nos documentos vêm dessas fontes |

Sem alterações de código, não foi necessário rebuild; baseline 21/21 mantido.

## Riscos / carry-forwards

- A documentação afirma apenas o que foi verificado; nomes de domínio/ID continuam
  provisórios e os cenários não exercitados permanecem `por validar`/`unverified`.
- A Task 4 ainda vai alterar `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md` e
  `docs/RELEASE_CHECKLIST.md` (processo de release + QA final); os seus resultados
  devem ser concatenados sem apagar a evidência destas Tasks 1–3.
- `docs/RELEASE_PROCESS.md` ainda não existe (criação prevista na Task 4), por isso
  as notas de versão não o referenciam como existente.
