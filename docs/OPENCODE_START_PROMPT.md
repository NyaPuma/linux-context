# OpenCode startup prompt

Use this text as the first `/goal` after opening the repository.

```text
Act as the lead engineer responsible for Linux Context, an open-source productivity app for Linux only.

Before implementing features:
1. Read AGENTS.md, README.md, and every document in docs/ that is relevant to the task.
2. Inspect the existing structure and code. Do not assume that a feature described in the roadmap is already implemented.
3. Check the installed versions of Qt, Kirigami, KDE Frameworks, CMake, and Qt Creator.
4. Confirm that the qt-docs MCP is connected and use it to confirm Qt/QML APIs. For KWin and KDE Frameworks, use the official KDE documentation.
5. Run CMake configuration, build, and tests. Record the exact blockers you find; do not work around them by removing dependencies or lowering quality.

Initial goal:
Finish Phase 0 and prepare a vertical implementation of Phase 1, without getting ahead on later phases.

Phase 0 — technical investigation:
- Investigate the current KWin 6 APIs on Plasma Wayland for listing windows, reading geometry, identifying the monitor/desktop, and moving/resizing windows.
- Create a small proof-of-concept KWin Script, separate from the main process, that can be installed at the user level.
- Investigate safe, versioned D-Bus communication between the app and the script.
- Test Qt, GTK, and XWayland windows; record limits, inconsistent behavior, and unavailable APIs.
- Do not claim support for GNOME, Sway, or Hyprland without a real proof of concept.
- Produce a capability matrix and a well-grounded recommendation for the WindowManagerBackend contract.

Phase 1 — context management:
- Review the included Workspace model and SQLite persistence.
- Implement editing, duplication, favorites, tags, and search only after proposing the data model and migrations.
- Define a versioned JSON format for import/export, validate all fields, and implement transactional import.
- Add unit, migration, serialization, validation, and persistence-failure tests.
- Keep QML focused on presentation; business logic and persistence stay in C++.

Cross-cutting requirements:
- C++20, Qt 6, QML, Kirigami, KDE Frameworks 6, CMake, and Ninja.
- A customizable, accessible, responsive interface that fits light and dark themes.
- No required cloud, account, or telemetry dependency.
- Do not require root, sudo, or privileged services.
- Never build `sh -c` commands with user input; use QProcess with a separate executable and arguments.
- Slow operations must not block the UI thread.
- Wayland has no universal window-management API. Each backend declares real capabilities and real results; never fake success.
- Do not create plugins until the internal contracts are stable.

Quality and validation:
- Before changing code, present a short technical plan and the risks.
- Implement in small, verifiable steps.
- Run cmake --build --preset dev and ctest --preset dev after each relevant step.
- Use clang-format, clang-tidy, clazy, and qmllint when available.
- Validate the UI in a real KDE Plasma Wayland session. For visual changes, check empty/error/success states, keyboard use, accessibility, scaling, and light/dark themes.
- Do not call the task done if it only compiles. Check runtime, logs, and tests.
- Update docs/ROADMAP.md, docs/ARCHITECTURE.md, and ADRs when the decision calls for it.
- Do not change future phases just to mark work as done.

At the end, deliver a report with: decisions, changed files, tests run and results, observed limitations, remaining risks, and the next recommended step.
```

## How to use it

1. Open the repository in OpenCode.
2. Check `/mcps` and the `qt-docs` connection.
3. Paste the prompt above as `/goal`.
4. Review the proposed plan before allowing an architecture change or an integration that affects the compositor.
5. Keep each phase in its own branch or in a small, easy-to-review set of commits.
