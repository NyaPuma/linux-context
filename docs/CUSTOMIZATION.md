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
