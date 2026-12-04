# ADR-0016 — Full multi-monitor topology for layout profiles

- **Status:** accepted
- **Date:** 2026-12-03
- **Phase:** 16

## Context

Layout profiles represented a single screen (legacy scalar fields). Phase 16 needed to represent full multi-monitor topologies, with strict compatibility and safe restore, without promoting Sway/Hyprland.

## Decision

- **Domain contract:** `DisplaySnapshot` and `LayoutProfile.displays` are the source of truth for new profiles. Legacy scalar fields are kept for reading/migration.
- **KWin protocol:** atomic bump to `org.linuxcontext.kwin.v3` (version 3). `listDisplays` includes `x`, `y`, `hasLogicalOrigin`. Older versions are rejected with no silent downgrade.
- **Persistence:** SQLite migration 8 adds `layout_profiles.displays TEXT NOT NULL DEFAULT '[]'` and converts legacy rows in the same transaction, without inventing serial/origin (`hasLogicalOrigin=false`, origin 0,0).
- **Serialization:** `schemaVersion` 5; import accepts 1–5 and rejects 6+. `displays` uses exact canonical keys; validation is fail-closed.
- **Compatibility:** exact topology (an extra output is incompatible), 1-to-1 matching, saved serial is authoritative with no name fallback when a serial exists; per-monitor resolution/scale; actionable reasons. Ambiguous/incomplete inventory/topology => incompatible.
- **Capture:** consistent A/B inventory, all active monitors included, transactional layout+profile persistence; failure => nothing persisted.
- **Restore:** zero movements before full validation. Delta `actualOrigin - savedOrigin` only when the origin is known on both sides; legacy profiles with no origin keep absolute coordinates. Safe automatic selection (1 compatible; multiple only when there is a single default; ambiguous/none does not pick one).
- **A1:** Sway/Hyprland remain with no capabilities advertised in production.

## Consequences

- Multi-monitor topology is now represented and validated explicitly (`unit-tested`).
- Physical validation with 2+ monitors/mixed scale/real `outputSerial` remains `unverified` until there is evidence on real hardware.
- KWin/schema/DB contracts change in a versioned, fail-closed way.
