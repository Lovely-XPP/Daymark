# 日序外部控制接口 v1

本机程序和获得授权的局域网电脑可以通过 HTTP 查询项目和任务、更新进度、补录日志、生成日报和周报。所有请求都作用于运行日序的电脑上的个人工作区。主窗口收到更新后会同步显示。后台运行期间服务继续，退出日序后服务停止。

HTTP 仅服务当前日序用户。切换用户会断开原连接、清空写入去重记录，并按目标用户自己的设置恢复监听。新用户默认关闭 HTTP。即使两人使用相同端口，也必须使用对应用户的令牌。切回后重试写入前请先核对任务和日志。

## 1. 启用与认证

1. 在「设置 → 外部控制 · HTTP API」中选择端口并开启服务。默认关闭。首次开启后仅限本机、只读。若端口被占用，可选择 1024–65535 内的空闲端口。
2. 需要更新任务时开启「允许写入」并确认。本机客户端使用「复制本机地址」和「复制本机令牌」。默认基础地址为 `http://127.0.0.1:17863/api/v1`。
3. 每次请求都要发送 `Authorization: Bearer <令牌>`。令牌只交给可信的程序，不放入 URL、脚本源码、截图或日志。若泄露，立即重置。HTTP 与 MCP 分开授权。

### 在另一台电脑更新进度

**仅在可信的家庭或办公局域网开启。** HTTP 明文传输令牌、任务和日志。能够监听该链路的人可能读取内容并冒用令牌。请勿在公共网络开启，也不要将端口映射到公网。

1. 在日序所在的电脑开启「局域网访问」。选择与调用电脑处于同一子网的有线或 Wi-Fi 网卡，核对 IPv4 地址后确认。选择具体网卡时，避免误选无关的虚拟网络。
2. 点击「复制局域网地址」和「复制局域网令牌」，通过可信渠道交给调用电脑。两种地址和令牌必须配套使用。另一台电脑不需要安装日序。
3. 例如主机地址为 192.168.1.20，调用电脑就把第 3 节脚本的 base 改为 `http://192.168.1.20:17863/api/v1`，运行时输入局域网令牌。先调用 `GET /tasks` 获取任务编号，再向 `POST /tasks/{taskId}/progress` 提交进度。所有下文路径均相对于所选基础地址。
4. 希望关闭主窗口后仍可更新时，选「后台运行」。可在任务栏通知区域点击日序图标恢复，或从右键菜单退出。系统托盘不可用时会最小化到任务栏。电脑睡眠、断网或程序退出时不能接收请求。

**授权范围**　局域网仅监听所选私有 IPv4 地址，保留本机入口。支持 10.0.0.0/8、172.16.0.0/12、192.168.0.0/16 中的地址。连接来源还必须在所选网卡的实际子网内。调用者共享主机的个人数据权限。只读时两端均不可写，打开写入后两端均可更新。切换读写、重置令牌或停止 HTTP 会使原令牌失效。单独关闭局域网只吊销局域网令牌，不影响本机脚本。

**开机自启动**　在「设置 → 开机自启动」选择「后台运行」。系统用户登录后，日序会驻留托盘并恢复已授权的接口，无需先打开主窗口。只有已启用的接口才会恢复，原有令牌和读写权限保持不变。开机自启动不提供登录前或睡眠期间的服务。

**网络就绪与重试**　启动时端口暂时被占用或网卡仍在连接，日序每 3 秒重试，最多 2 分钟。局域网未就绪时，本机入口仍可单独工作。可从托盘提示查看状态，打开设置可取消等待。超时后先检查端口、网卡和主机地址。日序只恢复已授权的网卡、地址和前缀，不会改用其他网络。运行中也会定期检查网络变化。更换网络前建议手动关闭局域网访问，重新开启后请重新复制地址和专用令牌。

## 2. 更新进度

**POST /tasks/{taskId}/progress**　需要写入权限。任务编号从 `GET /tasks` 返回的 `items[].id` 获取。

```json
{
  "progress": 70,
  "status": "waiting",
  "progressNote": "已提交评审，等待确认"
}
```

- `progress` 必填。0–100 的整数，表示当前绝对进度。70 表示完成 70%，不会加上旧值。
- `progressNote` 必填。1–10000 个字符，不能全是空白。只追加说明时也请传入当前百分比和状态。
- `status` 可选。待开始 `todo` 只能为 0，进行中 `doing` 和等待反馈 `waiting` 为 0–99，已完成 `done` 为 100。省略时 100 自动完成，等待反馈会在低于 100 时保持，其余任务按 0 和非零值转为待开始或进行中。建议显式给出状态。
- `logDate` 可选。默认本机今天，使用 YYYY-MM-DD，可补录过去的日期，不允许未来日期。

例如提交到 `/tasks/12/progress`，成功后返回重新计算的当前任务。下方仅列出部分字段。

```json
{
  "id": 12,
  "title": "样品确认",
  "status": "waiting",
  "progress": 70,
  "latestProgressNote": "已提交评审，等待确认"
}
```

补录会按日期重算历史。例如今天已完成 70%，补录昨天的 40%，昨天的日报计入这条日志，当前进度仍为 70%。可用 `GET /logs?taskId=12` 检查日志。

**防止重复写入**　写请求可带 `Idempotency-Key`，取 1–80 个英文字母、数字、点、下划线或连字符。每次新操作使用不同的键，超时重试时保持键、路径和请求内容不变。服务在内存中保存最近 128 个带键成功写入的结果，重复请求返回原结果，键与内容冲突返回 409。重启、重置令牌和权限变化会清空记录。未用键或缓存已过期时，请先查询再决定是否重试。

## 3. 调用示例

下列示例会更新所选任务。请在已获写入权限的测试任务上操作。示例提示输入令牌。默认地址用于本机，局域网调用请替换完整基础地址并输入局域网令牌。

### PowerShell 7

```powershell
$base = 'http://127.0.0.1:17863/api/v1'
$token = Read-Host '粘贴令牌' -MaskInput
$headers = @{Authorization = "Bearer $token"}
$tasks = Invoke-RestMethod "$base/tasks" -Headers $headers -NoProxy
$tasks.items | Format-Table id,title,status,progress
$taskId = [int](Read-Host '要更新的任务编号')
$headers['Idempotency-Key'] = [guid]::NewGuid().ToString()
$body = @{
    progress = 70
    status = 'waiting'
    progressNote = '已提交评审，等待确认'
} | ConvertTo-Json
Invoke-RestMethod "$base/tasks/$taskId/progress" -Method Post -NoProxy -Headers $headers -ContentType 'application/json; charset=utf-8' -Body $body
```

### Python 3

```python
import getpass, json, uuid
from urllib.request import Request, ProxyHandler, build_opener

base = "http://127.0.0.1:17863/api/v1"
token = getpass.getpass("访问令牌: ").strip()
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
task_id = int(input("要更新的任务编号: "))
key = str(uuid.uuid4())
log = {"progress": 70, "status": "waiting",
       "progressNote": "已提交评审，等待确认"}
print(call(f"/tasks/{task_id}/progress", log, key))
print(call("/reports", {"period": "daily"})["text"])
```

## 4. 接口清单

### 查询

- **GET /projects**　列出可见项目，包含空项目。
- **GET /tasks**　可选参数 `today`、`status`、`priority`、`projectId`、`query`。例如 `/tasks?today=true&priority=high`。今日任务仅含进行中和等待反馈，按优先级和截止日期排序，同级无截止日期的排在最后。query 搜索标题和描述。
- **GET /tasks/{taskId}**　查询单个任务，返回描述、项目编号、优先级、状态、进度、日期、前序任务编号和最新说明等。
- **GET /logs**　可选 `taskId`、`from` 和 `to`。按时间从新到旧，包含首尾日期。每条记录包含 id、taskId、at、status、previousProgress、progress 和 progressNote 等。
- **GET /openapi.json**　下载 OpenAPI 3.1 接口定义，包含 9 个业务操作的参数约束。定义不含访问令牌。返回的 servers 地址与本次调用的入口一致。安装包内的静态定义默认使用本机地址，在其他电脑导入后需改为局域网地址。

列表支持 `offset`（从 0 开始）和 `limit`（默认 50，范围 1–100）。响应为 `{"items":[],"total":0,"offset":0,"hasMore":false}`。hasMore 为 true 时，下一页 offset 加上本页 items 长度。查询值按 UTF-8 百分号编码，空格用 %20，布尔值用 true 或 false。

### 项目与任务写入

- **POST /projects**　创建项目。必填 `name`（最多 200 字符）。可选 `description`、`dueDate`、`color`（#RRGGBB）。返回项目对象。
- **POST /tasks**　创建本人待开始任务。必填 `title`（最多 500 字符）。可选 `description`、`projectId`、`priority`、`startDate`、`dueDate` 和 `predecessorId`。前序任务必须是本人已完成的任务。返回新任务对象。
- **PATCH /tasks/{taskId}**　修改基本信息，至少提交一个任务字段。仅允许 title、description、projectId、priority、startDate、dueDate。未提交的字段保持不变。日期传空字符串可清除，projectId 为 0 表示无项目。进度和状态必须通过日志接口修改。
- **POST /tasks/{taskId}/progress**　追加进度或补录历史，见第 2 节。

优先级为 `high`、`medium`、`low`，默认 medium。描述最多 10000 字符。日期为本机日历日期，开始日期不能晚于截止日期。路径中的任务编号为正整数，不在正文重复传 taskId。接口不提供删除、切换成员或直接访问数据库的操作。

### 日报和周报

**POST /reports**　只读权限即可。必填 `period`（daily 或 weekly），可选 `date`（默认今天，周报取当周周一至周日）。返回 date、period 和 Markdown 格式的 text。

```json
{"period":"weekly","style":"project","showProgress":true}
```

模板 `style` 为 classic、progress、project、date。布尔选项包括 onlyCompleted、showProgress、showDates、showNotes、showProject、showSummary、showPlan、showOverdue。未覆盖的选项沿用日序偏好，首次默认只勾选进度说明。生成报告不会改动手写草稿和偏好。

## 5. 请求限制与错误

使用 HTTP/1.1 和设置页显示的 IP 地址及端口。Host 必须与访问入口一致。每个连接处理一个请求。POST 和 PATCH 发送 UTF-8 JSON 对象，指定 Content-Type 为 application/json，并提供 Content-Length。请求头上限 16 KiB，正文上限 256 KiB。不支持分块上传、压缩正文、Expect 或浏览器 Origin 请求。连接超时 10 秒。

成功返回 200 和 JSON 对象。失败示例为 `{"error":"read_only","message":"请在日序中允许 HTTP 写入，并复制新令牌。"}`。

- 400　请求格式、查询参数或 JSON 对象错误。
- 401　缺少令牌或令牌已失效。
- 403　当前只读，或来源、主机地址不符合限制。
- 404、405　路径不存在或请求方法不支持。
- 409　幂等键与已记录的操作冲突。
- 413、415、431　正文过大、媒体类型错误或请求头过大。
- 422　字段无效、任务或项目不可用、业务校验失败。检查 message 后再提交。
- 503　连接过多，稍后重试。

若连接失败，请检查日序运行状态、局域网开关、地址和端口。其他电脑不能使用 127.0.0.1 访问主机。确认两端处于同一子网，访客网络没有隔离设备。日序不会自动修改防火墙；管理员如需允许入站，请仅放行可信专用网络中所需的来源和 TCP 端口。401 请检查是否错用本机令牌或已切换权限。工作区目录中的 http-access.json 保存接口权限和令牌，请勿外发。数据库备份不包含该文件。
