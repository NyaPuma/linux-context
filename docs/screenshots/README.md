# Capturas de validação visual

Este directório guarda capturas da interface em sessão **Plasma Wayland real**
(KWin 6.8.3, ecrã `eDP-1` 1920x1080), recolhidas em 2026-11-26.

| Ficheiro | Estado verificado |
|---|---|
| `dark-capabilities.png` | Tema escuro, painel de capacidades expandido com os cinco estados reais devolvidos pelo backend `kwin-wayland`. |
| `dark-editor-error.png` | Tema escuro, diálogo de edição com nome, descrição, ícone, cor e etiquetas; erro de cor inválida visível dentro do diálogo. |
| `dark-preview-empty.png` | Tema escuro, contexto sem acções: estado vazio explícito na pré-visualização. |
| `light-main.png` | Tema claro (`BreezeLight` através de `XDG_CONFIG_HOME` isolado), lista com ícone, cor de destaque e etiquetas. |
| `light-scaled-150.png` | Tema claro com `QT_SCALE_FACTOR=1.5`: sem clipping ou sobreposição, texto longo elidido correctamente. |

## Como foram obtidas

`grim` falha nesta sessão com `compositor doesn't support the screen capture protocol`.
As capturas foram obtidas com o backend `screenshot2` do MCP `kwin-mcp`
(`session_connect` → `screenshot`), que funciona nesta sessão e devolve coordenadas
lógicas. As imagens são recortes da janela da aplicação, não do ambiente completo.

Para repetir sem alterar a sessão do utilizador:

```sh
cmake --build --preset dev
./build/dev/bin/linux-context
```

Tema claro isolado:

```sh
mkdir -p /tmp/lc-light-config
printf '[General]\nColorScheme=BreezeLight\nColorSchemeHash=\n' > /tmp/lc-light-config/kdeglobals
XDG_CONFIG_HOME=/tmp/lc-light-config ./build/dev/bin/linux-context
```

Escala 150 %: acrescentar `QT_SCALE_FACTOR=1.5` ao comando anterior.

`qmllint` não está instalado neste ambiente; a sintaxe QML foi validada pelo
`qmlcachegen` executado durante `cmake --build --preset dev` e pela execução real.
