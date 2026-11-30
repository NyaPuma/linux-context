#!/usr/bin/env python3
"""Read-only AT-SPI probe for the isolated Linux Context instance.

Run inside the isolated dbus-run-session / KWin virtual session, with a 60 s
external timeout. The only action taken is Press on the app's own
"Editar disposição" button, to reach the remove buttons; no other window is
touched. Output is the raw accessible tree on stdout.
"""

import os
import sys
import time

import pyatspi
from pyatspi.utils import stateToString

APP_NAME = "Linux Context"
WAIT_SECONDS = 45
MAX_NODES = 1500
INTERACTIVE = {
    "button", "check box", "combo box", "dialog", "entry", "menu item",
    "spin button", "text", "toggle button", "slider", "link",
}
TARGET_NAMES = ("Remover perfil", "Remover regra", "Remover contexto")


def states(obj):
    try:
        return [stateToString(s) for s in obj.getState().getStates()]
    except Exception:
        return ["<unavailable>"]


def actions(obj):
    try:
        iface = obj.queryAction()
        return [iface.getName(i) for i in range(iface.nActions)]
    except Exception:
        return []


def line(node, depth):
    try:
        role = node.getRoleName()
        name = node.name
        description = node.description
    except Exception as exc:
        return f"{'  ' * depth}[dead] {exc}"
    tags = []
    if role in INTERACTIVE:
        tags.append("interactive")
    if any(t in (name or "") for t in TARGET_NAMES) or role == "dialog":
        tags.append("target")
    mark = f" <{' '.join(tags)}>" if tags else ""
    return (f"{'  ' * depth}[{depth}] role={role} name={name!r} "
            f"description={description!r} states={states(node)} "
            f"actions={actions(node)}{mark}")


def walk(node, depth=0, counter=None):
    if counter is None:
        counter = [0]
    if counter[0] >= MAX_NODES or depth > 40:
        return counter[0]
    counter[0] += 1
    print(line(node, depth), flush=True)
    try:
        children = [node.getChildAtIndex(i) for i in range(node.childCount)]
    except Exception as exc:
        print(f"{'  ' * (depth + 1)}[children unavailable] {exc}", flush=True)
        return counter[0]
    for child in children:
        walk(child, depth + 1, counter)
    return counter[0]


def find_all(node, predicate, found=None):
    if found is None:
        found = []
    try:
        if predicate(node):
            found.append(node)
        for i in range(node.childCount):
            find_all(node.getChildAtIndex(i), predicate, found)
    except Exception:
        pass
    return found


def main():
    print(f"# probe={os.path.abspath(__file__)}", flush=True)
    print(f"# XDG_RUNTIME_DIR={os.environ.get('XDG_RUNTIME_DIR')}", flush=True)
    print(f"# DBUS_SESSION_BUS_ADDRESS={os.environ.get('DBUS_SESSION_BUS_ADDRESS')}", flush=True)
    print(f"# WAYLAND_DISPLAY={os.environ.get('WAYLAND_DISPLAY')}", flush=True)
    print(f"# pyatspi={pyatspi.__version__}", flush=True)

    deadline = time.monotonic() + WAIT_SECONDS
    app = None
    while time.monotonic() < deadline:
        for candidate in pyatspi.Registry.getDesktop(0):
            if candidate.name == APP_NAME:
                app = candidate
                break
        if app is not None:
            break
        time.sleep(0.5)
    if app is None:
        print(f"# RESULT app_not_found name={APP_NAME!r}", flush=True)
        return 2

    print(f"# APP FOUND name={app.name!r} role={app.getRoleName()} "
          f"children={app.childCount}", flush=True)
    print("# TREE initial", flush=True)
    count = walk(app)
    matches = find_all(app, lambda n: any(t in (n.name or "") for t in TARGET_NAMES)
                       or n.getRoleName() == "dialog")

    # Reach the editor of our own isolated app so the remove buttons are in the
    # tree; nothing outside this application is invoked.
    if not any("Remover perfil" in (n.name or "") for n in matches):
        edit = find_all(app, lambda n: n.name == "Editar disposição"
                        and "Press" in actions(n))
        if edit:
            print(f"# ACTION Press on own app button {edit[0].name!r} "
                  "('Editar disposição')", flush=True)
            edit[0].queryAction().doAction(0)
            time.sleep(2)
            app = next((c for c in pyatspi.Registry.getDesktop(0)
                        if c.name == APP_NAME), app)
            print("# TREE after opening editor", flush=True)
            count += walk(app)
            matches = find_all(app, lambda n: any(t in (n.name or "") for t in TARGET_NAMES)
                               or n.getRoleName() == "dialog")

    print(f"# SUMMARY nodes={count} targets={len(matches)}", flush=True)
    for node in matches:
        print(f"# MATCH role={node.getRoleName()} name={node.name!r} "
              f"description={node.description!r} states={states(node)}", flush=True)
    return 0 if matches else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"# PROBE ERROR {type(exc).__name__}: {exc}", flush=True)
        sys.exit(3)
