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

Um plugin nativo não fica isolado apenas por estar numa pasta de plugins. Executa com os privilégios da conta. A instalação e activação devem exigir consentimento e apresentar origem e capacidades.

## Importação

- Limitar dimensão de ficheiros de importação.
- Validar schema e versões.
- Rejeitar campos desconhecidos quando possam activar funcionalidades perigosas.
- Não executar scripts presentes num ficheiro importado.
- Não substituir dados existentes sem apresentar um resumo e pedir confirmação.

## D-Bus e Wayland

- Preferir APIs documentadas.
- Não abrir serviços D-Bus na rede.
- Restringir comunicação local a interfaces e métodos necessários.
- Não contornar prompts de autorização de portais.
- Manter o processo principal sem privilégios elevados.

## Dados

Guardar a base de dados na localização de dados da aplicação do utilizador. Não guardar tokens, palavras-passe ou segredos em SQLite simples. Se futuramente existir integração com credenciais, avaliar KWallet ou Secret Service.
