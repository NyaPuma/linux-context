# Sway Wayland Backend (Phase 14) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Evolve `SwayBackend` into a safe and verifiable Sway integration, with a write/capture/restore POC covered by deterministic tests and production wiring only for proven capabilities (A1: read-only with a real Sway session observed; without a real POC, write/capture/restore stay `unverified` and are not announced).

**Architecture:** Keep `WindowManagerBackend` as the generic port; evolve `SwayBackend` (i3-ipc) with precise parsing, B1 mapping, a typed `RUN_COMMAND` builder, and C1 all-or-nothing preflight. Add backend selection/factory and an explicit capability policy so unproven capabilities are not announced. No Sway logic in QML/ActivationService beyond the existing port.

**Tech Stack:** C++20, Qt 6 (Core/DBus/Network/QLocalSocket/Test), CMake/Ninja, QtTest fake IPC servers, existing KDE Plasma/KWin with no regression.

**Spec:** `docs/superpowers/specs/2026-12-02-sway-backend-phase14-design.md`

## Global Constraints

- Keep C++20, Qt 6, Kirigami/KF6, SQLite, CMake, layered architecture.
- No new compositor/backend integrations besides Sway in this phase; no telemetry/accounts/root/network; no external visual dependencies.
- Do not move business logic into QML; do not break existing C++ contracts; do not remove KWin features.
- Do not create `.superpowers` or planning artifacts in the repo beyond the already approved spec/plan in `docs/superpowers/...`.
- Announce only verified capabilities (A1). A fake IPC server is never proof of a real compositor. With no real Sway session: write/capture/restore stay `unverified` and are not announced in production.
- Do not run shell commands; no root; local sockets; validate untrusted data.

## Review Focus

- **RUN_COMMAND injection / unsafe command construction:** output/workspace names, quotes, semicolons, newlines, malformed IDs, title-based criteria — must reject/fail closed, never build an arbitrary command.
- **Wrong persistent identity:** `con_id`/PID used as a persisted key or a weak match promoted — must use B1 selectors and reject ambiguity/weak/probable matches according to the existing policy.
- **All-or-nothing violated:** a failure after validating part of the restore moves windows partially — C1 requires full preflight before the first send; a failure after send is reported as a partial failure with no rollback claim.
- **KWin/capability gating regression:** Sway changes `CompositorBackends`/ActivationService and breaks Plasma Wayland or announces unvalidated capabilities — activation/compositor tests must stay green and KWin unchanged.
- **Geometry silently truncated:** doubles/fractional/NaN/Inf/out-of-range values pass through `static_cast<int>` or become invalid geometry silently — the parser must be explicit, finite, bounded, and tested.

---
## File Structure

- Modify: `src/infrastructure/sway/sway_backend.h` — expand parsing/state for RUN_COMMAND, displays/workspaces, validation helpers; keep QObject+WindowManagerBackend.
- Modify: `src/infrastructure/sway/sway_backend.cpp` — precise numeric parsing, B1 mapping, enriched GET_WORKSPACES, i3-ipc RUN_COMMAND type 0, safe typed builder, capture/restore POC-gated with C1 preflight.
- Modify: `src/infrastructure/compositor_backends.h/.cpp` — separate potentially supported capabilities from capabilities that can be announced/validated by policy; A1 for Sway.
- Modify: `src/application/activation_service.h/.cpp` — use an explicit policy gate (KWin unchanged; Sway not announced without proof).
- Modify: `src/main.cpp` — backend factory/selection by detected compositor (`KWinWindowBackend` for PlasmaWayland, `SwayBackend` for Sway), keeping existing wiring.
- Modify: `src/CMakeLists.txt` — compile `sway_backend.cpp/.h` in the production target when needed.
- Modify: `tests/CMakeLists.txt` — add/adjust Sway test targets and any new tests.
- Modify: `tests/tst_sway_backend.cpp` — extend fake-IPC coverage for geometry, B1, RUN_COMMAND, injection, restore preflight.
- Modify/Create: `tests/tst_compositor_backends.cpp` or extend an existing test — A1 policy and KWin regression. (If it does not exist, create a small QtTest.)
- Modify: docs `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`.
- Create: `docs/decisions/ADR-0014-sway-backend.md`, `docs/evidence/phase14-sway-backend.md` (or an equivalent evidence file).

---

### Task 0: Environment audit and Sway IPC references

**Files:**
- Create: `docs/evidence/phase14-sway-environment.md` (or include it in `docs/evidence/phase14-sway-backend.md`)

- [ ] **Step 1: Record the local environment**

Run:
```bash
echo "SWAYSOCK=${SWAYSOCK:-}" 
echo "XDG_SESSION_TYPE=${XDG_SESSION_TYPE:-}"
command -v sway >/dev/null && sway --version || echo "sway not installed"
command -v swaymsg >/dev/null && swaymsg -t get_version || echo "swaymsg unavailable"
```
Expected: in this environment, no `sway`/`SWAYSOCK`; record as `unverified/no real session`.

- [ ] **Step 2: Check the official Sway IPC docs**

Confirm i3-ipc framing, message types (`GET_TREE`, `GET_OUTPUTS`, `GET_WORKSPACES`, `GET_VERSION`, `RUN_COMMAND` type 0), RUN_COMMAND response format, and the meaning of relevant fields. Record the URLs/version you checked in the implementation/ADR notes.

- [ ] **Step 3: Commit the initial evidence**

```bash
git add docs/evidence/phase14-sway-environment.md
git commit -m "docs: record phase 14 sway environment audit"
```

---

### Task 1: Precise geometry and Sway numeric parsing

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: Sway JSON `rect`/`scale`/ids/version; existing internal helpers.
- Produces: parsing with no silent truncation; an explicit conversion rule for `QRect`/int (documented in code/test).

- [ ] **Step 1: Write failing tests for geometry/numbers**

Add cases in `tests/tst_sway_backend.cpp` that fail with current behavior:
```cpp
void rejectsFractionalOrUnsafeGeometry(); // or equivalent names
```
Cover: `rect.x/y/width/height` as `10.5`/`-1.2` (reject or normalize by an explicit rule; the test must lock in the chosen rule: finite fraction => `qRound` and an invalid dimension after conversion rejects), NaN/Inf rejected, out-of-limit values rejected, valid negative values accepted when valid, negative dimensions rejected.

- [ ] **Step 2: Run the test to see it fail**

Run: `cmake --build --preset dev --target tst_sway_backend && ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL on the new cases (today `boundedInt` truncates/silently accepts).

- [ ] **Step 3: Implement explicit numeric parsing**

In `sway_backend.cpp`, replace `boundedInt` with helpers like `readNumber`/`readBoundedInt`/`readGeometry` (names up to you) that:
- reject non-number, NaN, Inf;
- apply explicit limits;
- convert to int with an explicit rule (`qRound` for finite values within limits) and **never** silently `static_cast<int>` an arbitrary double;
- reject negative/invalid resulting dimensions.

- [ ] **Step 4: Re-run Sway tests**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "fix(sway): parse geometry without silent truncation"
```

### Task 2: Sway GET_TREE mapping with B1 identity and fail-closed

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: Sway `GET_TREE` tree; existing `WindowInfo`.
- Produces: `WindowInfo` populated by B1; `normalWindow/transient` fail-closed; `con_id`/PID not persisted as identity.

- [ ] **Step 1: Write failing tests**

Add tests covering:
- Native Wayland: node with `app_id="org.kde.dolphin"`, no `window_properties.class/instance` => `appId=="org.kde.dolphin"`, `resourceClass/resourceName=="org.kde.dolphin"` (B1), title/geometry/desktop/output mapped.
- XWayland: `window_properties.class/instance` present => `resourceClass/instance` from those properties; `appId` uses `app_id` if present, otherwise class.
- Transient node/insufficient signal => excluded (fail-closed).
- Node with no usable app identity => excluded.
- `pid` mapped to `WindowInfo.pid` when present and valid; container `id` stays only as session `WindowInfo.id`.

- [ ] **Step 2: Run the test to see it fail**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL on the new cases.

- [ ] **Step 3: Implement the mapping**

In `collectWindows`/helpers:
- Extract `app_id`, `pid`, `window_properties`, `window_type`, `transient_for`/available signals carefully.
- Apply B1 exactly. Do not use con_id/PID as persistent identity.
- Fail-closed: require usable app identity; exclude transients/insufficient signals; do not invent unknown fields.
- Keep excluding nodes with no useful window.

- [ ] **Step 4: Run Sway tests**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "fix(sway): map window identity with B1 fail-closed rules"
```

### Task 3: Robust GET_OUTPUTS/GET_WORKSPACES

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: Sway outputs/workspaces JSON.
- Produces: correct `DisplayInfo`/counts; serial never invented; strict validation.

- [ ] **Step 1: Write failing tests**

Cover: output with `active`, `make/model/serial` (serial only if protocol-available; by default empty per current A1/spec), `rect`, `scale`, `current_workspace`; workspace with `num`, `name`, `output`, `visible`, `focused` — correct count per output; reject invalid required fields/wrong types; outputs/workspaces with unexpected values do not crash.

- [ ] **Step 2: Run the test to see it fail**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL where current behavior is not enough.

- [ ] **Step 3: Implement robust parsing**

- Keep `serialNumber` empty unless there is clear, safe proof/protocol support; never invent it.
- Validate scale/rect/dimensions with the numeric parser from Task 1.
- Count workspaces per output with strict validation.

- [ ] **Step 4: Re-run tests**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "fix(sway): harden output and workspace parsing"
```

### Task 4: RUN_COMMAND i3-ipc + safe typed builder

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.h`
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: internal typed requests (validated con_id, validated geometry/output/workspace).
- Produces: i3-ipc `RUN_COMMAND` frame (type 0) with a safe payload; validated response; no public arbitrary-command API.

- [ ] **Step 1: Write failing tests for RUN_COMMAND framing/payload**

Add fake-IPC tests:
- backend sends `RUN_COMMAND` with type 0 and the expected payload.
- response `[{"success":true}]` => ok; `[{"success":false,"error":"..."}]` => failure.
- invalid payload/malformed response => fail closed.

- [ ] **Step 2: Write failing injection/validation tests**

Cover rejection before sending:
- invalid `con_id` (empty, non-numeric, out of safe range, negative).
- output/workspace with `;`, `"`, `'`, newline, backticks, control chars, or invalid format.
- invalid geometry (NaN/Inf/out of limits/invalid dimensions).
- no path accepts an arbitrary command.

- [ ] **Step 3: Run tests to see them fail**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL (RUN_COMMAND not supported).

- [ ] **Step 4: Implement payload support in request/writeRequest**

- Add `RequestType::RunCommand = 0`.
- Change `Request`/`request`/`writeRequest` to support an optional payload (GET keeps it empty).
- Validate the response header by type and size as before.

- [ ] **Step 5: Implement the safe typed builder**

- Create an internal helper (e.g. `SwayCommandBuilder` or private static functions) that returns `std::optional<QByteArray/QString>` or an explicit error.
- Validate `con_id` as a safe integer.
- Validate output/workspace against a strict format allowlist and, when used in restore, against the preflight inventory.
- Build only the minimum commands needed (move absolute position, resize set px, move container to output, move container to workspace) using Sway syntax confirmed in the official docs during implementation; if syntax cannot be confirmed, keep the operation disabled and document it.
- Escape/reject any untrusted data; never build through a shell.

- [ ] **Step 6: Re-run tests**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 7: Commit**

```bash
git add src/infrastructure/sway/sway_backend.h src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "feat(sway): add typed safe RUN_COMMAND builder"
```

### Task 5: POC-gated capture/restore with C1 preflight

**Files:**
- Modify: `src/infrastructure/sway/sway_backend.h`
- Modify: `src/infrastructure/sway/sway_backend.cpp`
- Test: `tests/tst_sway_backend.cpp`

**Interfaces:**
- Consumes: `WindowLayout`, current inventory (windows/outputs/workspaces) through fake IPC.
- Produces: capture/restore that can be exercised in deterministic tests; in production they remain unannounced/unvalidated (A1).

- [ ] **Step 1: Write failing tests for POC capture/restore**

Add an explicit test seam (e.g. `setWritePocEnabled(bool)` or a constructor flag for tests only; clear "Test"/"Poc" name and a comment that it is not real proof). Tests:
- with POC disabled: `captureLayout/restoreLayout` return `Unsupported` with an `unverified`/no real POC message.
- with POC enabled in fake IPC: `captureLayout` returns mapped windows; `restoreLayout` sends the expected RUN_COMMAND commands for resolved targets.

- [ ] **Step 2: Write failing C1 all-or-nothing tests**

Cover:
- selector/target with no resolved window, missing output, invalid workspace, invalid command => **no** RUN_COMMAND sent.
- failure after the first send => stop, report a partial failure with details, do not claim rollback.
- do not move windows that do not belong to the layout (only validated con_ids from the resolved layout).

- [ ] **Step 3: Run tests to see them fail**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: FAIL.

- [ ] **Step 4: Implement POC-gated capture**

- `captureLayout`: if POC is not enabled/validated, return Unsupported with an honest message. If enabled, reuse listWindows and return a `BackendResult` with windows.
- Do not persist con_id as a permanent identity outside the session id that already exists.

- [ ] **Step 5: Implement C1 restore**

- Full preflight: get the current tree/outputs/workspaces; validate each rule has a valid session target already resolved by the existing flow or validate the required fields; check that outputs/workspaces exist; build all commands before sending.
- If any validation fails: return Failed/Unsupported as appropriate, zero commands sent.
- Sequential execution: send commands; on failure, stop and return a message that includes how many operations completed and which one failed; do not claim rollback.
- Limit to windows explicitly identified by a validated con_id.

- [ ] **Step 6: Re-run tests**

Run: `ctest --preset dev -R sway-backend --output-on-failure`
Expected: PASS.

- [ ] **Step 7: Commit**

```bash
git add src/infrastructure/sway/sway_backend.h src/infrastructure/sway/sway_backend.cpp tests/tst_sway_backend.cpp
git commit -m "feat(sway): add POC-gated capture restore with C1 preflight"
```

### Task 6: Backend selection and A1 policy

**Files:**
- Modify: `src/infrastructure/compositor_backends.h`
- Modify: `src/infrastructure/compositor_backends.cpp`
- Modify: `src/application/activation_service.cpp`
- Modify: `src/main.cpp`
- Modify: `src/CMakeLists.txt`
- Modify: `tests/CMakeLists.txt` (if creating a compositor/policy test)
- Test: `tests/tst_activation_service.cpp` and/or a new policy test

**Interfaces:**
- Consumes: `Compositor`, `WindowManagerBackend::initialize/capabilities`.
- Produces: backend selected by compositor; capabilities announced only when validated by A1 policy; KWin unchanged.

- [ ] **Step 1: Write a failing test for A1 policy**

Add a test that locks in:
- `PlasmaWayland` still has the same 5 announced/validated capabilities as before.
- `Sway` with no real proof does not announce write/capture/restore capabilities; read is not announced until the A1 gate is satisfied (in this environment => empty).
- `Unknown/PlasmaX11/Gnome/Hyprland` stay empty.

If needed, expose an explicit helper `CompositorBackends::announcedCapabilities` or adjust `capabilities` with a clear name/documentation - but keep call sites compiling.

- [ ] **Step 2: Run the test to see failure/behavior**

Run: `ctest --preset dev -R "activation-service|compositor" --output-on-failure`
Expected: FAIL on the new case or missing coverage.

- [ ] **Step 3: Implement A1 policy**

- In `CompositorBackends` (or an explicit policy helper), encode announceable validated capabilities. For `PlasmaWayland`: keep the current set unchanged. For `Sway`: **empty by default in this phase** (conservative A1 - no real POC validated in this environment; no capability announced by inference/detection/fake init). Structure the code so future enablement requires an explicit policy/evidence change, not just detection.
- Keep KWin exactly as it is.
- Adjust `ActivationService::refreshBackendStatus/layoutBackendError` to use the announceable policy; do not let `backend->capabilities()` alone promote unvalidated Sway caps.

- [ ] **Step 4: Wire backend selection in main.cpp**

- Include `SwayBackend`.
- Create the backend by detected compositor: `PlasmaWayland` -> `KWinWindowBackend`, `Sway` -> `SwayBackend`, others -> `nullptr` (current unavailable behavior).
- Pass backend and compositor to `ActivationService`. Wire `aboutToQuit`/shutdown when applicable.
- Keep KWin script/protocol unchanged.

- [ ] **Step 5: Update build**

- Add `src/infrastructure/sway/sway_backend.cpp/.h` to `src/CMakeLists.txt`.
- Add `Qt6::Network` to `target_link_libraries(linux-context ...)` if it is not already there (SwayBackend uses `QLocalSocket`).
- Make sure includes/Qt modules are in place.

- [ ] **Step 6: Re-run tests**

Run: `ctest --preset dev -R "activation-service|sway-backend|window-protocol" --output-on-failure`
Expected: PASS.

- [ ] **Step 7: Commit**

```bash
git add src/infrastructure/compositor_backends.* src/application/activation_service.* src/main.cpp src/CMakeLists.txt tests/CMakeLists.txt tests/*compositor* tests/tst_activation_service.cpp
git commit -m "feat(sway): wire backend selection with A1 capability policy"
```

### Task 7: Docs, ADR, matrix, and evidence

**Files:**
- Modify: `README.md`
- Modify: `docs/ROADMAP.md`
- Modify: `docs/ARCHITECTURE.md`
- Modify: `docs/PLATFORM_SUPPORT.md`
- Modify: `docs/capability-matrix.md`
- Modify: `docs/TESTING.md`
- Modify: `docs/SECURITY_AUDIT.md`
- Create: `docs/decisions/ADR-0014-sway-backend.md`
- Create: `docs/evidence/phase14-sway-backend.md`

**Interfaces:**
- Consumes: actual implemented behavior, test results, local environment (no real Sway).
- Produces: honest docs with `unverified` where it applies.

- [ ] **Step 1: Write ADR-0014**

Record: context, decisions A1/B1/C1, typed RUN_COMMAND builder, C1 preflight with no rollback, production gate, limitations, expected evidence. Include Sway version/protocol as `unverified` in this environment.

- [ ] **Step 2: Update matrix/platform/architecture**

- `capability-matrix.md`: Sway read/write/capture/restore with the right level (`unit-tested` fake IPC; real compositor `unverified`; not announced in production).
- `PLATFORM_SUPPORT.md`: Sway moves from read-only research to POC-gated/A1 integration, without claiming full support.
- `ARCHITECTURE.md`: backend factory/policy, Sway IPC in the infrastructure layer, no Sway types in domain/QML.

- [ ] **Step 3: Update README/ROADMAP/TESTING/SECURITY_AUDIT**

- Document test commands, limitations, and that no real Sway session means no compositor proof.
- SECURITY_AUDIT: RUN_COMMAND validation, no shell, no arbitrary commands, injection tests.

- [ ] **Step 4: Create evidence**

`docs/evidence/phase14-sway-backend.md` with: date, environment, missing Sway/SWAYSOCK, commands run, ctest/build/lint results, list of what stayed `unverified`.

- [ ] **Step 5: Commit**

```bash
git add README.md docs/ROADMAP.md docs/ARCHITECTURE.md docs/PLATFORM_SUPPORT.md docs/capability-matrix.md docs/TESTING.md docs/SECURITY_AUDIT.md docs/decisions/ADR-0014-sway-backend.md docs/evidence/phase14-sway-backend.md
git commit -m "docs: record phase 14 sway backend status and evidence"
```

### Task 8: Final technical validation

**Files:**
- Modify as needed for formatting/lint fixes only.

- [ ] **Step 1: Build + dev tests**

Run: `cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure`
Expected: PASS, test count >= 24 (keep existing ones).

- [ ] **Step 2: Build + release tests**

Run: `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`
Expected: PASS.

- [ ] **Step 3: Lint/format/checks**

Run:
- `git diff --check`
- `find src tests -name '*.cpp' -o -name '*.h' | xargs clang-format --dry-run -Werror` (or apply per repo workflow)
- `cmake --build --preset dev --target clang-tidy` / commands used by the repo, if configured
- `find src/qml -name '*.qml' -print0 | xargs -0 /usr/lib/qt6/bin/qmllint`

Expected: clean, or pre-existing issues documented; no new regressions.

- [ ] **Step 4: KWin/Plasma Wayland smoke check**

Launch the app on Plasma Wayland (current environment) and confirm the KWin backend is still reported/ready; no visible regression. If it cannot be automated, record the manual check.

- [ ] **Step 5: Final fix commit (if any)**

```bash
git add -A
git commit -m "chore: finalize phase 14 validation fixes"
```


## Execution Handoff

Plan complete and saved to `docs/superpowers/plans/2026-12-02-sway-backend-phase14.md`. Please review the plan. Which execution approach would you prefer?

- **Subagent-driven** - A fresh subagent implements each task and a fresh reviewer checks it before the next one starts, then a whole-branch review at the end. Most thorough; costs a fresh context per task and per review.
- **Native** - I implement every task myself in this session, the way this harness runs work, then one fresh reviewer on the most capable model checks the whole branch. Cheapest and fastest; no independent review until the end. Runs well with a mid-tier session model, since the plan carries the design.

For this plan I recommend **Subagent-driven**, because tasks touch security-sensitive IPC parsing/command construction and cross-cutting capability gating where regressions in KWin or accidental capability announcement would be costly; independent task review catches those before they stack. Does the plan capture what you want, and which approach should we use?
