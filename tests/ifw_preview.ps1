# Run the Windows IFW wizard up to confirmation. No real installation is required.
[CmdletBinding()]
param([string]$Setup)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $root
try {
    $project = Get-Content -LiteralPath CMakeLists.txt -Raw -Encoding UTF8
    if ($project -notmatch 'project\(Daymark VERSION (\d+\.\d+\.\d+)') { throw 'Missing version' }
    $version = $Matches[1]
    if (!$Setup) { $Setup = "dist/Daymark-$version-Windows-x64-Setup.exe" }
    $setupFile = (Resolve-Path -LiteralPath $Setup).Path
    $work = (New-Item -ItemType Directory -Path "build/ifw-preview-$([guid]::NewGuid().ToString('N'))").FullName
    $target = ($work.Replace('\','/') + '/Preview & Test/DaymarkApp').Replace("'","\'")
    $controller = "var dmPackageVersion='$version', previewRoot='$target';`n"
    foreach ($src in 'packaging/ifw/upgrade.qs','packaging/ifw/controlscript.qs','tests/ifw_preview.qs') {
        $controller += (Get-Content -LiteralPath $src -Raw -Encoding UTF8) + "`n"
    }
    foreach ($scenario in 'fresh','upgrade','repair') {
        $path = Join-Path $work "$scenario.qs"
        [IO.File]::WriteAllText($path, "var scenario='$scenario';`n" + $controller, [Text.UTF8Encoding]::new($false))
        $p = Start-Process -FilePath $setupFile -WorkingDirectory $work -WindowStyle Hidden -PassThru `
            -ArgumentList @('--verbose','--script',('"'+$path+'"')) `
            -RedirectStandardOutput "$work/$scenario.log" -RedirectStandardError "$work/$scenario.err"
        if (!$p.WaitForExit(30000)) { $p.Kill(); throw "Wizard timeout: $work/$scenario.log" }
        $log = Get-Content -Raw -LiteralPath "$work/$scenario.log"
        if ($p.ExitCode -ne 3 -or $log -notmatch "PREVIEW PASSED $scenario" -or
            $log -match 'PREVIEW FAILED|Could not create pixmap|Could not parse application stylesheet|\[Daymark\] Committed') {
            throw "Wizard preview failed: $work/$scenario.log"
        }
        Write-Output "PASS $scenario"
    }
} finally {
    Pop-Location
}
