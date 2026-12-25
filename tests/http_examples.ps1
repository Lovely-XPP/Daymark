# Run via http_test only. The API.md examples get their interactive inputs
# from the isolated Qt test instead of a real user's profile.
$ErrorActionPreference = 'Stop'
if ($env:TEST_BASE -notmatch '^http://127\.0\.0\.1:[0-9]+/api/v1$' -or !$env:TEST_TOKEN -or !$env:TEST_TASK) {
    throw 'Run with http_test examples'
}
$base = $env:TEST_BASE
$token = $env:TEST_TOKEN
$headers = @{Authorization = "Bearer $token"}
$tasks = Invoke-RestMethod "$base/tasks" -Headers $headers -NoProxy
$tasks.items | Format-Table id,title,status,progress
$taskId = [int]$env:TEST_TASK
$headers['Idempotency-Key'] = [guid]::NewGuid().ToString()
$body = @{
    progress = 70
    status = 'waiting'
    progressNote = '已提交评审，等待确认'
} | ConvertTo-Json
Invoke-RestMethod "$base/tasks/$taskId/progress" -Method Post -NoProxy -Headers $headers -ContentType 'application/json; charset=utf-8' -Body $body

$env:PYTHONIOENCODING = 'utf-8'
$OutputEncoding = [System.Text.UTF8Encoding]::new($false)
@"
import os
import getpass, json, uuid
from urllib.request import Request, ProxyHandler, build_opener

base = os.environ["TEST_BASE"]
token = os.environ["TEST_TOKEN"]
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
task_id = int(os.environ["TEST_TASK"])
key = str(uuid.uuid4())
log = {"progress": 70, "status": "waiting",
       "progressNote": "已提交评审，等待确认"}
print(call(f"/tasks/{task_id}/progress", log, key))
print(call("/reports", {"period": "daily"})["text"])
"@ | python -
if ($LASTEXITCODE) { throw 'Python API example failed' }

$spec = Invoke-RestMethod "$base/openapi.json" -Headers $headers -NoProxy
if ($spec.openapi -ne '3.1.0') { throw 'OpenAPI export failed' }
$spec.servers[0].url = 'http://127.0.0.1:17863/api/v1'
$spec | ConvertTo-Json -Depth 50 | Set-Content -Encoding utf8 -LiteralPath (Join-Path (Get-Location) 'openapi.json')
