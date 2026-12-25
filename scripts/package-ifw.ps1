[CmdletBinding()]
param(
    [string] $AppDir,
    [string] $IfwRoot = $env:QT_IFW_ROOT,
    [string] $OutputDir = "dist",
    [ValidateSet("x64", "arm64")] [string] $Arch
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/windows-architecture.ps1"
$root = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $root
try {
    $project = Get-Content -Raw -Encoding UTF8 -LiteralPath "CMakeLists.txt"
    if ($project -notmatch 'project\s*\(\s*Daymark\s+VERSION\s+(\d+\.\d+\.\d+)\s') {
        throw "Cannot determine Daymark version from CMakeLists.txt"
    }
    $version = $Matches[1]
    if (!$AppDir) { $AppDir = "dist/Daymark-$version" }
    $payload = (Resolve-Path -LiteralPath $AppDir).Path
    $exe = Get-Item -LiteralPath (Join-Path $payload "Daymark.exe")
    if ($exe.VersionInfo.FileVersion -ne $version -or $exe.VersionInfo.ProductName -ne "Daymark") {
        throw "Expected Daymark $version in $payload. Run scripts/package-windows.ps1 first."
    }
    if (!$IfwRoot) {
        $IfwRoot = $env:QT_IFW_ROOT
        if (!$IfwRoot) {
            $tool = Get-Command binarycreator.exe -ErrorAction SilentlyContinue
            if ($tool) { $IfwRoot = Split-Path -Parent (Split-Path -Parent $tool.Source) }
        }
        if (!$IfwRoot) {
            $dir = Get-ChildItem -Directory -Path "D:\Qt\Tools\QtInstallerFramework","C:\Qt\Tools\QtInstallerFramework" -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -match '^\d+\.\d+(\.\d+)?$' -and (Test-Path -LiteralPath (Join-Path $_.FullName "bin\binarycreator.exe")) } |
                Sort-Object { [version] $_.Name } -Descending | Select-Object -First 1
            $IfwRoot = $dir.FullName
        }
    }
    if (!$IfwRoot) { throw "Supply -IfwRoot pointing to the Qt Installer Framework installation." }
    $ifw = (Resolve-Path -LiteralPath $IfwRoot).Path
    if (!$Arch) { $Arch = Get-DaymarkBinaryArchitecture $exe.FullName }
    foreach ($file in @($exe.FullName, "$payload/DaymarkMcp.exe", "$payload/Qt6Core.dll", "$ifw/bin/installerbase.exe")) {
        if ((Get-DaymarkBinaryArchitecture $file) -ne $Arch) { throw "Expected $Arch for $file" }
    }
    $output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDir)
    cmake "-DAPP_DIR=$payload" "-DVERSION=$version" "-DIFW_ROOT=$ifw" "-DOUTPUT_DIR=$output" `
        "-DWORK_DIR=$root/build/ifw" "-DARCH=$Arch" -P "$root/packaging/ifw/create.cmake"
    if ($LASTEXITCODE) { throw "Qt Installer Framework packaging failed" }
    $setup = Join-Path $output "Daymark-$version-Windows-$Arch-Setup.exe"
    if ((Get-DaymarkBinaryArchitecture $setup) -ne $Arch) { throw "Wrong installer architecture: $setup" }
    Get-Item -LiteralPath $setup | Select-Object FullName,Length
} finally {
    Pop-Location
}
