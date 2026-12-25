# Real per-user IFW install test. Use a Windows test account without a Daymark installation.
[CmdletBinding()]
param(
    [string] $Legacy = 'dist/Daymark-1.2.0-Windows-x64-Setup.exe',
    [string] $BuildDir = 'build'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $root
try {
    $project = Get-Content -LiteralPath 'CMakeLists.txt' -Raw -Encoding UTF8
    if ($project -notmatch 'project\(Daymark VERSION (\d+\.\d+\.\d+)') { throw 'Missing version' }
    $version = $Matches[1]
    $oldVersion = '1.2.0'
    $legacyFile = (Resolve-Path -LiteralPath $Legacy).Path
    $setup = (Resolve-Path -LiteralPath "dist/Daymark-$version-Windows-x64-Setup.exe").Path
    $fixture = (Resolve-Path -LiteralPath "$BuildDir/ifw_workspace.exe").Path
    $id = [guid]::NewGuid().ToString('N')
    $work = Join-Path $root "build/ifw-e2e-$id"
    $profileDir = Join-Path $work 'profile'
    $target = Join-Path $work 'Daymark App'
    $program = Join-Path $target 'Daymark.exe'
    $maintenance = Join-Path $target 'DaymarkMaintenance.exe'
    $group = "Daymark-IFW-test-$id"
    $menu = Join-Path ([Environment]::GetFolderPath('Programs')) $group
    $title = ([char]0x65E5).ToString() + [char]0x5E8F + ' Daymark'
    function Get-InstalledDaymark {
        $views = @('HKCU:\Software','HKCU:\Software\WOW6432Node','HKLM:\Software','HKLM:\Software\WOW6432Node')
        foreach ($view in $views) {
            $key = "$view\Microsoft\Windows\CurrentVersion\Uninstall"
            if (!(Test-Path -LiteralPath $key)) { continue }
            Get-ChildItem -LiteralPath $key | Get-ItemProperty | Where-Object {
                $_.DisplayName -eq $title -or $_.UninstallString -match 'DaymarkMaintenance\.exe'
            }
        }
    }
    if (@(Get-InstalledDaymark).Count -or (Test-Path $menu) -or (Test-Path $work) -or
        (Test-Path (Join-Path ([Environment]::GetFolderPath('Programs')) $title))) {
        throw 'Existing installation or shortcut found. No changes made.'
    }
    New-Item -ItemType Directory -Path $work | Out-Null
    Write-Output "Test directory $work"
    function Invoke-SetupStep([string]$Name,[string]$File,[string[]]$Arguments,[int]$Expected=0) {
        $p = Start-Process -FilePath $File -WorkingDirectory $work -WindowStyle Hidden -PassThru -Wait -ArgumentList $Arguments -RedirectStandardOutput "$work/$Name.log" -RedirectStandardError "$work/$Name-errors.log"
        if ($p.ExitCode -ne $Expected) { throw "$Name returned $($p.ExitCode), see $work/$Name.log" }
        Write-Output "PASS $Name (exit $Expected)"
    }
    function Test-WorkspaceState([string]$Stage) {
        & $fixture verify $profileDir
        if ($LASTEXITCODE -or (Get-FileHash "$profileDir/workspace.sqlite").Hash -ne $baseline) {
            throw "$Stage changed the workspace"
        }
    }
    function Test-DaymarkInstall([string]$Expected) {
        $records = @(Get-InstalledDaymark)
        if ($records.Count -ne 1 -or $records[0].InstallLocation -ne $target -or
            $records[0].DisplayVersion -ne $Expected -or !(Test-Path $maintenance) -or
            (Get-Item $program).VersionInfo.FileVersion -ne $Expected -or (Get-Item $target).LinkType) {
            throw "Unexpected installation registration, path or version ($Expected)"
        }
        $xml = [xml](Get-Content "$target/components.xml" -Raw -Encoding UTF8)
        if ($xml.Packages.Package.Name -ne 'org.daymark.workspace' -or $xml.Packages.Package.Version -ne $Expected) {
            throw "IFW metadata mismatch ($Expected)"
        }
        $shell = New-Object -ComObject WScript.Shell
        $links = @(Get-ChildItem -LiteralPath $menu -Filter '*.lnk' | ForEach-Object { $shell.CreateShortcut($_.FullName).TargetPath })
        if ($links.Count -ne 2 -or $links -notcontains $program -or $links -notcontains $maintenance) {
            throw 'Unexpected shortcut target'
        }
        Write-Output "PASS registry, application, component and shortcuts $Expected"
    }
    function Invoke-DaymarkWizard([string]$Stage,[string]$Installed,[bool]$Commit) {
        Test-DaymarkInstall $Installed
        # Append the input automation to the same shared controller as the release.
        $script = "var dmPackageVersion = '$version';" + [Environment]::NewLine
        foreach ($src in @('upgrade','controlscript')) {
            $script += (Get-Content -Raw -Encoding UTF8 "packaging/ifw/$src.qs") + [Environment]::NewLine
        }
        $quoted = $target.Replace('\','/').Replace("'","\'")
        $script += "var testRoot='$quoted',testOldVersion='$Installed',testCommit=$($Commit.ToString().ToLowerInvariant());" + [Environment]::NewLine
        $script += Get-Content 'tests/ifw_wizard.qs' -Raw -Encoding UTF8
        $path = Join-Path $work "$Stage.qs"
        [IO.File]::WriteAllText($path,$script,[Text.UTF8Encoding]::new($false))
        $exit = if ($Commit) { 0 } else { 3 }
        Invoke-SetupStep $Stage $setup @('--verbose','--script',('"'+$path+'"')) $exit
        $log = Get-Content -LiteralPath "$work/$Stage.log" -Raw
        if (!$log.Contains("TEST: detected $Installed") -or !$log.Contains('TEST: ready') -or
            $log.Contains('[Daymark] replace replaced') -ne $Commit) { throw "Incomplete wizard run $Stage" }
        Test-WorkspaceState $Stage
    }
    $env:QT_FORCE_STDERR_LOGGING='1'
    Invoke-SetupStep 'install' $legacyFile @('--verbose','--default-answer','--root',('"'+$target+'"'),'--confirm-command','install','DaymarkDesktop=false',"StartMenuDir=$group")
    Test-DaymarkInstall $oldVersion
    Invoke-SetupStep 'start-old' $program @('--check-install')
    & $fixture seed $profileDir
    if ($LASTEXITCODE) { throw 'Could not create test workspace' }
    $baseline = (Get-FileHash "$profileDir/workspace.sqlite").Hash
    Invoke-DaymarkWizard 'cancel' $oldVersion $false
    Invoke-DaymarkWizard 'upgrade' $oldVersion $true
    Test-DaymarkInstall $version
    Invoke-SetupStep 'start-new' $program @('--check-install')
    Invoke-DaymarkWizard 'repair' $version $true
    Test-DaymarkInstall $version
    Invoke-SetupStep 'start-repaired' $program @('--check-install')
    if ((Get-Item $maintenance).LinkType -or (Test-Path "$target/workspace.sqlite")) { throw 'Invalid test target' }
    Invoke-SetupStep 'uninstall' $maintenance @('--verbose','--accept-messages','--confirm-command','purge')
    if (@(Get-InstalledDaymark).Count -or (Test-Path $program) -or (Test-Path $maintenance) -or
        (Test-Path "$target/components.xml") -or (Test-Path "$target/installer.dat") -or
        ((Test-Path $menu) -and @(Get-ChildItem $menu -Filter '*.lnk').Count)) { throw 'Uninstall left installed components' }
    Test-WorkspaceState 'uninstall'
    Write-Output 'PASS Daymark installation lifecycle'
} finally {
    Pop-Location
}
