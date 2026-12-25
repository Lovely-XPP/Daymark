# 连接日序 MCP

日序提供独立的本地标准输入输出程序，支持 Windows、Linux 和 macOS 的 stdio 客户端。无需另外安装 Python 或 Node.js。无需填写网址，日序不会为此开放 HTTP 端口。

## 首次连接

1. 打开日序并完成个人设置。进入 **设置 → 本地 MCP 接口**，开启后默认只读。
2. 点击 **复制 MCP 配置**。在客户端的 MCP 配置中添加 `daymark` 这一项。如果已有其他服务，请将它合并到现有的 `mcpServers` 下。
3. 重新连接客户端。可以先问「请用日序列出我的今日任务，按优先级和截止日期排序」。
4. 需要写入时，在日序中打开 **允许写入** 并确认。重新复制配置并重连，新的配置包含 `--allow-write`。不带该参数的客户端仍然只能读取。

每份配置固定连接一个日序用户。切换桌面用户后，原客户端仍按原用户授权访问其工作区。请在目标用户的设置里复制配置，保留自动生成的 `--profile` 和用户标识。没有这个参数的旧配置始终连接最初的用户。要停止访问，请切回对应用户并关闭 MCP。

以下示例适用于最初的用户。路径请换成设置页显示的实际路径。使用免安装版时，移动文件夹后也要更新路径。

```json
{
  "mcpServers": {
    "daymark": {
      "command": "C:/Apps/Daymark/DaymarkMcp.exe",
      "args": []
    }
  }
}
```

如果客户端分开填写字段，类型选 stdio，命令填上面的程序完整路径，参数按复制配置中的 `args` 逐项填写。macOS 请先将应用从 DMG 拖入“应用程序”，再打开日序复制配置。默认安装路径下的命令为 `/Applications/Daymark.app/Contents/MacOS/DaymarkMcp`。

Linux AppImage 版使用 `.AppImage` 文件的绝对路径作为命令，首个参数为 `--mcp`，其后保留复制配置中的用户和权限参数。不要填写临时挂载目录。如果客户端所在环境不支持 FUSE，在 `--mcp` 前加上 `--appimage-extract-and-run`。移动或重命名 AppImage 后需更新客户端配置。

### 在 Codex 中使用

如果使用 [Codex 的 TOML 配置](https://developers.openai.com/codex/mcp/)，在 `config.toml` 中添加下面的段落。请将命令路径换成设置页显示的路径。如果已配置同名服务，请更新已有段落。

```toml
[mcp_servers.daymark]
command = "C:/Apps/Daymark/DaymarkMcp.exe"
args = []
```

如需写入，请同时在日序中授权，并在现有参数末尾加上 `"--allow-write"`。例如，新增用户的读写配置为 `args = ["--profile", "user-xxxxxxxxxxxx", "--allow-write"]`，其中用户标识以复制的配置为准。

## 可用工具

| 只读工具 | 用法 |
| --- | --- |
| `list_projects` | 列出工作台可见的项目，包含空项目 |
| `list_tasks` | 可选 `today`、`status`、`priority`、`projectId`、`query`。今日只列进行中和等待反馈，按高、中、低优先级以及截止日期升序排列，无截止日期的排在同级末尾 |
| `get_task` | 传入 `taskId` 查询详情、接续关系和最新说明 |
| `list_progress_logs` | 可选 `taskId`、`from`、`to`。包含首尾日期，按时间倒序 |
| `generate_report` | 必填 `period` 为 `daily` 或 `weekly`。可指定 `date`，默认本机今天。周报取所选日期所在周 |

三个列表工具均支持从零开始的 `offset` 和每页数量 `limit`，默认 50，上限 100。结果包含 `items`、`total`、`offset` 和 `hasMore`。日期格式为 YYYY-MM-DD。

报告沿用日序中对应的模板和显示选项。首次默认只显示进度说明。可临时指定 `style` 为 `classic`、`progress`、`project` 或 `date`，并设置 `onlyCompleted`、`showProgress`、`showDates`、`showNotes`、`showProject`、`showSummary`、`showPlan`、`showOverdue`。返回的 `text` 为自动生成的 Markdown。手写草稿和已保存偏好都不会被修改。

| 写入工具 | 用法 |
| --- | --- |
| `create_project` | 必填 `name`，可选 `description`、`dueDate`、`color`（#RRGGBB） |
| `create_task` | 必填 `title`，可选 `description`、`projectId`、`priority`、`startDate`、`dueDate`。可用 `predecessorId` 指定本人已完成的前序任务。新任务为待开始 |
| `update_task` | 必填 `taskId` 和至少一个要修改的基本字段。不能更换前序任务或直接修改进度。日期传空字符串可清除，项目编号 0 表示无项目 |
| `log_progress` | 必填 `taskId`、`progress` 和非空 `progressNote`。可传 `status` 和 `logDate`。默认当天，可补录，返回按时间重算后的当前任务 |

优先级取 `high`、`medium`、`low`。进度为绝对整数百分比。待开始 `todo` 只能为 0，进行中 `doing` 和等待反馈 `waiting` 可为 0–99，已完成 `done` 为 100。示例请求参数如下，任务编号由查询结果确定。

```json
{"taskId":12,"progress":70,"status":"waiting","progressNote":"已提交评审，等待反馈"}
```

## 数据与权限

- MCP 权限默认关闭。只允许本机使用，访问范围与本人工作台一致。没有删除、成员管理、任意 SQL 或文件操作工具。
- 设置对同一系统账户的本机客户端生效。客户端可能将工具结果交给外部模型。请只接入可信客户端，在客户端中保留写入确认。日序保存的写入授权不会逐条弹窗。
- 桌面正使用该工作区时，请求经本地进程通信交给工作台处理。切到其他用户或退出日序后，辅助程序只在调用期间持有对应工作区锁。关闭设置开关即可阻止后续读写。客户端可能仍缓存工具清单，重连可刷新。
- 权限文件 `mcp-access.json` 位于工作区目录，不随数据库备份导出。无需把该文件发送给客户端。升级或卸载前，请断开日序 MCP 并退出日序。
- 如果提示工作区忙，请等待日序启动完成，检查是否使用同一版本。写入后连接中断时，先查询任务和日志再决定是否重试，以免重复记录。

传输与工具调用遵循 MCP 的 [stdio 传输](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)和[工具接口](https://modelcontextprotocol.io/specification/2025-11-25/server/tools)约定。
