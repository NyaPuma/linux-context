# Processo de release — Linux Context 0.1.0

- Data: 2026-11-28 (actualizado em 2026-11-29 para a release candidate)
- Estado: **pré-visualização técnica**. Nenhum artefacto foi publicado ou assinado; sem tag,
  assinatura, mudança de identidade ou mudança de versão na Fase 9.
- Ambiente de validação: CachyOS/Arch, Qt 6.12.1, KF6 6.32.0, Plasma Wayland, KWin 6.8.3,
  GCC 16.2.1, CMake 4.5.1, Ninja 1.13.2.

Este documento descreve o que é reproduzível nesta máquina e separa isso do que ficou
**bloqueado**. O número `0.1.0` mantém-se por decisão explícita (design da Fase 8); uma
mudança de versão exigiria outra decisão. A identidade da aplicação
(`org.linuxcontext.LinuxContext`, domínio `linuxcontext.org`) permanece **provisória/bloqueada**
até confirmação de domínio, marca e colisão de nomes — a publicação formal não pode avançar
enquanto isso não estiver resolvido.

## 1. Configurar, compilar e testar

Os presets `dev` (Debug) e `release` (Release) estão em `CMakePresets.json`. Configure e
compile cada um antes de confiar nos testes:

```sh
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
```

Saída real obtida nesta verificação (2026-11-28, branch `phase8-release`):

```text
dev:     100% tests passed out of 21   (Total Test time (real) =  16.87 sec)
release: 100% tests passed out of 21   (Total Test time (real) =  18.91 sec)
```

Os 21 alvos são os mesmos em dev e release; os slots de upgrade/recuperação da Fase 8 foram
acrescentados ao alvo existente `schema-migrations`, sem novo alvo CTest. Saídas completas em
`docs/TESTING.md` (secção da Fase 8); a transcrição versionada está em
`docs/evidence/phase8-final-qa.log`. Os logs crus ficam em `/tmp/opencode/phase8qa/` e não são
versionados.

Na Fase 9 (Task 8, 2026-11-29) o workflow `.github/workflows/ci.yml` passou a configurar, compilar
e testar também o preset `release`; as execuções locais dos dois presets voltaram a **21/21**, com
um build release completo (76 alvos). A Fase 10 acrescentou o harness JS ao CTest (**22/22**) e a
Fase 11 acrescentou `qml-layout-editor` (**23/23** em dev e release). As execuções remotas
`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` e
`https://github.com/NyaPuma/linux-context/actions/runs/46306674576` terminaram 19/19 passos
`success`, mas **precedem os commits da Fase 11**; o CI do código actual deste branch não correu
e nenhuma nova run foi pedida.

## 2. Formatação e análise estática

A formatação usa o estilo do repositório; as linhas alteradas têm de passar no *dry-run*:

```sh
clang-format --dry-run --Werror <ficheiros C++ alterados>
git clang-format --diff HEAD
git diff --check
```

Nesta verificação: `clang-format --dry-run --Werror tests/tst_schema_migrations.cpp`
(exit 0), `git clang-format --diff HEAD` → `no modified files to format` (exit 0) e
`git diff --check` (exit 0).

O `clang-tidy` e o `clazy-standalone` exigem uma compile database filtrada: esta máquina usa
GCC 16 e a flag `-mno-direct-extern-access` não é reconhecida pelo clang. A filtragem é a mesma
do workflow de CI (remover essa flag de todas as entradas):

```sh
python3 - <<'PY'
import json, os
db = json.load(open('build/dev/compile_commands.json'))
for entry in db:
    entry['command'] = entry.get('command', '').replace('-mno-direct-extern-access', '')
os.makedirs('/tmp/opencode/phase8qa/compile-db', exist_ok=True)
json.dump(db, open('/tmp/opencode/phase8qa/compile-db/compile_commands.json', 'w'), indent=1)
PY
FILES=$(find src -name '*.cpp' | sort)
clang-tidy -p /tmp/opencode/phase8qa/compile-db --quiet --warnings-as-errors= $FILES
clazy-standalone -p /tmp/opencode/phase8qa/compile-db $FILES
```

Nesta máquina a invocação única do `clang-tidy` com os 26 ficheiros é demasiado lenta. A variante
reproduzível usada na verificação final analisa um ficheiro por invocação, em quatro grupos
paralelos, sem alterar CHECKS nem compile database:

```sh
FILES=$(find src -name '*.cpp' | sort)
printf '%s\n' $FILES | split -n l/4 -d - /tmp/opencode/phase8qa/tidy-group-
for group in /tmp/opencode/phase8qa/tidy-group-*; do
  while read -r file; do
    clang-tidy -p /tmp/opencode/phase8qa/compile-db --quiet --warnings-as-errors= "$file" \
      >> /tmp/opencode/phase8qa/clang-tidy-final-summary.log 2>&1
  done < "$group" &
done
wait
# Repetir isoladamente os ficheiros interrompidos por sinal (4 nesta verificação)
```

Nesta verificação a compile database tinha 126 entradas (126 filtradas); os 26 ficheiros
`src/**/*.cpp` foram analisados: `clang-tidy` e `clazy-standalone` terminaram com exit 0 e
**0 erros**, apenas avisos pré-existentes de estilo/complexidade e ruído de flags do GCC
(`clang-tidy`: 283 linhas de aviso; `clazy-standalone`: 418). Contagens e metodologia em
`docs/TESTING.md`. Com a compile database **original**, o clang rejeita
apenas `-mno-direct-extern-access` — é uma limitação de ferramenta, não do código. Nesta
máquina, a análise dos 26 ficheiros numa só invocação do `clang-tidy` foi excessivamente lenta;
a verificação final dividiu a mesma lista em quatro grupos paralelos (sem alterar CHECKS nem
compile database), para cobrir todos os ficheiros com a mesma configuração.

O wrapper `clazy` 1.17 não aceita `-p`/`--quiet` neste ambiente; usa-se `clazy-standalone`.

O `qmllint` não está no `PATH`; o executável real é `/usr/lib/qt6/bin/qmllint`:

```sh
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
```

Nesta verificação: exit 0, **0 erros de sintaxe** e avisos `unqualified` de propriedades
injectadas por C++ (contagem em `docs/TESTING.md`). A validação definitiva é a geração da cache
QML pelos builds dev/release e a execução em Wayland real. Desde a Task 8 o `qmllint` (com
fallback para `/usr/lib/qt6/bin/qmllint`) e `plugin_tool --validate examples/plugins/*.json` são
passos do CI; os avisos não são suprimidos e as contagens da Fase 9 estão em `docs/TESTING.md`.

## 3. Validadores de metadados, tradução e plugins

```sh
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
desktop-file-validate org.linuxcontext.LinuxContext.desktop
msgfmt --check --check-header -o /dev/null po/linux-context.pot
node --check src/infrastructure/kwin/script/contents/code/main.js
python3 -c 'import json; json.load(open("CMakePresets.json"))'
build/dev/bin/plugin_tool --validate examples/plugins/*.json
```

Saída real nesta verificação: `appstreamcli` → `✔ Validação bem sucedida: redundante: 1`
(exit 0); `desktop-file-validate` → sem saída (exit 0); `msgfmt` → exit 0 com 4 avisos de
cabeçalho ainda com valores iniciais (`PO-Revision-Date`, `Last-Translator`, `Language-Team`,
`Language`); `node --check` → exit 0; `CMakePresets.json` → JSON válido; `plugin_tool` →
exit 0 para `automation.json` (`org.linuxcontext.exemplo.automacao`) e `read-only.json`
(`org.linuxcontext.exemplo.leitura`).

A validação YAML dos ficheiros `.github/workflows/ci.yml` e `flatpak/...` não foi possível
nesta máquina: o módulo Python `yaml` não está instalado (`ModuleNotFoundError`), embora o CI
o instale. Não é apresentada como validada.

## 4. Tag assinada e checksums — procedimento, NÃO executado

Quando existir uma versão publicável, identidade confirmada e chave de assinatura decidida:

```sh
git tag -s vX.Y.Z -m 'Linux Context vX.Y.Z'
git tag -v vX.Y.Z
git push origin vX.Y.Z
sha256sum <artefactos publicados> > SHA256SUMS
sha256sum -c SHA256SUMS
```

**Não executado nesta fase.** Não existe chave/identidade de assinatura decidida, não há
artefactos publicados e o domínio/marca ainda não foram confirmados. Criar uma tag assinada
aqui exigiria credenciais que o utilizador não forneceu e faria passar por resolvida uma
identidade que está bloqueada. O `git tag -s` acima é o comando a usar **no momento da
publicação**, não uma evidência desta entrega. O mesmo se aplica ao `sha256sum`: há comandos
reproduzíveis, mas nenhum ficheiro publicado para os aplicar.

## 5. Publicação

A publicação formal está bloqueada por: (a) identidade/reverse-DNS/domínio provisórios;
(b) ausência de prova de conceito real em GNOME/Sway/Hyprland (Fase 7); (c) flatpak-builder,
CI remoto e chave de assinatura indisponíveis; (d) pacotes nativos testados apenas em
Arch/CachyOS. Até lá, `0.1.0` é apenas uma pré-visualização técnica construída a partir do
código-fonte.

## 5.1 Classificação dos bloqueios na RC (2026-11-29)

A evidência da Fase 9 não remove os bloqueios acima: apenas dá estado real a alguns deles. A
classificação usa `verified`, `partial` e `blocked`, sem promover `unit-tested` a prova de
compositor nem um ecrã físico a dois monitores. O detalhe item a item está em
`docs/RELEASE_CHECKLIST.md`.

| Bloqueio / critério | Classificação | Evidência da Fase 9 e limite |
|---|---|---|
| Build/teste dev + release e verificações locais do CI | `verified` | 21/21 na RC, 22/22 após a Fase 10 e **23/23** após a Fase 11 em cada preset; passos locais do workflow (qmllint, manifestos, metadados) executados. O CI remoto tem apenas as runs `46283717225` e `46306674576` (19/19 cada, anteriores à Fase 11), não uma execução do código actual. |
| Rascunho atómico, `0700`/`0600`, migração 7/repetição, gatilhos e custo de consentimento | `verified` (`unit-tested`) | Tasks 1–5; rollback por gatilho SQLite, symlink rejeitado e `strace`, repetição após reinício com consentimento corrente, 0,115 ms/leitura. |
| Ciclo real em Plasma Wayland | `verified` (`actual compositor verification`) | Task 7: novos IDs/PIDs, geometria exacta e logs D-Bus em `docs/evidence/p7-real-kwin-*.log`. |
| `listDisplays` e restauro por perfil | `partial` | Task 7 num único ecrã (`eDP-1`, serial vazio, `desktopCount:1`, 5 regras); por auto-selecção e por ID. |
| Dois monitores físicos, escala mista, serial não vazio, topologia e restauro multi-ecrã | `blocked` (`unverified`) | Sem sessão com dois monitores físicos; o KWin virtual de dois ecrãs permanece `virtual`. |
| `Weak`/`Probable`/ambiguidade em sessão real | `partial` | Falha fechada apenas `unit-tested`; nenhum caso promovido em sessão real. |
| Gatilhos automáticos no compositor | `verified` | Fase 10 Task 7: `SessionStart`, `FileAppeared` e `Timer` dispararam na aplicação real em Plasma Wayland (`actual compositor verification`); limites documentados: rótulos de estado na UI e reentrância de `Timer` < 60 s permanecem `unverified`/`unit-tested`. |
| Tema `Light` | `partial` | Sintoma histórico não reproduzido; paleta global declarada, sem mudança visual atribuível. |
| Identidade/domínio, assinatura/tag/artefactos, Flatpak/pacotes nativos e POCs de outros compositores | `blocked` | Inalterado face à Fase 8; ver secções 4 e 5 e a tabela «O que NÃO foi executado». |

### Reconciliação da Fase 11 (2026-11-30)

- **Atalhos externos:** os sinais `yourShortcutGotChanged`/`yourShortcutsChanged` passaram a ser
  espelhados em runtime sem polling nem escrita no daemon (ADR-0013). Evidência `virtual` no
  código de produto compilado num helper (`docs/evidence/p11-shortcut-external-change.md`);
  `unverified` dentro do processo GUI, no kcm da sessão live e no `setShortcut` sem sinal.
- **QuickTest:** `qml-layout-editor` no CTest (3 casos; 23/23 em dev e release), sem pixel-diff;
  a tabela acima reflecte a contagem actual.
- **AT-SPI:** árvore lida com `pyatspi` em KWin isolado (`virtual`,
  `docs/evidence/p11-atspi.md`); diálogo de confirmação e «Remover regra» de janela não
  exercitados/não alcançados; AT-SPI na sessão live continua `unverified`.
- **Hardware:** uma única saída física `eDP-1` (`1920x1080@60`, escala 1) observada com
  `kscreen-doctor -o` e `wayland-info` (`docs/evidence/p11-hardware.md`); dois monitores físicos,
  escala mista, serial não vazio e topologia dinâmica permanecem `unverified`/`blocked`. Nenhuma
  saída virtual criada na Fase 11 e nenhuma promoção de `virtual` a `actual compositor
  verification`. Os quatro graus de ADR-0007 mantêm-se.

## O que NÃO foi executado nesta máquina (e porquê)

| Item | Estado | Razão factual |
|---|---|---|
| Assinatura de artefactos / `git tag -s` | **não executado** | Sem chave, credenciais ou identidade decidida; nenhum artefacto publicado |
| Build Flatpak | **não executado** | `flatpak-builder` não está instalado; o manifesto em `flatpak/` é um esqueleto (o controlo de janelas não está disponível na sandbox) |
| GitHub Actions (CI remoto) | **não executado** | Só corre no GitHub; a execução local não foi reproduzida. `ci.yml` existe, mas a validação YAML local falhou por falta do módulo `yaml` |
| Outras distribuições | **não executado** | Apenas Arch/CachyOS está disponível nesta máquina; Debian/Fedora/etc. permanecem `unverified` |
| Outros compositores (X11, GNOME, Sway, Hyprland) | **não executado** | Sem sessões reais; apenas adaptadores de investigação e servidores IPC falsos (`unit-tested`) |
| Suíte QML automatizada | **executada na Fase 11** (`qml-layout-editor`, 3 casos, 23/23) | O bloqueio da Fase 10 foi superado com context properties antes de `create()`; corre `offscreen` no CTest. Não há pixel-diff nem verificação de renderização em ecrã físico — a interface continua exercitada em sessões Wayland reais |
| Revisão jurídica formal / redistribuição de licenças | **não executada** | A revisão das licenças **declaradas pelos pacotes** está concluída em `docs/DEPENDENCIES.md`; a leitura dos textos legais e a decisão sobre redistribuir dependências exigem decisão separada |

Os quatro graus de evidência (`unit-tested`, `simulated backend`, `actual compositor
verification`, `unverified`) mantêm o significado definido em
`docs/decisions/ADR-0007-instance-and-hardening.md`. Nenhum resultado de backend falso é
apresentado como prova de compositor. O estado item a item está em
`docs/RELEASE_CHECKLIST.md`; os comandos e saídas completos desta verificação estão em
`docs/TESTING.md`.
