# Visual validation screenshots

This is the current set of UI screenshots, taken on **2026-12-02** in a
**real Plasma Wayland session** (`WAYLAND_DISPLAY=wayland-1`, 1920x1080, scale 1) using the
`build/dev/bin/linux-context` binary from the `main` tree after Phase 14.

All previous screenshots in this folder were removed and replaced with this set.
References to old names (`p3-*`, `p5-*`, `p7-*`, `p9-*`, `p10t9-*`, `p32*`, `phase13-*`,
`task2-*`, `task5-*`, `dark-*`, `light-*`) in other documents are historical and point to files
that are no longer here.

| File | Page / state shown |
|---|---|
| `01-visao-geral.png` | Overview: empty state for favorites/contexts and a `kwin-wayland` compositor marked as ready. |
| `02-contextos.png` | Contexts: list with one context that has no description, plus search, filters, and the “New context” action. |
| `03-contexto-resumo.png` | Context summary subpage: name, description, tags, and settings. |
| `04-contexto-aplicacoes.png` | Context applications subpage: actions, search, and an empty state. |
| `05-contexto-disposicao.png` | Layout subpage: profiles, user rules, and an empty state. |
| `06-contexto-automatizacoes.png` | Automations subpage: trigger groups, variables, and conditions. |
| `07-plugins.png` | Plugins: empty state showing that no manifests were found. |
| `08-preferencias.png` | Preferences: appearance, actions/shortcuts, and global shortcuts. |

## How these were taken

`grim` fails in this session with `compositor doesn't support the screen capture protocol`.
The screenshots were taken with `spectacle -b -n -o docs/screenshots/<name>.png` (full screen,
1920x1080). Navigation between pages was done through the AT-SPI tree
(`pyatspi`, with `QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`) by using the actions on the sidebar buttons
and the “Quick actions” menu. The UI was not mocked up or stitched together.

To reproduce:

```sh
cmake --build --preset dev
QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 ./build/dev/bin/linux-context
```

Current theme: `System`/dark. This replacement did not capture light-theme variants, 150% scaling,
or dialogs.
