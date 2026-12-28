$ErrorActionPreference='Stop'
$installed=Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp8266\hardware\esp8266\3.1.2\platform.local.txt'
if (-not (Test-Path -LiteralPath $installed)) { Write-Host 'Clean baseline already restored.'; exit 0 }
if ((Get-FileHash -LiteralPath $installed).Hash -ne 'EDCF0CF2CA7EF6F0376E7DE63823BD0B4446D443E09123EB870AE194C53AE585') { throw 'Unknown installed flags. No changes.' }
Remove-Item -LiteralPath $installed
if (Test-Path -LiteralPath $installed) { throw 'Could not restore clean baseline.' }
Write-Host 'M62 flags removed. Restart Arduino IDE. Clean SDKCompare restored.'
