$ErrorActionPreference='Stop'
if (Get-Process AutoPrintEngine -ErrorAction SilentlyContinue) { throw 'Close Thunderbird first' }
$key='HKCU:\Software\Mozilla\NativeMessagingHosts\ru.labft.autoprint'
if(Test-Path $key){Remove-Item $key}
$root=Join-Path $env:LOCALAPPDATA 'LabFT\AutoPrint'
foreach($name in @('app','ru.labft.autoprint.json')) { $path=Join-Path $root $name; if(Test-Path $path){Remove-Item -LiteralPath $path -Recurse -Force} }
Write-Host 'Queue and documents retained. Remove extension manually.'
