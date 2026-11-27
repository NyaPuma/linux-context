# Task 4 — validação real fechar → reabrir → restaurar

Data: 2026-11-27. Branch `phase32-real-validation`, HEAD inicial `31e4fc7`.
Objetivo: executar o ciclo real no compositor Plasma Wayland vivo, sem backend falso, sem
fechar janelas do utilizador, e documentar procedimento + evidência.

## O que foi feito

1. `cmake --build --preset dev` → `ninja: no work to do.` (binário já atualizado).
2. `session_connect` (live), depois `session_stop` + `session_connect(enable_accessibility=true,
   keep_screenshots=true)` → `Connected to live KWin session. D-Bus:
   unix:path=/run/user/1000/bus, Wayland: wayland-1`, `Accessibility: switched on`.
3. Baseline `window_geometry` (janelas pré-existentes, **nunca tocadas**):

   | ID | app | caption | frame |
   |---|---|---|---|
   | `{8129af29-d1b2-48e5-9a3f-15621d79a7be}` | chromium | `Ideias De Aplicações Linux - Chromium` | `0,0 1920x1034` |
   | `{a9e42604-82a8-40d8-929b-e35863f54991}` | ai.opencode.desktop | `verifica todos os .md dentro da pasta docs, implementa todo… · OpenCode` | `0,0 1920x1034` |

   Verificação final (após toda a limpeza) mostrou os **mesmos IDs e geometrias**.
4. `launch_app` da app com `XDG_DATA_HOME=/tmp/opencode/lc-integration-data`,
   `XDG_CONFIG_HOME=/tmp/opencode/lc-integration-config` → PID 37271 ( primeira instância;
   reiniciada uma vez no meio do procedimento, PID 37271 mantido até ao fim).
   Interface reportou `Capacidades do compositor: Backend kwin-wayland pronto` e
   `Compositor detectado: KDE Plasma / Wayland`. `KWin version: 6.8.3` por D-Bus.
5. Contexto `Integracao P32` criado pela UI ("Novo contexto") com duas entradas adicionadas
   pela UI em "Acções do contexto": `org.kde.konsole.desktop` e `org.kde.dolphin.desktop`.
   Pré-visualização: `Executável: konsole`, `Executável: dolphin`.
6. Contextos adicionais importados pelo diálogo "Importar" da própria aplicação (JSON de
   esquema 2 preparados em `/tmp/opencode/`): `Integracao P32 Estavel`,
   `Integracao P32 Final`, `P32 Missing`, `P32 Dois Konsole`. Nenhuma escrita direta na BD.
7. Aplicações do procedimento lançadas com `launch_app` e fechadas **apenas** pelos PIDs
   devolvidos, com `kill -TERM`. `window_close` não foi usado (está desativado em sessões live).
8. `dbus-monitor --session > /tmp/opencode/p32-dbus-cycle{A,B,C}.log` iniciado **antes** de
   fechar as janelas; eventos `windowAdded`/`windowRemoved` reais do KWin filtrados para
   `docs/screenshots/p32-cycleA-windowevents.log` e `p32-cycleC-windowevents.log`.
9. `session_stop` no fim → `Disconnected from live session.`; `dbus-monitor` parado.

## Ciclo A — título dinâmico (falha segura)

- Konsole `{195acdf4-f1bc-4199-b128-9f0516771b86}` (`phase32-real-validation : fish — Konsole`),
  PID 36715, movido para `(80,80 740x560)`.
- Dolphin `{b4eb7a5c-825b-41fd-beeb-27c5153b870e}` (`linux-context-starter — Dolphin`),
  PID 36716, movido para `(1000,420 760x520)`.
- `Capturar janelas` → `Disposição guardada: 5 janela(s) [backend: supported]`. A BD isolada
  continha os 5 selectores com `legacyWindowId`, `normalizedTitle`, `outputName=eDP-1`,
  `windowRole=""`, `ordinal=0`, e as geometrias acima.
- Após `kill -TERM 36715 36716`, `window_geometry` mostrou apenas as 3 janelas anteriores.
- `Activar contexto` → `Executar acções` → `Iniciado: Aplicação iniciada.` ×2; novas janelas:
  Konsole `{605a32cd-e325-47c6-ae71-8eab4ef6ff12}`, PID 36993, título idêntico ao capturado;
  Dolphin `{0661644b-0d0a-43bf-997c-5db62fe46c81}`, PID 36994, título **`Pasta Pessoal — Dolphin`**.
- `PushState` D-Bus com `"kind":"windowAdded"` para ambos ( IDs/títulos/PIDs acima; geometria
  inicial `(590,237 740x560)` e `(580,257 760x520)`), confirmando relançamento real.
- Estado final: `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta:
  org.kde.dolphin (linux-context-starter — dolphin) (Janela em falta: org.kde.dolphin
  (linux-context-starter — dolphin))`. Geometria final permaneceu a inicial das novas janelas:
  **nada foi movido**. Captura: `p32a-04-restore-failed-dynamic-title.png`.

## Ciclo B — `workingDirectory` não resolve o título do Dolphin

Contexto importado com `workingDirectory` = worktree nas duas entradas. Após novo ciclo,
Dolphin continuou a abrir `Pasta Pessoal`: o launched processes herda `PWD=/home/puma` da app
(`/proc/<pid>/environ`), e o Dolphin usa `PWD` em vez do cwd real. Mesma falha explícita do
ciclo A. Evidência: `p32b-05-import-dialog.png`; a leitura de `/proc/<pid>/environ` não foi
guardada na execução original, mas foi repetida e registada no replay em
`docs/screenshots/p32c-final-geometry.log`.

## Ciclo C — sucesso real com títulos estáveis

- Contexto `Integracao P32 Final` importado: Konsole com `workingDirectory` = worktree;
  Dolphin com argumento `/tmp/opencode/linux-context-starter`.
- Konsole `{dd650d7f-3f37-4a5f-b6be-ecaeade2c084}` PID 37909 → `(80,80 740x560)`;
  Dolphin `{2155daad-6938-4735-becf-0a5ac9f439e3}` PID 37911 → `(1000,420 760x520)`.
  Ambos com os títulos que seriam reproduzidos no relançamento.
- Captura → 5 selectores guardados. Fecho apenas dos PIDs 37909/37911; `windowRemoved`
  observado no D-Bus para ambos.
- Activação → `Iniciado: Aplicação iniciada.` ×2; novos IDs
  `{8597db2a-2e5f-4bea-8aee-84d8911ffcde}` (Konsole, PID 38252) e
  `{c4f5f77b-3f21-4734-9176-41afca362990}` (Dolphin, PID 38254), captions idênticos aos
  capturados. `windowAdded` real registado com os novos IDs/PIDs e geometrias iniciais
  `(590,237 740x560)` / `(580,257 760x520)` (ver log C).
- Estado: **`Disposição reposta: 5 janela(s) [backend: supported]`**, tanto no rótulo da página
  como na caixa "Resultados da activação".
- Geometria final observada por `window_geometry`: Konsole `(80,80 740x560)`, Dolphin
  `(1000,420 760x520)` — **igual à capturada**, apesar dos IDs serem novos. Na execução
  original esta observação só estava no terminal; o replay de 2026-11-27 16:03–16:07 UTC
  guardou baseline/captura/final com timestamps em
  `docs/screenshots/p32c-final-geometry.log`.
- Capturas: `p32c-06-stable-layout-captured.png`, `p32c-07-preview-confirm.png`,
  `p32c-08-restore-success.png`.

## Ciclo D — aplicação em falta

Contexto `P32 Missing` importado com `org.kde.nao-existe.desktop`. Activação reportou
`Aplicação em falta: Aplicação não encontrada: org.kde.nao-existe.desktop` e, como não havia
disposição, `Falha ao repor janelas: não existe disposição guardada.` Evidência:
`p32d-09-missing-application.png`.

## Ciclo E — duas janelas da mesma aplicação

Duas janelas Konsole reais com o mesmo título (`phase32-real-validation : fish — Konsole`),
em `(120,120 600x400)` e `(800,200 600x400)`, capturadas num contexto com duas entradas
Konsole. Fechadas apenas pelos PIDs 38621/38623 e relançadas pela activação (PIDs 38844/38845,
novos IDs `{6a3f471e…}` e `{f2539007…}`). Resultado: `Falha ao repor janelas: tempo esgotado
(20000 ms): janelas em falta: org.kde.konsole (…), org.kde.konsole (…) (Correspondência
ambígua: …; Correspondência ambígua: …)`; geometria final `(660,317 600x400)` e
`(700,339 600x400)` — **não restaurada**, nada foi movido. Isto confirma no compositor a regra
tudo-ou-nada e que `Weak`/`Probable`/empates não movem janelas. Evidência:
`p32e-10-ambiguous-same-app.png`.

## Casos pedidos — cobertura honesta

| Caso | Exercitado em sessão real? | Onde |
|---|---|---|
| Múltiplas janelas da mesma app | Sim, com falha segura por ambiguidade | Ciclo E |
| Título dinâmico | Sim, falha (A/B) e sucesso com título estabilizado (C) | Ciclos A/B/C |
| Arranque tardio | **Não** — apps apareceram em < 1 s; coberto só por `tst_window_startup_tracker.cpp` | — |
| Janela pré-existente | Sim — Chromium e OpenCode presentes na captura e no restauro, IDs/frame inalterados | Todos |
| Aplicação em falta | Sim — entrada `.desktop` inexistente | Ciclo D |
| Fechar→reabrir→restaurar com sucesso | Sim | Ciclo C |

## Capturas e logs

`docs/screenshots/`: `p32a-01-home-backend-ready.png`, `p32a-02-layout-captured.png`,
`p32a-03-apps-closed.png`, `p32a-04-restore-failed-dynamic-title.png`,
`p32b-05-import-dialog.png`, `p32c-06-stable-layout-captured.png`,
`p32c-07-preview-confirm.png`, `p32c-08-restore-success.png`,
`p32d-09-missing-application.png`, `p32e-10-ambiguous-same-app.png`,
`p32-cycleA-windowevents.log`, `p32-cycleC-windowevents.log`,
`p32c-final-geometry.log` (replay com baseline/final e timestamps).

Nem toda a observação da execução original produziu um ficheiro: por exemplo, a saída de
terminal do `window_geometry`, os IDs completos em texto livre e o `/proc/<pid>/environ`
do ciclo B não foram guardados nessa execução. O replay acima voltou a medir a geometria e
o `environ`, e esses resultados estão no `p32c-final-geometry.log`; as capturas e os logs
D-Bus filtrados continuam a ser a evidência dos eventos do compositor.

## Falhas, armadilhas e limitações encontradas

- A captura de ecrã `grim` falha nesta sessão; `screenshot2` do `kwin-mcp` funcionou
  (`coverage full`).
- `keyboard_type` converteu um `/` inicial em `-` no diálogo de ficheiro; resolvido com
  `keyboard_type_unicode` depois de limpar o campo com Ctrl+A/BackSpace.
- Um diálogo de ficheiro ficou aberto **atrás** da janela principal e bloqueou cliques;
  detectado pela árvore AT-SPI e feito "Cancelar" antes de continuar.
- Rects AT-SPI de diálogos Qt Quick estão deslocados face às coordenadas reais da captura;
  o botão "Fechar" da caixa de resultados só respondeu ao clique usando as coordenadas da
  imagem. `invoke_ui_action` com nome único funcionou de forma fiável.
- O script KWin emitiu **3** eventos `windowAdded`/`windowRemoved` por janela (múltiplas
  ligações/instâncias do script); o protocolo usa upsert por ID, sem duplicação de estado.
- Após terminar a app com `SIGTERM`, `isScriptLoaded` do caminho isolado continua `true`:
  o unload ocorre apenas no shutdown limpo (`aboutToQuit`). Documentado, não corrigido nesta task.
- O timeout de restauro observado foi 20000 ms, não 3000 ms.
- Não foi exercitado: arranque tardio real, dois monitores, escala mista, XWayland/GTK,
  janelas transitórias/maximizadas/minimizadas/fullscreen e leitor de ecrã completo.
- A captura inclui as janelas pré-existentes do utilizador; a restauração tenta repor a
  geometria que já tinham. `p32c-final-geometry.log` regista os mesmos IDs/captions/frames
  antes e depois do replay (sem mudança observada), mas isto é uma limitação do desenho
  atual (não há filtro por contexto na captura).

## Limpeza

Todos os PIDs lançados pelo procedimento foram terminados: 36611 (primeira instância da
aplicação, reiniciada antes de 37271 — visível no log A como `org.linuxcontext.LinuxContext`,
omissa na lista original), 36715/36716, 36993/36994, 37271 (app), 37471/37473, 37621/37624,
37909/37911, 38252/38254, 38621/38623, 38844/38845. `session_stop` desligou a sessão live;
as duas janelas pré-existentes permaneceram intactas. Nenhum diretório de dados do utilizador
foi alterado (a app correu com XDG isolado).

No replay da correcção (16:03–16:07 UTC) foram terminados apenas 39551 (app), 39624/39652
(primeiras janelas do procedimento) e 39767/39770 (janelas relançadas), além do `dbus-monitor`
39725; o `window_geometry` final mostrou exclusivamente as duas janelas pré-existentes.

## Fix round 1 (2026-11-27, 16:03–16:07 UTC)

Finding do revisor (Medium, verbatim): «the successful cycle C claims exact final geometry
`(80,80 740x560)` / `(1000,420 760x520)` and that no pre-existing window changed, but the
committed evidence only has D-Bus logs with INITIAL geometry from windowAdded and screenshots.
There is no saved `window_geometry` output for baseline and final state.»

1. **Live replay executado.** `session_connect(enable_accessibility=true, keep_screenshots=true)`
   ligou ao Plasma Wayland real (KWin 6.8.3, `wayland-1`, D-Bus `unix:path=/run/user/1000/bus`).
   Baseline `window_geometry` às 16:03:40Z: chromium `{8129af29…}` e OpenCode `{a9e42604…}`,
   ambos `0,0 1920x1034`. Foram lançados apenas os nossos PIDs: app 39551, Konsole 39624,
   Dolphin 39652. O contexto `Integracao P32 Final` (já importado em `/tmp/opencode/`) foi
   usado: "Capturar janelas" → `Disposição guardada: 5 janela(s) [backend: supported]` às
   16:05:21Z; `kill -TERM 39624 39652` às 16:05:31Z; "Activar contexto" → "Executar acções"
   às 16:05:50Z; `window_geometry` final às 16:05:59Z e 16:06:23Z. Capturado e final são
   `(80,80 740x560)` / `(1000,420 760x520)`, com IDs novos `{ee18fe11…}`/`{185aa98b…}` e
   PIDs novos 39767/39770; as duas janelas pré-existentes mantiveram ID, caption e frame.
   `windowAdded`/`windowRemoved` reais também foram observados (6+6 eventos, 3 por janela).
   Todos os comandos, saídas e timestamps estão em
   `docs/screenshots/p32c-final-geometry.log`. Limpeza: apenas 39551/39624/39652/39767/39770
   e o monitor D-Bus 39725 foram terminados; `session_stop` às 16:07:23Z.
2. **PID accounting:** 36611 acrescentado à lista de limpeza e identificado como a primeira
   instância da aplicação no ciclo A (visível no log D-Bus como `org.linuxcontext.LinuxContext`,
   reiniciada antes de 37271).
3. **`recompilado`:** `docs/TESTING.md` agora diz explicitamente que o binário já estava
   actualizado e que `cmake --build --preset dev` devolveu `ninja: no work to do`.
4. **Caminhos de log:** `docs/INTEGRATION_PROCEDURE.md` define `P32_TMP=/tmp/opencode` e usa
   `$P32_TMP/p32-dbus-cycleC.log` e `$P32_TMP/p32-dbus-cycleC.pid` em todos os passos.
5. **Cobertura de evidência:** `docs/TESTING.md` e este relatório deixaram de afirmar que toda
   a saída foi guardada. O `environ` dos processos relançados foi lido de novo e registado no
   log do replay; os IDs completos e a saída de terminal da execução original não têm ficheiro
   próprio, e isso está declarado.

Concerns restantes: o replay reutilizou um contexto já importado (não repetiu a importação via
UI); a geometria foi medida com `window_geometry`, não por comparação pixel a pixel; e o
comportamento com dois ecrãs/arranque tardio continua sem verificação real.
