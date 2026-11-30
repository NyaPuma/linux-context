# Evidência — Fase 11, Task 4: árvore AT-SPI observada com `pyatspi`

- Data: 2026-11-30. HEAD de entrada `dbf2ad2` (sem alterações de código de produto).
- **Rótulo: `virtual`** — KWin 6.8.3 real, AT-SPI real, mas `kwin_wayland --virtual` com dois
  ecrãs `Virtual-0`/`Virtual-1`. **Nenhuma afirmação sobre AT-SPI na sessão live do utilizador.**
- Log bruto (stdout+stderr do probe, sem edição): `docs/evidence/p11-atspi-tree.log`
  (205 linhas, 32 625 bytes; `# SUMMARY nodes=193` = soma de dois snapshots — inicial e depois
  de abrir o editor). Script versionado: `tests/qml/p11_atspi_probe.py`.

## Verificação do barramento (antes de qualquer tentativa)

No barramento do utilizador (apenas leitura):

```sh
busctl --user list | grep -i a11y
# org.a11y.Bus                2493 at-spi-bus-laun puma :1.31
# org.freedesktop.a11y.Manager 1650 kwin_wayland   puma :1.9
busctl --user call org.a11y.Bus /org/a11y/bus org.a11y.Bus GetAddress
# s "unix:path=/run/user/1000/at-spi/bus_0"
ls -ld /run/user/1000/at-spi/bus_0
# srwxr-xr-x 1 puma puma 0 ... /run/user/1000/at-spi/bus_0
```

Dentro do `dbus-run-session` isolado, com `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime`
(criado com `mkdir -p` e `chmod 700`):

```text
ISOLATED_A11Y_ADDRESS=s "unix:path=/tmp/opencode/p11-atspi-runtime/at-spi/bus_0"
SOCKET=srwxr-xr-x 1 puma puma 0 nov 30 12:47 /tmp/opencode/p11-atspi-runtime/at-spi/bus_0
IS_ENABLED=b true
```

O socket é **diferente** do da sessão do utilizador (`/run/user/1000/at-spi/bus_0`): a condição
de paragem do builder-check para `blocked` por partilha de socket **não** se aplicou. O
`org.a11y.Bus`/`at-spi-bus-launcher` da sessão real não foi parado, reiniciado nem alterado.

## Comandos executados (uma única tentativa; sem repetição)

Harness manual **não versionado** em `/tmp/opencode/p11-atspi-attempt1/session.sh` (ficou em
`/tmp`; o que está versionado é o probe `tests/qml/p11_atspi_probe.py` e esta transcrição),
executado uma vez:

```sh
dbus-run-session -- bash /tmp/opencode/p11-atspi-attempt1/session.sh \
  > /tmp/opencode/p11-atspi-attempt1/session.log 2>&1
# exit 0
_dentro do harness_
/usr/lib/at-spi-bus-launcher --launch-immediately          # PID 14412
busctl --user set-property org.a11y.Bus /org/a11y/bus org.a11y.Status IsEnabled b true
/usr/lib/at-spi2-registryd                                 # PID 14435
kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
  --socket p11-atspi-kwin --no-lockscreen                  # PID 14441
build/dev/bin/linux-context                                # PID 14478
timeout 60s python3 tests/qml/p11_atspi_probe.py \
  > docs/evidence/p11-atspi-tree.log 2>&1
# PROBE_EXIT=0
```

Ambiente isolado: `HOME=/tmp/opencode/p11-atspi-attempt1/home`,
`XDG_CONFIG_HOME=.../config`, `XDG_DATA_HOME=.../data`, `XDG_CACHE_HOME=.../cache`,
`XDG_STATE_HOME=.../state`, `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime`,
`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=/tmp/opencode/p11-atspi-runtime/p11-atspi-kwin`,
`QT_ACCESSIBILITY=1`, `QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`, bus de sessão
`unix:path=/tmp/dbus-kh0b9GucgG,guid=5bd63006578f6db362c7c0796b0d7068`.
A base SQLite isolada foi semeada com 1 workspace, 1 perfil e 1 regra do utilizador
(IDs `p11-atspi-ws`, `p11-atspi-profile`, `p11-atspi-rule`) para que os botões de remoção
existam na árvore. Não foi usado `kwin-mcp`; a instância real do utilizador não foi fechada,
levantada nem modificada (a instância única usa um bus diferente).

Regra de paragem aplicada: **uma tentativa**. O probe terminou com exit 0, sem worker `-6` e sem
barramento inacessível, pelo que **não houve repetição** e o caso não foi classificado
`blocked`. Não houve polling de estado nem laços de espera fora da sonda de arranque do próprio
script (limite interno de 45 s; o `timeout` externo de 60 s não disparou).

## Resultado observado (literal)

O probe ligou via `pyatspi` 1.9.0, encontrou a aplicação `Linux Context` (application, 1 filha)
e imprimiu a árvore completa com `role`, `name`, `description`, `states` e `actions`. A árvore
inicial mostrou a página inicial; o único accionamento foi `Press` no botão próprio
**«Editar disposição»** para tornar os botões de remoção alcançáveis — nenhuma janela alheia
foi clicada. Depois disso, a árvore continha:

```text
[button] name='Remover perfil'
         description='Remove este perfil e recarrega a lista de perfis.'
         states=['enabled','focusable','sensitive','showing','visible'] actions=['Press','Set Focus']
[button] name='Remover regra do utilizador'
         description='Remove esta regra do utilizador e recarrega a lista de regras.'
         states=['enabled','focusable','sensitive','showing','visible'] actions=['Press','Set Focus']
```

O resumo impresso foi `# SUMMARY nodes=193 targets=2`; **193 é a soma de dois snapshots**
(árvore inicial + árvore depois de abrir o editor), não uma contagem de nós simultâneos — o
script soma `walk(app)` nas duas passagens. Além destes botões, a árvore regista rótulos,
`text`, `spin button`, `check box`, separadores e barras de deslocação, todos com nome/estados
observados (ver log). **Diálogo de confirmação: não exercitado nesta sonda** — não foi
pressionado o botão «Remover» de um contexto nem qualquer botão de remoção gravado; nada aqui
afirma que o editor abre ou não abre diálogo ao remover perfis/regras. O botão «Remover regra»
de uma regra de janela **não foi alcançado**: o perfil semeado não tinha regras de janela
(`Regras de janela (0)`, `rules=[]`), enquanto o botão «Remover regra do utilizador» estava
presente. Diálogos modais de remoção já têm evidência anterior em
`docs/evidence/p10-theme-a11y.md` (secção 3, `virtual`), não reivindicada aqui.

## Limites e grau

- `virtual`: AT-SPI e KWin reais, mas ecrãs virtuais e dados/config isolados; não prova leitor
  de ecrã físico, foco visual, tema/escala, nem a sessão live do utilizador.
- `unverified` (inalterado): AT-SPI na sessão live do utilizador, onde o worker do
  `kwin-mcp` morreu com `-6` na Fase 10. O socket isolado mostra que a partilha de
  `/run/user/1000/at-spi/bus_0` é evitável em KWin virtual; isso **não** revalida a sessão live.
- O log é a saída bruta do script; a única transformação foi o redireccionamento para ficheiro.
  Nenhuma árvore foi reconstruída a partir de capturas ou de execuções anteriores.
