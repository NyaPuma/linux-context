# ADR-0015 — Hyprland backend: POC-gated integration with A1/B1/C1 policy

- Status: accepted for POC-gated integration; **not** a decision for full Hyprland support
- Date: 2026-12-03
- Related: ADR-0011, ADR-0014, ADR-0004, ADR-0007, `docs/capability-matrix.md`,
  `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/evidence/phase15-hyprland-backend.md`

## Context

Phase 7 (ADR-0011) created Sway/Hyprland/GNOME investigation adapters with no production registration, no writes, and empty global capabilities for non-Plasma compositors. Phase 14 (ADR-0014) integrated Sway with the A1/B1/C1 policy. Phase 15 evolves only Hyprland: it hardens transport, parsing, identity, typed commands, and the capture/restore path, but keeps the rule of not advertising a capability without real proof. This machine has no real Hyprland session (`HYPRLAND_INSTANCE_SIGNATURE` is missing, `XDG_CURRENT_DESKTOP=KDE`, `hyprland`/`hyprctl` are not installed; see `docs/evidence/phase15-hyprland-backend.md`), so any real-compositor behavior remains `unverified`.

## Decision

1. **A1 — Capability announced only with explicit validation.** `CompositorBackends::capabilities()` returns an empty set for `Compositor::Hyprland` by default. Selection in `main.cpp` may instantiate `HyprlandBackend` when the detected compositor is Hyprland, but `ActivationService` only advertises/intersects capabilities present in the A1 policy; with an empty policy, the backend is not initialized for window actions and the UI reports "no validated backend — capabilities not yet verified". Detection, initialization, or a fake IPC server **never** promotes capabilities.
2. **Safe, limited IPC transport.** The backend uses only the request socket `.socket.sock` under `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/`; **never** `.socket2.sock`. One command per connection, mandatory close, 1500 ms timeout, 4 MiB max payload, max 2000 items, text 4096, path 4096, signature 1..128 with allowlist `[A-Za-z0-9_.-]`. The path is validated before connecting; failures are fail-closed.
3. **B1 — Fail-closed window identity.** `app_id`/class fields and normalized title are used as selector signals; `address`, PID, monitor index, and other temporary ids are **never** persisted as stable identity. Windows with no useful identity, transient windows, or insufficient signals are handled conservatively/fail-closed.
4. **Typed and safe `dispatch`.** There is no shell, no `sh -c`, no `exec_cmd`, no `exec_raw`, no `keyword`, and no public arbitrary-payload API. `HyprlandCommandBuilder` produces only the four confirmed write forms: `dispatch hl.dsp.window.move`/`resize` with selector `address:0x...`, `relative = false`, and move to named monitor/workspace. Addresses are validated (`0x` + hex 1..16), coordinates/dimensions have limits, and monitor/workspace names use a strict allowlist `[A-Za-z0-9_.:-]` (1..255); names with spaces are rejected. `ok`/error responses are validated; failure/malformed input is fail-closed.
5. **Minimum version for writes.** POC dispatch/capture/restore requires a documented Hyprland version >= 0.57.0; below that the backend returns `Unsupported` with an honest diagnostic. The version is read through `j/version` and is never invented.
6. **C1 — POC-gated capture/restore with all-or-nothing preflight.** `captureLayout`/`restoreLayout` return `Unsupported` with an honest diagnostic while the write POC is not explicitly enabled. Enablement exists only as a test seam (`setWritePocEnabledForTests`); a fake IPC is not proof of a real compositor. In the POC path, capture reuses the read-only inventory and does not persist volatile session ids as identity. Restore validates the full preflight before the first dispatch: it resolves rules, confirms windows/outputs/workspaces in the current inventory, and builds all typed payloads. Any preflight failure returns `Failed` with zero commands sent. If it fails after the first send, the backend stops and reports a partial failure with detail (completed/total commands, failing rule/command) and explicitly states **no rollback**.
7. **No monitor serial.** Hyprland inventory does not provide a reliable monitor serial number; `serialNumber` is left empty and is never invented.

## Consequences

- Hyprland is no longer just "read-only investigation" in code: there is backend selection, a typed builder, and a POC-gated capture/restore path, but **the capability is still not advertised in production** (A1).
- Hyprland behavior is `unit-tested` against a fake IPC server (transport, parsing, builder, dispatch, C1 preflight, A1 policy). This does **not** prove behavior on a real Hyprland compositor.
- With no real Hyprland session in this environment, real version/protocol/behavior are `unverified`. Before advertising capabilities, a controlled POC on a real Hyprland session with reproducible evidence is required.
- KWin and Sway are not changed by this integration; GNOME and other non-Plasma compositors keep their previous state.
- Layout capture no longer persists session `windowId`/`legacyWindowId` when the selector has stable signals, or when the id is volatile (`0x...`), reducing the risk of persisting Hyprland addresses as identity. Legacy data already persisted may still contain session ids; restore still treats them as session hints, not as stable identity.

## Limitations and next steps

- `unverified`: real Hyprland session, Hyprland version, real `hl.dsp.*` semantics, real outputs/workspaces, XWayland/native Wayland on a real compositor, dynamic topology, mixed scale, and two physical monitors.
- Workspace/monitor names with spaces are still rejected by the fail-closed allowlist until a confirmed, safe syntax exists.
- Next step: run a controlled POC on a real Hyprland session, collect evidence, and only then propose an explicit A1 policy change for proven capabilities.

## Verification

- `ctest --preset dev --output-on-failure` (or the `hyprland-backend` target and affected targets) passes.
- `git diff --check` is clean.
- Changed C++ code is formatted with `clang-format`.
- Honest status: "Hyprland backend implemented and unit-tested; production capabilities disabled; real compositor validation `unverified`".
