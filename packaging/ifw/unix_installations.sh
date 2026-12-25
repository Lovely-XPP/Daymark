#!/bin/sh
# Qt IFW invokes this resource as: sh -c script daymark probe|replace target oldVersion
# Only the committed replace path may call the installed maintenance tool.
set -u
PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH

fail() {
    printf 'error|%s\n' "$1"
    exit 1
}

mode=${1:-}
root=${2:-}
expected=${3:-}
case "$mode" in probe|replace) ;; *) fail '未知安装检查操作' ;; esac
case "$root" in /*) ;; *) fail '请选择绝对安装路径' ;; esac
case "$root/" in */../*|*/./*) fail '请使用不含相对路径段的安装目录' ;; esac
while [ "${root%/}" != "$root" ]; do root=${root%/}; done
[ -n "$root" ] && [ ! -L "$root" ] || fail '不能使用根目录或符号链接作为安装目录'

fresh() {
    [ "$mode" = probe ] || fail '旧安装已发生变化，请重新启动安装程序'
    printf '%s\n' fresh
    exit 0
}

if [ -e "$root" ]; then
    [ -d "$root" ] && [ -r "$root" ] && [ -x "$root" ] || fail '安装目录不可访问'
    root=$(cd -P "$root" && pwd -P) || fail '无法定位安装目录'
fi
home=$(cd -P "$HOME" && pwd -P) || fail '无法定位个人目录'
case "$root" in
    /|"$home"|/Applications|/opt|/usr|/usr/local|/home|/Users)
        fail '请为日序选择独立的应用目录' ;;
esac
for profile in "${XDG_DATA_HOME:-"$home/.local/share"}/Daymark/Daymark" "$home/Library/Application Support/Daymark/Daymark"; do
    if [ -d "$profile" ]; then
        profile=$(cd -P "$profile" && pwd -P) || fail '无法确认个人工作区路径'
    fi
    case "$profile/" in "$root/"*) fail '不能在个人工作区所在目录执行覆盖安装' ;; esac
    case "$root/" in "$profile/"*) fail '不能在个人工作区内安装应用' ;; esac
done

has_files() {
    for entry in "$root"/* "$root"/.[!.]* "$root"/..?*; do
        [ -e "$entry" ] || [ -L "$entry" ] || continue
        case "${entry##*/}" in
            .DS_Store|InstallationLog.txt) [ -f "$entry" ] && [ ! -L "$entry" ] && continue ;;
        esac
        return 0
    done
    return 1
}
has_files || fresh

system=$(uname -s)
case "$system" in
    Linux)
        app="$root/bin/Daymark"
        tool="$root/DaymarkMaintenance"
        data="$root/installer.dat"
        [ ! -L "$root/bin" ] || fail '旧安装包含重定向的程序路径' ;;
    Darwin)
        app="$root/Daymark.app/Contents/MacOS/Daymark"
        tool="$root/DaymarkMaintenance.app/Contents/MacOS/DaymarkMaintenance"
        data="$root/DaymarkMaintenance.app/Contents/Resources/installer.dat"
        for bundle in "$root/Daymark.app" "$root/DaymarkMaintenance.app"; do
            for part in "$bundle" "$bundle/Contents" "$bundle/Contents/MacOS" "$bundle/Contents/Resources"; do
                [ ! -L "$part" ] || fail '旧安装包含重定向的应用包路径'
            done
        done ;;
    *) fail '未知平台，无法确认原安装' ;;
esac
xml="$root/components.xml"
for file in "$app" "$tool" "$data" "$xml"; do
    [ -f "$file" ] && [ ! -L "$file" ] && [ -s "$file" ] && [ -r "$file" ] ||
        fail '该目录非空，且日序程序或维护记录不完整。请检查原安装'
done
[ -x "$app" ] && [ -x "$tool" ] || fail '原应用或维护工具不可执行'
[ -w "$root" ] || fail '原安装目录不可写，请检查当前用户权限'
workspace=$(find "$root" -name 'workspace.sqlite*' -print 2>/dev/null) || fail '无法检查安装目录内的工作区'
[ -z "$workspace" ] || fail '安装目录内存在个人工作区，请先将其备份并移出安装目录'

# Validate one complete package record. The global ApplicationVersion can differ
# from the actual component version. Never infer it from directory names.
if grep -q '<!DOCTYPE' "$xml"; then fail '组件记录包含不受支持的文档声明'; fi
if command -v xmllint >/dev/null 2>&1; then
    query='string(/Packages[count(Package)=1]/Package[count(Name)=1 and Name="org.daymark.workspace" and count(Version)=1]/Version)'
    version=$(xmllint --nonet --xpath "$query" "$xml" 2>/dev/null) || fail '无法解析原安装的组件记录'
elif [ "$system" = Linux ] && command -v python3 >/dev/null 2>&1; then
    version=$(python3 -I -c '
import sys, xml.etree.ElementTree as ET
root = ET.parse(sys.argv[1]).getroot()
pkg, = root.findall("Package")
name, = pkg.findall("Name")
version, = pkg.findall("Version")
if root.tag == "Packages" and name.text == "org.daymark.workspace":
    print(version.text)
' "$xml" 2>/dev/null) || fail '无法解析原安装的组件记录'
else
    fail '缺少 XML 读取工具，请安装 xmllint 后再更新'
fi
case "$version" in ''|*[!0-9.]*) fail '组件归属或版本无效，已停止更新' ;; esac
printf '%s\n' "$version" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || fail '原版本号格式无效'
if [ "$system" = Darwin ]; then
    bundle_version=$(plutil -extract CFBundleShortVersionString raw -o - "$root/Daymark.app/Contents/Info.plist" 2>/dev/null) ||
        fail '无法读取日序应用包版本'
    [ "$bundle_version" = "$version" ] || fail '原应用包与组件记录版本不一致'
fi
if [ "$mode" = probe ]; then
    printf 'installed|%s\n' "$version"
    exit 0
fi

[ "$expected" = "$version" ] || fail '原安装版本已变化，请重新启动安装程序'
if [ "$system" = Linux ]; then
    [ -d /proc/self ] || fail '无法确认原应用的运行状态'
    for process in /proc/[0-9]*/exe; do
        image=$(readlink "$process" 2>/dev/null) || continue
        case "$image" in "$app"|"$app (deleted)"|"${app}Mcp"|"${app}Mcp (deleted)"|"$tool")
            fail '请保存工作，断开 MCP 客户端并退出日序及维护工具后重试' ;;
        esac
    done
else
    command -v lsof >/dev/null 2>&1 || fail '无法检查日序应用运行状态'
    if lsof -nP -t -- "$app" "$tool" >/dev/null 2>&1 ||
        { [ -f "${app}Mcp" ] && lsof -nP -t -- "${app}Mcp" >/dev/null 2>&1; }; then
        fail '请保存工作，断开 MCP 客户端并退出日序及维护工具后重试'
    fi
fi

# IFW can finish its self-removal asynchronously. Do not write new files until
# both the executable and the old metadata are gone. Never sweep the directory.
cd / || fail '无法切换工作目录'
DAYMARK_IFW_UPGRADE=1 "$tool" --accept-messages --confirm-command purge >/dev/null 2>&1 || fail '原维护工具未能正常卸载，已停止更新'
remaining=30
while has_files; do
    [ "$remaining" -gt 0 ] || fail '原安装目录仍有文件，已停止更新。请检查目录后重试'
    sleep 1
    remaining=$((remaining - 1))
done
[ ! -L "$root" ] || fail '原安装目录发生变化，请检查后重试'
if [ -e "$root" ]; then
    [ -d "$root" ] && [ -r "$root" ] && [ -x "$root" ] || fail '无法确认卸载后的目录状态'
fi
printf '%s\n' replaced
