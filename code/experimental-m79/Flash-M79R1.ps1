param([string]$Port='COM3',[switch]$TestBoard)
$ErrorActionPreference='Stop'
if (-not $TestBoard) { throw 'Explicitly confirm the dedicated bench board with -TestBoard. Never use an operational clock.' }
$dir=Join-Path $PSScriptRoot 'prepared-M79-R1'
if (-not (Test-Path -LiteralPath (Join-Path $dir 'm79-gate.txt'))) { throw 'Missing linked M79 gate; run Export first.' }
$manifest=Get-Content -LiteralPath (Join-Path $dir 'manifest.json') -Raw | ConvertFrom-Json
$bin=Join-Path $dir 'M79-WPA-R1.bin'; $elf=Join-Path $dir 'M79-WPA-R1.elf'
if ($manifest.version -ne 'M79-WPA-R1' -or $manifest.stock_roundtrip -ne 'EXACT' -or $manifest.patch_bytes -ne '68118221118000909c66720c0137671192105f909ac0009911e619058696ff000000a2505f') { throw 'Unexpected patch manifest.' }
if ((Get-FileHash -LiteralPath $bin).Hash -ne $manifest.bin_sha256 -or (Get-FileHash -LiteralPath $elf).Hash -ne $manifest.elf_sha256) { throw 'Prepared artifact hash mismatch; no flash.' }
$bytes=[IO.File]::ReadAllBytes($bin)
$off=[Convert]::ToInt32($manifest.bin_offset.Substring(2),16)
if ($off -lt 4096 -or $off+37 -gt $bytes.Length -or (($bytes[$off..($off+36)] | ForEach-Object {$_.ToString('x2')}) -join '') -ne $manifest.patch_bytes) { throw 'Prepared BIN patch-byte verification failed.' }
if ([System.IO.Ports.SerialPort]::GetPortNames() -notcontains $Port) { throw "Missing $Port." }
$core=Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp8266\hardware\esp8266\3.1.2'
$python=Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp8266\tools\python3\3.7.2-post1\python3.exe'
$receipt=Join-Path $dir 'flash-verified.json'
if(Test-Path -LiteralPath $receipt){Remove-Item -LiteralPath $receipt -Force}
$tools=Join-Path $core 'tools'
$entry="import sys,os; p=sys.argv[1]; sys.path.insert(0,os.path.join(p,'pyserial')); sys.path.insert(0,os.path.join(p,'esptool')); import esptool; esptool.main(sys.argv[2:])"
Write-Host "Flashing only the verified experimental BIN at 0x0 on $Port; no erase_flash."
& $python -I -c $entry $tools --chip esp8266 --port $Port --baud 115200 --before default_reset --after hard_reset write_flash --flash_size detect 0x0 $bin
if ($LASTEXITCODE -ne 0) { throw 'Upload failed; do not test.' }
$start=$off - ($off % 4096); $length=4096
if ($off+37 -gt $start+4096){$length=8192}
if ($start+$length -gt $bytes.Length){throw 'Patch sector outside image.'}
$readback=Join-Path $dir 'flash-readback.bin'
if(Test-Path -LiteralPath $readback){Remove-Item -LiteralPath $readback -Force}
& $python -I -c $entry $tools --chip esp8266 --port $Port --baud 115200 --before default_reset --after hard_reset read_flash ('0x{0:x}' -f $start) ('0x{0:x}' -f $length) $readback
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $readback)){throw 'Physical readback failed; do not test.'}
$f=[IO.File]::ReadAllBytes($readback)
if ($f.Length -ne $length){throw 'Readback length mismatch; do not test.'}
$diff=0; for($i=0;$i -lt $length;$i++){if($f[$i] -ne $bytes[$start+$i]){$diff++}}
if($diff -ne 0){throw "Physical flash differs in $diff bytes; do not test."}
[ordered]@{version='M79-WPA-R1';port=$Port;bin_sha256=$manifest.bin_sha256;readback_sha256=(Get-FileHash -LiteralPath $readback).Hash;offset=('0x{0:x}' -f $start);length=$length;different_bytes=0;verified_utc=[DateTime]::UtcNow.ToString('o')} | ConvertTo-Json | Set-Content -LiteralPath $receipt -Encoding UTF8
Write-Host "M79 R1 FLASH MATCH: $length bytes, 0 differences. Check M73R2GATE, M72GATE, M76GATE, M76READY, M77READY, M78GATE, M78READY, M79GATE and M79READY."
