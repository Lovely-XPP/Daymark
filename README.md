<p align="center">
  <img src="assets/mark.svg" alt="日序 Daymark 应用图标" width="128" height="128">
</p>

<h1 align="center">日序 Daymark</h1>

<p align="center"><strong>个人任务排期、进度记录与日报周报</strong></p>

<!-- daymark:readme-versions:start -->
<p align="center">
  <a href="packaging/ifw/CHANGELOG"><img src="https://img.shields.io/badge/version-1.11.1-7954C9?style=flat-square" alt="当前版本 1.11.1"></a>
  <a href="docs/RELEASE.md"><img src="https://img.shields.io/badge/development-1.11.2-687386?style=flat-square" alt="开发中 1.11.2"></a>
</p>
<!-- daymark:readme-versions:end -->

<p align="center">Windows · macOS · Linux &nbsp; | &nbsp; x64 · ARM64 &nbsp; | &nbsp; C++17 · Qt 6 Quick · SQLite</p>

<p align="center">
  <a href="QUICKSTART.md">使用指南</a> ·
  <a href="docs/API.md">HTTP API</a> ·
  <a href="docs/MCP.md">MCP 接入</a> ·
  <a href="docs/RELEASE.md">构建与发布</a> ·
  <a href="packaging/ifw/CHANGELOG">更新日志</a>
</p>

**English** · Daymark follows your system display language by default. It uses Simplified Chinese for Chinese and English for all other languages. Choose a language on the welcome screen or in **Settings** (设置) to save an override. Select **System** to follow the system again. [HTTP API guide](docs/API.en.md)

日序是一款支持简体中文和英文的个人工作台。用甘特图安排任务，在看板中跟进等待反馈的事项，记录每次进展，再按日期或项目生成日报、周报。工作数据保存在本机 SQLite 数据库中。

同一台电脑上可以创建并切换多个本地用户，每人有独立的工作区。需要接入脚本或其他工具时，可分别启用 HTTP API 和 MCP，并为它们设置读写权限。

![工作台预览](docs/workbench.png)

## 运行

在 GitHub Releases 中按系统和处理器选择 x64 或 ARM64 版本，下载后核对 `SHA256SUMS`。各版本共用用户目录下的工作区，更新前请先退出日序并断开 MCP 客户端。

- **Windows** 可下载 `-Setup.exe` 结尾的 [IFW 离线安装包](packaging/ifw/README.md)。首次安装时可在确认页核对目录和快捷方式。检测到已有安装时，向导会提示原目录升级或修复。免安装版请完整解压 ZIP 后运行 `Daymark.exe`。
- **macOS** 打开 `.dmg`，将 `Daymark.app` 拖入 `Applications`，推出磁盘镜像后从“应用程序”启动日序。
- **Linux** 下载单文件 `.AppImage`，用 `chmod +x 文件名.AppImage` 添加执行权限后运行。

各平台的依赖、签名状态和自动发布规则见[发布说明](docs/RELEASE.md)。

### 首次打开与主题

默认跟随系统首选显示语言。中文系统（含繁体中文）显示简体中文，其他系统显示英文。在欢迎页或设置页手动选择后，日序会记住该选择。选择「跟随系统」可恢复自动切换。

[首次设置](docs/welcome.png)需要填写姓名或昵称，可以选填角色、选择头像颜色、预览主题和选择是否加入示例数据。默认从空白工作台开始。设置仅在提交成功后完成。已有工作区使用原来的本人资料，点击左下角头像，再点当前用户可修改。

Windows 通过原生标题栏命中测试启动系统移动，拖动和缩放期间暂停背景动效。其他平台由 Qt 请求系统移动。自绘标题栏把应用操作和窗口按钮放在同一行，双击空白处最大化或还原，右击打开窗口菜单。普通窗口使用 13 像素圆角和主题色描边，拖动边缘即可缩放。最大化时隐藏圆角和描边。点击顶部调色板快速切换主题。在[设置 → 外观与动效](docs/appearance.png)中可分别控制界面过渡和背景动画。偏好在本机保存。

| 浅色 | 深色 |
| --- | --- |
| [青岚](docs/workbench.png) | [星夜](docs/midnight.png) |
| [杏霞](docs/sand.png) | [松影](docs/forest.png) |

### 切换用户

点击左下角头像或 **设置 → 切换用户**，选择已有用户，或点击 **添加用户 → 创建并切换**。原工作区留在原位置。新用户从空白工作台开始，项目、任务、进度日志、报告草稿、模板、主题、语言和关闭偏好分别保存。切换前自动保存待写入的报告草稿，重启后打开上次使用的工作区。

每个用户可单独设置密码。添加用户时可选填密码，也可以进入 **设置 → 设置密码**。切换到带锁的用户时输入该用户的密码。修改或移除密码需要验证当前密码。

密码仅用于切换用户。重启日序直接打开上次使用的工作区，恢复后台窗口也无需输入密码。密码不加密数据库或备份，不改变 HTTP 和 MCP 的授权。需要隔离本机文件时，请分别使用独立的系统账户。

开机自启动共用系统账户的设置。每个用户分别授权 HTTP 和 MCP，初始均关闭。HTTP 仅服务当前用户，MCP 配置固定连接对应的工作区。请按用户分别备份。

## 开机自启动

使用[设置 → 开机自启动](docs/startup.png) 选择「关闭」「显示主窗口」或「后台运行」。默认关闭，设置只影响当前系统用户登录后的启动。不会在用户登录之前以系统服务运行。若将免安装版移到其他目录，请从新目录启动并重新选择启动方式。

「后台运行」会先恢复已启用的 HTTP 和 MCP 接口，不创建主窗口。点击托盘图标或再次手动启动日序即可打开工作台。系统托盘尚未就绪时，日序会等待托盘出现，也可以直接手动打开。手动启动不受开机选项影响，「关闭主窗口时」单独控制关闭行为。

开机启动不会自行授予接口权限。要让其他电脑在登录后更新任务，请事先启用 HTTP、允许写入并配置局域网访问。登录时端口占用或原网卡尚未连接，日序每 3 秒重试，最多 2 分钟。可以在设置中取消等待。更换网卡或地址后要重新选择网络，日序不会自动改用其他网卡。

## 后台运行与关闭主窗口

主窗口打开或最小化时可从任务栏切回日序。点关闭按钮时，默认会[询问关闭操作](docs/close-window.png)，可选「后台运行」「退出日序」或「取消」。可记住选择，也能在 **设置 → 关闭主窗口时** 恢复每次询问。

后台运行会保留任务及 HTTP 服务。单击任务栏通知区域的日序图标或重新启动日序即可恢复窗口。右键托盘图标可以打开主窗口、切到后台或完全退出。不支持系统托盘时，后台运行会最小化窗口。更新或卸载前，请在托盘菜单选择「退出日序」，并断开 MCP 客户端。

## 外部控制 HTTP API

进入 **设置 → 外部控制 · HTTP API**，开启服务并复制令牌。默认只读，外部脚本要更新进度，需先允许写入并复制新令牌。默认地址为 `http://127.0.0.1:17863/api/v1`，仅在日序运行期间提供服务。使用 `POST /tasks/{taskId}/progress` 提交百分比和进度说明，可附带状态和补录日期。点击设置页的 **接口文档** 可查看所有参数和示例。

默认仅本机访问。要从其他电脑更新进度，请开启「局域网访问」，选择与对方同一子网的网卡并确认，然后使用「复制局域网地址」和「复制局域网令牌」。两种令牌不可混用。权限切换会更新两端的令牌。只在可信网络使用，HTTP 不加密工作数据和令牌，请勿映射到公网。

详见[设置界面](docs/http-settings.png)、[HTTP API 使用指南](docs/API.md)和 [OpenAPI 3.1 定义](docs/openapi.json)。

HTTP 服务通过 Qt Network 分别监听本机回环地址和用户选定的私有 IPv4 地址，由工作台主线程调用共享的任务和报告逻辑。HTTP 和 MCP 分别授权。接口清单和参数约束根据同一份工具定义生成，运行中的服务通过 `GET /openapi.json` 返回符合 [OpenAPI 3.1](https://spec.openapis.org/oas/v3.1.0.html) 的描述，使用设置页当前端口。HTTP 服务关闭后不再监听。

## MCP 接入

进入 **设置 → 本地 MCP 接口**，启用后复制配置，添加到支持 stdio 的客户端。默认仅开放查询和报告生成。需要创建项目、维护任务或记录进度时，请另行允许写入并更新客户端配置。详见[接入说明和工具参数](docs/MCP.md)。

## 今日任务与排期

“今日任务”只显示进行中、等待反馈的个人任务。待开始任务单独列在右侧，点击“开始”并保存进度说明即可进入今日任务和甘特图。两个列表都先按高、中、低优先级排序，同级按截止日期升序，无截止日期的排在同级末尾。铃铛只提醒逾期和今天到期的任务。

[任务甘特图](docs/gantt.png)隐藏待开始任务，并可筛选项目和状态，查看 7、14 或 28 天的排期。实色部分表示进度。点任务名或时间条编辑排期，点百分比写日志。任务未设置开始日期时沿用创建日，若截止日在创建日前则显示截止日当天。无截止日的任务保留排期入口。

## 等待反馈与接续

[等待反馈](docs/board.png)单独统计，保留已有进度，继续计入未完成及到期提醒。切换状态需要写日志，四种日报及周报模板都能识别此状态。

在新建任务窗口选择已完成事项，或打开它点击[新建接续任务](docs/follow-up.png)。前序任务保留完成记录，接续任务继承项目、优先级和说明，进度独立。原任务也可以直接重开。查看日志时可以看到前后关联。删除前序任务时，SQLite 解除关联并保留后续任务。

## 记录进展

[新增日志](docs/backfill.png)默认日期为今天，可补录以往日期。选择日期后可核对当日进度，同日补录排在已有记录之后。补录写入对应日报和周报，当前任务以时间上最新的日志为准。

点击任务百分比或选择 **进度日志 → 更新进度**，输入 0–100 的整数或拖动滑块，填写本次进度说明。开始、完成和重新打开任务也需要一条新日志。进度不变时可以单独补记说明。新建 0% 的待开始任务、只修改任务描述等基本信息时可以不写日志。

在[更新进度窗口](docs/progress.png)中可以回顾本任务的记录。在[进度日志页](docs/journal.png)可以按日期筛选、按任务、项目或说明搜索。日报和周报按任务汇总当期说明。

点击日志右侧的 **修改日志** 或任务历史中的 **修改** 可[调整记录日期、百分比和进度说明](docs/change-log.png)。使用垃圾桶或编辑框中的删除按钮可[确认后删除单条日志](docs/delete-log.png)。同一事务内按记录时间和编号重新计算进度变化、完成和重新打开事件、任务状态及完成时间。最新日志决定当前进度。删除全部日志后任务回到 0%。自动报告按调整后的日期和状态生成，已编辑的草稿在源数据不一致时提示重新生成。

## 工作报告

[模板和显示设置](docs/templates.png)提供经典模板、按进度、按项目和[按日期](docs/date-report.png)四种格式。可以仅保留完成事项，选择是否显示进度、日期、说明、项目、摘要、计划和逾期事项。日报和周报默认只勾选“进度说明”，分开记忆偏好。点击“恢复默认”即可回到经典模板和这组勾选项。按日期的周报逐日归纳历史，跨天的同一任务在摘要中只统计一次。手动编辑过的报告保留原稿，确认“重新生成”后才会更新当前组合。

## 旧工作区升级

Windows 版从 1.3 起可通过 IFW 安装向导识别当前用户的既有安装，包括自定义目录。安装包版本更高时可以原目录升级，版本一致时可以修复。在确认页取消不会卸载旧版。免安装版没有系统安装登记，请解压新版到独立目录或全新安装。工作区始终沿用当前系统用户的数据目录。详见[升级流程和测试记录](docs/ifw-lifecycle.md)。

1.7 首次打开旧版工作区时，将在数据库同目录创建 `workspace.sqlite.v1.bak` 或 `workspace.sqlite.v2.bak`，遇到重名会加编号。备份成功后在一个事务中迁移至数据库版本 3，扩展任务状态约束，新增前序任务外键，保留历史、设置、报告草稿和任务编号。旧版本无法打开升级后的数据库，回退需使用升级前备份。

1.6 在原数据库中为任务增加可选的 `startDate` 字段，保留已有任务和历史记录。

每个工作区使用自己的本人档案（ID 1）。新任务自动归给本人。旧成员不会自动变为可切换用户。其他成员、他人的任务、未分配任务与全员报告草稿均保留在原数据库中，个人界面不展示这些内容。项目页显示包含本人任务的项目和空项目。共享项目若含个人视图外的任务则禁止删除。个人视图只限制界面展示，数据库及完整备份仍包含当前工作区的所有成员数据。

## 架构

| 层次 | 代码 | 职责 |
| --- | --- | --- |
| 启动与平台 | `src/main.cpp`、`src/window_caption.h`、`src/icons.cpp` | 字体选择、单实例锁、用户切换时重建界面和服务、SVG 图标缓存入口 |
| 本地用户 | `src/profiles.cpp`、`qml/UserSwitcher.qml` | 工作区目录、用户资料、数据库锁和上次使用的用户 |
| 语言 | `src/language.cpp`、`qml/LanguagePicker.qml`、`i18n/daymark_en.ts` | 在 `desktop.ini` 保存语言选择，桌面和 MCP 共用内嵌译文 |
| 外观与引导 | `qml/Setup.qml`、`qml/ThemePicker.qml`、`qml/Landscape.qml`、`src/scenery.cpp` | 设置个人资料、主题预览、按主题绘制山景和独立动画层 |
| 工作区状态 | `qml/Desk.qml` | 个人任务与项目索引、路由与筛选、进度汇总、日期、草稿写入队列 |
| 任务甘特图 | `qml/GanttPage.qml` | 按日绘制时间轴，复用可见行，按项目和状态筛选 |
| 进度记录 | `qml/Editor.qml`、`qml/ProgressPage.qml`、`qml/ProgressList.qml`、`qml/LogEditor.qml` | 统一的进度编辑、必填说明、按时间和任务回顾日志 |
| 桌面界面 | `qml/Main.qml`、`qml/TitleBar.qml`、`qml/WindowFrame.qml`、各页面及弹窗 | Qt Quick 场景图、界面布局、键盘操作、任务编辑和报告预览 |
| 数据访问 | `src/store.h`、`src/store.cpp` | SQLite 事务、约束校验、变更快照、近七天历史趋势、数据缓存、备份和草稿持久化 |
| 登录启动 | `src/startup.cpp`、`src/main.cpp` | 当前用户启动项、后台登录、延迟创建主窗口 |
| 桌面生命周期 | `src/desktop.cpp`、`qml/Main.qml` | 托盘菜单、重复启动唤醒、关闭选项、草稿保存与退出 |
| HTTP 接口 | `src/external_api.cpp` | 校验网卡、子网、令牌和写入权限、请求去重，与 MCP 共用业务校验和数据访问 |
| 本地 MCP | `src/mcp_main.cpp`、`src/mcp_tools.cpp`、`src/mcp_bridge.cpp` | 标准输入输出、工具参数与个人权限检查、桌面通信与离线工作区锁 |
| 报告 | `src/reports.cpp` | 按日期和成员重建进度、计划和逾期情况，按当前语言生成 Markdown，复制或原子写入 UTF-8 文件 |

### 数据流

新工作区引导保存时，用户档案、偏好和可选示例数据在同一事务中提交。日常修改外观时只通知外观组件，不触发任务列表重载。

1. 页面与 Store 都会检查本次进度说明，拒绝缺少说明的进度或状态变更。任务与对应的历史事件在同一事务中写入，提交成功后更新内存记录并通知界面。普通编辑只替换受影响的记录，批量清理和删除会重建缓存。
2. `projects`、`members` 与 `tasks` 保存当前状态。任务进度区间为 0–100，待开始为 0，进行中和等待反馈为 0–99，完成为 100。项目进度按项目内本人任务等权平均。
3. `events` 存储任务每次变更的标题、归属、进度、状态、截止日期、本地时间和进度说明。近七天趋势按日期顺序回放。报告根据期末或当前日期中较早的一天重建状态，合并同一任务的多次变更，按时间顺序保留本人填写的说明。周报以周一为起始日。
4. `report_preferences` 保存日报和周报各自的模板和选项，数据库版本为 3。`report_drafts` 按报告周期、开始日期、成员、模板及显示选项区分草稿。仅勾选进度说明的经典模板使用 `/1/classic/8`。旧版完整经典模板仍以 `/1` 结尾，与旧版全员草稿的 `/0` 分开。其余组合追加模板名和选项位掩码。连续修改在停顿 400 毫秒后写入，关闭窗口和备份前主动写入。重新生成会覆盖对应草稿。
5. 最初用户沿用原数据目录，新增用户使用 `profiles/<用户标识>/`，`profiles/active` 记录上次选择。每个工作区有独立的 `workspace.sqlite`、`desktop.ini` 和接口授权文件。SQLite 使用 WAL、外键及项目与负责人索引。QLockFile 防止同一工作区被多个实例同时打开。备份使用 VACUUM INTO 创建一致快照，再通过 QSaveFile 替换目标。
6. 可选的切换密码由 Qt 在后台线程使用 PBKDF2-HMAC-SHA256 计算。每次设置生成独立的 16 字节随机盐，迭代 600,000 次。工作区内的 `profile-password.dat` 保存格式标识、盐和校验值。密码校验通过后才切换工作区。该文件不随数据库备份导出。

### 渲染与性能边界

QML 在构建时预编译并嵌入程序。主页面按需加载，任务列表、看板和项目网格只创建可见区域附近的控件并复用。统计曲线在尺寸、颜色或数据变化时重绘。搜索输入有 100 毫秒延迟，减少连续输入的扫描。图标由图像提供器按尺寸和颜色栅格化，交给 Qt Quick 缓存。

页面平移和淡入、弹窗与按钮缩放通过 Qt Quick Animator 交给场景图处理。山景使用固定尺寸纹理。Qt Quick 在独立图层上移动云与帆船，调整反光的透明度。窗口失焦、最小化或背景不可见时，循环动画停止。首页卸载时随页面释放动效组件。

当前版本适合个人数据量。启动时加载全部任务和历史，筛选、进度汇总、报告与备份在主线程执行。数据量特别大时，下一步可按日期和任务 ID 分批查询历史，将报告和备份迁至独立数据库连接与工作线程。

## 构建

需要 CMake 3.21+、支持 C++17 的编译器及 Qt 6.5+，包含 Core、Gui、Network、Concurrent、Widgets、Sql、SQLite 驱动、Svg、Quick、QuickControls2、QuickDialogs 和 LinguistTools（lrelease）。测试需要 Qt Test。本机使用 Qt 6.12.0、MinGW 13.1 x64 和 Ninja。

更新界面文案后，用 `lupdate src qml -locations none -source-language zh_CN -target-language en -ts i18n/daymark_en.ts` 同步翻译源文件，并补齐英文译文。构建时会自动将译文编译到两个可执行文件中。

使用匹配当前平台的 Qt Kit，将其 `bin` 目录加入 PATH。Linux 桌面应具备中文字体，例如 Noto Sans CJK SC。用下列命令构建和测试，将 Qt 路径替换为实际安装位置。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.0/gcc_64 -DBUILD_TESTING=ON -DDAYMARK_UI_TESTS=ON
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure
```

- Windows 的 Qt 路径可使用 `D:/Qt/6.12.0/mingw_64`，macOS 使用相应的 `macos` Kit。Linux 运行 `build/Daymark`，macOS 打开 `build/Daymark.app`。
- 非测试构建可设置 `-DBUILD_TESTING=OFF -DDAYMARK_UI_TESTS=OFF`。Linux 和 macOS 可用 `cmake --install build --prefix ./install` 调用 Qt 部署脚本，分发前需在目标平台验证系统依赖与应用签名。
- Windows 在 PowerShell 运行 `./scripts/package-windows.ps1 -WithInstaller`，可用 `-QtRoot`、`-CompilerRoot`、`-IfwRoot` 指定工具链。脚本单独编译 Release，调用 windeployqt，检查运行库并隔离开发环境路径自检，生成免安装 ZIP 和 Qt IFW 离线安装包。单独构建安装器、维护更新日志及其他平台的步骤见[安装包说明](packaging/ifw/README.md)。

## 验证

| 检查 | 覆盖范围 |
| --- | --- |
| `tests/login_test.cpp` | 自启动配置、隐藏启动、重复登录、HTTP 写入、手动唤醒和数据持久化 |
| `tests/profiles_test.cpp` | 原库兼容、用户间数据与草稿隔离、密码设置、修改与移除、切换验证、工作区锁和重启恢复 |
| `tests/http_test.cpp` | 本机和局域网 HTTP 请求、授权与令牌轮换、更新进度、重试去重、补录回放、报告生成与成员隔离 |
| `tests/mcp_test.cpp` | 启动握手、工具发现、权限撤销、应用运行与退出后的读写、补录回放、报告生成及成员隔离 |
| `tests/store_test.cpp` | 首次设置与中途退出、偏好持久化、日志必填、归属、旧库升级和备份、失败回滚、示例清理、草稿 |
| `tests/reports_test.cpp` | 日报聚合、周边界、转交后的贡献归属、说明顺序与转义、历史快照、计划、Markdown 与文件输出 |
| `tests/ui_smoke.cpp` | 使用临时数据库检查自绘边框、窗口操作、首次引导、四套主题、背景运动和暂停、动效开关、未完成任务排序、甘特图时间范围、开始日期、跨周补录、进度说明、修改日志日期与进度、删除确认与报告同步、个人筛选、列表与看板、搜索、报告模板和显示选项、草稿隔离、Markdown 导出与紧凑窗口 |
| `Daymark --check-install` | 使用独立临时目录检查 SQLite、首次设置、示例数据、QML 加载和窗口图像，不接触日常数据 |

Windows x64 版 1.11.0 在隔离环境中模拟登录启动，验证了后台启动不创建主窗口、重复自启动保持静默、手动打开唤醒原实例。主窗口创建前，通过本机 HTTP 把测试任务更新到 61%，再通过局域网接口和 MCP 读回进度。Windows 原生托盘和离屏测试均通过。测试没有修改真实系统启动项，也没有重启电脑。

Windows x64 版 1.10.0 使用临时工作区验证了本机与局域网令牌隔离、权限切换、关闭局域网、服务重启和进度写入。WSL Ubuntu 24.04 的 Python 客户端从独立的虚拟网络地址把 Windows 端测试任务更新到 73%，并验证仅保存一条进度日志。未使用第二台物理电脑。Windows 原生托盘和离屏无托盘两种桌面测试均验证了关闭提示、记住选择、后台写入、恢复窗口和退出。

Windows x64 版 1.8.0 通过 MCP、数据、报告和桌面交互四组测试。MCP 测试使用独立临时数据库，另用 TypeScript SDK 1.32.3 实测握手、发现工具、创建任务、记录进度、查询今日任务与生成日报。IFW 和 ZIP 各解出 1,466 个文件，逐一核对散列与部署目录一致。移除开发环境搜索路径后，两个包均通过应用启动自检和 MCP 工具发现检查。旧版本安装、升级、修复和卸载的实测记录见 [1.3.0 安装验证](docs/ifw-lifecycle.md)。

### 1.7.0 窗口拖动测试

Windows 版在标题栏空白处返回 `HTCAPTION`，由系统处理移动。系统发出 `WM_ENTERSIZEMOVE` 时暂停首页背景动画，退出时按原设置恢复。Qt 拖动手势的后备路径使用 2 个逻辑像素的阈值。

在 125% 缩放、60 Hz 显示器、Direct3D 11 下，使用隔离测试窗口检查 1,000 次标题栏命中，平均每次 2.31 微秒。模拟移动开始后连续调用 120 次 `SetWindowPos` 并逐次核对窗口实际坐标。调用耗时中位数 1.89 毫秒，95 分位 3.14 毫秒，最大 5.48 毫秒。数据来自一次测试，仅测量窗口位置处理，不包含物理鼠标采样和屏幕显示延迟。标题栏菜单、按钮区域和八向缩放也通过了交互测试。

使用 1.6.0 的测试程序生成独立数据库，在副本上执行新版迁移并验证原资料、主题、动效、项目、72% 的任务进度、两条日志以及日报和周报草稿。

### 1.4.0 动画抽样

使用 Qt 6.12、Direct3D 11、NVIDIA RTX 3060，在 60 Hz、125% 缩放下运行 1420 × 900 逻辑像素的隔离测试窗口。测试构建启用 `DAYMARK_UI_TESTS`，运行时设置环境变量 `DAYMARK_SAMPLE_FRAMES=1`，执行 `Daymark --smoke-test build/screens`。通过渲染线程的 `QQuickWindow::frameSwapped` 信号记录相邻提交间隔。

| 场景 | 平均提交帧率 | 帧间隔中位数 | 第 95 百分位 | 最长间隔 |
| --- | ---: | ---: | ---: | ---: |
| 首页背景持续运动 3 秒 | 60.19 fps | 16.66 ms | 17.28 ms | 18.26 ms |
| 快速连续切换 14 次页面 | 59.94 fps | 16.64 ms | 20.65 ms | 33.02 ms |

以上是单次测量。帧率受渲染后端、显示器刷新率和系统负载影响。快速切页时有个别帧间隔达到两个刷新周期。尚未在 120 Hz 或更高刷新率的屏幕上实测。

### Linux 1.11.0 打包验证

在 WSL Ubuntu 24.04 x64 的 Linux 文件系统中检出源码，使用 Qt 6.12.0 完成 Release 构建，九组 CTest 全部通过。AppImage 通过常规挂载和免挂载两种方式的离屏启动自检及 MCP 握手。此次验证未覆盖原生桌面交互、ARM64 和 macOS。

### 可选的接口验证

可选的 SDK 互通测试需要 Node.js。在 `build/sdk-check` 下安装 `@modelcontextprotocol/sdk@1` 并复制 `tests/mcp_sdk.mjs` 到该目录，将环境变量 `DAYMARK_SDK_CHECK` 指向复制后的脚本绝对路径，再运行 `ctest --test-dir build -R mcp --output-on-failure`。测试使用独立的临时工作区，发行版不依赖该 SDK。

可选的 HTTP 示例测试需要 PowerShell 7 和 Python 3。将 `DAYMARK_HTTP_EXAMPLES` 指向 `tests/http_examples.ps1` 的绝对路径，再运行 `ctest --test-dir build -R http --output-on-failure`。两种客户端会在独立的临时工作区验证进度和中文日志，测试还会将服务返回的接口定义写到 `build/openapi.json`，基础地址统一使用默认端口以便与 `docs/openapi.json` 比较。

可选的局域网测试使用临时工作区和随机端口。设置 `DAYMARK_TEST_LAN=1` 后运行 `ctest --test-dir build -R http -V`，将测试本机与局域网入口隔离、权限和令牌轮换、重启恢复以及关闭监听。Windows 上可另设 `DAYMARK_TEST_WSL=Ubuntu-24.04`，使用已启动的 WSL 虚拟网络和 Linux Python 客户端测试跨地址访问。桌面测试默认使用无托盘的离屏环境；在支持系统托盘的原生桌面运行测试构建的 `--smoke-test` 时可设置 `DAYMARK_TEST_TRAY=1` 测试托盘。

登录启动采用当前用户的系统启动项。Windows 使用 [Run](https://learn.microsoft.com/en-us/windows/win32/setupapi/run-and-runonce-registry-keys)，Linux 使用 [XDG Autostart](https://specifications.freedesktop.org/autostart/latest/)，macOS 使用 [LaunchAgent](https://developer.apple.com/library/archive/documentation/MacOSX/Conceptual/BPSystemStartup/Chapters/CreatingLaunchdJobs.html)。前台模式参数为 `--autostart`，后台模式为 `--autostart --background`。通知区域尚未就绪时，[Qt 托盘图标](https://doc.qt.io/qt-6/qsystemtrayicon.html)会在可用后注册。若系统策略禁用了启动项，请在系统登录项管理中检查。测试构建的登录测试仅使用临时工作区和隔离的启动配置。
