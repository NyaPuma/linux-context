# Phase 15 — Hyprland backend: auditoria de ambiente e adaptador

Data: 2026-12-02

## Ambiente real

Comandos executados no worktree `/home/puma/.local/share/opencode/worktree/c6eb2c/phase15-hyprland-backend`:

```bash
printf 'HYPRLAND_INSTANCE_SIGNATURE=%s\nXDG_CURRENT_DESKTOP=%s\n' "${HYPRLAND_INSTANCE_SIGNATURE:-}" "${XDG_CURRENT_DESKTOP:-}"
command -v hyprland || echo 'hyprland not installed'
command -v hyprctl || echo 'hyprctl not installed'
```

Saída exacta:

```text
HYPRLAND_INSTANCE_SIGNATURE=
XDG_CURRENT_DESKTOP=KDE
hyprland not installed
hyprctl not installed
```

Conclusão: não existe sessão Hyprland real neste ambiente. `HYPRLAND_INSTANCE_SIGNATURE` está ausente, o desktop actual é KDE, e `hyprland`/`hyprctl` não estão instalados. Qualquer capacidade de escrita, captura ou restauro permanece **não verificada**; não se deve declarar suporte.

## Fontes oficiais consultadas

Data de consulta: 2026-12-02.

- https://wiki.hypr.land/ipc/
- https://wiki.hypr.land/configuring/core/dispatchers/
- https://wiki.hypr.land/configuring/core/advanced-configuration/using-hyprctl/
- https://wiki.hypr.land/configuring/selectors/
- https://github.com/hyprwm/Hyprland

Factos relevantes recolhidos das fontes (para orientar a evolução futura, sem assumir implementação verificada):

- IPC Hyprland tem sockets separados para pedidos e eventos; ligações são síncronas e o fecho é obrigatório.
- `dispatch` pode ser invocado via `eval 'hl.dispatch(...)'`.
- `hl.dsp.window.move/resize` recebe `window`, `x`, `y`, `relative`, `workspace`, `monitor`.
- Selectores incluem `address:0x...`, workspace por nome e monitor por nome.

## Auditoria do adaptador actual

Ficheiros auditados (leitura, sem modificação):

- `src/infrastructure/hyprland/hyprland_backend.h`
- `src/infrastructure/hyprland/hyprland_backend.cpp`
- `tests/tst_hyprland_backend.cpp`

### Problemas concretos encontrados

1. **Valores por omissão silenciosos em parsing numérico/geométrico** (`src/infrastructure/hyprland/hyprland_backend.cpp`): `boundedInt()` devolve `fallback` para valores ausentes/não numéricos/fora de intervalo (linhas ~56-65); `geometryOf()` usa `0` como fallback para `at/size` e força dimensões negativas a `0` (linhas ~87-95); `parseDisplays()` usa `0` para `width/height` ausentes/inválidos e `1.0` para `scale` inválida (linhas ~168-172). Isto pode mascarar dados incompletos ou malformados.
2. **Campos do cliente ignorados** (`parseWindows`, linhas ~115-139): `mapped`, `hidden`, `window_type`, `pid` e `workspace.name` são recebidos no JSON de teste/IPC mas não são validados nem mapeados para `WindowInfo`. A semântica de visibilidade/tipo/PID fica ausente do modelo actual.
3. **Detecção incompleta de monitores/workspaces** (`parseDisplays`/`countWorkspaces`, linhas ~143-205): não há detecção de monitores duplicados por nome; workspaces cujo `monitor` não corresponde a nenhum display conhecido são ignoradas silenciosamente (`continue`, linha ~196), sem erro nem diagnóstico; `desktopCount` é apenas incrementado sem validar consistência.
4. **Cobertura de testes insuficiente para caminhos de falha/fila/cancelamento** (`tests/tst_hyprland_backend.cpp`): existem testes para erro prefixado, JSON inválido, payload oversized, workspaces inválidas, timeout, falha de ligação, versão indisponível e unsupported capture/restore. Não há teste explícito para caminho de socket inválido/ausente além do fluxo indirecto, nem para comportamento de fila/cancelamento quando pedidos pendentes falham em sequência; o fake server não modela cancelamento explícito.
5. **`captureLayout`/`restoreLayout` apenas `Unsupported`** (`hyprland_backend.cpp`, linhas ~489-500): ambos reportam `CapabilityStatus::Unsupported` com mensagem e, no caso de capture/restore, fazem diagnóstico via `j/clients`. Não existe prova de conceito de captura/restauro; restauração por dispatch não está implementada. Sem sessão real, estas capacidades devem permanecer não suportadas/não verificadas.

## Limitações desta auditoria

- Sem sessão Hyprland real, sem `hyprctl`, sem VM e sem mocks de sessão real: não houve execução contra compositor.
- Não foram feitas alterações de código nem instalações.
- A auditoria baseia-se na leitura do código actual e nas fontes oficiais; factos de API Hyprland devem ser revalidados quando houver ambiente real.
