# ADR-0007 — Instância única, matching global e endurecimento local

- Estado: aceite
- Data: 2026-11-27
- Relacionado: ADR-0004, ADR-0006, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/capability-matrix.md`, design da Fase 3.2
- Atualização RC (2026-11-29): decisões e desfecho da Fase 9 em `docs/decisions/ADR-0012-release-candidate.md`; o texto abaixo regista a decisão original.

## Contexto

A Fase 3.2 validou o comportamento real em Plasma Wayland e encontrou quatro lacunas: uma segunda
instância registava `org.linuxcontext.Agent` e mostrava «Backend indisponível»; o matcher sequencial
declarava ambiguidade local mesmo quando existia uma atribuição global única; o agente D-Bus aceitava
payloads e chamadores sem verificação; e os ficheiros locais dependiam do `umask`. Este ADR regista as
decisões tomadas e, sobretudo, o que foi e não foi verificado.

## Decisão

### 1. Instância única com `Raise()`

1. Registar `org.linuxcontext.App`, objecto `/linuxcontext/app`, interface `org.linuxcontext.App1`,
   com o método `Raise()`, antes de qualquer inicialização do backend.
2. Se o nome estiver ocupado, a nova instância chama `Raise()` com timeout curto e termina com
   código 0. Não regista `org.linuxcontext.Agent`, não mostra «Backend indisponível» e não interfere
   com a primeira instância. Sem barramento de sessão o guard não consegue exclusivar e o arranque
   continua.
3. `Raise()` emite `raiseRequested`; o QML liga o sinal a `root.show()`, `root.raise()` e
   `root.requestActivate()` (apresentação apenas, sem regras de negócio no QML).
4. **Limite de aceitação:** o efeito garantido é o sinal e a janela mostrada/elevada. O KWin pode
   recusar a transferência de foco por prevenção de roubo de foco em Wayland; mudar a janela activa
   **não** é uma promessa desta decisão. O teste unitário confirma a emissão; a sessão real confirmou
   o handler, mas não a mudança de foco.
5. A propriedade do agente e do script pertence à primeira instância. Quando o processo termina, o
   D-Bus liberta o nome. No shutdown limpo (`aboutToQuit`) a aplicação desregista objecto/serviço e
   descarrega **apenas** o script que ela própria carregou, usando o caminho completo devolvido por
   `loadScript`/`isScriptLoaded` como `pluginName` em
   `org.kde.kwin.Scripting.unloadScript`. O nome curto `linux-context` não identifica o script para
   o compositor. Scripts de terceiros não são tocados. Um `SIGTERM`/crash não executa esse caminho.
6. `Raise()` **não** tem verificação de UID: ao contrário do agente, só pede `show`/`raise` da janela
   da própria aplicação, sem expor dados, completar pedidos nem executar comandos. O barramento de
   sessão é por UID e o efeito restante é apenas uma perturbação visual; a mudança de janela activa
   continua ao critério do KWin. Decisão registada e risco aceite, não uma omissão: um processo com
   acesso ao mesmo barramento pode provocar esse `raise`. A evidência live está em
   `docs/evidence/p32-single-instance.md`.

Alternativa rejeitada: `QLocalServer` — não distingue sessões e exigiria outro protocolo.

### 2. Matching global, tudo-ou-nada

- `WindowMatcher::match()` continua a devolver um `WindowMatch` por selector, na ordem de entrada.
- A atribuição global é construída como grafo bipartido com **apenas arestas `Exact`/`High`**.
  Selectores são ordenados por número de arestas (menos primeiro) e depois por índice. A pesquisa
  escolhe a atribuição com melhor perfil lexicográfico (`Exact` > `High` > ausente); dois óptimos com
  o mesmo perfil produzem `ambiguous` e nenhuma janela é movida. `Weak`/`Probable` nunca entram no
  grafo e apenas são reportados como não resolvidos; não é devolvido um emparelhamento parcial.
- `legacyWindowId` continua a gerar aresta `Exact` (soberania do formato antigo), mas não
  significa «`Exact` vence sempre»: com uma única janela contestada, o perfil lexicográfico segue a
  ordem determinística dos selectores, pelo que um `High` anterior pode ficar com a janela
  (teste `singleContestedWindowUsesSelectorOrderNotExactPriority`).
- Limites determinísticos: orçamento de 100 000 estados, memoização até 100 000 entradas e
  1 000 000 exames de aresta por chamada. Ao esgotar, a pesquisa degrada para `ambiguous`
  conservador: falha explícita, nunca movimento de janela errada. Não há medição de RSS em sessão
  real; o limite de trabalho é a garantia de tempo e o limite de memoização a garantia de memória.
- Aumentar a confiança de `Probable` foi rejeitado: quebraria a regra de não mover janelas alheias.

### 3. Endurecimento D-Bus e ficheiros

- `PushState`/`PushResult`/`push` rejeitam payloads UTF-8 acima de 64 KiB **antes** de
  `QJsonDocument::fromJson` (erro `InvalidArgs` quando vêm do barramento). `NextCommand()` passa
  pelo mesmo controlo de peer antes de ler/esvaziar a fila.
- A verificação de UID usa `QDBusContext::calledFromDBus()` no **objecto exportado** (não no
  adaptador, para não herdar `QDBusContext` e `QDBusAbstractAdaptor` no mesmo tipo):
  `serviceOwner()` → `serviceUid()` comparado com `getuid()`. Falha na consulta ou UID diferente
  produz `AccessDenied` e aviso. Chamadas directas em processo (testes) continuam permitidas. Não
  há polkit, segredo partilhado nem rede; processos com o **mesmo UID** continuam autorizados.
- `0600` explícito no SQLite principal e em `-wal`/`-shm` após `open()` e migrações, e nos ficheiros
  KConfig após `sync()`; falha ao aplicar é avisada. O script KWin é a excepção deliberada (`0644`)
  porque o compositor precisa de o ler; a instalação recusa symlinks e limita o recurso a 64 KiB.
- Limites conhecidos, não disfarçados: `-wal`/`-shm` recriados depois de checkpoint herdam o
  `umask`; uma pasta de dados partilhada permite substituição de ficheiros por quem nela pode
  escrever. Um chamador D-Bus com UID estrangeiro real não foi exercitado (o utilizador não tem
  `CAP_SETUID`); o ramo de recusa é testado com UID sintético injectado.

## Graus de evidência (usar sempre estes quatro nomes)

| Grau | O que é | Exemplo nesta fase | O que **não** prova |
|---|---|---|---|
| `unit-tested` | C++ / Qt Test com backend falso e compositor simulado | `ctest` 15/15 em dev e release; testes de matching global, `Raise()`, UID sintético, 64 KiB e `0600` | Comportamento do KWin real |
| `simulated backend` | Harness que simula o compositor/backend sem janela real | `tests/js/kwin-restore-atomicity.cjs` (`workspace`/`callDBus` falsos), adaptadores D-Bus falsos nos testes C++ | Geometria, `output.name` e D-Bus reais |
| `actual compositor verification` | KWin 6.8.3 real, com janelas reais | Sessão live Plasma Wayland (1 ecrã físico `eDP-1`): ciclo fechar→reabrir→restaurar; KWin virtual isolado com 2 ecrãs: `output.name`, `unavailable` e reordenação espacial | Dois monitores físicos, escala mista, foco ganho por `Raise()` |
| `unverified` | Sem execução observada | Dois monitores físicos, `outputSerial` não vazio, ordem numérica dos ecrãs, desconexão/reconexão, GTK/XWayland/transitórias, chamador com UID estrangeiro real, Flatpak/CI | Nada — não deve ser afirmado como suporte |

KWin virtual isolado é um **sub-grau** de `actual compositor verification`: há compositor real,
janelas reais e `output.name` real, mas os ecrãs são virtuais e a fonte de comandos é simulada. Por
isso não prova dois monitores físicos nem escala mista — a limitação acompanha sempre a evidência.
Quando um resultado usa compositor real com a **fonte de comandos** simulada (caso do agente Python
no teste de dois ecrãs), continua no grau `actual compositor verification`, com a ressalva acima.
Nenhum resultado de backend falso é promovido a verificação real.

## Consequências

- A segunda instância deixa de ser um erro visível: levanta a primeira e sai; o agente continua a
  pertencer-lhe. A política de foco do compositor continua a limitar `Raise()`.
- O restauro com vários selectores sobrepostos pode agora ter solução global única sem baixar o
  limiar de confiança; empates genuínos e orçamento esgotado falham de forma explícita.
- Superfície D-Bus e ficheiros locais ficaram com limites verificáveis por teste; riscos que não
  podem ser exercitados nesta máquina estão registados como `unverified`, não como sucesso.
- A disposição final de cada achado de segurança está em `docs/SECURITY_AUDIT.md`; os comandos e
  saídas reais da QA final em `docs/TESTING.md`.
