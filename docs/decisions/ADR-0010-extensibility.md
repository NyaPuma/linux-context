# ADR-0010 — Extensibilidade da Fase 6: atalhos globais, acções rápidas e plugins declarativos

- Estado: aceite
- Data: 2026-11-28
- Relacionado: design e plano em `docs/superpowers/specs/2026-11-27-extension-completion-design.md`,
  `docs/ROADMAP.md` (Fase 6), ADR-0001, ADR-0006, ADR-0007, ADR-0009,
  `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/PLUGIN_DEVELOPMENT.md`

## Contexto

A Fase 6 deixava três lacunas: o atalho de activação era apenas app-local, não havia menu de
acções rápidas e a API de plugins tinha metadados e confiança mas nenhuma ferramenta para autores.
A fronteira de segurança de ADR-0001 mantém-se: manifestos são dados, nunca código executado.
Não havia necessidade de nova dependência, daemon próprio, root, rede ou telemetria.

## Decisão

### 1. Atalhos globais com `KF6::GlobalAccel`

`GlobalShortcutManager` (camada Application) cria um `QAction` por contexto com objectName estável
`linux-context-workspace-<uuid>` e usa `KGlobalAccel` para registar, ler e remover sequências.
A gravação é feita em **Preferências**, por contexto; **nenhum atalho é atribuído por omissão**.
`sync(workspaceIds)` é chamado no arranque e após `modelReset` (criar/remover/arquivar/importar):
regista acções com `Autoloading` para restaurar o que o utilizador gravou e remove as acções dos
contextos ausentes. A remoção individual usa `removeAllShortcuts()`; o destructor apenas desliga as
ligações `triggered` e elimina os `QAction`, deixando o `SetInactive` do KGlobalAccel preservar a
configuração para o próximo arranque. `unregisterAll()` existe só para limpeza explícita nos
testes: limpa sequências, mantém os `QAction` e não é usado na remoção/arquivação em produção.

**Confirmação preservada.** O manager não chama `ActivationService`: emite
`globalActivationRequested(workspaceId)`. `Main.qml` encaminha esse sinal para
`root.activateWorkspace()`, exactamente o mesmo caminho do botão Activar — pré-visualização e
diálogo de confirmação continuam a respeitar `confirmBeforeActivate`. Nenhuma activação acontece
"pelo meio" do registo do atalho.

**Política de conflitos.** Sequências inválidas e duplicados internos são recusados com mensagem;
um atalho já ocupado por outra aplicação é recusado por
`KGlobalAccel::isGlobalShortcutAvailable(sequence, component)` — nunca se rouba a tecla. Regravar a
mesma sequência do próprio contexto é idempotente. Depois de registar, o manager relê
`KGlobalAccel::shortcut(action)` e reporta a sequência que o daemon manteve, falhando se não
houver nenhuma. No restauro (`sync()`) não se consulta disponibilidade: o KGlobalAccel já resolveu
conflitos externos, e uma colisão interna genuína é resolvida removendo a sequência desse contexto
com aviso. Persistência depende do `kglobalacceld` do KDE e do componente
`QCoreApplication::applicationName()`; não há ficheiro próprio nem sincronização remota.

**Alternativas rejeitadas:** biblioteca externa de hotkeys (nova dependência, comportamento
Wayland inconsistente) e registo de atalho só dentro da app (já existia, não cobre "global").

### 2. Acções rápidas e menu contextual

O delegado do cartão em `Main.qml` ganhou um botão «Acções rápidas» e um menu por clique direito
com sete itens em ordem estável: Activar, Capturar, Repor, Favorito, Duplicar, Arquivar/Restaurar,
Remover. Os botões existentes chamam as mesmas funções, para botão e menu não divergirem. Cada
função apenas encaminha para invokables e diálogos já existentes: activação pela pré-visualização/
confirmação e remoção pelo diálogo de remoção. QML não acrescenta regras de negócio nem estado;
os rótulos de favorito/arquivo reflectem o estado actual, os nomes são acessíveis,
`activeFocusOnTab` está presente e as cores vêm dos tokens Kirigami.

### 3. API de plugins declarativa, com ferramentas e exemplos

`PluginManifest::parse` continua a ser a única fonte de validação: ID reverse-DNS (≤ 255), campos
obrigatórios, `apiVersion` exactamente 1 e lista fechada de capacidades. `PluginRegistry` descobre
`$XDG_DATA_HOME/linuxcontext/plugins/*.json`, rejeita ficheiros acima de **256 KiB** e IDs
duplicados, e guarda confiança/activação em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`.
`tools/plugin_tool.cpp` reutiliza o mesmo analisador e a mesma constante de limite
(`PluginManifest::maxManifestBytes`) em `--validate` (exit 0/1, erro legível) e `--template`
(id/nome validados, `author=$USER` ou `desconhecido`, `apiVersion=1`, `workspace.read`).
`examples/plugins/read-only.json` e `automation.json` são manifestos válidos para copiar.
A CLI não conhece o conjunto de ficheiros descobertos: a rejeição de IDs duplicados pertence apenas
à descoberta. **Nenhum plugin é carregado ou executado**; confiar e activar apenas regista a
aceitação de metadados. Mudanças futuras exigem nova versão de API e nova decisão de segurança.

## Consequências e limitações

- Os quatro graus de evidência de ADR-0007 mantêm o significado: `unit-tested` (manager e CLI, com
  persistência e despacho D-Bus exercitados), `simulated backend` (substituição do virtual
  `isGlobalShortcutAvailable`; nenhum roubo de tecla entre processos reais), `actual compositor
  verification` (apenas menu e diálogos em Plasma Wayland real, capturas `task2-*.png`); o smoke
  de arranque sem erros de runtime não é verificação de compositor, e a persistência é
  `unit-tested` com `kglobalacceld` vivo (sem Plasma Wayland). `unverified` (conflito real entre
  processos na sessão live, alteração feita no kcm **dentro do processo GUI** enquanto a app corre
  — **superseded por ADR-0013** para os sinais D-Bus, com evidência `virtual` no helper e sem
  polling —, plugins executados, navegação por setas dentro do menu, tema escuro e escala 150 % no
  menu).
- A persistência depende do KDE (`kglobalacceld`). **Superseded by ADR-0013:** antes de ADR-0013,
  uma mudança externa feita no kcm enquanto a app corria não era relecta em tempo real — era
  necessário reiniciar ou gravar um valor diferente. Desde ADR-0013, os sinais D-Bus do daemon são
  espelhados em runtime, sem escrita no daemon pelo handler. Regravar a sequência igual é
  idempotente por desenho. Cada contexto suporta uma sequência: `sync()` usa apenas a primeira
  devolvida pelo daemon; arquivar/remover um contexto limpa o seu atalho sem o preservar.
- `grim` não funciona nesta sessão; as capturas `task2-*` foram obtidas com o backend `screenshot2`
  do `kwin-mcp`. Algumas observações AT-SPI da Task 2 não têm artefacto cometido (os nomes e estados
  estão no relatório da Task 2, as imagens cobrem o menu e as confirmações).
- A Fase 7 (outros compositores) **não** foi iniciada: só deve começar com provas de conceito reais
  por ambiente. A execução de plugins nativos continua fora do âmbito.
  > **Superseded by ADR-0011 / ADR-0012:** Fase 7 fechada com adaptadores de investigação
  > `unverified`; nenhum compositor não-KWin foi provado em sessão real.

## Reconciliação da Fase 11 (2026-11-30)

- Os quatro graus de evidência de ADR-0007 mantêm-se; `virtual` (KWin isolado, inclui o helper
  de atalhos e o probe `pyatspi` da Fase 11) não é um quinto grau nem prova de monitor físico.
  Nesta fase foi confirmada uma única saída física `eDP-1` (`docs/evidence/p11-hardware.md`).
- O QuickTest entrou no CTest como `qml-layout-editor` (3 casos; suíte **23/23** em dev e release),
  sem pixel-diff e sem alterar a decisão sobre plugins declarativos ou execução de código nativo.
- As runs de CI `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
  `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` terminaram 19/19 `success`,
  mas precedem a Fase 11; o CI do código actual deste branch não correu.
