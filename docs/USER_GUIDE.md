# Guia do utilizador — Linux Context 0.1.0

> Pré-visualização técnica. Os dados ficam no computador: não há conta, subscrição,
> sincronização remota nem telemetria. Este guia usa os termos exactos da interface,
> que está em português. O que não foi verificado está assinalado como **por validar**.

## Navegação

A janela tem uma barra lateral persistente com **Visão geral**, **Contextos**, **Plugins** e
**Preferências**. Ao abrir um contexto, aparecem secções do contexto: **Resumo**,
**Aplicações**, **Disposição** e **Automatizações**. Em janelas estreitas a barra lateral
colapsa para ícones ou gaveta; os atalhos `Ctrl+K` (Contextos), `Alt+Left` (voltar no histórico) e `Esc`
(fechar gaveta ou voltar) apoiam a navegação por teclado. Se o contexto seleccionado for removido
ou deixar de existir, a selecção é limpa e a aplicação volta a **Contextos**. A pesquisa e a opção
**Arquivados** mudam a lista sem alterar a identidade do contexto que já está aberto.

## 1. Contextos

Um contexto reúne aplicações, ficheiros, URLs, uma disposição de janelas e automatizações
para uma actividade, projecto ou rotina. A gestão faz-se na página **Contextos**.

| Acção | Onde | Como |
|---|---|---|
| Criar | Botão **Novo contexto** | Diálogo **Criar contexto**: **Nome** (obrigatório), **Descrição (opcional)** e **Criar**. |
| Editar | Botão **Editar** no cartão | Diálogo **Editar contexto**: **Nome**, **Descrição (opcional)**, **Ícone (nome do tema, ex.: folder)**, **Cor de destaque (#RRGGBB ou #RRGGBBAA)** e **Etiquetas (separadas por vírgula)**; **Guardar**. |
| Duplicar | **Duplicar** (cartão ou menu **Acções rápidas**) | Cria uma cópia do contexto. |
| Arquivar / restaurar | **Arquivar** / **Restaurar** no cartão ou no menu; caixa **Arquivados** no topo | Arquivados ficam escondidos da lista principal; marque **Arquivados** para os ver. |
| Favorito | **Favorito**, **Adicionar aos favoritos** ou **Remover dos favoritos** | O nome do contexto passa a começar por `★`. |
| Pesquisar | Campo **Pesquisar contextos...** | Filtra por nome, descrição ou etiquetas. Estados vazios distintos: **Nenhum contexto corresponde à pesquisa.**, **Nenhum contexto corresponde à etiqueta.**, **Nenhum contexto corresponde aos filtros.**, **Só existem contextos arquivados.** e, sem contextos, **Ainda não existem contextos. Cria o primeiro...**. **Mostrar arquivados** inclui os contextos arquivados; **Limpar filtros** repõe pesquisa, favoritos, etiqueta e essa opção. |
| Ordenar | **Subir** / **Descer** no cartão | Muda a ordem manual; os botões são desactivados durante uma pesquisa ou com **Arquivados** marcado. |
| Remover | **Remover** no cartão ou menu | Diálogo **Remover contexto** com aviso de que remove todas as acções, disposições e automatizações; confirme com **Remover**. Não pode ser anulado. |

Na **Visão geral**, a lista de favoritos não acompanha a pesquisa da página Contextos. Contextos
arquivados só aparecem nos favoritos quando **Arquivados** está activo; se não vires um favorito,
abre **Contextos** e verifica essa opção.

Não há botão de desfazer remoção: exporte primeiro os contextos que quer conservar (secção 3).

## 2. Activar um contexto e as suas acções

**Activar contexto** (no cartão, no menu **Acções rápidas** ou por atalho) mostra primeiro a
pré-visualização das acções com os comandos resolvidos — diálogo **Confirmar acções** com
**Executar acções**. O resultado aparece em **Resultados da activação**, uma linha por acção,
com sucesso ou falha; **Cancelar** interrompe uma activação em curso. O timeout de 30 s
aplica-se ao arranque de cada acção, não ao tempo de vida da aplicação lançada.

A página **Acções do contexto** edita as entradas de lançamento:

- Tipos: **Aplicação (.desktop)** (ID `.desktop`, por exemplo `org.kde.kate.desktop`),
  **Ficheiro ou pasta** (caminho local) e **URL** (`http`, `https`, `mailto`, `file`).
- Campos adicionais: **Argumentos separados por vírgula**, **Pasta de trabalho (opcional)**
  e **Ordem da acção**. **Adicionar ou guardar acção**, **Editar acção**, **Remover acção**
  e **Limpar formulário** gerem a lista.
- **Pré-visualização (comandos resolvidos)** mostra o que será executado antes de activar.

Segurança: as entradas `.desktop` são analisadas sem shell. `Exec` com metacaracteres,
shells explícitos ou códigos de campo desconhecidos é recusado; a única excepção é
`flatpak run <id>` com identificador validado. O lançamento usa executável e argumentos
separados — nunca `sh -c`. Aplicação em falta, caminho inválido e timeout são reportados
por item, sem abortar as restantes acções.

## 3. Importar e exportar

- **Importar** (topo) abre um ficheiro **Ficheiros JSON (\*.json)**; **Exportar** no cartão
  guarda um JSON com o mesmo filtro.
- Formato: `org.linuxcontext.workspace`, esquema **4** na exportação; a importação aceita
  esquemas **1, 2, 3 e 4** e rejeita versões futuras com uma mensagem explícita.
- Limite: 1 MiB. O ficheiro é validado (chaves exactas, tipos, caminhos, argumentos e
  referências de condições) antes de escrever; uma importação inválida não altera a base
  de dados.
- Preservação: contexto (nome, descrição, ícone, cor, etiquetas, favorito, arquivado,
  ordem), entradas de lançamento, disposição e selectores de janela (esquema 2),
  perfis e regras do utilizador (esquema 3) e variáveis/condições/gatilhos/permissões
  de automatização (esquema 4). Ver `docs/MIGRATION.md`.

## 4. Disposição de janelas — captura e restauro

No cartão: **Capturar janelas** guarda a disposição actual; **Repor janelas** reaplica-a;
**Editar disposição** abre o **Editor de disposição** com **Perfis**, **Regras de janela**
e **Regras do utilizador**. No editor há **Validar**, **Guardar**, **Adicionar perfil**,
**Restaurar este perfil**, **Remover perfil**, **Adicionar regra**, **Adicionar regra de
correspondência** e os respectivos botões de remoção.

### Limitações reais (não são meras advertências)

- O controlo de janelas está validado **apenas em KDE Plasma 6 / Wayland com KWin 6.8.3** e
  o script `org.linuxcontext.kwin.v3` instalado ao nível do utilizador. Versões anteriores do
  protocolo são recusadas dos dois lados; não há degrade silencioso.
- Noutros ambientes a interface mostra **sem backend validado — capacidades por validar** e
  nenhuma operação de janela é iniciada. O botão **Capacidades do compositor** mostra o
  estado real da sondagem (**A verificar capacidades...**, **Backend %1 pronto**,
  **Backend indisponível**, **Backend não suportado**, **Permissão necessária**,
  **Falha no backend**) e permite **Actualizar**.
- O restauro é **tudo-ou-nada**: se algum selector estiver em falta, fraco, provável ou
  ambíguo, **nenhuma** janela é movida. Só correspondências `Exact`/`High` movem;
  `Weak`/`Probable` e ambiguidades bloqueiam. Há espera limitada (20 s, configurável)
  com progresso `matched/total` e cancelamento; janelas que abrem mais tarde são
  reenviadas até 3 vezes.
- A captura guarda a geometria da moldura (`frameGeometry`), não o estado completo:
  minimização, ecrã inteiro, maximização, actividades ou tiling não são restaurados.
  Janelas não movíveis (por exemplo painéis) devolvem falha explícita.
- Perfis usam saída por nome/serial com índice legado como fallback; regras do utilizador
  usam **igualdade exacta** (sem wildcards/regex). Uma recaptura substitui as regras do
  perfil corrente. Alterações de escala ou topologia entre captura e restauro não são
  reconciliadas.
- **Por validar:** dois monitores físicos, escala mista, `outputSerial` não vazio, janelas
  GTK/XWayland/transitórias e troca real entre vários desktops. `listDisplays` e o **restauro por
  perfil** foram verificados em KWin real num único ecrã físico (Fase 9, Task 7); a gravação do
  rascunho é atómica (`saveLayoutDraft`, uma transacção) e a remoção de perfis/regras está
  disponível na interface. O sintoma de campos escuros no tema `Light` não se reproduziu na
  sessão da Task 6 e a paleta global ficou como protecção declarativa, sem mudança visual
  atribuível. Ver `docs/capability-matrix.md`, ADR-0008 e ADR-0012.
- **Fase 10:** os botões **Remover perfil** e **Remover regra do utilizador** passaram a ter
  descrição acessível; a remoção de um registo gravado continua **sem diálogo de confirmação** e
  recarrega a lista (edições por gravar no editor são perdidas). A matriz de temas foi amostrada
  em Wayland live e a confirmação por atalho continua a seguir a preferência **Pedir confirmação
  antes de activar um contexto** (`docs/evidence/p10-theme-a11y.md`).
- **Fase 11:** os atalhos globais passaram a acompanhar alterações externas anunciadas pelo
  `KGlobalAccel` sem sondagem e sem alterar a configuração do daemon (ADR-0013); a confirmação
  de activação mantém-se. `kscreen-doctor -o` e `wayland-info` confirmaram um único ecrã físico
  (`eDP-1`, `1920x1080@60`, escala 1); dois monitores físicos, escala mista, serial não vazio
  e mudanças dinâmicas de topologia continuam por validar (`docs/evidence/p11-hardware.md`).

## 5. Preferências e atalhos

A página **Preferências** organiza-se em três secções:

- **Aparência**: **Tema** (`System`/`Light`/`Dark`), **Densidade**
  (`Comfortable`/`Compact`) e **Apresentação dos contextos** (`List`/`Grid`). A apresentação é
  persistida e sincronizada entre **Contextos** e **Preferências**.
- **Acções e atalhos**: **Pedir confirmação antes de activar um contexto** e
  **Atalho para activar o primeiro contexto (ex.: Ctrl+Alt+L)** — sequência inválida
  produz **Sequência de teclas inválida.**; **Vazio desactiva o atalho**. O atalho local
  só actua enquanto a janela da aplicação tiver foco. Sem confirmação, o botão **Activar**
  e o atalho executam as acções sem pré-visualizar o comando resolvido; a validação do
  lançador continua activa.
- **Atalhos globais por contexto**: um campo por contexto (**Atalho global para %1**,
  **Vazio desactiva**, **Limpar**). Funcionam sem foco na aplicação e usam o
  `kglobalacceld` da sessão KDE (`KF6::GlobalAccel`). Não há atalho por omissão;
  duplicados internos e sequências ocupadas por outras aplicações são recusados, não
  roubados. **Os atalhos globais não contornam a confirmação**: activam pelo mesmo fluxo
  de pré-visualização/confirmação das preferências — com a opção activa, aparece
  **Confirmar acções** → **Executar acções**. A persistência depende do `kglobalacceld`;
  Desde a Fase 11, alterações externas anunciadas pelo `KGlobalAccel` são espelhadas em tempo
  real sem polling nem escrita no daemon (ADR-0013). A observação real foi feita em KWin isolado
  (`virtual`), pelo que o kcm da sessão live e o estado interno da janela permanecem por validar.

## 6. Plugins declarativos

A página **Plugins** mostra manifestos JSON descobertos em
`$XDG_DATA_HOME/linuxcontext/plugins/*.json` (limite 256 KiB): nome, versão, autor,
licença, **Versão da API: 1**, **Capacidades declaradas**, **Origem** e estado
(**Não confiável — desactivado**, **Confiável e activo**, **Confiável, desactivado**).

**Confiar...** abre um aviso e grava a confiança no perfil do utilizador; confiar não
activa o plugin, e **Retirar confiança** desactiva-o. **Activar plugin** liga-o.
**Nesta fase os plugins são apenas metadados declarativos em ficheiros JSON. Nenhum
código é carregado ou executado.** O executável `plugin_tool` valida manifestos
(`--validate`) e gera um template (`--template`); exemplos em `examples/plugins/`.
Ver `docs/PLUGIN_DEVELOPMENT.md` e ADR-0010.

## 7. Automatizações

A página **Automatizações** edita sequências por contexto:

- **Nome da sequência**, com tipos de acção **Atraso**, **Lançar aplicação**,
  **Abrir URL** e **Área de trabalho**. Os botões **Mover acção para cima** e **Mover acção
  para baixo** alteram a ordem; os limites da sequência desactivam a direcção impossível.
- **Gatilho e consentimento**: tipos **Manual**, **Início de sessão**,
  **Ficheiro criado** (com **Caminho do ficheiro**) e **Temporizador** (com
  **Intervalo (ms)**). Gatilhos automáticos exigem **Autorizar este gatilho**;
  alterar a configuração revoga o consentimento —
  **Configuração alterada: consentimento revogado. Autoriza e guarda novamente.**
  O painel **Revisão de consentimento: %1 (autorizada na revisão %2).** mostra a revisão
  autorizada. **Início de sessão** regista todas as automatizações activas com
  consentimento válido, em todos os workspaces — é o **arranque da aplicação, não o login do
  sistema**. Na Fase 10 estes três gatilhos foram observados na aplicação real com dados
  isolados (`docs/evidence/p10-automation-triggers.md`).
- **Variáveis** `Text`/`Number`/`Path` com substituição `${nome}` nos destinos das
  acções; reservados `lc.*` são só de leitura. **Condições** por identificador com
  `Equals`/`NotEquals`/`IsSet`/`IsUnset`; sem condições, todas as acções correm.
  Cada acção lista **Condições (IDs)** e **Permissões exigidas**.
- **Permissões concedidas**: cada acção declara o que exige; registos legados mantêm
  o modo antigo (`permissionsVersion` 0, *fail-closed*). **Pedir confirmação antes de
  executar** vale para **Área de trabalho**, que não tem backend e falha
  explicitamente após confirmação.
- **Guardar sequência**, **Pré-visualizar**, **Executar sequência** / **Executar guardada**
  e **Cancelar**. **Automatizações guardadas** oferece **Editar**, **Autorizar para
  executar** e **Executar**. **Gatilhos registados** e **Histórico de execuções** (até
  50 runs) mostram o estado; **Repetir** só aceita execuções `Completed`, cria novo
  UUID e tem cooldown de 5 s. Execuções de automatizações guardadas com a origem gravada
  (migração 7) são repetíveis mesmo após reinício do motor: a repetição relê a automatização
  actual da BD, incluindo o consentimento corrente. Rascunhos não são repetíveis e o
  histórico legado sem origem gravada é recusado (ADR-0012).

**Disparos observados em execução real (2026-11-29):** em Plasma Wayland, com perfil e base de
dados isolados, **`Início de sessão`** executou uma vez por arranque da aplicação (não por login
do sistema, nem ao gravar outra automatização, nem ao abrir uma segunda instância);
**`Ficheiro criado`** executou uma vez por ficheiro novo, não duplicou com notificações repetidas
da pasta e voltou a executar depois de apagar e recriar o ficheiro; **`Temporizador`** executou
a cada 60 s. Alterar a configuração revoga o consentimento e bloqueia os disparos seguintes,
embora uma execução já iniciada termine; gravações e fechos não acumulam timers nem observadores.
Evidência com horas, IDs e estados em `docs/evidence/p10-automation-triggers.md`. Ainda
`unverified` na sessão real: os rótulos de estado em **Gatilhos registados** (a árvore de
acessibilidade falhou) e a reentrância do temporizador com intervalo inferior a 60 s, que é
`unit-tested`. Ver ADR-0009.

## 8. Resolução de problemas

| Sintoma | Explicação e acção |
|---|---|
| **Backend indisponível** / **Backend não suportado** / **sem backend validado — capacidades por validar** | Sessão não-Plasma Wayland, KWin < 6, protocolo diferente, script não instalado/carregado ou agente D-Bus não registado. Abra **Capacidades do compositor** e **Actualizar**. O script é instalado ao nível do utilizador, sem `sudo`; o backend não inventa sucesso. |
| **Falha no backend** | Timeout (3 s), payload inválido, janela desaparecida ou não movível. Repita a captura/reposição; janelas transitórias e não normais são excluídas de propósito. |
| Aplicação em falta nos resultados | O ID `.desktop` não existe ou o ficheiro/caminho é inválido. Corrija em **Acções do contexto** e use **Pré-visualizar**. |
| Nenhuma janela se move, com aviso de ambiguidade | Várias janelas correspondem ao mesmo selector. O restauro falha fechado: edite **Regras de janela**/**Regras do utilizador** no **Editor de disposição** e use **Restaurar este perfil**. |
| Monitor em falta (nome/serial) | O alvo de saída devolve `unavailable` e a janela não é movida; o índice legado é apenas fallback. Perfis com nome/serial desactualizados precisam de recaptura. Dois monitores físicos e escala mista não foram validados. |
| Segunda instância não abre | Comportamento intencional: levanta a primeira janela e termina sem erro. O KWin pode recusar a mudança de foco; o efeito garantido é sinal + `show`/`raise`. |
| Atalho global não persiste | Depende do `kglobalacceld` da sessão KDE; verifique o serviço e **Preferências → Atalhos globais por contexto**. |

Para reportar um problema, use `https://github.com/NyaPuma/linux-context/issues` e as
instruções de `docs/SUPPORT_POLICY.md`. Não envie dados sensíveis: não há telemetria nem
recolha automática de logs.
