# Input: $request and $report from the bundled IFW controller.
$ErrorActionPreference = 'Stop'
function Get-DaymarkPath([string]$Value) {
    if ($Value -notmatch '^[a-zA-Z]:[\\/]' -or $Value -match '[\r\n"]') {
        throw '请选择本机磁盘上的日序专用目录。'
    }
    $directory = [IO.Path]::GetFullPath($Value).TrimEnd('\')
    if ($directory.Length -le 3) { throw '不能在磁盘根目录安装或升级。' }
    $profilePath = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Daymark\Daymark'
    foreach ($pair in @(@($directory,$profilePath),@($profilePath,$directory))) {
        if (($pair[0]+'\').StartsWith($pair[1]+'\', [StringComparison]::OrdinalIgnoreCase)) {
            throw '程序目录不能与个人工作区重叠。'
        }
    }
    return $directory
}
function Get-DaymarkRegistrations {
    $seen = @{}
    foreach ($view in @('Registry64','Registry32')) {
        $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey('CurrentUser',$view)
        $items = $base.OpenSubKey('Software\Microsoft\Windows\CurrentVersion\Uninstall')
        try {
            if (!$items) { continue }
            foreach ($key in $items.GetSubKeyNames()) {
                $entry = $items.OpenSubKey($key)
                try {
                    if (!$entry -or $entry.GetValue('DisplayName') -ne '日序 Daymark' -or
                        $entry.GetValue('Publisher') -ne 'Daymark') { continue }
                    $path = Get-DaymarkPath $entry.GetValue('InstallLocation')
                    $version = [string]$entry.GetValue('DisplayVersion')
                    $identity = "$key|$path|$version"
                    if ($seen.ContainsKey($identity)) { continue }
                    $seen[$identity] = $true
                    [pscustomobject]@{path=$path; version=$version; id=$key}
                } finally { if ($entry) { $entry.Dispose() } }
            }
        } finally { if ($items) { $items.Dispose() }; $base.Dispose() }
    }
}
function Get-DaymarkShortcutOptions([string]$Program) {
    $options = @{desktop=$false; menu=''}
    $desktop = [Environment]::GetFolderPath('DesktopDirectory')
    $programs = [Environment]::GetFolderPath('Programs')
    $shell = New-Object -ComObject WScript.Shell
    if ($desktop) {
        $lnk = Join-Path $desktop '日序 Daymark.lnk'
        if ([IO.File]::Exists($lnk)) { $options.desktop = $shell.CreateShortcut($lnk).TargetPath -eq $Program }
    }
    if ($programs -and [IO.Directory]::Exists($programs)) {
        foreach ($link in Get-ChildItem -LiteralPath $programs -Filter '日序 Daymark.lnk' -File -Recurse -ErrorAction SilentlyContinue) {
            if ($shell.CreateShortcut($link.FullName).TargetPath -eq $Program) {
                $options.menu = $link.DirectoryName
                break
            }
        }
    }
    return $options
}
function Test-DaymarkTarget([string]$Directory, $Registration) {
    if (![IO.Directory]::Exists($Directory)) { throw "未找到已登记的日序目录，请检查原安装。$Directory" }
    if ((Get-Item -LiteralPath $Directory -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw '原安装目录为链接，无法安全地确定更新位置。'
    }
    foreach ($name in @('Daymark.exe','DaymarkMaintenance.exe','DaymarkMaintenance.ini',
                         'DaymarkMaintenance.dat','installer.dat','components.xml')) {
        $file = Join-Path $Directory $name
        if (![IO.File]::Exists($file)) { throw "原安装缺少 $name，请先恢复缺失文件。$Directory" }
        $item = Get-Item -LiteralPath $file -Force
        if (!$item.Length -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "原安装文件异常：$name"
        }
    }
    $xml = [Xml.XmlDocument]::new()
    $xml.XmlResolver = $null
    $xml.Load((Join-Path $Directory 'components.xml'))
    $packages = $xml.SelectNodes('/Packages/Package[Name="org.daymark.workspace"]')
    if ($packages.Count -ne 1 -or $xml.SelectNodes('/Packages/Package').Count -ne 1 -or
        $packages[0].SelectNodes('Version').Count -ne 1) { throw '原安装的日序组件记录缺失或重复。' }
    $version = $packages[0].SelectSingleNode('Version').InnerText.Trim()
    $exe = Join-Path $Directory 'Daymark.exe'
    $info = (Get-Item -LiteralPath $exe).VersionInfo
    if ($version -notmatch '^\d+\.\d+\.\d+$' -or $version -ne $Registration.version -or
        $info.ProductName -ne 'Daymark' -or $info.FileVersion -ne $version) {
        throw "程序、组件与卸载登记中的版本不一致，已停止更新。$Directory"
    }
    $helper = Join-Path $Directory 'DaymarkMcp.exe'
    $running = @(Get-Process -Name 'Daymark','DaymarkMcp' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe -or $_.Path -eq $helper })
    if ($running.Count) { throw "请保存工作，退出日序并断开 MCP 客户端后再更新。$Directory" }
    return $version
}
function Invoke-DaymarkCheck {
    $dir = Get-DaymarkPath $request.target
    $registrations = @(Get-DaymarkRegistrations)
    if ($request.mode -eq 'discover') {
        if ($registrations.Count -gt 1) { throw '检测到多个日序安装记录，请先检查系统中的已安装应用。' }
        if ($registrations.Count) { $dir = $registrations[0].path }
    }
    $found = @($registrations | Where-Object { $_.path -eq $dir })
    if ($found.Count -gt 1) { throw '相同路径存在多条日序安装登记，请先核对原安装。' }
    if (!$found.Count) {
        if ($request.mode -eq 'replace') { throw '旧版安装登记已改变，请重新运行安装程序。' }
        if ($registrations.Count) { throw "请在原目录更新日序：$($registrations[0].path)" }
        if (Test-Path -LiteralPath $dir) {
            if (![IO.Directory]::Exists($dir) -or
                ((Get-Item -LiteralPath $dir -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                @(Get-ChildItem -LiteralPath $dir -Force | Where-Object { $_.Name -ne 'InstallationLog.txt' }).Count) {
                throw "目录非空且未检测到有效的日序安装登记，请勿覆盖免安装版或个人文件。$dir"
            }
        }
        return @{state='fresh'; path=$dir}
    }
    $version = Test-DaymarkTarget $dir $found[0]
    $exe = Join-Path $dir 'Daymark.exe'
    $tool = Join-Path $dir 'DaymarkMaintenance.exe'
    $hash = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($tool)
    try {
        $identity = $found[0].id + '/' + [BitConverter]::ToString($hash.ComputeHash($stream))
    } finally {
        $stream.Dispose()
        $hash.Dispose()
    }
    if ($request.mode -ne 'replace') {
        return @{state='installed'; path=$dir; version=$version; identity=$identity}
    }
    if ($request.version -ne $version -or $request.identity -ne $identity -or
        $request.next -notmatch '^\d+\.\d+\.\d+$' -or [version]$request.next -lt [version]$version) {
        throw '确认后版本或维护工具已改变，无法安全升级。'
    }
    $options = Get-DaymarkShortcutOptions $exe
    # Do not follow any links in the installation tree or let IFW remove a misplaced workspace.
    $pending = [Collections.Generic.Stack[string]]::new()
    $pending.Push($dir)
    while ($pending.Count) {
        foreach ($item in Get-ChildItem -LiteralPath $pending.Pop() -Force) {
            if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                $item.Name -match '\.(sqlite3?|db)([-.].*)?$') {
                throw "安装目录包含链接或个人数据库，请先将其移出程序目录。$($item.FullName)"
            }
            if ($item.PSIsContainer) { $pending.Push($item.FullName) }
        }
    }
    # Never execute a registry command. Start only the validated maintenance tool.
    # -Wait also waits for its delayed-cleanup child process on Windows.
    $previousUpgrade = $env:DAYMARK_IFW_UPGRADE
    try {
        $env:DAYMARK_IFW_UPGRADE = '1'
        $process = Start-Process -FilePath $tool -WorkingDirectory ([IO.Path]::GetTempPath()) -WindowStyle Hidden -Wait -PassThru -ArgumentList '--accept-messages','--confirm-command','purge'
    } finally {
        $env:DAYMARK_IFW_UPGRADE = $previousUpgrade
    }
    if ($process.ExitCode -ne 0) { throw "旧维护工具退出码 $($process.ExitCode)，已停止写入新版。" }
    $until = [DateTime]::UtcNow.AddSeconds(40)
    do {
        $pendingFiles = @('Daymark.exe','DaymarkMaintenance.exe','DaymarkMaintenance.dat','DaymarkMaintenance.ini','installer.dat','components.xml') |
            Where-Object { [IO.File]::Exists((Join-Path $dir $_)) }
        if (!$pendingFiles -and !@(Get-DaymarkRegistrations | Where-Object { $_.path -eq $dir }).Count) {
            return @{state='replaced'; path=$dir; links=$options}
        }
        Start-Sleep -Milliseconds 250
    } while ([DateTime]::UtcNow -lt $until)
    throw "旧版仍有文件或登记未清理，已停止写入新版。$dir"
}
try {
    $answer = Invoke-DaymarkCheck
} catch {
    $answer = @{state='error'; message=$_.Exception.Message}
}
$json = $answer | ConvertTo-Json -Depth 4 -Compress
[IO.File]::WriteAllText($report, $json, [Text.UTF8Encoding]::new($false))
