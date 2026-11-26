# Segurança e privacidade

## Princípios

- Local-first: os dados pessoais permanecem no computador.
- Sem conta, cloud ou telemetria obrigatória.
- Sem serviço root e sem `sudo` para utilização normal.
- Princípio do menor privilégio.
- Confirmação explícita para operações destrutivas ou execução de scripts.

## Processos e comandos

- Preferir executar aplicações por ID `.desktop` ou caminho validado.
- Usar `QProcess` com programa e argumentos em campos separados.
- Nunca concatenar texto fornecido pelo utilizador em `sh -c`, `bash -c` ou equivalente.
- Mostrar ao utilizador o executável, argumentos e directório de trabalho antes de executar uma acção personalizada.
- Definir timeouts e permitir cancelar tarefas.
- Não interpretar nomes de aplicações, caminhos ou argumentos como código.

## Plugins

**Nesta fase não é carregado nem executado qualquer código de plugin.** A API é declarativa: só são lidos manifestos JSON de `$XDG_DATA_HOME/linuxcontext/plugins/`. A descoberta rejeita JSON inválido, ID que não seja reverse-DNS válido (mínimo dois rótulos), `apiVersion` diferente de `1` e capacidades fora da lista reconhecida; ficheiros rejeitados são ignorados com aviso nos registos, sem alterar config.

Um plugin descoberto começa **não confiável e desactivado**. `setEnabled` recusa plugins não confiáveis; confiar não activa automaticamente; retirar a confiança desactiva. Confiar só acontece depois de um diálogo que mostra as capacidades declaradas e o aviso de que nenhum código nativo é carregado. Estado de confiança/activação é gravado apenas em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, sem privilégios de root e sem envio para fora do dispositivo.

Um plugin nativo futuro não fica isolado apenas por estar numa pasta de plugins: executaria com os privilégios da conta. A instalação e activação devem continuar a exigir consentimento e a apresentar origem, autor e capacidades; o carregamento exigirá uma decisão de segurança explícita e uma revisão desta secção.

## Importação

- Limitar dimensão de ficheiros de importação: 1 MiB, verificado antes da leitura e outra vez no validador.
- Validar o formato exacto `org.linuxcontext.workspace` e a versão 1 do esquema.
- Rejeitar chaves desconhecidas, tipos incorrectos, datas inválidas e campos obrigatórios em falta.
- Rejeitar caminhos que contenham `..` e argumentos que contenham `;`, `|`, `` ` `` ou `$(`.
- Não executar scripts presentes num ficheiro importado e não construir comandos de shell: os valores importados são apenas dados, guardados com declarações preparadas.
- Importar dentro de uma transacção: qualquer falha anula todas as escritas, deixando os contextos existentes intactos.
- A importação acrescenta um contexto; identificadores repetidos são rejeitados em vez de substituir dados existentes.

## D-Bus e Wayland

- Preferir APIs documentadas.
- Não abrir serviços D-Bus na rede.
- Restringir comunicação local a interfaces e métodos necessários.
- Não contornar prompts de autorização de portais.
- Manter o processo principal sem privilégios elevados.

## Automatizações

- Só são aceites acções tipadas: `launch`, `delay`, `setDesktop` e `openUrl`. Qualquer outro tipo é registado como falha e não é executado.
- Destinos são validados antes da execução: não podem conter `..`, caracteres de shell (`;`, `|`, `` ` ``, `$(`) ou nova linha. URLs só aceitam `http`, `https`, `mailto` e `file` com caminho existente. Nunca se constrói uma linha de comando a partir de dados do utilizador.
- Lançamentos usam o porto `ApplicationLauncher` com programa e argumentos separados; a troca de área de trabalho exige a confirmação configurada e falha explicitamente quando não há backend, em vez de simular sucesso.
- Gatilhos `fileAppeared` e `timer` só executam com consentimento explícito; sem ele a execução é recusada e auditada.
- Cada passo, falha, cancelamento e resultado final fica no histórico SQLite, gravado com declarações preparadas e limitado a 50 execuções. O histórico sobrevive à remoção do contexto porque não usa chave estrangeira para `workspaces`.
- A exportação mantém o esquema 1: parâmetros locais das acções não são incluídos nem interpretados na importação.

## Dados

Guardar a base de dados na localização de dados da aplicação do utilizador. Não guardar tokens, palavras-passe ou segredos em SQLite simples. Se futuramente existir integração com credenciais, avaliar KWallet ou Secret Service.
