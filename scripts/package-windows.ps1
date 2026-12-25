[CmdletBinding()]
param(
    [string] $QtRoot = "D:\Qt\6.12.0\mingw_64",
    [string] $CompilerRoot = "D:\Qt\Tools\mingw1310_64",
    [string] $BuildDir = "build-windows",
    [int] $Jobs = 8,
    [switch] $WithInstaller,
    [string] $IfwRoot = $env:QT_IFW_ROOT,
    [ValidateSet("x64", "arm64")] [string] $MsvcArch,
    [string] $OutputDir = "dist"
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/windows-architecture.ps1"
$root = Split-Path -Parent $PSScriptRoot
$oldPath = $env:Path
Push-Location -LiteralPath $root
try {
    if ($MsvcArch) {
        if ($env:VSCMD_ARG_TGT_ARCH -ne $MsvcArch) { throw "Load the MSVC developer shell for $MsvcArch first" }
        $CompilerRoot = Split-Path -Parent (Get-Command cl.exe -ErrorAction Stop).Source
    }
    $env:Path = "$QtRoot\bin;$CompilerRoot\bin;$oldPath"
    $deploy = Join-Path $QtRoot "bin\windeployqt.exe"
    if (!(Test-Path -LiteralPath $deploy)) { throw "Qt installation not found at $QtRoot" }

    cmake -S . -B $BuildDir -G Ninja "-DCMAKE_PREFIX_PATH=$QtRoot" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DDAYMARK_UI_TESTS=OFF
    if ($LASTEXITCODE) { throw "CMake configuration failed" }
    cmake --build $BuildDir --target Daymark --parallel $Jobs
    if ($LASTEXITCODE) { throw "Release build failed" }

    $version = (Get-Item -LiteralPath (Join-Path $BuildDir "Daymark.exe")).VersionInfo.FileVersion
    if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "Invalid executable version" }
    # Always assemble a fresh payload. Never pack local files from a previous deployment.
    $bundle = "Daymark-$version"
    $arch = if ($MsvcArch) { $MsvcArch } else { "x64" }
    $archive = "$bundle-Windows-$arch.zip"
    $staging = Join-Path (Resolve-Path -LiteralPath $BuildDir).Path "deploy-$([guid]::NewGuid().ToString('N'))"
    $appDir = Join-Path $staging $bundle
    $program = Join-Path $appDir "Daymark.exe"
    New-Item -ItemType Directory -Force -Path $appDir | Out-Null
    Copy-Item -LiteralPath (Join-Path $BuildDir "Daymark.exe") -Destination $program -Force
    Copy-Item -LiteralPath (Join-Path $BuildDir "DaymarkMcp.exe") -Destination $appDir
    $runtimeFlag = if ($MsvcArch) { "--no-compiler-runtime" } else { "--compiler-runtime" }
    & $deploy --release $runtimeFlag --no-opengl-sw --no-translations --qmldir qml --skip-plugin-types qmltooling,platforminputcontexts --exclude-plugins qsqlodbc,qsqlibase,qsqlmimer,qsqloci,qsqlpsql --include-plugins qsqlite,qsvg,qsvgicon,qoffscreen $program
    if ($LASTEXITCODE) { throw "Qt deployment failed" }
    if ($MsvcArch) {
        # Deploy the matching app-local CRT, not an interactive redistributable installer.
        $crt = Get-Item -Path "$env:VCToolsRedistDir\$arch\Microsoft.VC*.CRT" -ErrorAction Stop
        Copy-Item -Path "$($crt.FullName)\*.dll" -Destination $appDir
        foreach ($file in @("Daymark.exe", "DaymarkMcp.exe", "Qt6Core.dll", "vcruntime140.dll", "msvcp140.dll")) {
            if ((Get-DaymarkBinaryArchitecture (Join-Path $appDir $file)) -ne $arch) {
                throw "Expected $arch for $file"
            }
        }
    }

    $licenseDir = Join-Path $appDir "licenses"
    $translations = Join-Path $appDir "translations"
    New-Item -ItemType Directory -Path $licenseDir,$translations -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $QtRoot "translations\qtbase_zh_CN.qm") -Destination $translations
    $license = Join-Path $QtRoot "..\..\Licenses\LICENSE"
    if (Test-Path -LiteralPath $license) { Copy-Item -LiteralPath $license -Destination (Join-Path $licenseDir "Qt-LICENSE.txt") }
    $gccLicenses = Join-Path $CompilerRoot "licenses\gcc"
    if (Test-Path -LiteralPath $gccLicenses) { Copy-Item -Path "$gccLicenses\COPYING*" -Destination $licenseDir }
    Copy-Item -LiteralPath "QUICKSTART.md","docs/MCP.md","docs/API.md","docs/API.en.md","docs/openapi.json","packaging/ifw/CHANGELOG" -Destination $appDir
    @("[Paths]", "Prefix=.", "Plugins=.", "QmlImports=qml", "Translations=translations") | Set-Content -LiteralPath "$appDir\qt.conf" -Encoding ascii
    foreach ($runtime in @("Qt6Quick.dll", "sqldrivers\qsqlite.dll", "platforms\qwindows.dll", "qml\QtQuick\Controls\Basic\qmldir")) {
        if (!(Test-Path -LiteralPath (Join-Path $appDir $runtime))) { throw "Missing $runtime" }
    }

    # Run the packaged application with only Windows and the package on the search path.
    $saved = @{}
    $verifyEnv = @{
        Path = "$env:WINDIR\System32;$env:WINDIR"
        QT_FORCE_STDERR_LOGGING = "1"
        QT_QPA_PLATFORM = "offscreen"
        QT_QPA_FONTDIR = "$env:WINDIR\Fonts"
        QT_QUICK_BACKEND = "software"
        QT_PLUGIN_PATH = ""
        QML2_IMPORT_PATH = ""
        QML_IMPORT_PATH = ""
    }
    try {
        foreach ($key in $verifyEnv.Keys) {
            $saved[$key] = [Environment]::GetEnvironmentVariable($key)
            [Environment]::SetEnvironmentVariable($key, $verifyEnv[$key])
        }
        $log = Join-Path $BuildDir "install-check.log"
        $result = Start-Process -FilePath $program -ArgumentList "--check-install" -WorkingDirectory $appDir -WindowStyle Hidden -Wait -PassThru -RedirectStandardError $log
        Get-Content -LiteralPath $log
        if ($result.ExitCode -ne 0) { throw "Package failed its startup check, exit code $($result.ExitCode)" }
        $init = '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"package-check","version":"1"}}}'
        $reply = $init | & "$appDir\DaymarkMcp.exe" | ConvertFrom-Json
        if ($LASTEXITCODE -or $reply.result.serverInfo.version -ne $version) { throw "MCP startup check failed" }
    } finally {
        foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key,$saved[$key]) }
    }

    $zip = Join-Path $staging $archive
    tar.exe -a -c -f $zip -C $staging $bundle
    if ($LASTEXITCODE) { throw "Packaging failed" }
    $dist = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDir)
    New-Item -ItemType Directory -Path $dist -Force | Out-Null
    $final = Join-Path $dist $bundle
    if (Test-Path -LiteralPath $final) {
        if ((Get-Process -Name Daymark,DaymarkMcp -ErrorAction SilentlyContinue | Where-Object { $_.Path -and (Split-Path -Parent $_.Path) -eq $final })) {
            throw "This version is running. The checked build remains in $staging."
        }
        $existing = Get-Item -LiteralPath $final -Force
        if (!$existing.PSIsContainer -or $existing.Parent.FullName -ne $dist -or $existing.LinkType) {
            throw "Unexpected destination: $final"
        }
        Move-Item -LiteralPath $existing.FullName -Destination (Join-Path $staging "previous")
    }
    Move-Item -LiteralPath $appDir -Destination $final
    Move-Item -LiteralPath $zip -Destination (Join-Path $dist $archive) -Force
    Get-Item -LiteralPath (Join-Path $final "Daymark.exe"),(Join-Path $dist $archive) | Select-Object FullName,Length
    if ($WithInstaller) {
        & "$PSScriptRoot/package-ifw.ps1" -AppDir $final -IfwRoot $IfwRoot -OutputDir $dist -Arch $arch
    }
} finally {
    Pop-Location
    $env:Path = $oldPath
}
