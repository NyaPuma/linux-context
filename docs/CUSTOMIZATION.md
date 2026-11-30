# Personalização e extensibilidade

A personalização deve ser uma característica de produto, não uma colecção de opções dispersas.

## 1. Personalização da interface

Prever:

- temas claro, escuro e seguir o sistema;
- cores de destaque e ícones por contexto;
- densidade compacta/confortável;
- grelha ou lista;
- ordem e agrupamento de contextos;
- atalhos globais configuráveis;
- visibilidade de painéis e acções rápidas;
- preferências de confirmação para cada tipo de acção.

Usar Kirigami/Qt Quick Controls como base. Criar componentes próprios apenas onde a experiência do produto o justificar. Evitar hard-code de cores: usar tokens e cores do tema.

### Estado implementado

A página **Preferências** já permite escolher:

- tema `System`, `Light` ou `Dark` (cores lidas dos esquemas `Breeze Light` / `Breeze Dark` através de `KColorScheme`);
- densidade `Comfortable` ou `Compact` (espaçamentos e tamanho do título);
- apresentação dos contextos em `List` ou `Grid`;
- confirmação antes de activar um contexto;
- atalho local para activar o primeiro contexto;
- atalho global por contexto (gravado com `KF6::GlobalAccel`), via secção «Atalhos globais por
  contexto» em Preferências — sem atalho por omissão.

Cada cartão de contexto tem também um botão «Acções rápidas» e um menu por clique direito com
activar, capturar, repor, favorito, duplicar, arquivar/restaurar e remover. As acções usam os
mesmos diálogos e invokables dos botões, incluindo a confirmação de activação e de remoção. Ver
ADR-0010.

As preferências são guardadas apenas no ficheiro do utilizador `~/.config/linuxcontextrc`, grupo `[General]`, com as chaves `theme`, `density`, `viewMode`, `confirmBeforeActivate` e `shortcut`. Valores inválidos lidos do ficheiro caem nos valores por omissão (`System`, `Comfortable`, `List`, confirmação activa, sem atalho). Não há escrita global, telemetria ou sincronização.

**Atenção:** desactivar a confirmação remove também a pré-visualização do comando resolvido (executável, argumentos e directório de trabalho). Nesse modo, o botão “Activar contexto” e o atalho executam as acções directamente, sem abrir a janela “Confirmar acções”. A validação no lançador continua activa, mas o utilizador deixa de ver o que vai ser executado antes da execução. O valor por omissão é confirmação activa e não deve ser alterado sem perceber este efeito.

**Limitações conhecidas:** a chave `shortcut` em `~/.config/linuxcontextrc` continua a ser o atalho **local** (só actua com a janela em foco); os atalhos globais são gravados pelo `kglobalacceld` do KDE e aparecem em Preferências, não nesse ficheiro. Não há atalho global por omissão, sequências ocupadas por outras aplicações são recusadas sem as roubar e a activação por atalho global passa pelo mesmo diálogo de pré-visualização/confirmação. Desde a Fase 11, alterações externas anunciadas pelo `KGlobalAccel` são espelhadas em tempo real sem sondagem nem escrita no daemon (ADR-0013); a evidência real é em KWin isolado (`virtual`), pelo que o kcm da sessão live continua por validar. Cada contexto guarda **uma única** sequência global: `sync()` lê apenas a primeira devolvida pelo `KGlobalAccel` e ignora as restantes. Arquivar ou remover um contexto limpa o atalho desse contexto — não é preservado para uma eventual restauração. O estilo `org.kde.desktop` usa a paleta global do Plasma para alguns controlos e os diálogos modais são janelas separadas, pelo que esses elementos não mudam quando o tema da aplicação é alterado; a aplicação aplica a paleta escolhida à paleta do `QApplication` e aos tokens `Kirigami.Theme` das páginas.

## 2. Personalização dos contextos

Cada contexto deverá poder declarar:

- nome, descrição, ícone, cor e etiquetas;
- aplicações, argumentos e directórios de trabalho;
- ficheiros, pastas e URLs;
- layout de janelas e destino por monitor;
- área de trabalho virtual preferida;
- automatizações ao activar e desactivar;
- comportamento quando uma aplicação não está instalada;
- ordem de lançamento e atrasos entre acções.

## 3. Modelo de plugin

### Estado implementado (Task 10)

A API é **apenas declarativa**: a aplicação lê metadados de manifestos JSON e **não carrega nem executa código de plugin nesta fase**. Não existem pontos de extensão executáveis, bibliotecas dinâmicas nem scripts de plugin.

Cada manifesto em `$XDG_DATA_HOME/linuxcontext/plugins/*.json` (por omissão `~/.local/share/linuxcontext/plugins/`) deve fornecer:

- `id`: identificador reverse-DNS com pelo menos dois rótulos (ex.: `org.example.clock`);
- `name`, `version`, `author`, `license`: texto obrigatório;
- `apiVersion`: actualmente só a versão `1` é compatível;
- `capabilities`: lista de capacidades reconhecidas — `workspace.read`, `workspace.write`, `window.list`, `window.move`, `desktop.switch`, `app.launch`, `automation.run`;
- `description`: opcional.

Exemplo:

```json
{
  "id": "org.example.clock",
  "name": "Relogio de foco",
  "version": "1.2.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": 1,
  "capabilities": ["window.list", "app.launch"],
  "description": "Mostra a hora no contexto"
}
```

Manifestos com ID inválido, `apiVersion` incompatível, capacidade desconhecida, tipos errados ou JSON inválido são rejeitados e ignorados na descoberta (com aviso no registo da aplicação). A origem apresentada na interface é o caminho do ficheiro descoberto.

A página **Plugins** lista origem, autor, licença, versão da API e capacidades. Confiar exige confirmar um diálogo com aviso explícito; confiar **não activa** o plugin. A confiança e o estado de activação ficam apenas em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc` (grupos `[Plugins][id]`), sem root, telemetria ou sincronização. Retirar a confiança desactiva-o imediatamente.

Ferramentas e exemplos já estão disponíveis: `build/dev/bin/plugin_tool --validate <ficheiro>`
(valida com o mesmo analisador e limite de 256 KiB) e `--template <id> <nome>` (gera um manifesto
inicial), além dos exemplos em `examples/plugins/`; ver `docs/PLUGIN_DEVELOPMENT.md`.

Ainda por fazer: configuração declarativa de plugins, acções tipadas, documentação de política de
erros/timeouts e — numa fase futura, com consentimento e revisão de segurança — carregamento de
plugins nativos. Plugins nativos executam código com os privilégios do utilizador e devem continuar
a ser tratados como software de confiança.

## 4. Importação e exportação

Usar um formato declarativo versionado. Exemplo conceptual:

```json
{
  "format": "org.linuxcontext.workspace",
  "schemaVersion": 1,
  "workspace": {
    "name": "Desenvolvimento",
    "description": "Projectos e ferramentas de código",
    "launchEntries": [],
    "windowLayout": null,
    "automations": []
  }
}
```

A importação deve validar tamanho, versão, tipos, paths, argumentos e acções permitidas antes de modificar a base de dados. A importação deve ser transaccional.

## 5. Configuração avançada

Preferências simples podem ser editadas na interface. Para utilizadores avançados, considerar um modo de edição de configuração com validação, documentação dos campos e botão de reverter. Não expor opções internas sem explicar o seu efeito.
