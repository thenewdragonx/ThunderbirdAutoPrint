$ErrorActionPreference='Stop'
$dest=Join-Path $env:LOCALAPPDATA 'LabFT\AutoPrint\app'
if (Get-Process AutoPrintEngine -ErrorAction SilentlyContinue) { throw 'Close Thunderbird before installing' }
New-Item -ItemType Directory -Force $dest | Out-Null
Copy-Item -Path "$PSScriptRoot\bin\*" -Destination $dest -Recurse -Force
& "$PSScriptRoot\register-windows.ps1" -EnginePath (Join-Path $dest 'AutoPrintEngine.exe')
Write-Host 'Install the XPI manually in Thunderbird Add-ons Manager.'
