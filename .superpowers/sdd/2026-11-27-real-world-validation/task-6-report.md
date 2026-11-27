# Task 6 — Documentação, ADR, QA final e relatório (Fase 3.2)

- Data: 2026-11-27
- Branch: `phase32-real-validation`; HEAD de partida: `25ee669` («test: replay two-output KWin
  with real geometry and reorder evidence»)
- Estado: concluído. Commit final: `docs: close phase 3.2 with ADR-0007 and final QA`
  (SHA em `git log -1`).
- Âmbito: apenas documentação e QA. **Nenhuma linha de C++/QML foi alterada**; não foram iniciadas
  a Fase 4, backends GNOME/Sway/Hyprland nem execução de plugins.

## 1. Ficheiros alterados

| Ficheiro | Alteração |
|---|---|
| `docs/decisions/ADR-0007-instance-and-hardening.md` | **Novo.** Política de instância única (`org.linuxcontext.App.Raise()`), limite de foco sob prevenção de roubo de foco do KWin, descarrego do script pelo caminho carregado, matching global, limites D-Bus (peer/64 KiB), âmbito do `0600` (com excepção `0644` do script KWin) e os quatro graus de evidência. |
| `README.md` | 15 alvos CTest; ciclo real e instância única assinalados como concluídos; distinção clara entre KWin virtual com dois ecrãs e monitores físicos por validar; secção de validação com saídas reais da QA final. |
| `docs/ROADMAP.md` | Fase 3.2 marcada como concluída (Tasks 1-6), com o estado actualizado; Fase 4 identificada como próxima fase recomendada (editor visual de layouts); removida a afirmação desactualizada de que a segunda instância mostra «Backend indisponível». |
| `docs/ARCHITECTURE.md` | `InstanceController` na camada Application, atribuição global no matcher, endurecimento D-Bus/permissões na Infrastructure, shutdown limpo e os quatro graus de evidência. |
| `docs/SECURITY_AUDIT.md` | Referências de linha desactualizadas corrigidas (ver §4); respostas inline a achados antigos; nova secção «Disposição final dos riscos residuais» com **29 entradas** (corrigido / verificado / aceite / não verificado / diferido); conclusão reescrita. |
| `docs/TESTING.md` | Caption histórica da captura 150 % corrigida; nova secção «QA final da Fase 3.2» com comandos, saídas reais, verificação visual e limitações. |
| `docs/capability-matrix.md` | Protocolo com verificação de UID/limite de 64 KiB; segunda instância descrita pelo comportamento actual; tabela de evidência com quatro linhas (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`). |
| `docs/PLATFORM_SUPPORT.md` | Instância única e limite de foco; `Raise()` não reivindica mudança de janela activa; ponteiro para os quatro graus e para o procedimento real. |
| `docs/INTEGRATION_PROCEDURE.md` | Passo de arranque alinhado com o guard `Raise()` (a mensagem «Backend indisponível» passou a ser um sinal de anomalia, não o comportamento esperado). |
| `docs/screenshots/README.md` | A captura `p3-light-150-scale.png` passou a estar identificada como histórica, anterior à política de instância única. |

## 2. Decisões arquitecturais registadas (ADR-0007)

1. **Instância única:** guard `org.linuxcontext.App` (`/linuxcontext/app`, `org.linuxcontext.App1`,
   `Raise()`) antes de qualquer backend. A segunda instância levanta a primeira e termina com
   código 0, sem registar `org.linuxcontext.Agent`. Sem barramento de sessão, o arranque continua.
2. **`Raise()` com aceitação limitada:** sinal `raiseRequested` ligado a `show()`/`raise()`/
   `requestActivate()` no QML. Não é prometida a mudança de janela activa: o KWin pode recusar o
   foco em Wayland por prevenção de roubo de foco. O teste unitário confirma a emissão; a sessão
   real confirmou o handler, não a activação.
3. **Descarrego do script:** `shutdown()`/`aboutToQuit` usa o caminho completo devolvido por
   `loadScript`/`isScriptLoaded` como `pluginName` em
   `org.kde.kwin.Scripting.unloadScript`; verifica a resposta e o estado final, e não toca em
   scripts de terceiros. `SIGTERM`/crash não percorre esse caminho — limite documentado.
4. **Matching global:** grafo bipartido só com arestas `Exact`/`High`, selecção pelo melhor perfil
   lexicográfico, ambiguidade conservadora em empates e falha segura quando o orçamento é
   esgotado; `Weak`/`Probable` nunca movem janelas. API pública inalterada (um `WindowMatch` por
   selector), preservando restauro tudo-ou-nada e `layoutProgress`.
5. **Endurecimento:** payloads > 64 KiB rejeitados antes do parse; `serviceOwner`/`serviceUid`
   comparados com `getuid()` via `QDBusContext` no objecto exportado, incluindo `NextCommand`;
   chamadas directas em processo permanecem válidas para testes; sem polkit/rede; `0600` em
   SQLite/`-wal`/`-shm` e KConfig, com `0644` deliberado no script KWin.
6. **Quatro graus de evidência:** `unit-tested`, `simulated backend`,
   `actual compositor verification`, `unverified`. Um compositor real com fonte de comandos
   simulada continua no terceiro grau apenas com a ressalva explícita; nenhum resultado de
   backend falso é promovido a verificação real.

## 3. Comandos e saídas reais (2026-11-27)

Executados no worktree, com `set -e` efectivo e registos em `/tmp/opencode/p32qa/`.

### 3.1 Build e testes

```text
cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed out of 15
  Total Test time (real) =   2.92 sec
  15/15: appstreamtest, workspace-repository, workspace-list-model, workspace-serializer,
  schema-migrations, activation-service, window-protocol, settings, automation-engine,
  plugin-registry, desktop-environment, window-identity, window-matcher,
  window-startup-tracker, instance-controller

cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  exit 0; 100% tests passed out of 15
  Total Test time (real) =   4.79 sec
  build termina em [142/142] Linking CXX executable bin/tst_window_startup_tracker
```

### 3.2 Formatação e análise estática

```text
git clang-format --diff HEAD   -> exit 0; "no modified files to format"
git diff --check               -> exit 0
compile DB: 96 entradas; -mno-direct-extern-access removido como no CI
  (saída: /tmp/opencode/p32qa/compile-db/compile_commands.json)
clang-tidy -p /tmp/opencode/p32qa/compile-db --quiet --warnings-as-errors=  (20 ficheiros src/*.cpp)
  exit 0; 174 linhas "warning:"; 0 erros
  checks mais frequentes: readability-trailing-comma (38), pro-bounds-array-to-pointer-decay (23),
  performance-implicit-conversion-in-loop (17), pro-bounds-avoid-unchecked-container-access (13)
clazy-standalone -p /tmp/opencode/p32qa/compile-db  (20 ficheiros src/*.cpp)
  exit 0; 0 erros; 249 linhas de aviso (39 únicos), incluindo 112 avisos repetidos de
  -Wunknown-warning-option (-Wlogical-op é específico do GCC) e range-loop-detach preexistente
clang-format --dry-run -Werror em todo o src
  exit 123; 74 violações preexistentes em 8 ficheiros (estilo LLVM/Attach vs Allman antigo).
  Nenhuma reformatação ampla: as linhas alteradas estão limpas segundo git clang-format.
```

Versão das ferramentas LLVM nesta máquina: 23.1.5. Contagens de avisos podem diferir noutras
versões; os exit codes e a ausência de erros são os resultados relevantes.

### 3.3 QML e validadores de metadados

```text
command -v qmllint            -> não está no PATH
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 erros de sintaxe; 469 avisos
  (467 unqualified, 1 missing-property, 1 Quick.layout-positioning)
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validação bem sucedida: redundante: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop
  exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido (PO-Revision-Date, Last-Translator, Language-Team, Language)
python3 JSON check (CMakePresets.json) -> OK
```

## 4. Verificação visual (capturas reais já guardadas)

Sessão actual: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`. `kscreen-doctor -o` reporta um único ecrã físico `eDP-1`,
1920x1080 e `Scale: 1`. Reinspeccionei as imagens existentes; **não** criei capturas novas.

| Imagem | Observação ao inspeccionar |
|---|---|
| `docs/screenshots/p3-dark-main.png` | Tema escuro; «Backend kwin-wayland pronto»; nome de contexto longo elidido sem sobreposição; captura 1920x1080. |
| `docs/screenshots/p3-light-preferences.png` | Tema `Light` aplicado no painel Preferências; fundo claro e texto escuro legíveis, sem clipping. |
| `docs/screenshots/p3-light-150-scale.png` | `QT_SCALE_FACTOR=1.5`; texto/botões legíveis sem clipping. «Backend indisponível» é história de uma segunda instância anterior ao guard `Raise()` — não é o comportamento actual. |
| `docs/screenshots/p32c-08-restore-success.png` | Caixa «Activação terminada» com `Disposição reposta: 5 janela(s) [backend: supported]`; Konsole e Dolphin nas posições restauradas com novos IDs. |
| `docs/screenshots/p32a-04-restore-failed-dynamic-title.png` | Falha explícita por título dinâmico; janelas não movidas. |
| `docs/screenshots/p32e-10-ambiguous-same-app.png` | Falha explícita por ambiguidade com duas janelas Konsole. |
| `docs/evidence/p32-two-outputs-backend-ready.png`, `p32-two-outputs-after-move-by-name.png` | KWin **virtual** com dois ecrãs (workspace 2560x800); backend pronto e janelas reais, uma por ecrã, após movimento por `output.name`. |

Escala: 100 % observada no ecrã real e nas capturas; 150 % exercitada via `QT_SCALE_FACTOR`.
125 % e 200 % não foram exercitados. Temas claro/escuro verificados em capturas reais; leitor de
ecrã completo e navegação por teclado apenas parcialmente (nomes/estados AT-SPI).

## 5. Evidência real das fases anteriores referida na documentação

- **actual compositor verification (1 ecrã físico):** ciclo fechar→reabrir→restaurar em Plasma
  Wayland live; `dbus-monitor` com `windowAdded`/`windowRemoved`, geometria baseline/final em
  `docs/screenshots/p32c-final-geometry.log`, procedimento em `docs/INTEGRATION_PROCEDURE.md`.
  Nenhuma janela do utilizador foi fechada; PIDs do procedimento terminados no fim.
- **actual compositor verification (KWin virtual, 2 ecrãs):** `kwin_wayland --virtual
  --output-count 2 --width 1280 --height 800` em `dbus-run-session`; `workspace.screens`, `list`
  e `move` por `output.name` com geometria real em
  `docs/evidence/p32-two-outputs-final-geometry.log`. A fonte dos comandos foi um cliente Python
  (`p32-two-outputs-mock-agent.py`); compositor, script, janelas e geometrias são reais.
- **Instância única:** `busctl --user introspect org.linuxcontext.App /linuxcontext/app` mostrou
  `org.linuxcontext.App1.Raise`; segunda instância com exit 0 e sem novo `org.linuxcontext.Agent`;
  `dbus-monitor` capturou `unloadScript(<caminho completo>)` no shutdown limpo e
  `isScriptLoaded(path)` passou a `false`, sem afectar scripts alheios (relatórios Task 2/4).

## 6. Disposição dos achados de segurança

A nova secção de `docs/SECURITY_AUDIT.md` atribui estado a 29 achados residuais. Pontos centrais:

- **Corrigidos/verificados:** segunda instância (agora `Raise()`); descarrego do script no
  shutdown limpo; limite de payload e verificação de UID (com teste de UID sintético); `0600` em
  SQLite/KConfig; propagação de erro em migrações; contagem «12 casos» inexistente em documentos
  versionados.
- **Aceites com decisão explícita:** mesmos UIDs autorizados (sem polkit); lista negra de
  wrappers; timeout de arranque de 30 s não exercitado em tempo real; confiança de plugins ligada
  ao ID enquanto não houver código nativo; orçamento determinístico do matcher.
- **Não verificados / diferidos:** chamador D-Bus com UID estrangeiro real (sem `CAP_SETUID`),
  `-wal`/`-shm` recriados depois de checkpoint (herdam `umask`), directório partilhado, dois
  monitores físicos, escala mista, `outputSerial` não vazio, ordem numérica dos ecrãs,
  GTK/XWayland/transitórias, Flatpak/CI e assinatura de manifestos.
- **Referências de linha:** corrigidas em `activation_service.cpp`, `automation_engine.cpp`,
  `xdg_desktop_entry.cpp`, `workspace_serializer.cpp`, `workspace_repository.cpp`,
  `plugin_registry.cpp`, `main.cpp`, `kwin_window_backend.h`; as referências a
  `docs/capability-matrix.md` passaram a citar secções, não números de linha.

## 7. Limitações conhecidas

- `Raise()` não garante mudança de janela activa; depende da política de foco do KWin.
- Com `SIGTERM`/crash, o script KWin pode ficar carregado (apenas o shutdown limpo descarrega).
- `0600` não é reaplicado se o SQLite recriar `-wal`/`-shm` após checkpoint; depende do `umask`.
- O teste de UID sintético exercita o ramo de recusa, mas não há chamador com UID estrangeiro real.
- O matcher degrada para `ambiguous` quando excede os limites determinísticos; pico de RSS não medido.
- Dois monitores físicos, escala mista, reordenação numérica, desconexão/reconexão e restauro
  completo com layout multi-ecrã permanecem `unverified`.
- `qmllint` não está no `PATH` (caminho real `/usr/lib/qt6/bin/qmllint`); Flatpak e GitHub Actions
  não foram executados localmente; PyYAML/validação YAML não foi exercitada nesta task.
- Deriva de formatação preexistente (74 violações em 8 ficheiros) não foi reformatada; as linhas
  alteradas estão limpas.

## 8. Próxima fase recomendada

**Fase 4 — editor visual de layouts.** A base está pronta: esquema 2 com selectores por janela,
`outputName`/`outputSerial` persistidos e `userRuleId` reservado, matching global e evidência real
do protocolo em KWin. A Fase 4 deve introduzir editor visual, perfis por monitor/resolução, regras
por classe/app ID/título, mapeamento para áreas de trabalho virtuais e detecção de layouts
incompatíveis — sem iniciar backends de outros compositores nem execução de plugins. Antes de
publicação ampla, continuar a priorizar a validação com dois monitores físicos, escala mista e
janelas GTK/XWayland/transitórias.

## 9. Concerns finais

- As contagens de avisos de `clang-tidy`/`clazy` dependem da versão das ferramentas (LLVM 23.1.5
  aqui); os exit codes e a ausência de erros são estáveis.
- A QA final não repetiu capturas de ecrã: a verificação visual usa capturas reais guardadas nas
  fases anteriores e inspeccionadas agora; a captura 150 % é anterior à política de instância única.
- O relatório depende, para os eventos de compositor, de logs/capturas já cometidos nas Tasks 4/5
  e dos relatórios dessas tasks; nada aqui afirma uma nova sessão live na Task 6.
