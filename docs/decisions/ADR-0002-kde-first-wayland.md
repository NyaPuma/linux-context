# ADR-0002 — KDE Plasma Wayland como primeiro backend

- Estado: aceite para investigação e MVP
- Data: 2026-11-26

## Contexto

A aplicação precisa de activar contextos e, futuramente, recuperar disposições de janelas. Wayland não fornece uma API universal para aplicações externas controlarem janelas de forma arbitrária.

## Decisão

Começar por KDE Plasma 6/Wayland e implementar a integração através de mecanismos documentados do KWin. O core não deve depender directamente de tipos KWin.

## Consequências

- É possível validar um fluxo real num ambiente específico antes de generalizar.
- A primeira versão não deve afirmar suporte completo a GNOME, Sway ou Hyprland.
- Cada backend deve anunciar capacidades e limitações.
- O core continua utilizável para guardar contextos e lançar aplicações mesmo sem suporte de gestão de janelas.
