# Product specification

## 1. Vision

Linux Context is a work-context manager for Linux. A context describes how you want your computer set up for an activity: apps, projects, files, URLs, terminals, window layout, monitors, virtual desktops, and automations.

The app should not replace the window manager or the desktop environment. It should coordinate the features that already exist and add a clear layer of reusable profiles.

## 2. Problem

People often have to rebuild the same work setup by hand every time they switch tasks. Existing tools usually solve only one piece of that: launching apps, saving window layouts, or managing virtual desktops. This product should bring those pieces together without promising things the compositor cannot do.

## 3. Priority users

- Developers working across several active projects.
- People who switch between work, study, communication, and personal tasks.
- Users with multiple monitors.
- Power users who want to automate routines without writing scripts.

## 4. Main use cases

1. Create a context called "Development".
2. Attach apps, projects, folders, and URLs to it.
3. Save a window and monitor layout.
4. Activate the context and run the set of actions you configured.
5. Open the context later and recover as much as the desktop environment allows.
6. Export the context to share it or use it on another Linux machine.
7. Automate a routine with a trigger and a sequence of actions.

## 5. MVP scope

The MVP is only done when:

- The user can create, edit, duplicate, archive, and remove contexts.
- Data is stored locally and survives restarts.
- It is possible to attach apps through `.desktop` identifiers, paths, and structured arguments.
- It is possible to attach folders, files, and URLs.
- The app clearly shows which window capabilities are supported on the current compositor.
- It is possible to save and restore a window layout on KDE Plasma Wayland, with limits and results reported to the user.
- The user can export/import contexts with validation and a schema version.
- There are automated tests for persistence, validation, import/export, and core services.

## 6. Not goals for the first version

- Replacing KWin, GNOME Shell, or another compositor.
- Being a full window manager.
- Controlling third-party apps through code injection.
- Blindly automating any graphical interface.
- Syncing data to a cloud service.
- Requiring privileged services or a root daemon.
- Supporting every compositor in the first release.

## 7. UX principles

- One clear main action: activate a context.
- Show what will be started, closed, or changed before it happens.
- Make it clear which actions finished, were skipped, or failed.
- Explain compositor limits in plain language, not cryptic technical messages.
- Support keyboard use, screen readers, scaling, and light/dark themes.
- Let people customize shortcuts, colors, icons, tags, layout, and behavior.
- Do not hide core features behind subscriptions or accounts.

## 8. Quality measures

- Startup time and memory use measured on real hardware.
- Activation success rate per backend.
- No data loss during normal failures or unexpected shutdowns.
- Invalid imports rejected without changing existing data.
- Zero shell commands built from unvalidated text.
- No UI freezes during slow operations.
