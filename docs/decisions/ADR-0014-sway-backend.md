# ADR-0014 — Sway backend: POC-gated integration with A1/B1/C1 policy

- Status: accepted for POC-gated integration; **not** a decision for full Sway support
- Date: 2026-12-02
- Related: ADR-0011, ADR-0004, ADR-0005, ADR-0007, `docs/capability-matrix.md`,
  `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/evidence/phase14-sway-environment.md`, `docs/evidence/phase14-sway-backend.md`

## Context

Phase 7 (ADR-0011) created Sway/Hyprland/GNOME investigation adapters with no production registration, no window movement, and empty global capabilities for non-Plasma compositors. Phase 14 evolves only Sway: it hardens parsing, identity, commands, and the restore path, but keeps the rule of not advertising a capability without real proof. This machine has no real Sway session (`SWAYSOCK` is empty, `sway`/`swaymsg` are not installed; see `docs/evidence/phase14-sway-environment.md`), so any real-compositor behavior remains `unverified`.

## Decision

1. **A1 — Capability announced only with explicit validation.** `CompositorBackends::capabilities()` returns an empty set for `Compositor::Sway` by default. Selection in `main.cpp` may instantiate `SwayBackend` when the detected compositor is Sway, but `ActivationService` only advertises/intersects capabilities present in the A1 policy; with an empty policy, the backend is not initialized for window actions and the UI reports "no validated backend — capabilities not yet verified". Detection, initialization, or a fake IPC server **never** promotes capabilities.
2. **B1 — Fail-closed window identity.** For native Wayland nodes, `app_id` is the primary identity and maps to `resourceClass`/`resourceName`. For XWayland, `window_properties.class` and `window_properties.instance` map to `resourceClass`/`resourceName`; `appId` uses `app_id` when present, otherwise `class`. Nodes with no useful identity, transient nodes, non-normal types, or insufficient signals are excluded. `con_id` and `PID` are session-only data; they are **never** persisted as identity.
3. **C1 — POC-gated capture/restore with all-or-nothing preflight.** `captureLayout`/`restoreLayout` return `Unsupported` with an honest diagnostic while the write POC is not explicitly enabled. Enablement exists only as a test seam (`setWritePocEnabledForTests`); a fake IPC is not proof of a real compositor. In the POC path, capture reuses the read-only inventory. Restore validates the full preflight before the first `RUN_COMMAND`: it resolves rules, confirms windows/outputs/workspaces in the current inventory, and builds all typed payloads. Any preflight failure returns `Failed` with zero commands sent. If it fails after the first send, the backend stops and reports a partial failure with detail (completed/total commands, failing rule/command) and explicitly states **no rollback**.
4. **Typed and safe `RUN_COMMAND`.** There is no shell, no `sh -c`, and no public arbitrary-payload API. `SwayCommandBuilder` produces only the confirmed forms (`[con_id=<id>] move absolute position ...`, `resize set ...`, `move container to output ...`, `move container to workspace ...`) from validated inputs. `con_id` is strict decimal (`1..2^53-1`), output/workspace names use a strict allowlist and are checked against the pre-validated inventory in the restore overloads; coordinates/dimensions are validated with limits. `RUN_COMMAND` responses are validated as a non-empty JSON array with a boolean `success` per element; failure/malformed input is fail-closed.
5. **Robust, fail-closed parsing.** Geometries and numeric fields use finite/limit validation; invalid dimensions/rects fail parsing instead of being silently truncated. GET_OUTPUTS/GET_WORKSPACES validate required types/fields and fail closed; unexpected data does not produce an invented partial inventory.

## Consequences

- Sway is no longer just "read-only investigation" in code: there is backend selection and a POC-gated capture/restore path, but **the capability is still not advertised in production** (A1).
- Sway behavior is `unit-tested` against a fake IPC server (i3-ipc framing, parsing, B1, RUN_COMMAND builder, C1 preflight, A1 policy). This does **not** prove behavior on a real Sway compositor.
- With no real Sway session in this environment, real version/protocol/behavior are `unverified`. Before advertising capabilities, a controlled POC on a real Sway session with reproducible evidence is required.
- GNOME, Hyprland, and other non-Plasma compositors keep their previous state: no claimed support.

## Limitations and next steps

- `unverified`: real Sway session, Sway version, real `RUN_COMMAND` semantics, real outputs/workspaces, XWayland/native Wayland on a real compositor, dynamic topology, mixed scale, and two physical monitors.
- The POC restore emits geometry commands and, when applicable, moves to validated output/workspace targets; `screen` index is not mapped as an ambiguous Sway target. Workspace names with spaces are still rejected by the fail-closed allowlist until a confirmed, safe syntax exists.
- Next step: run a controlled POC on a real Sway session, collect evidence, and only then propose an explicit A1 policy change for proven capabilities.
