# Design — Fase 3.2: validação real e endurecimento

- Data: 2026-11-27
- Estado: aceite (utilizador delegou decisões)
- Relacionado: ADR-0004, ADR-0005, ADR-0006, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`

## Intenção

A Fase 3.1 provou o comportamento com backend falso e sondou o backend KWin, mas não executou um
ciclo real fechar→relaçar→restaurar, não resolveu a exclusividade do nome D-Bus e deixou achados
de segurança por endereçar. Esta fase valida a implementação em uso real e corrige esses点 antes da
Fase 4.

## Objectivos

- Procedimento de integração reproduzível com aplicações reais em Plasma Wayland.
- Atribuição global única no matching, mantendo `Weak`/`Probable` incapazes de mover janelas.
- Política de instância única testada, com `Raise()` e limpeza de serviço/script no shutdown.
- Endurecimento D-Bus (peer UID, limite de bytes) e permissões `0600` de ficheiros locais.
- Investigação de multi-monitor com API documentada e sessão KWin de dois ecrãs quando disponível.

## Não objectivos

- Editor visual de layouts (Fase 4), backends GNOME/Sway/Hyprland, execução de plugins.
- Afirmar suporte multi-monitor sem evidência de sessão com dois ecrãs.
- Reformulação não relacionada da interface.

## Abordagens e decisões

### 1. Matching global

O algoritmo sequencial actual (`window_matcher.cpp:97-155`) pode rejeitar um layout com atribuição
global única: um selector com dois candidatos `High` é declarado ambíguo antes de um segundo
selector, que só corresponde a um deles, ser considerado.

Decisão: construir um grafo bipartido com **apenas arestas `Exact`/`High`**; ordenar selectores por
número de arestas (menos primeiro) e depois por índice; procurar a atribuição perfeita com melhor
perfil lexicográfico de confiança (Exact > High). Se existirem duas atribuições com o mesmo perfil
melhor, o resultado é `Ambiguous` e nada é movido. `Weak`/`Probable` nunca entram no grafo — apenas
são reportados como não resolvidos. Limite: até 256 janelas, pesquisa com poda e memoização. Soberania
do legado preservada: `legacyWindowId` gera aresta `Exact`.

Decisão do autor (builder-check Q3): `match()` continua a devolver **um `WindowMatch` por selector**;
selectores sem atribuição no emparelhamento perfeito recebem `None` com motivo
(`ambiguous`/`no-candidate`/`missing-application`/`unresolved`). Não é devolvido um emparelhamento
parcial: o restauro tudo-ou-nada e o `layoutProgress` mantêm-se inalterados. A atribuição global só
é usada para decidir quais as arestas `Exact`/`High` que podem ser promovidas a `matchedWindowId`.

Alternativa rejeitada: aumentar a confiança de `Probable` para melhorar a taxa de sucesso — isso
quebraria a regra de não mover janelas não relacionadas.

### 2. Instância única

Decisão: registar `org.linuxcontext.App` (objecto `/linuxcontext/app`, interface
`org.linuxcontext.App1`) com método `Raise()` anti-segundo-processo. Se o serviço já estiver
ocupado, a nova instância chama `Raise()` com timeout curto e termina com código 0, sem registar
`org.linuxcontext.Agent` e sem mostrar «Backend indisponível». O agente continua a ser propriedade
da primeira instância; quando o processo termina (inclusive por crash), o D-Bus liberta o nome.
No shutdown limpo, a primeira instância desregista os objectos e tenta descarregar **apenas** o
script que carregou, usando o **caminho completo** devolvido por `loadScript`/`isScriptLoaded` como
`pluginName` em `org.kde.kwin.Scripting.unloadScript`, sem afectar outros scripts (ADR-0007 §1.5).
Decisão do autor (builder-check Q1): `Raise()` tem efeito observável — emite um sinal
`raiseRequested` ligado no QML a `root.show()`, `root.raise()` e `root.requestActivate()`. A
aceitação é **sinal emitido e janela mostrada/elevada**, não mudança de janela activa: o KWin pode
recusar a transferência de foco por prevenção de roubo de foco em Wayland, e esse comportamento é
política do compositor. O teste unitário confirma a emissão do sinal; a verificação em sessão real
não deve afirmar que a janela ficou activa.

Alternativa rejeitada: `QLocalServer` — não distingue sessões e exigiria outro protocolo.

### 3. Segurança

- `KWinAgentAdaptor::push/PushState/PushResult`: rejeitar payloads acima de 64 KiB antes de
  `fromJson`; verificar `QDBusConnectionInterface::serviceOwner()` e UID do chamador igual ao UID do
  processo. Decisão do autor (builder-check Q2): usar `QDBusContext::calledFromDBus()` — chamadas
  directas em processo (testes) continuam permitidas; chamadas D-Bus com UID diferente são recusadas.
  Sem polkit, sem rede.
- Decisão do autor (builder-check Q5): `0600` explícito no ficheiro SQLite principal e em `-wal`/`-shm`
  após abertura e após migração, e nos ficheiros KConfig após `sync()`. O script KWin permanece `0644`
  porque o compositor precisa de o ler; esta exclusão é documentada na auditoria.
- Eventos malformados continuam rejeitados; adicionar testes de payload gigante e chamador inválido
  onde o barramento permitir simulação.
- Migração 4 já é transaccional; documentar disposição final de cada achado residual da auditoria.

### 4. Validação real e multi-monitor

- Decisão do author (builder-check Q4): o ciclo real corre na **sessão ao vivo**, mas apenas com
  janelas abertas pelo próprio procedimento (Konsole + Dolphin lançados por nós); nenhuma janela do
  utilizador é fechada. Procedimento `docs/INTEGRATION_PROCEDURE.md`: iniciar app, criar contexto,
  capturar, fechar essas janelas, activar, observar `windowAdded` e geometria final com KWin,
  registar captura e saída.
- Usar MCP `kwin-mcp` para observar janelas/capturas; nunca substituir por backend falso.
- Para dois ecrãs: tentar sessão KWin virtual com `output_count=2`, executando o mesmo backend com
  `XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`. É KWin real, mas virtual — a documentação
  deve dizer exactamente isso e não «dois monitores físicos».
- Se a sessão virtual não permitir o script/agente, reportar como não validado, sem sucesso fingido.

## Verificação

Todos os testes existentes (14 alvos) devem continuar a passar em dev e release. Novos testes para
atribuição global, adversarial overlapping, instância única, limites D-Bus e permissões. Executar
clang-format/tidy/clazy/qmllint/validadores, capturas claro/escuro nas escalas disponíveis, e um
ciclo real fechar→reabrir→restaurar com evidência guardada.
