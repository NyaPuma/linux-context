# Notas de versão — Linux Context 0.1.0

- Data: 2026-11-30 (actualizado com a release candidate, a Fase 10 e a Fase 11; sem alteração de versão)
- Estado: **pré-visualização técnica**, não versão final. Número de versão mantido por
  decisão explícita; não há artefactos publicados, assinados ou pacotes nativos.
- Ambiente de validação: CachyOS/Arch, Qt 6.12.1, KDE Frameworks 6.32.0, Plasma Wayland,
  KWin 6.8.3, GCC 16.2.1, CMake 4.5.1, Ninja 1.13.2.

## O que esta versão inclui

Gestão local de contextos (criar, editar, duplicar, ordenar, pesquisar, favoritar,
arquivar, remover com confirmação); entradas de lançamento para aplicações `.desktop`,
ficheiros e URLs com pré-visualização; importação/exportação JSON versionada
(`org.linuxcontext.workspace`, esquema 4, aceita 1–4); editor visual de disposições com
perfis por saída e regras de correspondência; captura/restauro de janelas em Plasma
Wayland via script `org.linuxcontext.kwin.v2`; personalização (tema, densidade, vista,
confirmação, atalho local); atalhos globais por contexto com `KF6::GlobalAccel`;
automatizações com variáveis, condições, gatilhos com consentimento, permissões e
histórico; API de plugins declarativa e CLI `plugin_tool`; instância única, limites D-Bus
e permissões `0600` em SQLite/KConfig (best-effort: se `QFile::setPermissions` falhar, regista
o aviso `Falha ao aplicar 0600: <caminho>` e continua). A Fase 9 acrescentou pasta de dados
`0700` com symlink rejeitado e falha explícita (ADR-0012 A2).

Qualidade nesta versão: `ctest --preset dev` **21/21** na Fase 8, **22/22** após a Fase 10
acrescentar o harness JS ao CTest e **23/23** em dev e release após a Fase 11 acrescentar
`qml-layout-editor` (3 casos de teste QML); teste completo de upgrade de
uma base de dados v1 representativa até v6 e de rollback em linha de layout corrompida;
auditoria de dependências com saída real de `pacman -Qi` em `docs/DEPENDENCIES.md`.
Comandos e saídas completos de build, estática e validadores em `docs/TESTING.md` e
`docs/evidence/`; o estado item a item está em `docs/RELEASE_CHECKLIST.md`.

## Capacidades validadas

- **Gestão e persistência:** modelos e repositório SQLite com migrações transaccionais
  1→6; serialize/importação versionada; `unit-tested` e interface exercitada em
  sessão Plasma Wayland real (estados vazios, edição, confirmações, menu de acções rápidas).
- **Lançamento:** comandos resolvidos sem shell; sucesso, falha, aplicação em falta e
  timeout reportados por item.
- **Janelas:** ciclo real fechar→reabrir→restaurar em Plasma Wayland (KWin 6.8.3) com
  títulos estáveis; sondagem num KWin **virtual** com dois ecrãs (`output.name`,
  `unavailable` com nome ausente, reordenação espacial); atribuição global um-para-um
  e recusa de mover janelas ambíguas com backend falso.
- **Automatizações/plugins/atalhos:** editor e fluxo de gravação/repetição vistos em
  Wayland real; menu de acções rápidas e diálogos em Wayland real; persistência de
  atalhos `unit-tested` com `kglobalacceld`; manifestos validados pela CLI. Nenhum
  código de plugin é executado.
- **Repetição (Fase 9):** execuções guardadas com a origem persistida (migração 7) são
  repetíveis após reinício do motor, relendo a automatização e o consentimento correntes
  da BD (`unit-tested`); rascunhos e histórico legado sem origem continuam não repetíveis.
- **Perfis em KWin real (Fase 9, Task 7):** `listDisplays` e o restauro por perfil (por
  selecção automática e por ID) foram verificados num **único ecrã físico** (`eDP-1`,
  serial vazio), com geometria exacta e captura da mensagem «Disposição guardada.»
  (`p7-01-capture-success-real.png`, `docs/evidence/p7-real-kwin-*.log`).
- **Fase 10 (2026-11-29):** `verified` — inventário/restauro multi-saída em KWin **virtual**,
  gatilhos automáticos na aplicação real, conflito/persistência de atalhos com diálogo de
  confirmação, matriz de temas amostrada em Wayland live e descrições AT-SPI nos botões de
  remoção. `unverified` — dois monitores físicos, escala mista, `outputSerial` não vazio,
  `Weak`/`Probable`/ambiguidade em sessão real, kcm em execução, QuickTest/pixel-diff e nova
  execução do CI **até ao fim da Fase 10** (ver o ponto da Fase 11 abaixo para o que mudou).
  A run `https://github.com/NyaPuma/linux-context/actions/runs/46283717225`
  (19/19 `success`) precedeu estes commits. Nenhuma versão, tag ou publicação alterada.
- **Fase 11 (2026-11-30):** `verified` — sincronização em runtime de atalhos externos pelos
  sinais do `KGlobalAccel` no código de produto compilado num helper (`virtual`, sem polling nem
  escrita no daemon; ADR-0013), QuickTest `qml-layout-editor` no CTest (3 casos; **23/23** em dev
  e release) e árvore AT-SPI lida com `pyatspi` em KWin isolado (`virtual`). `kscreen-doctor -o`
  e `wayland-info` na sessão real confirmaram **um** ecrã físico `eDP-1`, `1920x1080@60`, escala 1
  (`docs/evidence/p11-hardware.md`); nenhuma saída virtual foi criada. `unverified` — dois
  monitores físicos, escala mista, `outputSerial` não vazio, topologia dinâmica, AT-SPI na sessão
  live, espelho no processo GUI, `setShortcut` sem sinal e pixel-diff. As runs
  `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
  `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (19/19 `success` cada)
  **precedem esta fase**; o CI do código actual não correu. Versão, identidade, tag, assinatura e
  publicação inalterados.

## Capacidades por validar (não reivindicar como suporte)

- Dois monitores físicos, escala mista, alteração da ordem numérica dos ecrãs,
  desconexão e serial de saída não vazio continuam `unverified` — inclusive para
  `listDisplays` e restauro por perfil, verificados apenas num ecrã físico. Janelas GTK,
  XWayland e transitórias com perfis e troca real entre vários desktops também permanecem
  por validar.
- Disparo automático de gatilhos de automatização num compositor real **até Fase 10**; na Fase 10
  Task 7 `SessionStart`, `FileAppeared` e `Timer` dispararam na aplicação real em Plasma Wayland
  live, com histórico SQLite bruto em `docs/evidence/p10-automation-triggers.md` (`actual
  compositor verification` para esses casos; rótulos de UI, reentrância < 60 s e alguns sub-casos
  continuam `unverified`/`unit-tested`). Continuam por verificar: conflito real de atalho entre
  processos na sessão live (só `virtual`/`unit-tested` na Task 8), alterações no kcm do Plasma
  enquanto a aplicação corre (os sinais são espelhados desde a Fase 11, mas o kcm em live e o
  estado interno da GUI permanecem `unverified`), menu em tema escuro/escala 150 % e navegação
  por setas.
- Sway/i3, Hyprland e GNOME: apenas adaptadores **de investigação** e testes com
  servidor IPC falso (`unit-tested`), sem prova de conceito em sessão real. Nenhum é
  seleccionado em produção. Plasma X11 e outros ambientes: `por validar`.
- Flatpak (manifesto esqueleto), GitHub Actions (não executado localmente), outros
  compositores/distribuições, artefactos assinados, revisão jurídica formal das licenças e
  redistribuição de dependências. O termo «topic» (usado em versões anteriores destas notas)
  referia-se a estes tickets/assuntos em aberto — nenhum deles está resolvido nesta versão.

## Graus de evidência (quatro níveis explícitos)

| Grau | O que é | O que prova | O que não prova |
|---|---|---|---|
| `unit-tested` | C++/Qt Test com backend e compositor simulados; **21/21** alvos CTest na Fase 8 (histórico), **22/22** na Fase 10, **23/23** na Fase 11 (inclui `qml-layout-editor`, 3 casos) | Contratos de protocolo, validação, restauro tudo-ou-nada, migrações 1–6, esquemas 1–4, serialização, motor/gatilhos/consentimento/permissões/repetição, atalhos e CLI; em Fase 7, framing IPC contra `QLocalServer` falso | Comportamento de compositor real em geral; `listDisplays` e o restauro por perfil têm evidência real separada na Fase 9 (um ecrã físico), não proveniente deste grau; disparo automático de gatilhos, conflito de atalho entre processos; **servidor IPC falso não prova Sway/Hyprland/GNOME reais** |
| `simulated backend` | `tests/js/kwin-restore-atomicity.cjs` com `workspace`/`callDBus` falsos e adaptadores/launcher/repositório falsos em C++ | Lógica do `main.js`, dos adaptadores e do motor sem compositor | Geometria, `output.name` e D-Bus reais |
| `actual compositor verification` | KWin 6.8.3 real: sessão com 1 ecrã físico (`eDP-1`); o KWin isolado com dois ecrãs (`--output-count 2`) é classificado `virtual` fora destes quatro graus; na Fase 9, `listDisplays`, restauro por perfil e captura «Disposição guardada.» em KWin real (`p7-01-capture-success-real.png`); para a interface, abertura de editores, menu, diálogos e fluxo de gravação/repetição em Plasma Wayland | Ciclo real fechar→reabrir→restaurar, `workspace.screens`, `output.name`, movimento por nome, `unavailable`, reordenação espacial, `listDisplays` em KWin real (um ecrã), restauro por perfil por auto-selecção e por ID, captura da escrita «Disposição guardada.»; navegação e validação das interfaces; disparo automático de `SessionStart`, `FileAppeared` e `Timer` na aplicação real (Fase 10 Task 7) | Dois monitores físicos, escala mista, `outputSerial` não vazio, janela activa após `Raise()`, rótulos de estado na UI, reentrância de `Timer` com intervalo < 60 s e `Weak`/`Probable` em sessão real |
| `unverified` | Sem execução observada neste ambiente | Nada — não deve ser apresentado como suporte | Tudo o que depende de sessão real não executada, incluindo todas as sessões Sway/Hyprland/GNOME, Flatpak/CI e artefactos assinados |

Estes quatro graus são definidos em `docs/decisions/ADR-0007-instance-and-hardening.md`
e aplicados em `docs/capability-matrix.md`. Nenhum resultado de backend falso é
apresentado como prova de compositor.

## Privacidade, identidade e suporte

- Sem conta, subscrição, serviço remoto ou telemetria: nenhuma chamada de rede no
  código. Os dados (incluindo logs de execução de automatizações) ficam no computador.
- O nome **Linux Context** é provisório. O identificador `org.linuxcontext.LinuxContext`,
  o domínio `linuxcontext.org` e o identificador de developer AppStream são
  **provisórios/bloqueados** até confirmação de domínio, marca e colisão de nomes —
  não são apresentados como resolvidos nesta versão.
- Canal de bugs: `https://github.com/NyaPuma/linux-context/issues` (derivado do remote
  real do repositório). Âmbito e forma de reportar em `docs/SUPPORT_POLICY.md`.
- Migração e compatibilidade de formatos em `docs/MIGRATION.md`; guia de utilização em
  `docs/USER_GUIDE.md`.
