# ADR-0017 — `resourceClass` identity fallback when `desktopFileName` is missing

- Status: accepted
- Date: 2026-12-03
- Related: ADR-0004, ADR-0006, ADR-0007, ADR-0008,
  `src/application/window_matcher.cpp`,
  `src/application/activation_service.cpp`,
  `src/application/window_startup_tracker.cpp`,
  `docs/capability-matrix.md`, `docs/TESTING.md`

## Context

Persistent window restore depends on stable KWin 6 metadata. In some clients — typically GTK,
XWayland, or apps with incomplete metadata — `desktopFileName` can be missing or unusable. The
previous matcher (ADR-0006) only considered app identity when `desktopFileName` was equal on both
sides, so selectors without `desktopFileName` or windows without that field fell into
`no-candidate` / false `missing-application` cases, even when `resourceClass` and other strong
signals allowed a safe match.

These cases needed recovery without weakening safety guarantees: no movement for
weak/probable/ambiguous identity, no persistent identity by PID/session/internalId/address/launch
order, and no parallel matcher.

## Decision

### 1. Central app identity

`WindowMatcher` now uses a central app-identity notion, reused by `score()`, app-presence detection
(`appPresentByRule`), and ordinal grouping:

- `desktopFileName` equal and non-empty on both sides: same app.
- Both `desktopFileName` values known and different: **conflict**; no fallback, even if
  `resourceClass` matches.
- At least one side has no usable `desktopFileName`: fallback by equal, non-empty `resourceClass`.

### 2. Strong signals and limits

The existing `High` cases remain the only strong-movement paths, evaluated over the app identity
above:

- **Case A / `identity-triple`:** same app + `windowRole` + (`resourceClass` or `resourceName`).
- **Case B / `app-normalized-title`:** same app + exact `normalizedTitle`. The matcher's global 1-to-1
  assignment still fails closed when there is no unique optimum.

Never promoted to `High`: `resourceClass` alone, `resourceName` alone, `titleKey`, `ordinal`,
PID/session/internalId/address/launch order. `Weak`/`Probable` still do not authorize movement. The
Exact/High global assignment remains fail-closed (ADR-0007).

### 2.1. `UserMatchRule` precedence and limits

The app-identity policy applies **before** any `UserMatchRule` promotion. The rule still requires
exact equality on its filled fields and only produces a `High` edge when there is valid app
identity between the selector and the window (`sameAppIdentity`) and a single candidate. A known
`desktopFileName` conflict between selector and window blocks user-rule promotion. The rule does
not change `legacyWindowId` precedence (ADR-0007).

**Defect found in Phase 17.1 (audit):** `UserMatchRule` promotion could ignore a `desktopFileName`
conflict between selector and window, producing an invalid `High`. **Fix:** `WindowMatcher::match()`
filters rule candidates by `sameAppIdentity` before considering them. Coverage: `tst_window_matcher`
(`userRuleBlockedByDesktopFileNameConflict`, `userRuleWithContradictoryIdentityDoesNotPromote`,
`userRuleConflictDoesNotEnterGlobalGraph`) and `tst_activation_service`
(`conflictingDesktopFileNameNeverMovedEvenWithUserRule`).

### 3. Ordinals and app presence

Ordinals are computed per `desktopFileName` group and per `resourceClass` group; scoring uses the
group consistent with the applied identity (desktopFileName or class fallback). This avoids false
`missing-application` results and wrong ordinal groups when `desktopFileName` is missing.

### 4. Diagnostics

`ActivationService` and `WindowStartupTracker` now report app identity by `desktopFileName`, or by
`resourceClass` when `desktopFileName` is missing. The `missing-application` reason remains, but is
only emitted when the selector has a usable app identity (`desktopFileName` or `resourceClass`).

### 5. Persistence and compatibility

No SQLite migration or export/import schema version change was needed: `desktopFileName`,
`resourceClass`, `resourceName`, `windowRole`, `normalizedTitle`, and `titleKey` are already
persisted in `WindowSelector`/JSON. The KWin script already exposes these fields.

## Evidence

- `unit-tested`: `tst_window_matcher` covers Case A/B fallback, both directions when one side has no
  `desktopFileName`, missing `resourceClass`, class alone, app presence without false
  `missing-application`, fail-closed ambiguity, and the `UserMatchRule` precedence rule (including
  the desktopFileName conflict defect). `tst_activation_service` covers the restore cycle with
  alternative identity by `resourceClass`, blocked movement on desktopFileName conflict even with a
  matching `UserMatchRule`, and diagnostics by `resourceClass`. `tst_window_startup_tracker` covers
  a late window without `desktopFileName`, alternative-identity ambiguity, and desktopFileName
  conflict with no resolution.
- `actual compositor verification`: not obtained for a real GTK/XWayland case without
  `desktopFileName`; the KWin script was inspected and still reports
  `desktopFileName/resourceClass/resourceName/windowRole`.
- `unverified`: real recovery in a KWin Wayland session with a GTK/XWayland window without a usable
  `desktopFileName`. Concrete reason: in this session no suitable test window with missing
  `desktopFileName` was identified/automated without installing apps or changing the system.

## Consequences

- Improves recovery for windows whose `desktopFileName` is missing, while keeping the fail-closed
  contract.
- Does not change the persisted format or export schema.
- Real GTK/XWayland cases without `desktopFileName` remain `unverified` until validated in a real
  compositor with captured evidence.
