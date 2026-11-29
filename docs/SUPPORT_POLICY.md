# Política de suporte — Linux Context 0.1.0

## Princípio

Esta é uma pré-visualização técnica. Só é apresentado como suporte o que foi
executado e observado neste repositório. Detectar um compositor não é reivindicar
suporte, e um adaptador de investigação não é um backend validado. Nenhuma função
normal exige `sudo`, privilégios de root ou alterações globais ao sistema.

## Ambientes

| Ambiente | Estado | Base factual |
|---|---|---|
| Arch / CachyOS + KDE Plasma 6 **Wayland** + KWin 6.8.3 | **Validado** | Sessão real com 1 ecrã físico (`eDP-1`, 1920x1080, escala 1); script `org.linuxcontext.kwin.v2` instalado ao nível do utilizador; ciclo fechar→reabrir→restaurar com títulos estáveis. KWin isolado `--virtual --output-count 2` foi usado apenas para investigação multi-ecrã (`output.name`, `unavailable`, reordenação espacial) — **não** é evidência de dois monitores físicos. |
| Qt 6.12.1 / KF6 6.32.0 / GCC 16.2.1 / CMake 4.5.1 / Ninja 1.13.2 | **Validado** (versões de compilação/teste neste ambiente) | `cmake --preset dev`/`release`, `ctest --preset dev` 22/22, validadores e análise estática; evidência em `docs/TESTING.md` e `docs/DEPENDENCIES.md`. |
| KDE Plasma / X11 | **por validar** | Detectável (`PlasmaX11`), matriz de capacidades vazia; nenhuma sessão X11 exercitada. XWayland serve apenas como comparação, nunca como base de conclusão. |
| GNOME / Wayland | **por validar** | Adaptador `gnome-unsupported`: todas as operações devolvem `Unsupported`; sem extensão do Shell, sem D-Bus e sem sessão GNOME real. |
| Sway / i3 e Hyprland | **por validar** | Adaptadores de investigação somente leitura, lidos por IPC documentado e testados contra servidor falso (`unit-tested`); sem movimento de janelas, sem factory e sem prova de conceito em sessão real. IDs de janela são apenas de sessão. |
| Outros compositores wlroots / `Unknown` | **por validar** | Não detectados de forma fiável; aplicação mantém-se utilizável, sem operações de janela. |

## Capacidades por validar em Plasma Wayland

Mesmo no ambiente validado, os seguintes cenários não têm evidência de execução e
**não** são suporte garantido: dois monitores físicos, escala mista, alteração da ordem
numérica dos ecrãs, desconexão e serial de saída não vazio; `listDisplays` e restauro
por perfil com dois monitores físicos (num único ecrã físico, Fase 9 Task 7, há
`actual compositor verification`); janelas GTK/XWayland/transitórias com perfis;
troca real entre vários desktops; rótulos de estado na UI, reentrância de `Timer` com
intervalo < 60 s e `Weak`/`Probable` em sessão real; execução de plugins e carregamento
de código nativo; conflito de atalho entre processos em dois monitores físicos (observado
em KWin `virtual` na Fase 10 Task 8); alterações no kcm do Plasma enquanto a aplicação
corre; menu em tema escuro ou escala 150 %; Flatpak, GitHub Actions, assinatura de
artefactos, customizações e outras distribuições. O disparo automático de `SessionStart`,
`FileAppeared` e `Timer` foi verificado na aplicação real em Plasma Wayland (Fase 10
Task 7). Consulte `docs/capability-matrix.md` para os quatro graus de evidência
(`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`)
linha a linha.

Quando uma capacidade não está disponível, a aplicação falha explicitamente
(`Unsupported`, `Unavailable`, `PermissionRequired` ou `Failed`) em vez de simular
sucesso. Não há suporte garantido para compositores não validados: o máximo
oferecido é uma mensagem clara e a continuação das funções que não dependem de janelas.

## Canal de bugs

Abra uma issue em **https://github.com/NyaPuma/linux-context/issues**
(endereço derivado do remote real `origin` do repositório). Não há canal privado,
service desk, conta ou telemetria obrigatória; nenhum dado é enviado automaticamente.

### Como reportar

Inclua:

1. Versão da aplicação (`0.1.0`) e do sistema (`cat /etc/os-release`), Qt/KF6 e KWin
   (`LC_ALL=C pacman -Qi qt6-base kirigami`, `kwin_wayland --version` — nesta máquina devolve
   `kwin 6.8.3`; `kwin_x11` não está disponível).
2. Sessão e compositor: `echo "$XDG_SESSION_TYPE"`, `echo "$XDG_CURRENT_DESKTOP"`,
   `echo "$WAYLAND_DISPLAY"`, e o texto mostrado em **Capacidades do compositor**
   (incluindo **Backend: %1 — %2**, **Compositor detectado: %1** e a mensagem de
   backend). Use o botão **Actualizar** antes de reportar.
3. Passos para reproduzir, resultado esperado e resultado obtido, com a mensagem
   exacta da interface ou do terminal. Para automatizações, indique o tipo de gatilho
   e o estado em **Gatilhos registados** / **Histórico de execuções**.
4. Logs locais, se relevantes: saída de `journalctl --user -b`, saída padrão da
   aplicação e, quando aplicável, categorias Qt como
   `QT_LOGGING_RULES="linuxcontext.automation.debug=true"`.
5. Capturas de ecrã, se ajudarem. **Remove sempre segredos, tokens e caminhos
   pessoais** antes de publicar a issue.

Os logs ficam no computador e são enviados apenas se o utilizador decidir anexá-los:
não existe recolha automática nem serviço remoto.

## Identidade e publicação

`Linux Context` é um nome de trabalho. O ID `org.linuxcontext.LinuxContext`, o domínio
`linuxcontext.org` e a identidade de developer nos metadados AppStream são
**provisórios/bloqueados** até confirmação de domínio, marca e colisão de nomes.
Enquanto isso, a publicação formal está bloqueada; não se assume que a identidade
está resolvida. Flatpak, customização e assinatura de artefactos também não foram
executados — não são apresentados como suporte.
