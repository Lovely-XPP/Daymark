# 日序 Daymark 开发指南

本文件适用于整个项目。日序是面向 Windows、macOS 和 Linux 的个人工作台，支持项目和任务管理、甘特排期、看板、进度日志、日报与周报。工作区保存在本机 SQLite 中，用户可以分别启用 HTTP 和 MCP。桌面程序为 `Daymark`，本地 MCP 辅助程序为 `DaymarkMcp`。

先用 [README.md](README.md) 了解架构和数据流，用 [QUICKSTART.md](QUICKSTART.md) 核对用户操作。版本以 [CMakeLists.txt](CMakeLists.txt) 的 `project(Daymark VERSION …)` 为准，版本变更见 [CHANGELOG](packaging/ifw/CHANGELOG)。

## 开始修改前

- 先看相关实现和回归用例。有 Git 元数据时检查 `git status --short` 和相关差异，保留已有改动。没有 Git 元数据时直接核对文件，避免覆盖其他工作。
- 只改任务涉及的文件。遵循 [.gitignore](.gitignore)，不要直接编辑 `build*/`、`cmake-build-*/`、`install/`、`dist/` 和 `release-assets/` 中的生成物。构建问题从 CMake、源文件或打包脚本修复。
- 使用临时工作区验证。普通启动会打开当前用户的数据，可能触发迁移。不要用真实数据库、登录项或访问令牌做测试。数据库及其备份、`-wal`、`-shm`、`desktop.ini`、`http-access.json`、`mcp-access.json`、签名材料和密钥不得进入提交或发布包。

## 按改动定位代码和测试

| 改动 | 主要入口 | 相关 CTest |
| --- | --- | --- |
| 启动、窗口、托盘、自启动 | `src/main.cpp`、`src/desktop.cpp`、`src/startup.cpp`、`src/window_caption.h`、`qml/Main.qml` | `login`、`desktop` |
| 页面导航、个人筛选、主题、图标和背景 | `qml/Desk.qml`、`qml/Main.qml`、`qml/Landscape.qml`、`src/icons.cpp`、`src/scenery.cpp` | `desktop` |
| 语言切换与翻译 | `src/language.cpp`、`qml/LanguagePicker.qml`、`i18n/daymark_en.ts` | `desktop`，另核对中英文切换 |
| 工作台、任务、项目和排期 | `qml/Dashboard.qml`、`qml/TasksPage.qml`、`qml/DirectoryPage.qml`、`qml/GanttPage.qml`、`qml/Editor.qml` | `desktop`、`store` |
| 进度日志和历史回放 | `qml/ProgressPage.qml`、`qml/ProgressList.qml`、`qml/LogEditor.qml`、`src/store.cpp` | `store`、`reports`、`desktop` |
| 数据库、迁移、备份和偏好 | `src/store.h`、`src/store.cpp`、`qml/SettingsPage.qml` | `store` |
| 报告生成、导出和草稿 | `src/reports.cpp`、`qml/ReportsPage.qml`、`qml/ReportOptions.qml`、`qml/Desk.qml`、`src/store.cpp` | `reports`、`store`、`desktop` |
| HTTP、MCP 和共享工具 | `src/external_api.cpp`、`src/mcp_main.cpp`、`src/mcp_bridge.cpp`、`src/mcp_tools.cpp` | `http`、`mcp`，启动恢复还要跑 `login` |

## 开发约定

- 格式遵循 [.editorconfig](.editorconfig) 和 [.gitattributes](.gitattributes)。使用 UTF-8，文件末尾保留换行。默认缩进四个空格，YAML 和 JSON 使用两个空格。C++ 和 QML 沿用邻近代码的命名习惯，类型名大驼峰，函数和属性名小驼峰，C++ 类的私有成员变量用 `m_` 前缀。
- CMake 的 `workspace` 库提供 `Store`、`Reports` 和 `Language`。业务校验、持久化和报告计算放在共享 C++ 层。QML 负责展示、输入提示和交互。检查写入返回值，失败时向用户显示对应错误，如 `Desk.db.lastError`。
- `src/main.cpp` 向 QML 注入服务。`Desk.qml` 是单例，集中管理个人视图、索引、筛选、日期、主题和草稿队列。新增页面要核对 `Desk.titles`、`Desk.icons`、`qml/Sidebar.qml` 和 `qml/Main.qml` 的路由顺序。顶层 `qml/*.qml` 自动加入模块，新增 C++ 文件和嵌入资源要在 CMake 中登记。
- 界面和提示以简体中文为源文案，QML 用 `qsTr()`，C++ 用 `Language::tr()`，同步维护英文翻译 `i18n/daymark_en.ts`。构建时生成的 `.qm` 由两个程序嵌入。切换语言只改变展示，保持状态值、工具名、JSON 字段、日期存储格式和用户原文不变。
- 复用 `Txt`、`Btn`、`Field`、`Card`、`Modal` 等组件和 `Desk` 主题色。保留键盘操作、焦点提示、图标按钮的可访问名称及测试依赖的 `objectName`。界面改动检查浅色、深色、中英文长文本和最小窗口 960 × 610。
- 保持页面按需加载、长列表复用和动效开关。避免在每个列表项中反复扫描全部任务或历史。外观变更走 `appearanceChanged`，避免触发任务全量刷新。
- 平台差异集中在启动、桌面服务和窗口适配代码中。后台登录先恢复已授权的接口，按需创建主窗口。手动启动应唤醒已有实例，关闭窗口、转入后台和退出应用是不同操作。

## 必须保持的业务行为

### 工作区与任务

- **个人范围**　本人是成员 ID `1`，报告的 `0` 表示全员。桌面和外部工具只展示本人任务、含本人任务的项目及空项目。个人界面禁止删除含其他成员或未分配任务的项目。保留完整成员模型、历史和全员草稿。
- **状态与进度**　进度是绝对整数百分比。`todo` 为 0，`doing` 和 `waiting` 为 0–99，`done` 为 100。今日任务只含 `doing` 和 `waiting`，等待反馈仍计入未完成和到期提醒。状态或进度变化要提交本次非空 `progressNote`，不能复用展示字段 `latestProgressNote`。
- **接续任务**　仅在新建时允许关联本人已完成的前序任务。接续进度独立，删除前序任务只解除关联，保留后续任务。
- **日志回放**　补录按本地日期追加到当日已有记录之后。修改或删除前检查原记录及当时归属。按 `(at, id)` 回放，重算进度、状态、完成和重开事件及完成时间。补录较早的日志不能覆盖较新的进度。保留删除任务后的历史快照。
- **事务与迁移**　用绑定参数执行 SQL。任务及事件在同一事务内写入，提交成功后更新缓存并发送信号，失败时回滚。保留外键、WAL 和 `workspace.sqlite.lock`。当前 `PRAGMA user_version` 为 3，只有桌面端可初始化或升级。旧库升级先备份，再在事务中迁移并保留编号。完整备份沿用 `VACUUM INTO` 和 `QSaveFile`。

### 报告与草稿

- 记录归属取决于事件发生时的负责人。报告按本地日期回放到周期末，尚未结束的周期只统计到今天。周一为周起点。用户输入写入 Markdown 时按文本转义，保留说明顺序和换行。
- 日报、周报分开保存偏好。草稿按周期、起始日、成员、模板和选项位掩码区分。保持 `src/store.cpp` 的 `reportFlags` 与 `qml/ReportsPage.qml` 的 `mask` 位序一致，保留旧版经典模板键。新增选项还要核对掩码上限、报告生成和外部参数。
- 源数据变化时保留手改草稿，用户确认重新生成后才覆盖。关闭窗口或备份前调用 `Desk.flushDrafts()` 并处理失败。外部生成报告不改动草稿。

### 外部接口

- HTTP 和 MCP 默认关闭，分别授权。HTTP 默认仅监听本机回环地址，局域网需明确选择网卡并使用独立令牌。保持来源、权限、参数及幂等键校验。按工具的读写属性判断权限，生成报告用 POST 但仍是只读操作。
- MCP 写入同时需要桌面授权和客户端 `--allow-write`。桌面运行时通过本地桥接调用。离线时先取得工作区锁，只打开已存在且版本匹配的库。`DaymarkMcp` 的标准输出只写协议消息。
- 修改工具时先核对 `src/mcp_tools.cpp` 的 `catalog()`、校验和 `Mcp::execute()`，再核对 `src/external_api.cpp` 的 `routes()` 与 OpenAPI 生成逻辑。两个入口共用业务实现和个人范围检查。
- 接口变化时同步更新受影响的 [HTTP 文档](docs/API.md)、[OpenAPI 定义](docs/openapi.json) 和 [MCP 文档](docs/MCP.md)。`docs/API.md` 和 `docs/API.en.md` 都嵌入桌面程序，修改后需重新构建，在设置页切换语言验证。

## 构建与验证

从项目根目录执行。需要 CMake 3.21+、C++17 编译器、Qt 6.5+，包含 Core、Gui、Widgets、Sql、SQLite 驱动、Svg、Network、Quick、QuickControls2、Quick Dialogs 和 LinguistTools。测试需要 Qt Test。CI 使用 Qt 6.12.0、Ninja 和 Release 配置。

Windows PowerShell 示例使用本机 MinGW Kit。其他环境换成匹配的 Qt 和编译器，并将两者的 `bin` 加入 `PATH`。不同平台、编译器或 Qt Kit 使用独立构建目录。

```powershell
$qt = 'D:/Qt/6.12.0/mingw_64'
$env:Path = "$qt/bin;D:/Qt/Tools/mingw1310_64/bin;$env:Path"
cmake -S . -B build -G Ninja "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DDAYMARK_UI_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure --no-tests=error --timeout 120
```

- 行为变化在 `tests/` 中补对应回归用例。先按上表选择测试，例如 `ctest --test-dir build -R '^(store|reports)$' --output-on-failure --no-tests=error`。共享逻辑或跨层改动跑完整套件。纯文档改动核对链接、命令和描述即可。
- `BUILD_TESTING=ON` 提供 `store`、`reports`、`http`、`mcp`。`DAYMARK_UI_TESTS=ON` 另启用 `login` 和 `desktop`。对应源码是 `tests/<名称>_test.cpp`，其中 `desktop` 使用 `tests/ui_smoke.cpp`，截图在 `build/screens/`。部署自检用 `Daymark --check-install`，它使用临时工作区。
- 验证 HTTP 示例需要 PowerShell 7 和 Python 3。将 `DAYMARK_HTTP_EXAMPLES` 设为 `tests/http_examples.ps1` 的绝对路径，再运行 `http` 测试并比较 `build/openapi.json` 与 `docs/openapi.json`。可选的 MCP SDK、局域网和原生托盘测试见 [README 验证说明](README.md#验证)。
- 交付时说明改动、实际执行的检查和未覆盖的环境。区分离屏测试、原生桌面验证与真实安装测试。

## 文档、打包与发布

- 用户操作变化时同步 README 和使用指南。普通开发沿用当前版本。准备发布时更新 CMake 三段式版本号，并在 `packaging/ifw/CHANGELOG` 顶部写入同版本的 `日序 Daymark X.Y.Z` 标题及变更列表。用 Python 3.11+ 同步并检查，README 版本徽章由脚本维护。

```sh
python scripts/release.py sync
python scripts/release.py check
python -m unittest discover -s tests -p test_release.py
```

- Windows 打包用 `scripts/package-windows.ps1`，Linux 和 macOS 用 `scripts/package-unix.sh`。发行构建关闭两个测试开关，保留 `DaymarkMcp`、Qt 插件和 SQLite 驱动。Windows x64 本地可加 `-WithInstaller` 生成 IFW 安装包，详见 [IFW 说明](packaging/ifw/README.md)。`tests/ifw_lifecycle.ps1` 会真实安装、卸载并修改系统登记，仅在无既有安装的独立测试账号执行。
- [CI 工作流](.github/workflows/ci.yml) 覆盖 Windows、Linux、macOS 的 x64 和 arm64。默认分支正常推送且版本高于推送前版本和已有正式版本标签时，六组构建通过后可自动发布。发布条件及重试流程见 [发布说明](docs/RELEASE.md)。日常验证使用 `check`，`publish` 会操作远端 Release。
