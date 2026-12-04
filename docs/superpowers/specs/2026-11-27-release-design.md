# Design — Phase 8: release

- Date: 2026-11-28
- Status: accepted (the user delegated the decisions; "let's go to phase 8")
- Related: ROADMAP Phase 8, RELEASE_CHECKLIST, ADR-0001..0011

## Goal

Get the project ready for a public release without overstating what was verified. This machine does not have `flatpak-builder`, cannot run GitHub Actions locally, has no signing key decision, and has only validated Arch/CachyOS with Plasma Wayland. Those items stay documented as blockers, not as success.

## Goals

- A full v1→v6 upgrade test with real data and rollback on corruption.
- User guide, release notes, and migration/compatibility guide.
- Dependency and license audit with evidence from the environment.
- Support policy, bug channel (GitHub Issues), and a release process (build, tag, checksums, signature).
- Checklist updated only with verified items.

## Non-goals

- Claiming support for GNOME/Sway/Hyprland without a real POC (Phase 7).
- Producing signed artifacts without the user's key/credentials.
- Installing Flatpak/CI locally with sudo.
- Changing the version number without an explicit decision: it stays at `0.1.0` as a **technical preview**.

## Approaches

| Option | Decision |
|---|---|
| Document and test locally what is possible; record blockers | **Chosen** |
| Install tools with sudo to "complete" the checklist | Rejected — breaks the project rule |
| Mark everything as done by intent | Rejected — not true |

## Decisions

1. **Upgrade/recovery:** DECISION — add cases to the existing `schema-migrations` target (no new target; QA stays 21/21). The first case creates a v1 DB with representative data built in the test (no published DB exists), applies migrations up to v6, and checks that workspaces/layouts/automations/profiles/rules are preserved. The second case seeds a corrupted layout row in a DB with versions 1–3 recorded (like the existing rollback test) and confirms rollback/explicit error.
2. **Docs:** `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `docs/RELEASE_PROCESS.md`, and `docs/DEPENDENCIES.md`.
3. **Dependencies:** DECISION — record the REAL output of `pacman -Qi` for each package (e.g. `qt6-base`: GPL-3.0-only/LGPL-3.0-only/LicenseRef-Qt-Commercial/Qt-GPL-exception-1.0; `kirigami` and `kglobalaccel`: LGPL-2.0-only/LGPL-3.0-only), without repeating the generic claim "GPL for Qt/KF6". The project is MIT. If a package is not installed, mark it `unverified`. Done in Task 2: all 16 packages were installed and the third-party license review now has evidence in `docs/DEPENDENCIES.md` and the checklist; `qtpaths6` does not exist on this machine and was marked `unverified`. Redistribution of dependencies is still out of scope.
4. **Support:** DECISION — Plasma 6/Wayland validated; X11/GNOME/wlroots `to be validated`; bug channel = GitHub Issues on the public repo (`https://github.com/NyaPuma/linux-context/issues`, taken from the real remote); no telemetry and no account required. Identity (`org.linuxcontext.LinuxContext`, domain `linuxcontext.org`) remains **provisional/blocked** until domain/trademark confirmation — it is not "resolved" in this phase.
5. **Release process:** reproducible commands (`cmake --preset release`, `ctest`, `appstreamcli`, `git tag -s`, `sha256sum`); signing is documented but not run without a key.
6. **Checklist:** each item gets a verified/blocked state with a command or a factual reason.

## Verification

Dev/release 21/21, clang-format/tidy/clazy/qmllint/validators, new upgrade test, guides checked by reading; Flatpak/CI/signing/other distros remain `unverified` with an explicit reason.
