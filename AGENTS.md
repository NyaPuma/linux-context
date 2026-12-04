# Instructions for coding agents

## Mission

Build Linux Context as a Linux-first, local, reliable, and extensible productivity app. Correct behavior and solid desktop integration matter more than feature count.

## Before changing code

1. Read `README.md`, `docs/PRODUCT_SPEC.md`, `docs/ARCHITECTURE.md`, and the relevant ADR.
2. Pick the right layer for the change. Do not put business logic in QML.
3. Check the official Qt docs through the `qt-docs` MCP when the task involves Qt/QML APIs.
4. For KDE Frameworks and KWin, check the official KDE docs linked in `docs/REFERENCES.md`.
5. Confirm the versions and APIs actually installed. Do not assume Qt 5 or Plasma 5 examples still apply.

## Technical rules

- C++20; Qt 6; QML; Kirigami; KDE Frameworks 6.
- Use CMake and Ninja. Keep dependencies explicit.
- Keep QML focused on presentation and visual interaction. Business rules, persistence, and system integration belong in C++ or dedicated adapters.
- Do not add dependencies for problems Qt/KDE already solve.
- Do not create generic abstractions without at least one concrete use case.
- Do not block the UI thread with I/O, processes, or slow D-Bus calls.
- Use signals/slots, async tasks, or workers as appropriate.
- Every persistent operation must handle errors and have tests.
- Preserve export format compatibility with explicit schema versions.
- Do not run commands by building strings for `sh -c`. Use a process with a separate executable and arguments.
- Never require `sudo`, root privileges, or global system changes for normal features.
- Do not assume Wayland lets an app control arbitrary windows. Use specific adapters and detectable capabilities.
- Never pretend a feature is implemented. Keep roadmap statuses accurate.

## Required quality checks

Before calling a task done:

1. Build with `cmake --build --preset dev`.
2. Run `ctest --preset dev`.
3. Run `clang-format` on changed C++ files.
4. Run `clang-tidy`/`clazy` when applicable.
5. Validate QML with `qmllint` and test the UI in a real KDE Plasma Wayland session.
6. Check logs and runtime errors; a successful build is not enough.
7. Update docs and the roadmap.

For UI changes, check empty, loading, error, and long-content states, plus scaling, keyboard use, accessibility, and light/dark themes. Save screenshots as CI artifacts or in the pull request description when the infrastructure allows it.

## Security

- Treat app names, paths, imported files, and settings as untrusted data.
- Ask for confirmation before running destructive actions or user-defined commands.
- Separate permissions by capability. Do not give plugins broad system access.
- Do not add telemetry, external services, or remote sync without an explicit, documented decision.

## Language policy

- English is the required language for all maintained project content.
- English is the source language for QML `i18n()` messages and the `po/linux-context.pot` template.
- Do not add Portuguese or mixed-language UI strings, validation/status/error/log messages, docs, or examples.
- Keep future localization possible through proper translation catalogs; do not change the source language.
- Do not translate stable machine-readable identifiers/contracts (JSON keys, schema fields, enum IDs, DB columns, protocol names, app IDs) unless an explicit architectural decision requires it.
- Do not falsify generated or historical raw evidence. If a historical log is in another language, keep it intact and add an English explanation.

## Workflow

- One change per goal; avoid unrelated refactors.
- Add or update tests before changing relevant contracts.
- Record architecture decisions in `docs/decisions/`.
- Update `docs/ROADMAP.md` only for work that is actually done.
- If a compositor API is not available, document the limitation and provide a safe fallback.
