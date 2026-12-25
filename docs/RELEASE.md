# 日序的构建与发布

[工作流](../.github/workflows/ci.yml)在分支推送、拉取请求和手动运行时检查版本信息，并在六台对应架构的 GitHub 托管运行器上构建。普通构建的下载入口是 Actions 运行详情中的 Artifacts，保留 14 天。正式发布的下载入口是 Releases。

## 准备一次发布

1. 在 [CMakeLists.txt](../CMakeLists.txt) 的 `project(Daymark VERSION …)` 中提高三段式版本号。每段使用十进制数字，不带前导零或预发布后缀。
2. 在 [CHANGELOG](../packaging/ifw/CHANGELOG) 顶部添加同版本的 `日序 Daymark X.Y.Z` 标题和以 `- ` 开头的变更列表。GitHub Release 只采用第一节内容。
3. 在项目根目录用 Python 3.11 或更高版本运行以下命令。同步脚本只更新 README 的版本区块。当前版本取自 CMake，开发版按下一补丁号展示，不会自动改动 CMake 或创建标签。

   ```sh
   python scripts/release.py sync
   python scripts/release.py check
   python -m unittest discover -s tests -p test_release.py
   ```

4. 将版本号、更新日志、README 和对应代码一起合并到默认分支。无需提前打标签。仓库需允许 GitHub Actions 使用工作流指定的操作，并允许发布任务用内置 `GITHUB_TOKEN` 写入仓库内容和创建 `v*` 标签。

## 哪些变更会发布

- 只处理默认分支的正常推送。第一次创建分支、强制推送、其他分支、拉取请求和手动运行只做 CI。单独推送标签不会启动流程。
- 按数字比较本次推送前后的 CMake 版本，支持一次推送多个提交。新版本必须同时高于旧版本及所有已有的 `vX.Y.Z` 标签。同版本、降级和已打标签的版本都会跳过发布。
- 六组构建全部成功后，发布任务再次检查标签，核对八个程序包并生成 `SHA256SUMS`。Windows ZIP、Windows IFW、macOS DMG 和 Linux AppImage 各有 x64、arm64 两份。缺包或混入其他文件都会停止发布。工作流用当前提交创建草稿，上传全部附件并检查远端文件名和大小，最后公开发布。只有这个任务拥有 `contents: write`。
- 如果运行中断，在 Actions 中重跑原来那次版本升级的运行。相同提交可以补传本工作流留下的草稿。已有正式版本、手工草稿或其他提交的草稿不会被覆盖。若需提交代码修复，请再提升版本号。

## 下载与运行

| 平台 | 架构 | 文件名 | 启动方式 |
| --- | --- | --- | --- |
| Windows 安装版 | x64、arm64 | `Daymark-X.Y.Z-Windows-<架构>-Setup.exe` | 运行 IFW 离线安装向导 |
| Windows | x64、arm64 | `Daymark-X.Y.Z-Windows-<架构>.zip` | `Daymark.exe` |
| macOS | x64、arm64 | `Daymark-X.Y.Z-macOS-<架构>.dmg` | 打开镜像，将 `Daymark.app` 拖入 `Applications` |
| Linux 单文件版 | x64、arm64 | `Daymark-X.Y.Z-Linux-<架构>.AppImage` | 添加执行权限后直接运行 |

Windows 可用 PowerShell 的 `Get-FileHash -Algorithm SHA256 文件名`，macOS 用 `shasum -a 256 文件名`，Linux 用 `sha256sum 文件名`。将输出与同一 Release 中 `SHA256SUMS` 的对应行比较。

Windows 包含 MSVC 运行库，未做发行商签名。使用 ZIP 时请完整解压，保留 Qt 插件和 DaymarkMcp。需要 IFW 安装器时见[本地打包说明](../packaging/ifw/README.md)。macOS 使用临时签名，未做 Developer ID 签名或 Apple 公证。系统可能提示来源未验证。Linux 在 Ubuntu 24.04 构建，依赖兼容的 glibc、图形系统和系统字体，建议安装 Noto Sans CJK。

Linux 单文件版下载后执行 `chmod +x 文件名.AppImage`，然后运行 `./文件名.AppImage`。没有 FUSE 时可用 `./文件名.AppImage --appimage-extract-and-run`。自启动和 MCP 配置会引用该文件的完整路径，升级时请保持路径不变，或在更名后重新配置。

## 构建检查

两个 macOS 作业分别生成只读压缩 DMG，内含 `Daymark.app`、指向 `/Applications` 的快捷方式和 `Documentation` 目录。工作流用 `hdiutil` 校验并挂载镜像，检查应用签名，在镜像内运行启动自检和 MCP 握手，再卸载镜像并上传。

两个 Linux 作业只生成 AppImage。[打包脚本](../scripts/package-appimage.sh) 按架构下载并校验 [AppImage Type 2 运行时](https://github.com/AppImage/type2-runtime/releases/tag/20251108)，再用 `squashfs-tools` 打包。离线构建可用 `APPIMAGE_RUNTIME` 指定同版本、同架构的运行时文件。CI 用 `desktop-file-utils` 检查桌面入口，并以免挂载方式运行成品的启动自检和 `--mcp` 握手。

两个 Windows 作业分别下载对应架构的 Qt Installer Framework 4.11.1，校验工具包 SHA-256 后解压。更新 IFW 时同步调整工作流中的下载地址和两份校验值。ZIP 和安装器取自同一个已自检的部署目录。打包脚本检查应用、MCP、Qt 运行库、IFW 模板和安装器的架构，并用安装器的 `search` 命令核对组件标识和版本。此步骤不会执行安装或卸载。

CI 使用 Qt 6.12.0、Ninja 和 Release 配置。先开启 `BUILD_TESTING` 和 `DAYMARK_UI_TESTS` 运行 CTest，再关闭两个开关重建发布程序。Windows 调用 [windeployqt 打包脚本](../scripts/package-windows.ps1)，Linux 和 macOS 使用 [Unix 打包脚本](../scripts/package-unix.sh)。打包时检查架构、离屏启动、SQLite 和 QML 加载，以及 MCP 握手返回的版本。

Linux 旧构建目录可能已有名为 `Daymark` 的 QML 目录，与可执行文件重名。遇到此问题请用新的构建目录。新配置把 QML 模块输出到 `qml/Daymark`。
