param([Parameter(Mandatory=$true)][string]$EnginePath)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath $EnginePath).Path
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Engine not found' }
$dir=Join-Path $env:LOCALAPPDATA 'LabFT\AutoPrint'
New-Item -ItemType Directory -Force $dir | Out-Null
$manifest=Join-Path $dir 'ru.labft.autoprint.json'
@{name='ru.labft.autoprint';description='AutoPrint native host';path=$exe;type='stdio';allowed_extensions=@('autoprint@labft.ru')} | ConvertTo-Json | ForEach-Object { [IO.File]::WriteAllText($manifest, $_, (New-Object System.Text.UTF8Encoding($false))) }
$key='HKCU:\Software\Mozilla\NativeMessagingHosts\ru.labft.autoprint'
New-Item -Force $key | Out-Null
Set-Item -Path $key -Value $manifest
