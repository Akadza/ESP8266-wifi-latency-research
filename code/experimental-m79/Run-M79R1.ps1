param([string]$Port='COM3',[string]$Adapter='REPLACE_WITH_WIFI_ADAPTER_NAME',[ValidateSet(1200,10000)][int]$Count=10000,[string]$ApBssid='02:11:22:33:44:66')
$ErrorActionPreference='Stop'
$prepared=Join-Path $PSScriptRoot 'prepared-M79-R1'
$receipt=Join-Path $prepared 'flash-verified.json'
if(-not (Test-Path -LiteralPath $receipt)){throw 'Missing physical flash verification; run Flash-M79R1.ps1 first.'}
$v=Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json
if($v.readback_sha256 -ne (Get-FileHash -LiteralPath (Join-Path $prepared 'flash-readback.bin')).Hash){throw 'Readback file hash mismatch.'}
if($v.version -ne 'M79-WPA-R1' -or $v.port -ne $Port -or $v.different_bytes -ne 0 -or $v.bin_sha256 -ne (Get-FileHash -LiteralPath (Join-Path $prepared 'M79-WPA-R1.bin')).Hash){throw 'Flash receipt mismatch; no HTTP load.'}

$captureSeconds=if($Count -eq 1200){720}else{3300}
$prefix=Join-Path $env:USERPROFILE ('Desktop\M79-WPA-R1-WAIT210-A'+$Count)
$serial="$prefix-serial.txt"; $http="$prefix-http.txt"; $pcap="$prefix-windows.pcapng"; $zip="$prefix-results.zip"
foreach($f in @($serial,$http,$pcap,$zip)){if(Test-Path -LiteralPath $f){throw "Existing output: $f. Move it before a repeat."}}
$a=Get-NetAdapter -Name $Adapter -ErrorAction Stop
if(($a.MacAddress -replace '[:-]','') -ne ('00:11:22:33:44:55' -replace '[:-]','')){throw "Unexpected STA MAC: $($a.MacAddress). Use the adapter selected during local configuration."}
if([IO.Ports.SerialPort]::GetPortNames() -notcontains $Port){throw "Missing $Port"}
$dump=Join-Path $env:ProgramFiles 'Wireshark\dumpcap.exe'
if(-not (Test-Path -LiteralPath $dump)){throw "Missing $dump. Install Wireshark with Npcap and retry."}
$npf='\Device\NPF_'+([Guid]$a.InterfaceGuid).ToString('B')
$interfaces=(& $dump -D 2>&1 | Out-String)
if($interfaces -notmatch [regex]::Escape($npf)){throw "Wireshark interface not found: $npf"}
$filter='host 192.168.4.1 or arp or igmp or icmp6 or (udp and (port 67 or port 68 or multicast or broadcast))'
if($ApBssid -notmatch '^(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$' -or $ApBssid -eq '02:11:22:33:44:66'){throw 'Supply the actual AP BSSID from the new firmware boot log with -ApBssid.'}
function Test-LabAssociation {
    $wlan=(& netsh wlan show interfaces | Out-String)
    return ((Get-NetAdapter -Name $Adapter).Status -eq 'Up' -and $wlan -match [regex]::Escape('ESP8266-RESEARCH-PRIVATE') -and $wlan -match [regex]::Escape($ApBssid))
}
$timer=[Diagnostics.Stopwatch]::StartNew()
$cap=$null; $job=$null; $completed=0; $valid=$false
try {
    $cap=Start-Process -FilePath $dump -ArgumentList @('-i',('"{0}"' -f $npf),'-B','32','-a',("duration:$captureSeconds"),'-w',('"{0}"' -f $pcap),'-f',('"{0}"' -f $filter)) -NoNewWindow -PassThru
    $job=Start-Job -ScriptBlock {
        param($name,$file,$duration)
        $ErrorActionPreference='Stop'
        $p=[IO.Ports.SerialPort]::new($name,115200)
        $p.DtrEnable=$false; $p.RtsEnable=$false; $p.ReadTimeout=500
        $w=[IO.StreamWriter]::new($file,$false,[Text.UTF8Encoding]::new($false));$w.AutoFlush=$true
        try {
            $p.Open()
            $w.WriteLine("[HOST] SERIAL_OPEN $([DateTimeOffset]::Now.ToString('o'))")
            $clock=[Diagnostics.Stopwatch]::StartNew()
            while($clock.Elapsed.TotalSeconds -lt $duration) {
                try { $w.WriteLine($p.ReadLine().TrimEnd([char]13)) } catch [TimeoutException] {}
            }
        } finally {$p.Dispose();$w.Dispose()}
    } -ArgumentList $Port,$serial,($captureSeconds-5)
    while($timer.Elapsed.TotalSeconds -lt 12) {
        if((Test-Path -LiteralPath $serial) -and (Select-String -LiteralPath $serial -SimpleMatch '[HOST] SERIAL_OPEN' -Quiet)){break}
        if($job.State -in @('Failed','Completed','Stopped')){throw 'Serial job failed.'}
        Start-Sleep -Milliseconds 250
    }
    if(-not (Test-Path -LiteralPath $serial) -or -not (Select-String -LiteralPath $serial -SimpleMatch '[HOST] SERIAL_OPEN' -Quiet)){throw 'Serial not ready.'}
    if($cap.HasExited){throw "dumpcap failed: $($cap.ExitCode)"}
    $serialBeforeReset=(Get-Item -LiteralPath $serial).Length
    Write-Host 'RESET ESP once NOW; reconnect to ESP8266-RESEARCH-PRIVATE. Keep normal scanning ON. Press ENTER only after connection is UP.'
    [void](Read-Host 'Confirm reset and connected Wi-Fi')
    if($timer.Elapsed.TotalSeconds -gt 75){throw 'Reset/association confirmation took >75s. Restart with fresh output names.'}
    if(-not (Test-LabAssociation)){throw 'Expected isolated AP not connected; no HTTP load.'}
    & {
        "ASSOCIATION_CONFIRMED $([DateTimeOffset]::Now.ToString('o'))"
        "WAIT_START $([DateTimeOffset]::Now.ToString('o'))"
        $waitEnd=$timer.Elapsed.TotalSeconds+210
        while($timer.Elapsed.TotalSeconds -lt $waitEnd) {
            if($cap.HasExited -or $job.State -in @('Failed','Completed','Stopped')){throw 'Capture stopped before HTTP.'}
            Start-Sleep -Milliseconds 250
        }
        $stream=[IO.File]::Open($serial,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
        try{$raw=New-Object byte[] ([int]$stream.Length);$read=0;while($read -lt $raw.Length){$nread=$stream.Read($raw,$read,$raw.Length-$read);if($nread -le 0){throw 'Short serial snapshot.'};$read+=$nread}}finally{$stream.Dispose()}
        if($raw.Length -le $serialBeforeReset){throw 'No serial after manual reset.'}
        $new=[Text.Encoding]::UTF8.GetString($raw,[int]$serialBeforeReset,$raw.Length-[int]$serialBeforeReset)
        $boots=[regex]::Matches($new,'M79Wpa-SoftAP v1')
        if($boots.Count -ne 1){throw "Expected exactly one new M79 boot; found $($boots.Count)."}
        $boot=$new.Substring($boots[0].Index)
        foreach($marker in @('[M73R2GATE] ok=1 comparator=cyclic16 sdk305=1','[M76GATE] ok=1','[M76READY] v=1','[M77READY] v=1','[M78GATE] ok=1 ccount=80','[M78READY] v=1','[M79GATE] ok=1 journal=64 ccount=80 cca_nav=unknown','[M79READY] v=1','[M75READY] v=2','[M67READY] v=1')){if(-not $boot.Contains($marker)){throw "Missing runtime marker $marker. No HTTP load."}}
        if($boot -notmatch '\[M72GATE\].*ok=1'){throw 'Missing M72 callback gate.'}
        if($boot -match 'M73R2GATE\] fail=|M72FAIL|stop test'){throw 'Firmware gate or callback failure. No HTTP load.'}
        if((Get-NetAdapter -Name $Adapter).Status -ne 'Up'){throw 'Test adapter is not Up.'}
        if(-not (Test-LabAssociation)){throw 'Expected isolated test AP not connected; no HTTP load.'}
        $routes=@(Get-NetIPAddress -InterfaceIndex $a.ifIndex -AddressFamily IPv4 -ErrorAction Stop | Where-Object { $_.IPAddress -like '192.168.4.*' -and $_.IPAddress -ne '192.168.4.1' })
        if($routes.Count -eq 0){throw 'Expected a DHCP/static client IPv4 address in 192.168.4.0/24 on the selected adapter.'}
        "HTTP_START $([DateTimeOffset]::Now.ToString('o'))"
        for($n=1;$n -le $Count;$n++){
            if($timer.Elapsed.TotalSeconds -ge ($captureSeconds-30)){Write-Host 'Hard deadline reached; no further requests.';break}
            if($cap.HasExited -or $job.State -in @('Failed','Completed','Stopped')){throw 'Capture stopped mid-test.'}
            $line=curl.exe --noproxy '*' -s -o NUL --connect-timeout 5 --max-time 10 -w "$n %{http_code} %{time_connect} %{time_starttransfer} %{time_total}`n" http://192.168.4.1/
            Write-Output $line
            $script:completed=$n
            Start-Sleep -Milliseconds 200
        }
        "HTTP_END $([DateTimeOffset]::Now.ToString('o'))"
        "COMPLETED $script:completed"
    } | Tee-Object -FilePath $http
    $valid=$true
    Write-Host "HTTP ended ($completed requests); waiting for capture auto-stop ($captureSeconds sec)."
    while(-not $cap.HasExited -and $timer.Elapsed.TotalSeconds -lt ($captureSeconds+10)){Start-Sleep -Milliseconds 250}
    if(-not $cap.HasExited){throw 'Capture did not auto-stop.'}
    if($cap.ExitCode -ne 0){throw "dumpcap exit $($cap.ExitCode)"}
    if($job.State -eq 'Failed'){throw 'Serial capture failed.'}
} finally {
    if($job){if($job.State -eq 'Running'){Stop-Job -Job $job};Receive-Job -Job $job -ErrorAction SilentlyContinue;Remove-Job -Job $job -Force}
    if($cap -and -not $cap.HasExited){Stop-Process -Id $cap.Id -ErrorAction SilentlyContinue;Write-Warning 'Capture interrupted; PCAP may be partial.'}
    $files=@(@($serial,$http,$pcap,$receipt) | Where-Object {Test-Path -LiteralPath $_})
    if($files.Count){Compress-Archive -LiteralPath $files -DestinationPath $zip}
}
if($valid){Write-Host "Results: $zip";if($completed -ne $Count){Write-Warning "Only $completed of $Count completed; do not silently repeat."}}
