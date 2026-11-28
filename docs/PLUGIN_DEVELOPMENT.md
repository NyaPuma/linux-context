# Desenvolvimento de plugins

A API de plugins do Linux Context é **declarativa**. Um plugin é apenas um ficheiro JSON com
metadados; **nenhum código nativo é carregado ou executado** (ADR-0001, `SECURITY_AUDIT.md`).
Os exemplos em `examples/plugins/` são dados, não programas: copie um deles como ponto de partida.

## Manifesto

O ficheiro deve ser um objecto JSON com os seguintes campos:

| Campo | Tipo | Regra |
| --- | --- | --- |
| `id` | string | Obrigatório. Reverse-DNS com pelo menos dois rótulos, começando por letra; letras, dígitos, `_` e `-` permitidos; sem espaços nem `../`. Máximo 255 caracteres. Ex.: `org.exemplo.relatorio`. |
| `name` | string | Obrigatório. Nome curto visível na interface. |
| `version` | string | Obrigatório. Versão do plugin, ex.: `0.1.0`. |
| `author` | string | Obrigatório. Autor ou organização. |
| `license` | string | Obrigatório. Identificador da licença, ex.: `MIT`. |
| `apiVersion` | número | Obrigatório. Tem de ser `1`. Versões futuras exigem uma nova versão da API. |
| `capabilities` | array de string | Obrigatório. Lista de capacidades declaradas; nomes fora da lista conhecida são rejeitados. |
| `description` | string | Opcional. Texto apresentado na página **Plugins**. |

Capacidades reconhecidas na API 1: `workspace.read`, `workspace.write`, `window.list`,
`window.move`, `desktop.switch`, `app.launch`, `automation.run`. Declare apenas o que descreve
realmente o plugin: a lista é mostrada ao utilizador no diálogo de confiança.

Exemplo mínimo:

```json
{
  "id": "org.exemplo.relatorio",
  "name": "Relatório",
  "version": "0.1.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": 1,
  "capabilities": ["workspace.read"]
}
```

## Ferramenta de linha de comando

O alvo CMake `plugin_tool` (gerado em `build/dev/bin/plugin_tool`) usa exactamente o mesmo analisador
`PluginManifest::parse` e a mesma constante `PluginManifest::maxManifestBytes` (256 KiB) da
aplicação. Assim, `--validate` aplica o mesmo limite de tamanho e as mesmas regras de campo da
descoberta:

```sh
plugin_tool --validate examples/plugins/read-only.json   # exit 0 se válido, 1 se inválido
plugin_tool --template org.exemplo.relatorio "Relatório"  # escreve JSON na saída padrão
```

`--validate` imprime o erro e o caminho do ficheiro na saída de erro quando falha, incluindo
ficheiros acima de 256 KiB (a CLI lê o tamanho antes de `readAll()`). `--template` valida `id` e
`name` com o mesmo analisador, usa `version=0.1.0`, `license=MIT`, `apiVersion=1`,
`capabilities=["workspace.read"]` e `author=$USER` (ou `desconhecido` se `USER` estiver vazio).
Nenhum argumento ou argumento inválido termina com `exit 1`. A ferramenta não carrega nem executa
código de plugin. A rejeição de **IDs duplicados** é feita apenas na descoberta, que compara vários
ficheiros; a CLI valida um manifesto de cada vez e não mantém esse conjunto.

## Instalação e confiança

1. Coloque o manifesto em `$XDG_DATA_HOME/linuxcontext/plugins/` com extensão `.json` (por omissão
   `~/.local/share/linuxcontext/plugins/`). Ficheiros com mais de 256 KiB ou com ID duplicado são
   ignorados com aviso nos registos.
2. Na página **Plugins**, o plugin descoberto aparece **não confiável e desactivado**, com origem,
   autor e capacidades. Reveja estes dados antes de continuar.
3. Confiar exige confirmação explícita num diálogo de aviso. Confiar **não activa** o plugin.
4. Active o plugin separadamente. Retirar a confiança desactiva-o automaticamente.
5. O estado fica apenas em `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, com permissões restritas ao
   utilizador. Não há root, rede, telemetria nem sincronização remota.

Como não há execução de código nesta fase, confiar e activar apenas regista a aceitação dos
metadados; não abre permissões de sistema nem executa acções automáticas. Qualquer futuro suporte
a plugins nativos exigirá uma decisão de segurança explícita, uma nova versão de API e a revisão de
`docs/SECURITY.md`.
