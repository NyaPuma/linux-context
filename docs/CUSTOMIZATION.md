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
- atalho para activar o primeiro contexto.

As preferências são guardadas apenas no ficheiro do utilizador `~/.config/linuxcontextrc`, grupo `[General]`, com as chaves `theme`, `density`, `viewMode`, `confirmBeforeActivate` e `shortcut`. Valores inválidos lidos do ficheiro caem nos valores por omissão (`System`, `Comfortable`, `List`, confirmação activa, sem atalho). Não há escrita global, telemetria ou sincronização.

**Atenção:** desactivar a confirmação remove também a pré-visualização do comando resolvido (executável, argumentos e directório de trabalho). Nesse modo, o botão “Activar contexto” e o atalho executam as acções directamente, sem abrir a janela “Confirmar acções”. A validação no lançador continua activa, mas o utilizador deixa de ver o que vai ser executado antes da execução. O valor por omissão é confirmação activa e não deve ser alterado sem perceber este efeito.

**Limitações conhecidas:** o atalho configurável é local (actua enquanto a janela tem foco); o registo de atalhos globais com `KF6::GlobalAccel` ainda não foi feito. O estilo `org.kde.desktop` usa a paleta global do Plasma para alguns controlos e os diálogos modais são janelas separadas, pelo que esses elementos não mudam quando o tema da aplicação é alterado; a aplicação aplica a paleta escolhida à paleta do `QApplication` e aos tokens `Kirigami.Theme` das páginas.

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

## 3. Modelo de plugin futuro

Não criar a API de plugins na primeira fase. Primeiro identificar pontos de extensão reais e estabilizar contratos.

Quando existir uma API, cada plugin deve fornecer:

- identificador reverse-DNS;
- nome, versão, autor, licença e compatibilidade da API;
- capacidades solicitadas;
- configuração declarativa;
- acções tipadas e documentação;
- política de erros e timeouts.

Plugins nativos executam código com os privilégios do utilizador. A interface deve mostrar origem, autor, permissões e avisos antes da instalação/activação.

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
