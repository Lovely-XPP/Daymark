# Daymark HTTP API v1

Work with your personal workspace from a local script or an authorized computer on the same subnet. Changes appear in Daymark immediately. The service stays active in the background and stops when you quit Daymark.

HTTP serves the active Daymark user only. Switching users closes connections, clears the retry cache and loads the selected user's HTTP settings. New users start with HTTP off. Each user has separate tokens even when using the same port. Check tasks and logs before retrying a write after switching back.

## 1. Access and authentication

1. Open **Settings → External access · HTTP API**, select an available port from 1024 to 65535 and enable HTTP. The service starts with local read-only access. The default base URL is `http://127.0.0.1:17863/api/v1`.
2. To modify data, enable **Allow writes** and confirm. Use **Copy local URL** and **Copy local token**.
3. Send `Authorization: Bearer <token>` with every request. Give the token only to trusted clients. Keep it out of URLs, source files, screenshots and logs. Reset it immediately if exposed. HTTP and MCP permissions are independent.

### Access from another computer

**Use only a trusted home or office network.** HTTP sends tokens and workspace data in plain text. Anyone who can monitor that connection may read the data or reuse your token. Avoid public networks and public port forwarding.

1. Enable **LAN access** on the Daymark computer. Choose the Wi-Fi or Ethernet adapter on the same subnet as the client, verify the private IPv4 address and confirm.
2. Use **Copy LAN URL** and **Copy LAN token**. Deliver them securely to the other computer. Each token works only at its own endpoint. The client computer does not need Daymark.
3. For a host at 192.168.1.20, set the base URL in section 3 to `http://192.168.1.20:17863/api/v1` and enter the LAN token. Use `GET /tasks` to find the ID, then `POST /tasks/{taskId}/progress`. Paths below are relative to the base URL.
4. Select **Run in background** when closing the window to keep serving requests. Click the tray icon to restore the window or right-click to quit. Without a tray the window minimizes. Requests cannot reach a sleeping or disconnected host.

**Scope.** Daymark keeps local access and listens on the selected private IPv4 address in 10.0.0.0/8, 172.16.0.0/12 or 192.168.0.0/16. LAN clients must be on the adapter's subnet. Both endpoints share the same personal workspace and write permission. Changing permissions, resetting tokens or stopping HTTP invalidates existing tokens. Disabling LAN access alone revokes only the LAN token.

**Launch at login.** Choose **Settings → Launch at login → Background** to resume enabled services with existing tokens and permissions after sign-in. If a port or adapter is unavailable, Daymark retries every three seconds for up to two minutes. Local access can work while LAN access is pending. Check the tray status or cancel retries in Settings. Daymark only restores the authorized adapter, address and prefix. It also checks for network changes while running. Disable LAN access before switching networks, then re-enable it and copy the new URL and token.

## 2. Log progress

**POST /tasks/{taskId}/progress** requires write access. Get the ID from `items[].id` in the response to `GET /tasks`.

```json
{"progress":70,"status":"waiting","progressNote":"Submitted for review, awaiting confirmation"}
```

- `progress` is required. Enter an absolute integer percentage from 0 to 100.
- `progressNote` is required. Supply 1–10000 characters with some non-whitespace text. To add a note only, send the current percentage and status.
- `status` is optional. Use `todo` at 0, `doing` or `waiting` at 0–99 and `done` at 100. If omitted, 100 completes the task. Waiting tasks remain waiting below 100. Other tasks use todo at 0 and doing above 0.
- `logDate` is optional. It defaults to today in the host's local time zone. Use YYYY-MM-DD for earlier entries. Future dates are invalid.

The response gives the recalculated current task. For example, adding a 40% entry for yesterday leaves today's 70% intact and updates yesterday's report. Check the history with `GET /logs?taskId=12`.

**Retries.** Optionally send an `Idempotency-Key` of 1–80 ASCII letters, digits, periods, underscores or hyphens. Use a new key per operation and reuse the same key, path and payload on retry. Daymark remembers the last 128 successful keyed writes in memory. Repeats return the original result. A conflicting request returns 409. Restarting, resetting tokens or changing permissions clears the cache. Check the current state before retrying an uncached write.

## 3. Examples

These examples update the selected task. Use a test task with write access. For LAN use, replace the full base URL and enter the LAN token when prompted.

### PowerShell 7

```powershell
$base = 'http://127.0.0.1:17863/api/v1'
$token = Read-Host 'Paste token' -MaskInput
$headers = @{Authorization = "Bearer $token"}
$tasks = Invoke-RestMethod "$base/tasks" -Headers $headers -NoProxy
$tasks.items | Format-Table id,title,status,progress
$taskId = [int](Read-Host 'Task ID to update')
$headers['Idempotency-Key'] = [guid]::NewGuid().ToString()
$body = @{
    progress = 70
    status = 'waiting'
    progressNote = 'Submitted for review, awaiting confirmation'
} | ConvertTo-Json
Invoke-RestMethod "$base/tasks/$taskId/progress" -Method Post -NoProxy -Headers $headers -ContentType 'application/json; charset=utf-8' -Body $body
```

### Python 3

```python
import getpass, json, uuid
from urllib.request import Request, ProxyHandler, build_opener

base = "http://127.0.0.1:17863/api/v1"
token = getpass.getpass("Access token: ").strip()
client = build_opener(ProxyHandler({}))

def call(path, data=None, key=None):
    headers = {"Authorization": "Bearer " + token}
    if key:
        headers["Idempotency-Key"] = key
    body = None
    if data is not None:
        headers["Content-Type"] = "application/json"
        body = json.dumps(data).encode("utf-8")
    request = Request(base + path, data=body, headers=headers)
    with client.open(request, timeout=8) as reply:
        return json.load(reply)

for item in call("/tasks")["items"]:
    print(item["id"], item["title"], item["progress"])
task_id = int(input("Task ID to update: "))
key = str(uuid.uuid4())
log = {"progress": 70, "status": "waiting",
       "progressNote": "Submitted for review, awaiting confirmation"}
print(call(f"/tasks/{task_id}/progress", log, key))
print(call("/reports", {"period": "daily"})["text"])
```

## 4. Endpoints

### Queries

- **GET /projects** includes visible projects, even empty ones.
- **GET /tasks** accepts `today`, `status`, `priority`, `projectId` and `query`. For example, `/tasks?today=true&priority=high` returns high-priority tasks in progress or waiting. Tasks sort by priority and due date, with missing dates last within each priority. Search matches titles and descriptions.
- **GET /tasks/{taskId}** returns task details, project ID, priority, status, progress, dates, predecessor ID and latest note.
- **GET /logs** accepts optional `taskId`, `from` and `to` filters. Results include both dates and run newest first. Entries include id, taskId, at, status, previousProgress, progress and progressNote.
- **GET /openapi.json** returns the OpenAPI 3.1 definition for all nine operations with the current server URL and no token. Replace the local URL when using the packaged static definition on another computer.

Lists accept `offset` (zero-based) and `limit` (1–100, default 50). A typical response is `{"items":[],"total":0,"offset":0,"hasMore":false}`. When hasMore is true, add the number of returned items to offset. Percent-encode UTF-8 query values, use %20 for spaces and true or false for booleans.

### Writes

- **POST /projects** requires `name` (up to 200 characters). Optional fields are `description`, `dueDate` and `color` (#RRGGBB). Returns the new project.
- **POST /tasks** requires `title` (up to 500 characters). Optional fields are `description`, `projectId`, `priority`, `startDate`, `dueDate` and `predecessorId`. The predecessor must be your own completed task. Returns the new to-do task.
- **PATCH /tasks/{taskId}** accepts one or more of title, description, projectId, priority, startDate and dueDate. Omitted fields stay unchanged. Clear dates with an empty string or remove the project with projectId=0.
- **POST /tasks/{taskId}/progress** changes progress or status and adds a log entry as described in section 2.

Priorities are high, medium (default) and low. Descriptions allow up to 10000 characters. Dates are local calendar dates. Start dates cannot follow due dates. Supply positive task IDs in paths only. Deletion, member switching and direct database access are unavailable.

### Reports

**POST /reports** works with read-only access. Supply `period` (daily or weekly) and optionally `date` (default today, weeks run Monday through Sunday). Returns date, period and Markdown text.

```json
{"period":"weekly","style":"project","showProgress":true}
```

Choose classic, progress, project or date for `style`. Boolean options are onlyCompleted, showProgress, showDates, showNotes, showProject, showSummary, showPlan and showOverdue. Omitted options use saved preferences. Initially only showNotes is enabled. Generating a report leaves drafts and preferences unchanged.

## 5. Limits and errors

Use HTTP/1.1 with the host and port shown in Settings and a matching Host header. Each connection handles one request with a 10-second timeout. Send POST and PATCH bodies as UTF-8 JSON objects with Content-Type application/json and Content-Length. Maximum headers are 16 KiB and bodies 256 KiB. Chunked uploads, compressed bodies, Expect and browser Origin requests are unsupported.

Success returns 200 and a JSON object. Errors include an error code and message, for example `{"error":"read_only","message":"Allow HTTP writes in Daymark and copy the new token."}`.

- 400 — Invalid request, query or JSON object
- 401 — Missing or invalid token
- 403 — Read-only access or a disallowed source or host
- 404 / 405 — Unknown path or unsupported method
- 409 — Conflicting idempotency key
- 413 / 415 / 431 — Body too large, incorrect media type or headers too large
- 422 — Invalid field, unavailable task or project, or failed validation. Check the message before retrying.
- 503 — Too many connections. Try again later.

Check Daymark, LAN access, URL, port and subnet. Remote clients cannot use 127.0.0.1 to reach the host. Guest networks may isolate devices. Daymark leaves firewall rules unchanged. Limit inbound access to the required trusted sources and TCP port on a private network. For 401, verify the token matches the endpoint and current permissions. Keep the workspace file http-access.json private. It contains permissions and tokens and is excluded from database backups.
