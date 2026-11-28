# Fase 7 — Portabilidade investigada — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Investigar e implementar adaptadores de leitura para Sway/Hyprland e um adaptador GNOME explícito, sem reivindicar suporte não validado.

**Architecture:** Domain port (`WindowManagerBackend`) → Infrastructure adapters (Sway/Hyprland IPC locais) → Application compatibility matrix. Nenhum factory/wiring em produção até POC real.

**Tech Stack:** C++20, Qt 6.12 (`QLocalSocket`/`QLocalServer` nos testes), CMake/Ninja, Qt Test/CTest.

**Spec:** `docs/superpowers/specs/2026-11-27-portability-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; sem novas dependências; QML intocada.
- Nenhum shell/root/rede remota; sockets Unix locais com caminho validado.
- Nenhuma janela é movida; `restoreLayout()` devolve `Unsupported` fora do KWin validado.
- `CompositorBackends::capabilities()` permanece vazio para não-Plasma; UI continua «por validar».
- IDs de janela de outros compositores são de sessão, nunca chave persistida.
- Testes com fake IPC não são evidência de compositor real; docs devem dizer `unverified`.
- 19 alvos CTest existentes continuam verdes; clang-format/tidy/clazy/qmllint/validadores.
- Sem Fase 8, sem instalação de compositores, sem VMs.

## Review Focus

- Framing Hyprland trocado por专职 → seguir contrato verificado do `hyprctl` (Task 2).
- Backend não ligado à UI mas devolvendo `Supported` → matriz vazia e `captureLayout` Unsupported (Tasks 1/4).
- Versão ilegível aceita → `Unavailable` (Tasks 1/2).
- ID de janela persistido como chave → apenas string de sessão (Tasks 1/2).
- Documentação a afirmar suporte → quatro graus de evidência e `unverified` (Task 4).

---

### Task 1: Port e adaptador Sway

**Files:** Modify `src/domain/ports/window_manager_backend.h`; Create `src/infrastructure/sway/sway_backend.h/.cpp`; Test `tests/tst_sway_backend.cpp`.

- [ ] **Step 1:** Testes com fake IPC i3 (`GET_VERSION=7`, `GET_OUTPUTS=3`, `GET_WORKSPACES=1`, `GET_TREE=4`): framing `i3-ipc`, versão lida, janelas mapeadas, outputs mapeados, payload inválido/timeout recusado, versão ilegível => Unavailable, `captureLayout`/`restoreLayout` Unsupported. Confirmar falha.
- [ ] **Step 2:** Adicionar `backendVersion()` virtual default e implementar `SwayBackend` somente leitura.
- [ ] **Step 3:** Ligar novo target em `tests/CMakeLists.txt`; build + ctest até 20 alvos verdes; clang-format.
- [ ] **Step 4:** Commit `feat: read-only Sway IPC backend`.

### Task 2: Adaptador Hyprland

**Files:** Create `src/infrastructure/hyprland/hyprland_backend.h/.cpp`; Test `tests/tst_hyprland_backend.cpp`.

- [ ] **Step 1:** Testes com fake IPC Hyprland: comando cru `j/clients`, `j/monitors`, `j/workspaces`, `j/version`; uma conexão por comando; leitura até EOF; `error:` => falha; timeouts; mapeamento de campos; versão ilegível; restore Unsupported. Confirmar falha.
- [ ] **Step 2:** Implementar `HyprlandBackend` somente leitura com `QLocalSocket`, validação de JSON e limites.
- [ ] **Step 3:** build + ctest até 21 alvos verdes; clang-format.
- [ ] **Step 4:** Commit `feat: read-only Hyprland IPC backend`.

### Task 3: Adaptador GNOME e matriz

**Files:** Create `src/infrastructure/gnome/gnome_backend.h/.cpp`; Modify `src/infrastructure/compositor_backends.cpp`/`.h`, `tests/tst_desktop_environment.cpp`; docs `docs/capability-matrix.md`.

- [ ] **Step 1:** Testes: GNOME devolve `Unsupported` com mensagem sem tentar D-Bus; matriz continua vazia para todos os não-Plasma após adicionar adaptadores; versão do backend visível apenas via `backendVersion()`.
- [ ] **Step 2:** Implementar adaptador GNOME explícito e actualizar matriz com graus de evidência.
- [ ] **Step 3:** build + ctest verde; commit `feat: explicit GNOME unsupported backend and matrix`.

### Task 4: Documentação e QA final

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/capability-matrix.md`; Create `docs/decisions/ADR-0011-portability.md`.

- [ ] **Step 1:** Documentar APIs investigadas, adaptadores somente leitura, ausência de POC real, matriz por compositor/versão/capacidade, próximos passos para POC.
- [ ] **Step 2:** Rodar dev/release, clang-format/tidy/clazy/qmllint/validadores; registar limitações.
- [ ] **Step 3:** Revisão final de todo o branch e relatório com decisões, ficheiros, comandos, limitações e próxima fase (Fase 8 — lançamento, apenas após POCs).
