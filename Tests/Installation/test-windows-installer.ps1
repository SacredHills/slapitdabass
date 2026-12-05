param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference = 'Stop'
$preset = Join-Path $env:APPDATA 'SacredHills\SlapItDaBass\Presets\keep-me.sidbpreset'
New-Item -ItemType Directory -Force -Path (Split-Path $preset) | Out-Null
Set-Content $preset '<SIDBPreset name="keep"/>'

$vst3 = Join-Path $env:CommonProgramFiles 'VST3\Slap It Da Bass.vst3\Contents\x86_64-win\Slap It Da Bass.vst3'
$app = Join-Path $env:ProgramFiles 'SacredHills\Slap It Da Bass\Slap It Da Bass.exe'
# install twice: the second run exercises the upgrade path
foreach ($i in 1..2) {
    $p = Start-Process $Installer -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait -PassThru
    if ($p.ExitCode -ne 0) { throw "install failed: $($p.ExitCode)" }
    if (-not (Test-Path $vst3)) { throw "VST3 missing: $vst3" }
    if (-not (Test-Path $app)) { throw "standalone missing: $app" }
}
$uninstall = Join-Path $env:ProgramFiles 'SacredHills\Slap It Da Bass\unins000.exe'
$p = Start-Process $uninstall -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait -PassThru
Start-Sleep -Seconds 5
if (Test-Path $vst3) { throw 'VST3 left behind' }
if (Test-Path $app) { throw 'standalone left behind' }
if (-not (Test-Path $preset)) { throw 'user preset was deleted' }
Write-Host 'Windows installer test passed'
