# Capturas de validação visual

Conjunto actual de capturas da interface, recolhido em **2026-12-02** numa sessão
**Plasma Wayland real** (`WAYLAND_DISPLAY=wayland-1`, 1920x1080, escala 1) com o binário
`build/dev/bin/linux-context` da árvore `main` após a Fase 14.

Todas as capturas anteriores deste directório foram removidas e substituídas por este
conjunto. Referências a nomes antigos (`p3-*`, `p5-*`, `p7-*`, `p9-*`, `p10t9-*`,
`p32*`, `phase13-*`, `task2-*`, `task5-*`, `dark-*`, `light-*`) noutros documentos são
históricas e apontam para ficheiros que já não existem aqui.

| Ficheiro | Página / estado verificado |
|---|---|
| `01-visao-geral.png` | Visão geral: estado vazio de favoritos/contextos e compositor `kwin-wayland pronto`. |
| `02-contextos.png` | Contextos: lista com um contexto sem descrição, pesquisa, filtros e acção «Novo contexto». |
| `03-contexto-resumo.png` | Subpágina Resumo do contexto: nome, descrição, etiquetas e configuração. |
| `04-contexto-aplicacoes.png` | Subpágina Aplicações do contexto: acções, pesquisa e estado vazio. |
| `05-contexto-disposicao.png` | Subpágina Disposição: perfis, regras de utilizador e estado vazio. |
| `06-contexto-automatizacoes.png` | Subpágina Automatizações: grupos de gatilho, variáveis e condições. |
| `07-plugins.png` | Plugins: estado vazio com indicação de manifestos ausentes. |
| `08-preferencias.png` | Preferências: aparência, acções/atalhos e atalhos globais. |

## Como foram obtidas

`grim` falha nesta sessão com `compositor doesn't support the screen capture protocol`.
As capturas foram obtidas com `spectacle -b -n -o docs/screenshots/<nome>.png` (ecrã
completo, 1920x1080). A navegação entre páginas foi feita pela árvore AT-SPI
(`pyatspi`, com `QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`) usando as acções dos botões da
barra lateral e do menu «Acções rápidas»; não houve montagem ou simulação de interface.

Para repetir:

```sh
cmake --build --preset dev
QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 ./build/dev/bin/linux-context
```

Tema actual: `System`/escuro. Não foram capturadas variantes de tema claro, escala
150 % nem diálogos nesta substituição.
