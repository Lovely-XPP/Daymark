# 日序离线安装包

安装包使用 Qt Installer Framework 的官方 `archivegen` 和 `binarycreator`。版本来自项目根目录的 CMake 文件。Windows 打包脚本会核对主程序版本，检查运行库、翻译和 SQLite 插件，拒绝夹带数据库、测试库或旧的压缩包。

## Windows

在项目根目录使用 PowerShell。正常发布可以一次生成部署目录、免安装 ZIP 和 IFW 离线安装程序。

```powershell
./scripts/package-windows.ps1 -WithInstaller -IfwRoot D:/Qt/Tools/QtInstallerFramework/4.11
```

已有同版本的部署目录时，只需重做安装包。

```powershell
./scripts/package-ifw.ps1 -AppDir dist/Daymark-1.11.2
```

脚本可以从 `QT_IFW_ROOT`、PATH 或常见的 Qt Tools 目录找到工具。默认从主程序读取架构，生成 `dist/Daymark-<版本>-Windows-<架构>-Setup.exe`。可传 `-Arch x64` 或 `-Arch arm64` 校验指定架构。IFW 模板和应用必须同架构。已有 CMake 构建目录时也可以执行 `cmake --build build --target package_ifw`。该目标使用已部署的应用，路径可通过 `DAYMARK_IFW_APP_DIR` 覆盖，工具路径由 `DAYMARK_IFW_ROOT` 指定。

[GitHub Actions](../../.github/workflows/ci.yml) 在 Windows x64 和 ARM64 上分别使用原生 MSVC、Qt 和 IFW 打包。两个架构都提供 ZIP 和离线安装器，版本更新时一起发布到 GitHub Releases。

安装采用当前用户目录，默认位置为 `%LOCALAPPDATA%/Programs/Daymark`。支持包含中文和空格的路径，安装向导提供开始菜单和桌面快捷方式选项。命令行安装传入 `DaymarkShortcuts=false` 可跳过全部快捷方式。命令行默认跳过桌面快捷方式，传入 `DaymarkDesktop=true` 可启用。

首次安装时，在“确认安装”页核对完整路径、开始菜单文件夹、桌面快捷方式和磁盘空间。可点“上一步”返回修改。检测到已安装的日序时，向导会锁定原目录，显示“确认升级”或“确认修复”。请先保存工作、退出日序并断开 MCP 客户端。

安装完成后可以直接启动日序。卸载时先关闭应用，再从开始菜单打开“维护与卸载日序”或从安装目录运行 `DaymarkMaintenance.exe`。个人资料、工作库和报告草稿位于独立数据目录，维护工具保留这些数据。免安装版无需卸载。

## 包结构

- `config.xml.in` 指定中文翻译、默认目录、维护工具和完成页启动项。`installer.qss`、`controlscript.qs` 与 `resources.qrc.in` 负责界面和内嵌图标。Windows IFW 使用 PNG 资源。修改侧栏插图 `lake.svg` 后，同步导出 204 × 183 的 `lake.png` 和 408 × 366 的 `lake@2x.png`。`mark@2x.png` 取自应用图标的 96 × 96 版本。
- `package.xml.in` 和 `installscript.qs` 声明唯一的必选组件 `org.daymark.workspace`。快捷方式使用 IFW 操作登记，卸载时由框架撤销。
- 发布前更新 `CHANGELOG`，首行需与当前版本对应。日志随安装包嵌入，作为组件变更说明。
- `create.cmake` 在独立暂存目录创建单个 7z 归档，源部署目录保持原样。Windows 优先用 MSVC 的 `editbin` 将临时模板设为图形子系统，x64 也支持 MinGW 的 `objcopy`，双击安装器时不会额外打开控制台。Qt 安装目录保持原样。
- Windows 和 Linux 生成后自动通过 IFW 的 `search` 命令读取内嵌组件，确认组件标识与版本匹配。该检查不会安装应用。安装包未作代码签名。

## 原目录升级

Windows GUI 由 `controlscript.qs` 探测当前用户的 32 位和 64 位卸载登记，支持自定义安装位置。它与组件脚本共用 `upgrade.qs`。构建时注入项目版本并嵌入平台辅助程序。检查 Windows 记录时使用系统自带的 Windows PowerShell。探测失败、登记歧义、组件版本不匹配、维护文件缺失或运行中的目标程序都会阻止覆盖。工作区与程序目录不能重叠。

- 通过产品名、发布者和安装位置定位，再交叉核对组件 ID、文件版本及系统登记。升级比较使用 `components.xml` 中 `org.daymark.workspace` 的版本。版本相同允许修复，禁止降级。
- 已识别安装会锁定目录，显示新旧版本和更新说明。只有在原生确认页提交后，组件的 `beginInstallation` 才会核对路径、版本、登记键和维护工具摘要，并调用原目录内的维护工具。安装器不会执行卸载登记中的命令字符串，也不会强制结束工作台。
- 旧维护工具完成卸载并清理登记和关键文件后，IFW 开始写入新版。恢复指向原路径的开始菜单和桌面快捷方式。若旧程序已移除、随后写入失败，请先检查安装日志，再使用完整离线安装包重新安装。此流程没有跨版本的程序文件自动回滚。
- 本机数据库、报告草稿和主题动效设置位于用户数据目录。安装器不复制、不清空数据库。请避免在安装目录下存放个人文件。
- 通过图形向导升级。当前 IFW 的普通 CLI `install --root` 会拒绝已安装目录。免安装版不作为已安装实例处理。

## 真实安装测试

在未安装日序的 Windows 测试账号上运行，PATH 应包含 Qt 和对应编译器的运行库。脚本会真实创建和清除测试安装、系统卸载登记及临时开始菜单组，不创建桌面快捷方式。检测到现有安装时停止。分别保留 `dist` 中的 1.2.0 和当前版本安装包，使用开启 `BUILD_TESTING` 的构建目录。

```powershell
cmake --build build --target ifw_workspace
./tests/ifw_lifecycle.ps1
```

测试在独立目录执行安装、取消确认、升级、修复、卸载，用 `--check-install` 启动已安装程序，以同一 Store 读写隔离的测试工作区。输出目录为 `build/ifw-e2e-*/`。结果和范围见[测试记录](../../docs/ifw-lifecycle.md)。

## 隔离验证

在项目根目录运行 `./tests/ifw_preview.ps1`，或用 `-Setup` 指定当前版本的 Windows 安装包。测试向导使用本地控制脚本和模拟安装记录，核对首次安装、返回修改快捷方式、升级与修复的确认信息，并在提交前取消。测试不会执行安装、卸载或快捷方式操作。日志位于 `build/ifw-preview-*/`。

可用 IFW 的 `devtool dump` 提取本项目生成的安装包，检查实际载荷。下面的命令不会向系统注册应用或创建桌面快捷方式。示例使用本机 IFW 4.11 和支持 7z 的 CMake。

```powershell
$setup = (Resolve-Path dist/Daymark-1.11.2-Windows-x64-Setup.exe).Path
$temp = (New-Item -ItemType Directory -Path "build/ifw-check-$([guid]::NewGuid().ToString('N'))").FullName
& D:/Qt/Tools/QtInstallerFramework/4.11/bin/devtool.exe dump $setup "$temp/dump"
if ($LASTEXITCODE) { throw "IFW dump failed" }
$archive = "$temp/dump/metadata/org.daymark.workspace/1.11.2-Daymark.7z"
$app = (New-Item -ItemType Directory -Path "$temp/app").FullName
cmake -E chdir $app cmake -E tar xf $archive
if ($LASTEXITCODE) { throw "Archive extraction failed" }
$check = Start-Process -FilePath "$app/Daymark.exe" -ArgumentList '--check-install' -WorkingDirectory $app -WindowStyle Hidden -Wait -PassThru
if ($check.ExitCode) { throw "Daymark package check failed" }
```

## Linux 和 macOS

在各自系统安装对应的 Qt 与 IFW，并将 `binarycreator` 所在目录放入 PATH，或在配置时指定 `-DDAYMARK_IFW_ROOT=/path/to/QtInstallerFramework/4.11`。应用构建成功后，将应用部署到独立目录，再创建安装器。

```sh
cmake --install build --prefix ./build/install
cmake --build build --target package_ifw
```

Linux 预期入口为 `bin/Daymark`，macOS 预期入口为 `Daymark.app/Contents/MacOS/Daymark`。这两个平台的 IFW 配置尚未实机验证，发布前需确认运行库、翻译、签名与维护工具。

卸载时，IFW 在移除应用文件之前运行 `--ifw-uninstall`，仅删除当前应用路径对应的用户登录项。原目录升级在原维护工具的进程环境中设置 `DAYMARK_IFW_UPGRADE=1` 以保留已选择的启动方式。免安装版删除目录前，建议在设置中关闭开机自启动。
