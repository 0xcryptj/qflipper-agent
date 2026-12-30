# Live preview: builds, opens the app, then keeps it current while you edit.
#   *.qml          reloads inside the running app (chat and USB connection survive)
#   C++, .pro/.qrc rebuilds and restarts the app
# Close the app window to end the preview.
param([switch]$NoBuild)

$root = $PSScriptRoot
$qt = if ($env:QT_DIR) { $env:QT_DIR } else { "$env:USERPROFILE\Tools\Qt\6.4.2\msvc2019_64" }
$env:PATH = "$qt\bin;$env:PATH"
$sources = 'application', 'backend', 'dfu', 'plugins', '3rdparty' | ForEach-Object { "$root\$_" }

function Get-SourceStamp {
    (Get-ChildItem $sources -Recurse -File -Include *.cpp, *.c, *.h, *.pro, *.pri, *.qrc |
        Measure-Object LastWriteTimeUtc -Maximum).Maximum
}

function Invoke-Build {
    Write-Host 'Building...'
    # Copies that AI apps started also lock the executable
    Get-Process qFlipperAgent -ErrorAction SilentlyContinue | Where-Object Path -eq "$root\build-dev\qFlipperAgent.exe" | Stop-Process -Force
    & "$root\dev-build.bat" *> "$root\build-dev.log"
    if ($LASTEXITCODE -eq 0) { Write-Host 'Build OK'; return $true }
    Select-String -Path "$root\build-dev.log" -Pattern '\berror\b' | Select-Object -First 15 | ForEach-Object { Write-Host $_.Line -ForegroundColor Red }
    Write-Host 'Build failed (full output in build-dev.log). Waiting for the next change.' -ForegroundColor Red
    return $false
}

$stamp = Get-SourceStamp
$ok = $NoBuild -or (Invoke-Build)

while ($true) {
    $app = if ($ok) { Start-Process "$root\build-dev\qFlipperAgent.exe" -ArgumentList '--ui-dir', "`"$root\application`"" -PassThru }
    if ($app) { Write-Host "Preview running (PID $($app.Id))" }

    while ((Get-SourceStamp) -eq $stamp) {
        if ($app -and $app.HasExited) { Write-Host 'Preview closed'; exit }
        Start-Sleep -Seconds 1
    }

    Start-Sleep -Milliseconds 500 # Let the editor finish saving
    $stamp = Get-SourceStamp
    # The linker cannot replace a running executable
    if ($app -and -not $app.HasExited) { [void]$app.CloseMainWindow(); if (-not $app.WaitForExit(5000)) { $app.Kill(); $app.WaitForExit() } }
    $ok = Invoke-Build
}
