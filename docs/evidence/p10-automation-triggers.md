# Evidence — Phase 10, Task 7: automatic triggers in a real run

- Date: 2026-11-29 (UTC). Fix round 1/5 at 18:49–18:51Z.
- Entry HEAD: `5b148e6`. **No code changes in this task.**
- Subject: `SessionStart`, `FileAppeared`, and `Timer` in the real app, with isolated data/config
  and SQLite history as the deterministic result.
- Level: **`actual compositor verification`** for the triggers that were observed (real app on a
  **live** Plasma Wayland session, real file system, isolated SQLite database). Cases that were not
  exercised are explicitly marked `unverified` / `unit-tested`.
- **Raw result** (every line below, including the `log` column, was copied from literal `sqlite3`
  output; no line was invented or edited).

## 1. Isolated environment, seed, and commands

Live session: `session_connect` on Wayland `wayland-1`, KWin 6.8.3,
`DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus`. The kwin-mcp AT-SPI tree failed
(`AT-SPI2 worker exited (status -6)`); observation used `window_geometry`, screenshots, and above
all the SQLite history. No user windows, shortcuts, or contexts were changed.

The exact seed config is archived in **`docs/evidence/p10-automation-seed.sql`**
(byte-for-byte copy of `/tmp/opencode/p10t7/seed.sql`, SHA-256
`e3477efb4d7074df683aa89f5b5da5011e2474132a7b8412a87832564b9dbad0`). It defines the
`ws-p10t7` workspace, the IDs, trigger types, each automation's **watched paths and file name**,
intervals (`timer-main` = 60000 ms), `enabled=1`, and consent (`consent_given=1`, revision 1
granted at revision 1). The actions are only `delay` (80 ms; 3000 ms in `file-revoke`),
`permissions_version=1`, with no required permissions. All watched paths are inside the isolated
`$HOME` (`/tmp/opencode/p10t7/home`), which is a root allowed by
`src/application/automation_path_guard.h`.

```sh
BASE=/tmp/opencode/p10t7
mkdir -p "$BASE/home" "$BASE/data" "$BASE/config" \
         "$BASE/home/watch" "$BASE/home/watch-pre" \
         "$BASE/home/watch-link" "$BASE/home/watch-revoke"
touch "$BASE/home/watch-pre/entrada.txt"     # created BEFORE the seed and registration
DB="$BASE/data/Linux Context/Linux Context/linux-context.sqlite3"
sqlite3 "$DB" < docs/evidence/p10-automation-seed.sql   # 8 automations
```

Launch (kwin-mcp `launch_app`, one instance at a time):

```sh
command: /home/puma/.local/share/opencode/worktree/c6eb2c/phase10-integration/build/dev/bin/linux-context
env: { HOME: "/tmp/opencode/p10t7/home",
       XDG_DATA_HOME: "/tmp/opencode/p10t7/data",
       XDG_CONFIG_HOME: "/tmp/opencode/p10t7/config",
       QT_ACCESSIBILITY: "1",
       QT_LOGGING_RULES: "linuxcontext.automation=true" }
```

Canonical query — used in all raw results below:

```sh
sqlite3 -header -column "$DB" \
  "select id,started_at,finished_at,status,source_automation_id,log \
   from automation_history order by rowid;"
```

PIDs: 42431 (baseline with no automations), **42686** (main startup), 42727 (second launch),
**43513** (relaunch), **44113** (fix round). Closed with the app window's own **X** button.
`*app_linux-context_*.log` files had no errors or warnings. Screenshots:
`/tmp/kwin-mcp-screenshots-xorgm3uc/screenshot_20261129_182851.png`, `..._183218.png`,
`..._183542.png`, `..._183757.png`, `..._184215.png`.

## 2. Full raw result (canonical query, 2026-11-29T18:51:37Z)

```
                 id                          started_at               finished_at          status    source_automation_id                            log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  --------------------------------------------------------
4ad9cfc1-84f5-4491-a392-0b516f0d7c99  2026-11-29T18:30:11.531Z  2026-11-29T18:30:11.955Z  Completed  start-a               ["delay: 80 ms"]
7ca6d2e3-6365-4b6b-aaf9-7d5e621f0b5b  2026-11-29T18:30:43.748Z  2026-11-29T18:30:43.828Z  Completed  file-once             ["delay: 80 ms"]
a4a24bc9-012e-4f31-9d3e-43c6698c4337  2026-11-29T18:30:59.069Z  2026-11-29T18:30:59.149Z  Completed  file-once             ["delay: 80 ms"]
ee4cca1e-fca8-4300-b83e-a130e2119c14  2026-11-29T18:31:00.279Z  2026-11-29T18:31:00.279Z  Refused    file-once             ["Repetição recusada: cooldown de 5 s entre execuções."]
1ba92148-6223-441e-bd50-9e392de27e02  2026-11-29T18:31:11.709Z  2026-11-29T18:31:11.789Z  Completed  timer-main            ["delay: 80 ms"]
643add86-a39e-4ef7-8ec6-249d192a1479  2026-11-29T18:31:38.091Z  2026-11-29T18:31:41.207Z  Completed  file-revoke           ["delay: 3000 ms"]
e0ded7fe-a359-43be-9b28-c40fdce5f185  2026-11-29T18:32:11.709Z  2026-11-29T18:32:11.789Z  Completed  timer-main            ["delay: 80 ms"]
7a4e550c-25cb-4c00-8e4e-1dcc0d677e4a  2026-11-29T18:33:11.709Z  2026-11-29T18:33:11.797Z  Completed  timer-main            ["delay: 80 ms"]
bb92e266-1f00-48bb-b52a-c659c8ee84e4  2026-11-29T18:34:11.709Z  2026-11-29T18:34:11.796Z  Completed  timer-main            ["delay: 80 ms"]
1c4f8f14-4746-4d8d-94a5-66a36035928a  2026-11-29T18:35:11.709Z  2026-11-29T18:35:11.796Z  Completed  timer-main            ["delay: 80 ms"]
a1b3ef9a-456f-4580-8d36-43b6ac7a5537  2026-11-29T18:37:01.710Z  2026-11-29T18:37:01.798Z  Completed  timer-main            ["delay: 80 ms"]
6b70aa24-9c85-4cf6-bbb2-fe7961671011  2026-11-29T18:38:43.708Z  2026-11-29T18:38:43.801Z  Completed  timer-main            ["delay: 80 ms"]
24b68e95-9002-4870-a33a-3f863ae691b0  2026-11-29T18:41:19.812Z  2026-11-29T18:41:20.231Z  Completed  start-a               ["delay: 80 ms"]
e84745ba-20be-4de9-8aee-84f1b0433a8c  2026-11-29T18:49:44.049Z  2026-11-29T18:49:44.471Z  Completed  start-a               ["delay: 80 ms"]
96d434a4-a082-477a-b764-b441feaffa7b  2026-11-29T18:50:01.361Z  2026-11-29T18:50:01.441Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
c7cb1243-e344-4633-b833-cf5063a277a7  2026-11-29T18:50:07.268Z  2026-11-29T18:50:07.349Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
01fa5fdc-1d4e-4660-b5b8-dc29c792af0b  2026-11-29T18:50:13.177Z  2026-11-29T18:50:13.258Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
```

## 3. SessionStart

Raw result for this case (same canonical query columns, filtered by source):

```
                 id                          started_at               finished_at          status    source_automation_id        log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ----------------
4ad9cfc1-84f5-4491-a392-0b516f0d7c99  2026-11-29T18:30:11.531Z  2026-11-29T18:30:11.955Z  Completed  start-a               ["delay: 80 ms"]
24b68e95-9002-4870-a33a-3f863ae691b0  2026-11-29T18:41:19.812Z  2026-11-29T18:41:20.231Z  Completed  start-a               ["delay: 80 ms"]
e84745ba-20be-4de9-8aee-84f1b0433a8c  2026-11-29T18:49:44.049Z  2026-11-29T18:49:44.471Z  Completed  start-a               ["delay: 80 ms"]
```

- Seed + first startup (PID 42686, 18:30:11Z) → row `4ad9cfc1…`, `Completed`,
  `["delay: 80 ms"]`.
- **Second launch** (PID 42727, 18:30:28Z): `pgrep -af 'build/dev/bin/linux-context'` showed only
  42686; the request raised the existing instance and the second process exited without recording a
  run. **No second instance was observed running at the same time** — the claim is only "second
  launch requested, existing instance raised, process 42727 exited". There is no screenshot of the
  raised window: that detail is `unverified`.
- QML editor: creating and saving `Guarda Sem Refire` (18:35:54–18:36:10Z) and saving again
  (18:37:37Z) called `registerTriggers(false)`; no new `start-a` row appeared during that period.
  The created entity was `d8d68dd1-8c0c-4e95-8a34-16f4df56c29c` (`manual`, `delay` 1000 ms).
- Normal close (18:41:13Z) + relaunch (PID 43513) → row `24b68e95…`; fix-round relaunch
  (PID 44113, 18:49:44Z) → row `e84745ba…`. Three startups, three rows, one per startup.
  `SessionStart` means app startup, not system login.

## 4. FileAppeared

### 4.1 Creation, recreation, and cooldown — raw result

```
                 id                          started_at               finished_at          status    source_automation_id                            log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  --------------------------------------------------------
7ca6d2e3-6365-4b6b-aaf9-7d5e621f0b5b  2026-11-29T18:30:43.748Z  2026-11-29T18:30:43.828Z  Completed  file-once             ["delay: 80 ms"]
a4a24bc9-012e-4f31-9d3e-43c6698c4337  2026-11-29T18:30:59.069Z  2026-11-29T18:30:59.149Z  Completed  file-once             ["delay: 80 ms"]
ee4cca1e-fca8-4300-b83e-a130e2119c14  2026-11-29T18:31:00.279Z  2026-11-29T18:31:00.279Z  Refused    file-once             ["Repetição recusada: cooldown de 5 s entre execuções."]
```

Commands (UTC): `touch .../watch/entrada.txt` at 18:30:43Z → `7ca6d2e3…`; `rm entrada.txt;
sleep .4; touch entrada.txt` at 18:30:59Z → `a4a24bc9…`; immediate repeat at 18:31:00Z →
`ee4cca1e…`, `Refused`, with the exact `log` text.

### 4.2 Dedupe — rerun in the fix round with notifications in the same folder

The `file-dedupe-probe` probe (full INSERT in the fix round below) watches **`notify.tmp` in the
same folder** as `file-once` (`entrada.txt`), with valid consent and an 80 ms `delay`. Three cycles
at 18:50:01Z, 18:50:07Z, and 18:50:13Z: `touch notify.tmp; sleep .4; rm notify.tmp; sleep 5.5`
(interval > the probe cooldown). Raw result for the probe:

```
                 id                          started_at               finished_at          status    source_automation_id        log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ----------------
96d434a4-a082-477a-b764-b441feaffa7b  2026-11-29T18:50:01.361Z  2026-11-29T18:50:01.441Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
c7cb1243-e344-4633-b833-cf5063a277a7  2026-11-29T18:50:07.268Z  2026-11-29T18:50:07.349Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
01fa5fdc-1d4e-4660-b5b8-dc29c792af0b  2026-11-29T18:50:13.177Z  2026-11-29T18:50:13.258Z  Completed  file-dedupe-probe     ["delay: 80 ms"]
```

All three creation notifications were delivered to the dispatcher (three probe runs) while
`entrada.txt` **already existed and was already recorded as seen**; `file-once` did not add any
row (the raw `file-once` block in 4.1 contains only the three rows from 18:30–18:31Z). This rules
out the alternative explanation of "name filter" or "cooldown": notifications happened, the probe
fired, and the watched file did not. The earlier test with `ruido-N.tmp` is not used as proof.

### 4.3 Pre-existing file, missing folder, and symlink — raw results (zero rows)

```
RAW-CASE file-pre
id  started_at  finished_at  status  source_automation_id  log
--  ----------  -----------  ------  --------------------  ---
RAW-CASE file-noparent
id  started_at  finished_at  status  source_automation_id  log
--  ----------  -----------  ------  --------------------  ---
RAW-CASE file-symlink
id  started_at  finished_at  status  source_automation_id  log
--  ----------  -----------  ------  --------------------  ---
```

- **Pre-existing:** `touch "$BASE/home/watch-pre/entrada.txt"` was run at **18:29:53Z**,
  *before* the seed (18:30:01Z) and before startup registration (18:30:11Z). At **18:31:16Z** the
  command was only `touch` **again on the same existing file** (metadata update, not creation), plus
  3 `touch/rm ruido.tmp` cycles in the same folder. No creation event for `entrada.txt` was
  produced; the lack of rows is consistent with dedupe for a pre-existing file. **This does not
  claim** that a file created before registration was "recreated" during the run.
- **Missing folder:** `mkdir -p .../sem-pasta; touch .../sem-pasta/entrada.txt` at 18:31:23Z, with
  the folder missing at registration time → no watcher, zero rows.
- **Symlink (rerun in the fix round):** at 18:50:29Z, with the app running and the watcher
  registered on the real folder: `mv watch-link watch-link-antiga`, `mkdir -p /tmp/p10t7-outside`,
  `ln -s /tmp/p10t7-outside watch-link`, **`touch watch-link/entrada.txt`** — the file was created
  **through the symlink, in the watched path**, and `ls -l` confirmed
  `/tmp/p10t7-outside/entrada.txt`. Then `touch watch-link-antiga/sinal.tmp` generated a
  notification on the old inode that `QFileSystemWatcher` observes; the dispatcher resolved the
  watched path's canonical parent again (`/tmp/p10t7-outside`, outside the allowed roots) and
  **did not** run the automation. Raw result: `RAW-CASE file-symlink` block above, zero rows. The
  folder was restored at 18:50:30Z and the external directory was removed. The original attempt at
  18:31:30Z created the file in the renamed folder and **did not** exercise the guard — it is
  superseded by this rerun.

### 4.4 Revocation during execution and shutdown

```
                 id                          started_at               finished_at          status    source_automation_id         log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ------------------
643add86-a39e-4ef7-8ec6-249d192a1479  2026-11-29T18:31:38.091Z  2026-11-29T18:31:41.207Z  Completed  file-revoke           ["delay: 3000 ms"]
```

`touch .../watch-revoke/entrada.txt` at 18:31:38Z; about 0.3 s later
`update automations set consent_given=0, consent_revision_at_grant=-1 where id='file-revoke'`.
The in-flight run finished as `Completed` with `["delay: 3000 ms"]`; creating the file again at
18:31:43Z did not produce a row. Closing with active watchers at 18:41:13Z and relaunching at
18:41:19Z produced no new file rows (the raw `file-once` block in 4.1 is the same).

`unverified`: the exact **Registered triggers** labels (`active`, `trigger path unavailable`,
`trigger path invalid`) were not read — AT-SPI failed and mouse wheel scrolling did not move the
`ScrollView`. The behavior is conclusive from history; the labels are not claimed.

## 5. Timer

Raw result:

```
                 id                          started_at               finished_at          status    source_automation_id        log
------------------------------------  ------------------------  ------------------------  ---------  --------------------  ----------------
1ba92148-6223-441e-bd50-9e392de27e02  2026-11-29T18:31:11.709Z  2026-11-29T18:31:11.789Z  Completed  timer-main            ["delay: 80 ms"]
e0ded7fe-a359-43be-9b28-c40fdce5f185  2026-11-29T18:32:11.709Z  2026-11-29T18:32:11.789Z  Completed  timer-main            ["delay: 80 ms"]
7a4e550c-25cb-4c00-8e4e-1dcc0d677e4a  2026-11-29T18:33:11.709Z  2026-11-29T18:33:11.797Z  Completed  timer-main            ["delay: 80 ms"]
bb92e266-1f00-48bb-b52a-c659c8ee84e4  2026-11-29T18:34:11.709Z  2026-11-29T18:34:11.796Z  Completed  timer-main            ["delay: 80 ms"]
1c4f8f14-4746-4d8d-94a5-66a36035928a  2026-11-29T18:35:11.709Z  2026-11-29T18:35:11.796Z  Completed  timer-main            ["delay: 80 ms"]
a1b3ef9a-456f-4580-8d36-43b6ac7a5537  2026-11-29T18:37:01.710Z  2026-11-29T18:37:01.798Z  Completed  timer-main            ["delay: 80 ms"]
6b70aa24-9c85-4cf6-bbb2-fe7961671011  2026-11-29T18:38:43.708Z  2026-11-29T18:38:43.801Z  Completed  timer-main            ["delay: 80 ms"]
```

Production interval unchanged: `kMinAutomationIntervalMs = 60000`. Explicit windows:

| Window | Set of rows from the raw block | What it shows |
|---|---|---|
| 18:31:11–18:35:11Z, no re-registration | 5 rows (`1ba92148…`, `e0ded7fe…`, `7a4e550c…`, `bb92e266…`, `1c4f8f14…`), one every 60 s | periodicity |
| save 18:35:54–18:36:10Z (`registerTriggers(false)`) | **no row** at 18:36:11Z | timer restarted; 18:36:11Z window had no run |
| after 1st re-registration (until 18:37:37Z) | **one** row: `a1b3ef9a…` at 18:37:01.710Z; no other row before the 2nd save | no accumulation in this window |
| after 2nd re-registration (18:37:37Z → revocation 18:39:29Z) | **one** row: `6b70aa24…` at 18:38:43.708Z | no accumulation in this window |
| after revocation at 18:39:29Z (checked 18:40:57Z) | **no** row after 18:38:43Z; total stayed at 7 | consent blocked the expected 18:39:43Z run |

The "no accumulation" claim is based on the per-window row sets above **and** the final count of 7
(5 periodic + 2 after re-registrations), not just the count.

`unverified` in a real run: reentrancy/cooldown **for the timer itself** with an interval below
60 s was not exercised — the production limit was kept. The 5 s cooldown was observed in the real
app with `FileAppeared` (`ee4cca1e…`), and engine reentrancy is `unit-tested`
(`tests/tst_automation_engine.cpp`, `tests/tst_automation_triggers.cpp`).

## 6. Fix round 1/5 — extra config and commands

```sh
# /tmp/opencode/p10t7/fix-round.sql (probe; fixed file name notify.tmp)
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-dedupe-probe', 'ws-p10t7', 'Sonda Notificacoes', 'fileAppeared', 1,
        '[{"id":"act-dedupe-probe","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/watch/notify.tmp', 0, 1, 1, 1, '[]', 1);

sqlite3 "$DB" < /tmp/opencode/p10t7/fix-round.sql        # 18:49:28Z
rm -f "$BASE/home/watch-link/entrada.txt" "$BASE/home/watch/notify.tmp"
# relaunch PID 44113 at 18:49:44Z -> start-a e84745ba… (raw row in §2/§3)
for i in 1 2 3; do touch "$BASE/home/watch/notify.tmp"; sleep .4; \
                 rm "$BASE/home/watch/notify.tmp"; sleep 5.5; done
# 18:50:01Z / 18:50:07Z / 18:50:13Z -> three file-dedupe-probe rows (§4.2)
# symlink: see literal commands in §4.3; zero file-symlink rows
```

No rows were added artificially: the probe is a real automation, stored in the same isolated
database, with valid consent, and its runs are the proof that folder notifications were delivered.

## 7. Classification

| Item | Classification |
|---|---|
| SessionStart (3 startups, saves, relaunch) | `actual compositor verification` |
| Second launch: existing instance raised, process exited | `actual compositor verification` (PID + no run); raised window `unverified` |
| FileAppeared create/recreate/cooldown/dedupe/revocation/shutdown | `actual compositor verification` |
| FileAppeared symlink (rerun through the symlink) | `actual compositor verification` |
| FileAppeared pre-existing (no creation event in the test) | `actual compositor verification` for no trigger with notifications; creation before registration `unit-tested` |
| Timer (60 s, re-registration windows, revocation, shutdown) | `actual compositor verification` |
| Engine internal reentrancy/cooldown and interval limits | `unit-tested` |
| State labels in **Registered triggers** and the AT-SPI tree | `unverified` |

No reproduced runtime defect: no code changes, no weakened tests, and no production limit changed.
Final validation (no code changes): `cmake --build --preset dev` → `ninja: no work to do.`;
`ctest --preset dev` → **22/22**, 17.40 s.

Cleanup: `session_stop` at the end; only the launched PIDs were closed; `/tmp/opencode/p10t7/*` is
isolated data and does not belong to the user.
