# ADR-0005 — Detecção local de compositor e matriz de capacidades honesta

- Estado: aceite
- Data: 2026-11-26
- Relacionado: ADR-0002, ADR-0004, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`

## Contexto

O ADR-0004 validou um backend para Plasma Wayland. Wayland não oferece uma API universal para
enumerar ou posicionar janelas de outras aplicações, e a existência de um IPC num compositor não
prova os casos de uso do produto. Sem detecção explícita, a aplicação poderia apresentar o estado
do backend KWin num sessão GNOME/Sway/Hyprland e dar a impressão de suporte que não existe.

## Decisão

1. `DesktopEnvironment::detect()` devolve `Compositor { PlasmaWayland, PlasmaX11, GnomeWayland,
   Sway, Hyprland, Unknown }` e lê **apenas** variáveis de ambiente locais:
   `HYPRLAND_INSTANCE_SIGNATURE`, `SWAYSOCK`, `XDG_CURRENT_DESKTOP`, `XDG_SESSION_TYPE` e
   `WAYLAND_DISPLAY`. Sinais próprios do compositor precedem o nome declarado; sem sinal
   utilizável, devolve `Unknown` em vez de adivinhar.
2. `CompositorBackends::capabilities(Compositor)` é uma matriz explícita: só `PlasmaWayland`
   recebe as cinco capacidades do ADR-0004. `PlasmaX11`, `GnomeWayland`, `Sway`, `Hyprland` e
   `Unknown` recebem um conjunto vazio até existir prova de conceito e matriz publicada.
3. Nenhuma acção de janela (`listWindows`, `captureLayout`, `restoreLayout`) é iniciada sem
   backend validado. `ActivationService` usa a matriz para bloquear a sondagem e cruza as
   capacidades declaradas pelo backend com as da matriz; a interface mostra o compositor
   detectado e «sem backend validado — capacidades por validar».
4. Detecção não implica suporte: GNOME, Sway e Hyprland não são anunciados como suportados nesta
   versão. A documentação distingue «detectável» de «validado em sessão real».
5. Não são introduzidas dependências, comandos externos, acesso remoto, root ou chamadas D-Bus
   na detecção.

## Alternativas consideradas

- Detectar por nomes de serviços D-Bus do compositor: não é fiável para todos os casos e
  exigiria sondagem de serviços; rejeitado para a detecção (a sondagem do backend validado
  continua no KWin, ADR-0004).
- Confiar apenas em `XDG_CURRENT_DESKTOP`: Sway e Hyprland podem não publicar um valor
  canónico; rejeitado.
- Anunciar capacidades por «família» (wlroots, por exemplo): implicaria partilhar suporte não
  provado entre compositores; rejeitado.
- Fixar o compositor na interface: impede portabilidade e esconde o estado real; rejeitado.

## Consequências

- O core continua independente do compositor; adicionar um backend exige prova de conceito,
  matriz de capacidade documentada, teste e actualização do roadmap — não basta detectar o nome.
- Sessões sem variáveis utilizáveis são `Unknown` e recebem a mesma mensagem honesta dos
  compositores por validar.
- A detecção reflecte o ambiente ao arranque: mudanças de sessão exigem reinício da aplicação.
- Nenhuma capacidade de janela é oferecida fora do backend KWin validado.

## Verificação

`tests/tst_desktop_environment.cpp` cobre combinações simuladas das cinco variáveis, a precedência
dos sinais próprios e a matriz vazia para compositores sem prova de conceito. Em 2026-11-26, na
sessão real (`XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP=KDE`, `WAYLAND_DISPLAY=wayland-1`),
`detect()` devolveu `PlasmaWayland`; a interface apresentou «Backend kwin-wayland pronto» e as
cinco capacidades. Com `XDG_CURRENT_DESKTOP=GNOME` simulado, apresentou «Compositor GNOME /
Wayland detectado; sem backend validado — capacidades por validar» e nenhuma capacidade de janela.
