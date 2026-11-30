# Procedimento de integração real — fechar → reabrir → restaurar

Este procedimento valida o ciclo completo no compositor real (Plasma Wayland/KWin 6), sem
backend falso. Foi executado a 2026-11-27 e **repetido em 2026-11-29** (Fase 9, Task 7); os
resultados estão em `docs/TESTING.md`, `docs/evidence/p7-real-kwin-*.log` e em
`.superpowers/sdd/2026-11-27-real-world-validation/task-4-report.md`. A repetição usou um
único ecrã físico (`eDP-1`); o cenário de dois ecrãs é uma sessão KWin **virtual** separada
(§6), nunca promovida a `actual compositor verification`.

## 1. Preparação

```bash
cd <worktree>
cmake --build --preset dev
```

Requisitos: sessão nativa `XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP=KDE`,
`WAYLAND_DISPLAY` definido, `kwin-mcp` com sessão **live** (`session_connect`), AT-SPI
ativado (`enable_accessibility=true`) e `dbus-monitor` disponível. Nesta máquina as capturas
de ecrã do `grim` falham (`compositor doesn't support the screen capture protocol`); usar
a ferramenta `screenshot` do `kwin-mcp` (backend `screenshot2`).

Todos os artefactos temporários usados na execução real ficaram em `/tmp/opencode/`.
Definir `P32_TMP=/tmp/opencode` antes de seguir os passos; os comandos abaixo usam
`$P32_TMP`. Exemplo real: log D-Bus do ciclo C em `$P32_TMP/p32-dbus-cycleC.log`, com o PID
do monitor em `$P32_TMP/p32-dbus-cycleC.pid`; o registo auditável da geometria final está em
`docs/screenshots/p32c-final-geometry.log`.

## 2. Regras de segurança (obrigatórias)

1. **Nunca** fechar, mover ou redimensionar janelas pré-existentes. Antes de lançar qualquer
   aplicação, registar `window_geometry` e comparar no fim.
2. `window_close` está desativado em sessões live. Fechar **apenas** os PIDs devolvidos por
   `launch_app`, com `kill -TERM <pid>`; confirmar com `window_geometry` que as janelas
   desapareceram. Nunca usar `pkill` em nomes partilhados com o utilizador.
3. Isolar os dados da aplicação com `XDG_DATA_HOME`/`XDG_CONFIG_HOME` próprios, para não
   alterar os contextos reais do utilizador. O script KWin é instalado nesse diretório e
   continua acessível ao compositor.
4. Terminar sempre com `session_stop` (em live apenas desliga; não mata janelas alheias).

## 3. Passos

1. **Ligar e observar a baseline**

   ```
   kwin-mcp session_connect(enable_accessibility=true, keep_screenshots=true)
   kwin-mcp window_geometry({})
   kwin-mcp screenshot({max_edge:1280})
   ```

   Guardar a lista de IDs/captions/geometria de todas as janelas pré-existentes.

2. **Lançar a aplicação** (PID devolvido pelo `launch_app`):

   ```
   kwin-mcp launch_app({
     command: "<worktree>/build/dev/bin/linux-context",
     env: { XDG_DATA_HOME: "/tmp/opencode/lc-integration-data",
            XDG_CONFIG_HOME: "/tmp/opencode/lc-integration-config" }
   })
   ```

   Confirmar no painel "Capacidades do compositor" o rótulo real
   `Backend kwin-wayland pronto`. Desde a Fase 3.2, uma segunda instância chama
   `org.linuxcontext.App.Raise()`, levanta a primeira janela e termina com código 0 sem registar
   `org.linuxcontext.Agent`. Se aparecer "Backend indisponível" (ou nenhuma janela for levantada),
   parar e investigar antes de continuar — ver ADR-0007.

3. **Criar o contexto com duas aplicações reais.** Pela interface:
   "Novo contexto" → nome → "Criar"; depois "Acções do contexto" → selecionar o contexto →
   adicionar duas entradas do tipo "Aplicação (.desktop)":

   - `org.kde.konsole.desktop`, com "Pasta de trabalho" = diretório estável;
   - `org.kde.dolphin.desktop`, com argumento = diretório estável (ex.:
     `/tmp/opencode/linux-context-starter`).

   A "Pré-visualização (comandos resolvidos)" deve mostrar `Executável: konsole` e
   `Executável: dolphin`. Alternativa documentada quando a edição de formulários é
   bloqueada por um diálogo modal: importar um JSON de esquema 2 preparado, através do
   botão "Importar" da aplicação (nunca escrever diretamente na base de dados).

4. **Lançar as duas aplicações do procedimento** com `launch_app` e registar os PIDs.
   Esperar as janelas aparecerem em `window_geometry` e dar-lhes geometrias distintas e
   verificáveis com `window_set_geometry` (ex.: Konsole `80,80 740x560`; Dolphin
   `1000,420 760x520`). Confirmar `observed` igual ao pedido.

5. **Capturar a disposição**: na janela da aplicação, selecionar o cartão do contexto e
   premir "Capturar janelas". Esperar o rótulo
   `Disposição guardada: N janela(s) [backend: supported]`. A captura inclui **todas** as
   janelas normais visíveis, incluindo as pré-existentes — é por isso que os seus IDs e
   geometrias foram registados no passo 1.

6. **Iniciar a observação de eventos antes de fechar**:

   ```bash
   nohup dbus-monitor --session > "$P32_TMP/p32-dbus-cycleC.log" 2>&1 & echo $! > "$P32_TMP/p32-dbus-cycleC.pid"
   ```

   Fechar **apenas** os dois PIDs do passo 4 (`kill -TERM`). Confirmar com
   `window_geometry` que só restam as janelas pré-existentes + a aplicação, e que as
   janelas pré-existentes mantêm ID e geometria originais.

7. **Activar o contexto**: premir "Activar contexto" no cartão e depois "Executar acções"
   na caixa "Confirmar acções". A aplicação relança as entradas e, no fim, dispara a
   restauração da disposição.

8. **Observar e guardar evidência**:

   - eventos reais do compositor: `grep -A2 'member=PushState' "$P32_TMP/p32-dbus-cycleC.log"` —
     procurar `"kind":"windowAdded"` com os novos IDs, captions, PIDs e geometria inicial;
   - janelas vivas e geometria final: `window_geometry` (comparar com as geometrias do
     passo 4);
   - estado da interface: rótulo `Disposição reposta: N janela(s) [backend: supported]`
     ou `Falha ao repor janelas: ...` na árvore AT-SPI e na caixa "Resultados da activação";
   - capturas: `screenshot` antes da captura, depois de fechar, e depois de restaurar.

9. **Critérios de sucesso**

   - [x] Motor de D-Bus do KWin reporta `windowAdded` para cada janela relançada, com ID
         diferente do ID capturado (prova de que é uma instância nova).
   - [x] As duas aplicações do procedimento voltam a existir em `window_geometry`.
   - [x] Geometria final igual à capturada (tolerância de arredondamento do compositor).
   - [x] Estado da aplicação diz `Disposição reposta: ... [backend: supported]`.
   - [x] Nenhuma janela pré-existente muda de ID, caption ou geometria.
   - [x] Capturas e log D-Bus guardados com os comandos usados.

10. **Critérios de falha (honestos)**

   - `Falha ao repor janelas: tempo esgotado ... janelas em falta: ...` — um selector não
     foi correspondido; nada é movido (tudo-ou-nada). Exemplo real: título dinâmico do
     Dolphin mudou de `linux-context-starter — Dolphin` para `Pasta Pessoal — Dolphin`.
   - `Correspondência ambígua` — duas janelas da mesma aplicação com a mesma identidade;
     nada é movido. Isto é segurança, não regressão.
   - Ausência de `windowAdded` no log D-Bus, ou geometria final diferente da capturada com
     estado de sucesso: investigar antes de declarar êxito.

11. **Limpeza**

    ```bash
    kill -TERM <pids das aplicações lançadas pelo procedimento e da aplicação>
    ```

    Confirmar que só restam as janelas da baseline; `session_stop`; parar o `dbus-monitor`
    (`kill $(cat "$P32_TMP/p32-dbus-cycleC.pid")`). Se o processo da aplicação foi terminado com sinal,
    o script KWin pode ficar carregado (`isScriptLoaded` = true); isso não afeta o
    compositor e o próximo arranque reutiliza o script.

## 4. Notas operacionais observadas na execução real

- Diálogos Qt Quick reportam retângulos AT-SPI deslocados; para clicar no botão "Fechar"
  da caixa de resultados foi preciso usar as coordenadas da captura, não as da árvore AT-SPI.
- Um diálogo de ficheiro pode ficar aberto **atrás** da janela principal e bloquear cliques;
  verificar a árvore AT-SPI por `role=dialog` antes de atribuir falha a um botão.
- `keyboard_type` reproduziu um `/` inicial como `-` no diálogo de ficheiro; usar
  `keyboard_type_unicode` com o caminho absoluto.
- O script KWin emitiu três `windowAdded` por janela (ligações duplicadas de instâncias
  anteriores do script); o protocolo usa `upsert` por ID, pelo que o resultado é idempotente.

## 5. Correcções da repetição de 2026-11-29 (Task 7)

Repetição integral em sessão **live**, com o mesmo resultado de sucesso (evidência em
`docs/TESTING.md` e `docs/evidence/p7-real-kwin-*.log`). Três pontos do procedimento ganharam
precisão operacional:

1. **Importação alternativa (passo 3):** no JSON de esquema 2, o campo `type` de cada entrada
   tem de ser `application` — escrever `desktop` (o rótulo da interface é «Aplicação (.desktop)»)
   produz `Não foi possível pré-visualizar as acções: Acção desconhecida: desktop`. Os `id` das
   entradas também têm de ser únicos entre contextos: reimportar com os mesmos IDs devolve
   `UNIQUE constraint failed: launch_entries.id Não foi possível obter a linha`. Usar sempre
   diretórios XDG isolados, como no passo 2, para que um import falhado não toque nos dados reais.
2. **Foco antes de clicar (passos 5 e 7):** `launch_app` de Konsole/Dolphin deixa essas janelas à
   frente da aplicação; um clique nas coordenadas da aplicação pode ir parar a uma janela
   sobreposta. Chamar `focus_window` da janela `org.linuxcontext.LinuxContext` antes de clicar
   nos cartões. Confirmar sempre o rótulo de estado pela árvore AT-SPI, não só pela captura — a
   caixa «Resultados da activação» pode ficar parcialmente escondida pelas janelas restauradas.
3. **Perfis (passo 8):** a captura com `listDisplays` real grava
   `Perfil guardado: <nome da saída>.` e cria um perfil com `outputName`/`outputSerial` do
   inventário. Não é necessário reiniciar o compositor para exercitar o restauro por perfil:
   **Repor janelas** (`restoreWorkspaceLayout`, selecção automática) e **Restaurar este perfil**
   no editor (`restoreWorkspaceLayoutForProfile`, por ID) correm na própria sessão live. O botão
   do editor fica no fim da lista de regras do perfil; pode ser preciso arrastar a barra de
   deslocação interna até ele ficar visível na árvore AT-SPI (`showing`/`visible`). Isto prova
   restauro por perfil em **um ecrã físico**; dois monitores físicos, escala mista e `outputSerial`
   não vazio continuam `unverified`.

## 6. Inventário `listDisplays()` em KWin virtual de duas saídas (Fase 10, Task 5)

Procedimento reproduzível para o rótulo **`virtual`** — nunca `actual compositor
verification`: o compositor e o script v2 são reais, os ecrãs são virtuais. Evidência
completa em `docs/evidence/p10-two-output-kwin-virtual.md`.

1. **Preparar diretórios isolados** (modo 700) e arrancar o compositor fora do MCP, porque
   `session_start` não expõe `output_count`:

   ```bash
   mkdir -p -m 700 /tmp/opencode/p10-runtime /tmp/opencode/p10-config /tmp/opencode/p10-data
   dbus-run-session -- bash -c '
     echo "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p10-dbus
     echo $$ > /tmp/opencode/p10-kwin.pid
     XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
     XDG_CONFIG_HOME=/tmp/opencode/p10-config \
     XDG_DATA_HOME=/tmp/opencode/p10-data \
     exec kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
          --socket p10-kwin --no-lockscreen > /tmp/opencode/p10-kwin.log 2>&1
   '
   ```

   Confirmar com `WAYLAND_DISPLAY=p10-kwin XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime
   wayland-info -i wl_output`: duas entradas `Virtual-0` (0,0) e `Virtual-1` (1280,0),
   1280x800, escala 1.

2. **Ligar o MCP ao compositor isolado** com `session_connect`, passando o valor lido de
   `/tmp/opencode/p10-dbus` e o **caminho absoluto** do socket
   `/tmp/opencode/p10-runtime/p10-kwin`. O nome `p10-kwin` sozinho é procurado em
   `/run/user/1000/` e falha. Usar `enable_accessibility=true` se for preciso AT-SPI.

3. **Invocar `listDisplays()` pelo protocolo v2 real** no mesmo barramento:

   ```bash
   env DBUS_SESSION_BUS_ADDRESS="$(cat /tmp/opencode/p10-dbus)" \
       XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
       XDG_CONFIG_HOME=/tmp/opencode/p10-config \
       XDG_DATA_HOME=/tmp/opencode/p10-data \
       XDG_CURRENT_DESKTOP=KDE XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=p10-kwin \
       LINUXCONTEXT_LIVE_KWIN=1 LINUXCONTEXT_LIVE_DISPLAY_COUNT=2 \
       build/dev/bin/tst_window_protocol \
       liveListDisplaysReturnsNonInventedInventory -vs
   ```

   O teste falha se o inventário não tiver duas entradas válidas e únicas, se um
   `outputName` de janela não existir no inventário ou se a contagem divergir de
   `LINUXCONTEXT_LIVE_DISPLAY_COUNT`. Para guardar a resposta D-Bus bruta, iniciar
   `dbus-monitor --session` nesse barramento antes da execução e filtrar
   `listDisplays`/`PushResult`.

4. **Aplicação real (executada):** `launch_app` com `build/dev/bin/linux-context` e os mesmos
   XDG dirs isolados; confirmar na interface
   `Capacidades do compositor: Backend kwin-wayland pronto` e guardar a captura. A janela
   ocupa um workspace de 2560x800; nenhuma janela do utilizador é afectada.

5. **Estabilidade/identidade:** repetir o passo 3 e, se disponível, trocar as posições com
   `kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`.
   Os nomes têm de permanecer `Virtual-0`/`Virtual-1`; a resolução por nome precede o
   índice (`outputName`/`serialNumber` primeiro). Não inferir identidade da ordem do array.

6. **Limpeza:** `session_stop`, terminar apenas os PIDs da aplicação e do KWin isolado
   registados nos passos 1 e 4, e confirmar que o socket desapareceu do runtime dir.

## 7. Fase 11 — confirmação de hardware e evidências isoladas (2026-11-30)

Antes de qualquer cenário multi-saída, confirmar o que existe fisicamente **sem criar saídas
virtuais**:

```bash
echo "$XDG_SESSION_TYPE" "$WAYLAND_DISPLAY"   # -> wayland wayland-1
kscreen-doctor -o
wayland-info
```

Nesta máquina há **uma** saída física: `eDP-1`, `1920x1080@60.05`, `Geometry: 0,0 1920x1080`,
`Scale: 1`, descrita por `wayland-info` como `Built-in Screen`. Saída bruta e blocos legíveis em
`docs/evidence/p11-hardware.md` (ficheiros integrais `p11-kscreen-doctor-raw.txt` e
`p11-wayland-info-raw.txt`). Dois monitores físicos, escala mista, `outputSerial` não vazio e
topologia dinâmica permanecem `unverified`/`blocked`.

As evidências de atalho externo e de AT-SPI da Fase 11 não alteram este procedimento: decorreram
em `dbus-run-session` com KWin `--virtual --output-count 2` e XDG dirs isolados, são `virtual` e
não revalidam a sessão live (`docs/evidence/p11-shortcut-external-change.md` e
`docs/evidence/p11-atspi.md`). O harness `session.sh` do exercício AT-SPI ficou em `/tmp` e não
foi versionado; o probe `tests/qml/p11_atspi_probe.py` e as transcrições foram.
