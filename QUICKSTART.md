# 日序 Daymark 使用指南

[English quick start](#english-quick-start)

按系统和处理器选择 x64 或 ARM64 版本。更新前请先退出正在运行的版本。

**macOS** 打开 DMG 磁盘镜像，将 **Daymark.app** 拖入 **Applications** 文件夹。复制完成后推出镜像，从“应用程序”启动日序。

**Linux** 将下载的 AppImage 放到固定目录，在该目录下执行 `chmod +x 文件名.AppImage`，然后运行 `./文件名.AppImage`。请把文件名替换为实际下载的名称。如果系统无法挂载 AppImage，可运行 `./文件名.AppImage --appimage-extract-and-run`。移动文件或更改文件名后，请重新设置自启动并更新 MCP 客户端配置。

**Windows** 免安装版请完整解压 ZIP，保留 Qt 运行库和插件，双击 **Daymark.exe**。

Windows x64 和 ARM64 也可从 GitHub Releases 下载对应的 IFW 离线安装程序（文件名以 `-Setup.exe` 结尾）。首次安装时，按向导选择安装目录、开始菜单文件夹和桌面快捷方式。在“确认安装”页核对选项和磁盘空间，需要修改时点“上一步”。安装版和免安装版使用同一份本地工作区。

## 添加与切换用户

1. 完成首次设置后，点击左下角头像，或进入 **设置 → 切换用户**。点击当前用户可编辑姓名、角色和头像颜色。
2. 点击 **添加用户**，填写不同的姓名或昵称，选择头像颜色。要设置密码，请输入两次相同的密码，也可将两栏都留空。点击 **创建并切换**。新用户从空白工作台开始，语言默认跟随系统，HTTP 和 MCP 默认关闭。
3. 点击左下角头像，选择要切换的用户。姓名旁有锁图标时，输入该用户的密码并按回车或点击 **切换用户**。无密码的用户可直接切换。切换前日序会保存报告草稿。密码错误、取消、草稿保存失败或目标工作区正在被占用时，仍留在当前工作区。

每个用户的项目、任务、日志、报告、草稿、模板、外观、语言和关闭偏好分别保存。开机自启动按系统账户设置。

### 管理切换密码

在当前用户的 **设置** 页顶部点击 **设置密码**，输入两次相同的密码并保存。已有密码时，可选 **修改密码** 或 **移除密码**，两项操作都要先填写当前密码。请妥善保存密码，日序不提供密码找回功能。

**只在切换到该用户时验证密码。** 重启日序直接进入上次使用的用户，从后台恢复窗口也无需验证。密码不会加密数据库或备份。换设备时需要重新设置密码。若需隔离本机文件，请使用不同的系统账户。

切换后，HTTP 只使用当前用户的设置和令牌。MCP 客户端仍连接原配置对应的工作区，需要访问其他用户时，在该用户的设置中重新复制配置。

## 切换语言

日序默认**跟随系统**的首选显示语言。中文系统（含繁体中文）使用简体中文，其他系统使用英文。

首次打开时，可在窗口右上角选择 **简体中文** 或 **English**。已有工作区可打开左下角的 **设置**，在个人资料旁切换。手动选择立即生效，重启或更改系统语言后仍保留。选择 **跟随系统**（System）可清除手动选择，恢复自动切换。

任务、日志、个人资料、已添加的示例和手写报告草稿保留原文。新加入的示例和新生成的报告使用当前语言。要用新语言重新生成已有草稿，请先导出需要保留的内容，再点击 **重新生成**（Regenerate）。独立 MCP 客户端重新连接后会读取新的语言设置。

## 开机自启动

使用 **设置 → 开机自启动** 选择「关闭」「显示主窗口」或「后台运行」。默认关闭，设置只影响当前系统用户登录后的启动。不会在用户登录之前以系统服务运行。若将免安装版移到其他目录，请从新目录启动并重新选择启动方式。

「后台运行」会先恢复已启用的 HTTP 和 MCP 接口，不创建主窗口。点击托盘图标或再次手动启动日序即可打开工作台。系统托盘尚未就绪时，日序会等待托盘出现，也可以直接手动打开。手动启动不受开机选项影响，「关闭主窗口时」单独控制关闭行为。

开机启动不会自行授予接口权限。要让其他电脑在登录后更新任务，请事先启用 HTTP、允许写入并配置局域网访问。登录时端口占用或原网卡尚未连接，日序每 3 秒重试，最多 2 分钟。可以在设置中取消等待。更换网卡或地址后要重新选择网络，日序不会自动改用其他网卡。

## 后台运行与关闭主窗口

主窗口打开或最小化时可从任务栏切回日序。点关闭按钮时，默认会询问「后台运行」「退出日序」或「取消」。可记住选择，也能在 **设置 → 关闭主窗口时** 恢复每次询问。

后台运行会保留任务及 HTTP 服务。单击任务栏通知区域的日序图标或重新启动日序即可恢复窗口。右键托盘图标可以打开主窗口、切到后台或完全退出。不支持系统托盘时，后台运行会最小化窗口。更新或卸载前，请在托盘菜单选择「退出日序」，并断开 MCP 客户端。

## 外部控制 HTTP API

进入 **设置 → 外部控制 · HTTP API**，开启服务并复制令牌。默认只读，外部脚本要更新进度，需先允许写入并复制新令牌。默认地址为 `http://127.0.0.1:17863/api/v1`，仅在日序运行期间提供服务。使用 `POST /tasks/{taskId}/progress` 提交百分比和进度说明，可附带状态和补录日期。点击设置页的 **接口文档** 可查看所有参数和示例。

默认仅本机访问。要从其他电脑更新进度，请开启「局域网访问」，选择与对方同一子网的网卡并确认，然后使用「复制局域网地址」和「复制局域网令牌」。两种令牌不可混用。权限切换会更新两端的令牌。只在可信网络使用，HTTP 不加密工作数据和令牌，请勿映射到公网。

随包附带 `API.md` 和 `openapi.json`。

## 连接 MCP 客户端

进入 **设置 → 本地 MCP 接口**，开启后点击 **复制 MCP 配置**，将配置添加到支持 stdio 的客户端中。默认只读，可查询我的项目、任务、日志和生成工作报告。要修改任务或追加进度日志，请另行开启 **允许写入**，重新复制配置并连接。权限在退出日序后仍然有效，请只接入可信客户端。完整参数见随包的 `MCP.md`。

## 从已安装的旧版升级

1. 建议在 **设置 → 本地数据** 导出备份，断开 MCP 客户端，保存工作并退出要升级的日序。请将个人文件保存在安装目录之外。
2. 双击新版安装包。Windows 向导会查找当前用户的安装记录。检查显示的旧版本、新版本和安装目录，确认后按提示继续。版本相同时可选择修复，低版本安装包不能覆盖更高版本。
3. 确认前可以取消。确认后安装器调用原维护工具移除旧程序，再将新版安装到原目录。请等待完成再打开日序。个人资料、任务、进度日志、报告草稿、主题和动效设置仍保存在个人工作区。

免安装版没有 IFW 登记。请将新版解压到单独的文件夹或全新安装，使用同一系统账号启动即可继续使用原工作区。不要把安装器指向免安装目录或数据库目录。

1.7 首次打开旧工作区时，会在数据库旁自动创建 `workspace.sqlite.v2.bak` 或 `workspace.sqlite.v1.bak`，然后升级至数据库版本 3。旧版应用无法直接打开升级后的工作区。请保留升级前的备份。

## 首次打开与外观

- 新工作区首次打开时填写**姓名或昵称**，角色选填。可预览头像颜色和工作台主题。默认从空白工作台开始，勾选“加入示例项目和任务”后可以用示例体验各项功能。点击“进入工作台”保存。如果中途关闭，下次打开时会继续引导。
- 旧工作区保留原有资料和数据，直接进入工作台。点击左下角头像，再点击当前用户可修改姓名、角色和头像颜色。
- 点击顶栏调色板或打开 **设置 → 外观与动效**，随时切换浅色“青岚”“杏霞”和深色“星夜”“松影”。更换主题后立即生效，重启后沿用。
- 标题栏和圆角边框随主题变色。拖动标题栏空白处可移动窗口，双击可最大化或还原，右击打开窗口菜单。普通窗口可拖动四边或四角调整大小。
- **界面动效** 控制页面切换、按钮反馈和进度过渡。**背景动效** 控制云影、帆船和水面微光。两项可独立关闭。窗口失去焦点、最小化或离开工作台首页时，首页背景停止运动。

## 开始工作

1. 在 **设置 → 本地数据** 可以添加或清除示例。清除时，修改过的示例和对应的进度日志也会被清除，自建项目、任务和手动报告草稿会保留。
2. 在 **项目管理** 中新建项目，设置截止日期和颜色。点击项目上的“新建任务”可自动关联项目。
3. 用 **新建任务** 填写任务名称、优先级、开始日期和截止日期。任务说明适合写目标或要求。新建任务自动归到自己名下，待开始且进度为 0% 时可以不填日志。
4. **今日任务** 展示进行中和等待反馈的任务。右侧 **待开始** 单独列出尚未开始的任务，点击“开始”并保存日志即可进入今日任务。两栏均按高、中、低优先级分组排序，每组内按截止日由早到晚排列，无日期的在组内最后。任务完成后从这里移除。在 **任务管理** 可筛选已完成任务并重新打开。
5. **任务甘特图** 隐藏待开始任务，显示进行中、等待反馈和已完成的任务。可切换 7、14 或 28 天，按项目和状态筛选。日期选择器可跳转到指定日期。点击任务名称或时间条修改排期，点击百分比更新进度。未填开始日期时从创建日算起，若截止日早于创建日，显示为截止日当天。未设截止日的任务可在图中点击“设置截止日期”安排时间。
6. 在 **工作报告** 中选择日报或周报和日期。周报范围为周一至周日。

## 等待反馈和接续任务

- **等待反馈** 适用于已提交材料、需要等别人确认的工作。更新进度时选择此状态、填写说明并保存，当前进度可以是 0% 至 99%。它仍列在今日任务中，到期时正常提醒。收到回复后，在看板“等待反馈”一栏点“继续”，填写日志即可恢复进行中，保留进度。
- **新建接续任务** 适用于已完成一轮、需要继续跟进的工作。在新建任务窗口右上角选择本人已完成的前序任务，也可打开已完成任务点“新建接续任务”。新任务带入项目、优先级和任务说明，默认从 0% 开始。保存前可更改任务名、排期和进度。原任务保留完成记录，两个任务分别记录进度。点击“查看日志”可看关联任务。删除前序任务只解除关联。
- **重开原任务** 适用于原任务本身尚未结束。在看板“已完成”一栏点“重开”，核对进度、填写说明并保存，默认回到“待开始”，如已恢复工作可直接选择“进行中”。

## 选择报告格式

在报告右侧选择模板和显示内容。窗口较窄时，点击正文上方的 **模板与内容**。日报和周报默认只勾选 **进度说明**，分别记住上次的选择。点击“恢复默认”可回到该周期的经典模板，并只勾选进度说明。

| 模板 | 用途 |
| --- | --- |
| 经典模板 | 延续原有报告格式，分段展示完成事项、进展、待办和计划 |
| 按进度 | 按已完成、进行中、等待反馈、待开始分组，组内按进度从高到低排列 |
| 按项目 | 把各项目的事项放在一起，未关联项目的任务单独列出 |
| 按日期 | 按实际发生日期汇总变更和日志，未发生变更的待办与计划另列 |

- 勾选 **仅显示完成**，只列本期完成、截至统计日仍为完成状态的任务。逾期和计划自动隐藏。按日期输出时只展示完成当天的记录。
- 可以分别勾选进度、日期、进度说明、项目、统计摘要、后续计划和逾期事项。按项目分组时保留项目组名。按日期分组并关闭日期时保留星期。手写日志中的日期和百分比会保留。
- 点击“编辑”补充文字，再点“预览”查看排版。“复制全文”和“导出 Markdown”使用当前正文。
- 手动修改会按周期、日期、模板及勾选组合分别保存。切回原组合可继续编辑原稿。手写草稿不会随任务更新。确认“重新生成”会用最新记录替换当前组合的草稿。需要保留旧版本时请先导出。

## 更新进度与记录日志

- 点击工作台中的任务百分比、任务列表中的进度条或 **进度日志 → 更新进度**。选择状态、拖动滑块或直接输入 0–100 的整数，填写“本次进度说明”，再点“保存日志”。
- 每次调整百分比或状态都需要手写一条新说明，包括开始、勾选完成、重新打开，以及创建时直接设置为进行中、等待反馈或已完成。空白说明无法提交，取消不会更新任务。只编辑任务名称、描述、日期等不要求填写日志。
- 进度未变时也可单独写日志，例如“已提交评审，等待测试结果”。进度为 100% 时任务完成。项目进度取项目内个人任务进度的平均值。
- **日志日期** 默认今天。补录时选择之前的日期，核对当天的进度并填入说明。同日的补录追加在当天已有记录之后。没有手动调整过进度时，会带入所选日期结束时的进度，没有更早记录时从 0% 开始。日报和周报按日志日期汇总，较新的日志继续决定当前进度。
- **进度日志** 按时间倒序显示进度变化和说明，可按今天、本周筛选，或搜索任务、项目及说明。编辑任务时点击“查看日志”可回顾该任务的全部个人记录。删除任务后，原有日志仍可在进度日志和历史报告中查看。

## 修改和删除日志

1. 在 **进度日志** 中点击记录右侧的 **修改日志**，也可以打开任务的 **查看日志**，或在 **更新进度** 的历史记录里点 **修改**。
2. 可改记录日期、进度百分比和说明。说明不能为空，进度范围为 0–100 的整数。提交前可点 **还原修改**，或点击 **取消** 放弃本次修改。
3. 点击 **保存修改** 后，工作台按日期和原记录时间重新排列日志。可以补记过去的日期。改到今天时，如果原时间晚于当前时间，会使用当前时间。不能选择未来日期、跨越任务转交时间或把日志移到任务删除后。
4. 点击日志右侧的垃圾桶或编辑框里的 **删除日志**，核对任务名称、日期、百分比和说明后点 **确认删除**。点 **取消** 或按 Esc 保留原记录。删除日志无法撤销，任务本身会保留。

每条日志保留当时的进度值，最新日志决定任务当前进度。例如先记 30%，再记 80%，删除后一条会回到 30%。删完所有进度日志，任务回到待开始、0%。调整日期可能改变哪一条是最新记录。

工作台、任务和项目进度、自动生成的日报与周报随日志变更刷新。手动编辑的报告草稿保留原文，数据变化时页面会提示。需要刷新草稿时，先导出想保留的内容，再点 **重新生成**。已导出的文件不会被自动改写。

## 个人视图和旧版升级

每个工作区都有自己的本人档案。原工作台的旧成员不会自动列入切换用户菜单。旧版中分配给其他人或未分配的任务、其他档案和原有全员报告草稿仍保留在原数据库中。工作台显示本人任务相关的项目和空项目。

首次从 1.0 升级时，应用会在数据库同一目录创建升级前备份 `workspace.sqlite.v1.bak`，重名时追加编号。原有日志缺少手写说明时会标记为“历史记录未填写说明”。1.0 无法打开已升级的数据库，需要回退时请使用升级前的备份。1.1 升级到 1.2 会添加本地偏好设置。

## 常用操作

- Ctrl + N 新建任务，Ctrl + K 搜索任务、项目或历史进度说明，Esc 关闭弹窗。macOS 使用 Command。
- 点击首页统计卡片进入对应任务列表。卡片内的曲线显示近七天趋势，鼠标悬停时不弹出提示。右上角铃铛列出未完成的逾期任务和今天到期的任务。
- 删除项目会解除项目关联，已有任务和日志保留。有关联到个人视图以外任务的项目会阻止删除。

## 数据与迁移

**设置 → 本地数据** 显示当前用户的数据库位置。点击“备份数据库”保存该工作区的完整 SQLite 快照，包含项目、任务、历史和报告草稿。请切换到每个用户分别备份，使用不同文件名。语言、关闭偏好和外部接口授权单独保存在本机，换设备后需要重新设置。

Windows 安装版可使用开始菜单“维护与卸载日序”或安装目录中的 **DaymarkMaintenance.exe** 卸载。工作区位于程序目录以外，卸载程序保留个人数据。安装和升级前建议先备份工作区。

换设备时先在目标设备创建对应用户，分别记下设置中显示的数据库路径，再断开 MCP 客户端并完全退出。先将各自的原数据库以及同名的 -wal、-shm 文件（如有）一起移到单独的安全目录，再将每份备份复制到对应路径，命名为 workspace.sqlite，重新打开日序。两个设备间没有自动同步。

## English quick start

On Windows, run the offline installer ending in `-Setup.exe` or extract the full ZIP and launch **Daymark.exe**. On macOS, open the DMG, drag **Daymark.app** into **Applications**, eject the disk image and open Daymark from Applications. On Linux, make the AppImage executable with `chmod +x filename.AppImage` and run `./filename.AppImage` using its actual filename.

1. Daymark follows the system display language by default, using Simplified Chinese on Chinese systems and English elsewhere. Choose **English** or **简体中文** at the top right of the welcome screen or beside your profile in **Settings** (设置). Daymark remembers this choice even if the system language changes. Select **System** (跟随系统) to restore automatic selection.
2. Enter a name or nickname and choose a theme. Turn on **Add sample projects and tasks** to explore the app with examples in the selected language. Leave it off to start with an empty workspace.
3. Choose **New task** to enter a title, project, priority and schedule. Use **Tasks** to switch between the list and board. The **Dashboard** separates tasks you have yet to start from those in progress or awaiting feedback.
4. Select a percentage to **Update progress**. Enter the current percentage and a note. Use **Waiting** when a task needs feedback and **Done** when it reaches 100%. For an earlier entry, select the date the work happened. Daymark recalculates progress in date order.
5. In **Reports**, choose **Daily** or **Weekly**, a date and a template. Select **Edit** to customize the report. Daymark saves manual drafts locally. Changing the language keeps existing tasks, notes, sample data and drafts in their original language. Export any edits you want to keep before choosing **Regenerate** to replace a draft.

Click the bottom-left avatar or **Settings → Switch user** to select a user or choose **Add user → Create and switch**. Each user has a separate local workspace and preferences. HTTP serves the active user only. MCP clients stay connected to their configured workspace.

Set an optional password when adding a user or choose **Settings → Set password**. A lock icon means you must enter that user's password to switch to them. Changing or removing a password requires the current password. Restarting Daymark opens the last user without a prompt. The password does not encrypt files or backups or change HTTP and MCP permissions.

Use **Ctrl+N** for a new task, **Ctrl+K** for search and **Esc** to close a dialog. Use Command on macOS. Choose **Settings → Local data → Back up database** for each user separately.

**Run in background** keeps the workspace and any enabled HTTP service active. Choose **Quit Daymark** and disconnect MCP clients before updating. The HTTP and MCP interfaces are off by default and have independent permissions. For HTTP setup and examples, open **Settings → External access · HTTP API → API guide**.
