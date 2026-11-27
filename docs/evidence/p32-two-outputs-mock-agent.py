#!/usr/bin/env python3
"""Mock command source for the REAL linux-context KWin v2 script.

Only the app's D-Bus agent peer is replaced; the compositor and the KWin
script under test are real. Used to observe list output identity, the
absent-monitor path and resolution by output name in a two-output virtual
KWin session.

LC_WINDOW_ID must be the id of a window initially on Virtual-1: the positive
move deliberately sends coordinates inside Virtual-1 (1400,100) while naming
Virtual-0, so only outputName can explain a final placement on screen 0.
"""
import json
import os
from datetime import datetime, timezone

import dbus
import dbus.service
import dbus.mainloop.glib
from gi.repository import GLib

dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus = dbus.bus.BusConnection(os.environ["DBUS_SESSION_BUS_ADDRESS"])

WINDOW_ID = os.environ["LC_WINDOW_ID"]
BASE = "org.linuxcontext.kwin.v2"
commands = [
    {
        "protocol": BASE, "version": 2, "id": "probe-list-1",
        "command": "list", "payload": {},
    },
    {
        "protocol": BASE, "version": 2, "id": "probe-move-missing-monitor",
        "command": "move",
        "payload": {"targets": [{
            "windowId": WINDOW_ID, "x": 200, "y": 200,
            "width": 600, "height": 400, "desktop": -1, "screen": -1,
            "outputName": "Virtual-DOES-NOT-EXIST", "outputSerial": "",
        }]},
    },
    {
        "protocol": BASE, "version": 2, "id": "probe-move-by-name",
        "command": "move",
        "payload": {"targets": [{
            "windowId": WINDOW_ID, "x": 1400, "y": 100,
            "width": 640, "height": 420, "desktop": -1, "screen": -1,
            "outputName": "Virtual-0", "outputSerial": "",
        }]},
    },
    {
        "protocol": BASE, "version": 2, "id": "probe-list-final",
        "command": "list", "payload": {},
    },
]

results = []


def stamp():
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


class Agent(dbus.service.Object):
    def __init__(self):
        dbus.service.Object.__init__(self, bus, "/linuxcontext")
        self.index = 0

    @dbus.service.method("org.linuxcontext.Agent1", out_signature="s")
    def NextCommand(self):
        if self.index < len(commands):
            command = commands[self.index]
            self.index += 1
            print(stamp() + " SENT " + command["id"], flush=True)
            return json.dumps(command)
        return ""

    @dbus.service.method("org.linuxcontext.Agent1", in_signature="ss")
    def PushResult(self, ident, result):
        print(stamp() + " RESULT " + str(ident) + " " + str(result), flush=True)
        results.append(ident)
        if len(results) >= len(commands):
            GLib.timeout_add(300, loop.quit)

    @dbus.service.method("org.linuxcontext.Agent1", in_signature="ss")
    def PushState(self, ident, event):
        pass


Agent()
bus.request_name("org.linuxcontext.Agent")
print(stamp() + " AGENT_READY", flush=True)
loop = GLib.MainLoop()
GLib.timeout_add(20000, loop.quit)
loop.run()
