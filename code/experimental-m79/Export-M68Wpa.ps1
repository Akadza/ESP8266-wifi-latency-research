param([string]$BuildDir='')
$ErrorActionPreference='Stop'
$core=Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp8266\hardware\esp8266\3.1.2'
$installed=Join-Path $core 'platform.local.txt'
if ((Get-FileHash -LiteralPath $installed).Hash -ne 'EDCF0CF2CA7EF6F0376E7DE63823BD0B4446D443E09123EB870AE194C53AE585') { throw 'Unexpected diagnostic flags.' }
$lib=Join-Path $core 'tools\sdk\lib\NONOSDK305'
$expectedLib=@{
'libpp.a'='9B4865045BCC78116E7E8F042E1993B9376DD9659290D17C0ACE468B50A3D36D'
'libnet80211.a'='7725959A1570633CD91CE034144DA44C783011EC1353AEA0C509D2A6E813F94F'
'libphy.a'='93853FA02CBD4C1ED18BC38562CD1489E7024CEAC0A9C5082FA3732F5A67F99A'
'libmain.a'='1CFB74101CB268FEC5FFBE4919A7C56A07D6D5FB51C94EE9080AB659ADAA1592'
}
foreach ($n in $expectedLib.Keys) { if ((Get-FileHash -LiteralPath (Join-Path $lib $n)).Hash -ne $expectedLib[$n]) { throw "SDK305 library mismatch: $n. Do not Upload." } }
$root=Join-Path $env:LOCALAPPDATA 'arduino\sketches'
$t=Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp8266\tools\xtensa-lx106-elf-gcc\3.1.0-gcc10.3-e5f9fec\bin'
function Test-Build([string]$p) {
    $cpp=Join-Path $p 'sketch\M68Wpa.ino.cpp'
    foreach ($n in @('M68Wpa.ino.elf','M68Wpa.ino.bin','M68Wpa.ino.map','sketch\M68Wpa.ino.cpp')) { if (-not (Test-Path -LiteralPath (Join-Path $p $n) -PathType Leaf)) { return $false } }
    return [bool]((Select-String -LiteralPath $cpp -SimpleMatch 'M79Wpa-SoftAP v1' -Quiet) -and (Select-String -LiteralPath $cpp -SimpleMatch '305-m79-r1-wpa2' -Quiet))
}
if ($BuildDir) { if (-not (Test-Build $BuildDir)) { throw 'BuildDir is not a complete M79 build.' }; $b=$BuildDir }
else {
    $hits=@(Get-ChildItem -LiteralPath $root -Directory | Where-Object { Test-Build $_.FullName })
    if ($hits.Count -ne 1) { throw "Expected exactly one complete M79 build, found $($hits.Count). Send verbose Verify log or specify -BuildDir." }
    $b=$hits[0].FullName
}
$e=Join-Path $b 'M68Wpa.ino.elf'
$o=Get-Content -LiteralPath (Join-Path $b 'build.options.json') -Raw | ConvertFrom-Json
if ($o.fqbn -notmatch '(?:[:,])eesz=4M(?:,|$)' -or $o.fqbn -notmatch '(?:[:,])FlashMode=dio(?:,|$)' -or $o.fqbn -notmatch '(?:[:,])FlashFreq=40(?:,|$)' -or $o.fqbn -notmatch '(?:[:,])xtal=80(?:,|$)' -or $o.fqbn -notmatch '(?:[:,])wipe=none(?:,|$)') { throw 'Incorrect M73 R2 flash/CPU settings.' }
if ($o.fqbn -notmatch '^esp8266:esp8266:generic(?:$|:)' -or $o.fqbn -notmatch '(?:[:,])sdk=nonosdk305(?:,|$)') { throw 'Wrong board or SDK. Do not Upload.' }
if (-not (Select-String -LiteralPath (Join-Path $b 'M68Wpa.ino.map') -SimpleMatch 'NONOSDK305' -Quiet)) { throw 'Wrong SDK map.' }
if (Select-String -LiteralPath (Join-Path $b 'M68Wpa.ino.map') -Pattern 'NONOSDK22x_190703|NONOSDK306' -Quiet) { throw 'Unexpected SDK map.' }

$src=Join-Path $PSScriptRoot 'M68Wpa'
$expectedSource=@{
    'M62Probe.h'='DB7102D45C28BD54626B4D208965B1AB03AF81AA8C59742E43BA0E4536EB9CF3'
    'M63Core.h'='10BE4DEA672367A983687623781ACB4BEACF6320FFE81084C6FA39D839AC57DD'
    'M63Probe.h'='DE17E80C074E5D0395262B1EB2DDE5D0105C138833F60EC6A423D6AFDA21FEA2'
    'M65Core.h'='D49ED18B6C6E34375AB028D1A7D3A38E85CCA7B47B91388CD76AE55098591EE4'
    'M65Probe.h'='E820509B515B4B1451E056668DA1A64BE2F35F12D56AC5FD5E4D2DAE4FCCA6AE'
    'M66Probe.h'='60E05B5639CBF65D885516B208F11ABCDE35DFF4071DD67876D595F2E83B46E4'
    'M66TraceCore.h'='B3F45635D511189C00F81339396DB6C5A755FBD22C9A6F05B89F08871106C08D'
    'M67StateCore.h'='8FF09995ED1C23AB8B371F1AB7DC0CFBB8F97086EFED6A10FAEC3D7A05F9058F'
    'M67StateProbe.h'='DC29471F13277672117F10F56ADC1C833B75506B6A5CAAE1EB736EA7CC6032FC'
    'M68Probe.h'='37FF648AD703EE479BFC21C844BD34C8014717BB3C642131ABA197ABEF9AF418'
    'M68Wpa.ino'='D9DD6EBB69D943E11B65853B1B87F138943C3306AB775494B23448790BA52895'
    'M72Core.h'='B9DEFD6ACF677E37173D981577535031CC233B33674DA71E936C5ACD631A3A36'
    'M72Probe.h'='891E3FDBF645304609E16E02ED748DF12CC6915873E3EDBBFE583AB0D84ABE2B'
    'M73Core.h'='993FC82A2474B02F2AC75D5998EB2C3760D7E4F261A6A48E4710A388A7F6CBE0'
    'M73Probe.h'='FA0EF6BFEFA8BD5C4BC1C106AE7506149F5963C8D82362AF15253E14FFFB68D8'
    'M75Core.h'='1FC7F4B4FA27FA3363AC7FCB85260C828D29F67C4AB6DA65F0A1AD1B3602B018'
    'M75Report.h'='8F044D4C639499AEF41B7F3CDE44CAABE4A249DA556784E6ACA8A935D692CFF2'
    'M76Core.h'='F12BAF42476809BE66A7DB955788CA0635348F180241CCC6BA3178703FE12C8D'
    'M76Probe.h'='AE7E330007ACBF20164FB6EA6911CBA6BBC34226CD9470651C1B90608F6978AE'
    'M77Core.h'='35F6553C2A2F1D726E606DCA182B4790ADFA73877005605329B9277BB1E707F3'
    'M77Probe.h'='783F40F419AC8D84430ECD3E05D74317AFF20BA1B05BEEBC3A3F4C11CDF3C444'
    'M78Core.h'='3E924717629801D30C314821E9D489477D5AD5A4664A4C5248840B235CB3CDE7'
    'M78Probe.h'='A73C58AF766EA4D8FFBE0B3E199E4C57864A67895CD751E929FF011C5FB1AABC'
    'M79Core.h'='FFAB82469F46787D40C376A76FD47CF2D3132A22D31AF261C613A5849A43D7C5'
    'M79Probe.h'='8882A5CA27835E26AE0A130A09A7751F0649F97F460ABE4D995BD1BF72458073'
    'Pool61Core.h'='8801429D8CBC06F45DE92016EB8F32EC258CDDF4429F2F3C7D8E35101314324C'
    'Pool61Probe.h'='E1FBAE620D1E4F423C7C016EB18975F6582567E849DA12507DD15A1929EACD0C'
    'Syn59Probe.h'='0EAC7B0060831D6DCA042C29A046B0B4005D001C8438A3ABB94B2612969BEBA4'
    'Syn59Trace.h'='502C790CA5EE5E40A2E829E4629EA5C211387CBC157F0034C2A585B8CC0585BB'
    'Tx60Core.h'='574E2CFAAB622A746CA393DB56D5DD99BCE1D515287844FDBBAF0654EA6AC323'
    'Tx60Probe.h'='4B5EB16E736615F6732F1F79EC19202BAD5B8945085C6F7793FA41828A808649'
}
foreach ($n in $expectedSource.Keys) { if ((Get-FileHash -LiteralPath (Join-Path $src $n)).Hash -ne $expectedSource[$n]) { throw "Source hash mismatch: $n. No changes." } }
# The source hashes above remain byte-exact. Some Arduino builders copy
# headers with line-ending conversion or an initial source-location directive.
# Accept only complete content equivalence to the trusted source, with these
# narrowly defined transformations. Never modify compiled inputs or ELF/BIN.
$strictUtf8=New-Object System.Text.UTF8Encoding($false,$true)
$headerReport=@()
$badHeaders=@()
foreach ($n in ($expectedSource.Keys | Sort-Object)) {
    if (-not $n.EndsWith('.h')) { continue }
    $original=Join-Path $src $n
    $compiled=Join-Path (Join-Path $b 'sketch') $n
    if (-not (Test-Path -LiteralPath $compiled -PathType Leaf)) {
        $badHeaders += "$n : missing compiled copy"
        continue
    }
    $actual=(Get-FileHash -LiteralPath $compiled).Hash
    if ($actual -eq $expectedSource[$n]) {
        $headerReport += "$n : EXACT $actual"
        continue
    }
    try {
        $bytes=[IO.File]::ReadAllBytes($compiled)
        $copyText=$strictUtf8.GetString($bytes)
        $sourceText=$strictUtf8.GetString([IO.File]::ReadAllBytes($original))
        $transforms=@()
        if ($copyText.StartsWith([string][char]0xFEFF,[StringComparison]::Ordinal)) {
            $copyText=$copyText.Substring(1)
            $transforms += 'UTF8-BOM'
        }
        if ($copyText.Contains("`r`n")) {
            $copyText=$copyText.Replace("`r`n","`n")
            $transforms += 'CRLF'
        }
        # Only a single initial #line 1 directive pointing to this exact
        # trusted source file is allowed; never strip other directives.
        $full=[IO.Path]::GetFullPath($original)
        $pathVariants=@($full,$full.Replace('\','\\'),$full.Replace('\','/'))
        foreach ($p in $pathVariants) {
            $prefix='#line 1 "'+$p+'"'+"`n"
            if ($copyText.StartsWith($prefix,[StringComparison]::Ordinal)) {
                $copyText=$copyText.Substring($prefix.Length)
                $transforms += 'source-line-directive'
                break
            }
        }
        if ([string]::Equals($copyText,$sourceText,[StringComparison]::Ordinal)) {
            $mode=$transforms -join '+'
            if (-not $mode) { throw 'Unexpected byte difference without a recognized transformation.' }
            $headerReport += "$n : EQUIVALENT ($mode) $actual"
        } else {
            $badHeaders += "$n : content differs; compiled SHA256=$actual; bytes=$($bytes.Length)"
        }
    } catch { $badHeaders += "$n : $($_.Exception.Message)" }
}
$headerReport | ForEach-Object { Write-Host $_ }
if ($badHeaders.Count) {
    $badHeaders | ForEach-Object { Write-Warning $_ }
    Write-Host "Compiled headers directory: $(Join-Path $b 'sketch')"
    throw 'Compiled header content mismatch. Send the differing compiled header(s). Do not Upload.'
}
foreach ($f in (Get-ChildItem -LiteralPath $src -File)) { if ($f.LastWriteTimeUtc -gt (Get-Item -LiteralPath $e).LastWriteTimeUtc) { throw 'Source newer than ELF; Verify again.' } }

$d=Join-Path $env:USERPROFILE 'Desktop\M79-WPA-R1-analysis'
$z=Join-Path $env:USERPROFILE 'Desktop\M79-WPA-R1-analysis.zip'
if ((Test-Path -LiteralPath $d) -or (Test-Path -LiteralPath $z)) { throw 'Previous M79 R1 analysis exists. Rename it before exporting; no overwrite.' }
New-Item -ItemType Directory -Path $d | Out-Null
$headerReport | Out-File -LiteralPath (Join-Path $d 'headers-check.txt') -Encoding utf8
function Export-Tool([string]$exe,[string[]]$argsList,[string]$output) {
    Write-Host "EXPORT: $output | $exe $argsList"
    & (Join-Path $t $exe) @argsList | Out-File -LiteralPath (Join-Path $d $output) -Encoding utf8
    if ($LASTEXITCODE -ne 0) { throw "$exe failed: $LASTEXITCODE" }
}
Export-Tool 'xtensa-lx106-elf-nm.exe' @('-n','-S',$e) 'nm.txt'
$nm=[IO.File]::ReadAllText((Join-Path $d 'nm.txt'))
if ($nm -match '(?m)\b__wrap_(?:ppEnqueueRxq|sta_input|ieee80211_deliver_data|wDev_ProcessFiq)\s*$') { throw 'Unexpected RX/raw FIQ hooks.' }
foreach ($sym in @('__wrap_ethernet_input','ethernet_input','eagle_lwip_getif','__wrap_hostap_input','hostap_input','ieee80211_output_pbuf','esf_buf_alloc','ppTxPkt','__wrap_ieee80211_output_pbuf','__wrap_esf_buf_alloc','__wrap_ppTxPkt','__wrap_glue2esp_linkoutput','esf_buf_recycle','__wrap_esf_buf_recycle','esf_buf_setup','__wrap_ethernet_input_LWIP2','__wrap_ip4_input','__wrap_tcp_rexmit_rto','__wrap_tcp_rexmit_rto_commit','tcp_rexmit_rto','tcp_rexmit_rto_commit')) {
    if ($nm -notmatch ('(?m)^[0-9a-fA-F]+(?:\s+[0-9a-fA-F]+)?\s+[Tt]\s+'+[regex]::Escape($sym)+'\s*$')) { throw "Missing linked text symbol: $sym. Do not Upload." }
}
$wraps=@([regex]::Matches($nm,'(?m)\b(__wrap_\w+)\s*$') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
$allowed=@('__wrap_ethernet_input','__wrap_hostap_input','__wrap_ethernet_input_LWIP2','__wrap_ip4_input','__wrap_glue2esp_linkoutput','__wrap_ieee80211_output_pbuf','__wrap_esf_buf_alloc','__wrap_ppTxPkt','__wrap_esf_buf_recycle','__wrap_spi_flash_read','__wrap_system_restart_local','__wrap_tcp_rexmit_rto','__wrap_tcp_rexmit_rto_commit','__wrap_ppFetchTxQFirstAvail','__wrap_lmacTxFrame','__wrap_wDev_EnableTransmit','__wrap_ppEnqueueTxDone','__wrap_lmacProcessTXStartData','__wrap_lmacProcessTxSuccess','__wrap_lmacProcessTxError','__wrap_lmacProcessAckTimeout','__wrap_lmacProcessCtsTimeout','__wrap_lmacProcessAllTxTimeout','__wrap_lmacProcessCollisions','__wrap_lmacProcessRtsStart','__wrap_lmacProcessTxRtsError','__wrap_lmacIsIdle','__wrap_wDev_GetTxqCollisions','__wrap_wDev_Get_Next_TBTT')
if (@($wraps | Where-Object { $_ -notin $allowed }).Count) { throw 'Unexpected linked wraps. Do not Upload.' }
Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-dwC',$e) 'disassembly.txt'
# Verify the local completion function and the exact return PC relative to ppTxPkt.
$pp=[regex]::Match($nm,'(?m)^([0-9a-fA-F]+)\s+[0-9a-fA-F]+\s+T\s+ppTxPkt\s*$')
$done=[regex]::Match($nm,'(?m)^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+t\s+ppProcTxDone\s*$')
if (!$pp.Success -or !$done.Success) { throw 'Missing TX completion symbols. Do not Upload.' }
$base=[Convert]::ToUInt32($pp.Groups[1].Value,16); $start=[Convert]::ToUInt32($done.Groups[1].Value,16); $size=[Convert]::ToUInt32($done.Groups[2].Value,16)
$dis=[IO.File]::ReadAllText((Join-Path $d 'disassembly.txt'))
$calls=@([regex]::Matches($dis,'(?m)^\s*([0-9a-fA-F]+):\s+[0-9a-fA-F]{6}\s+call0\s+[0-9a-fA-F]+\s+<__wrap_esf_buf_recycle>') | ForEach-Object { [Convert]::ToUInt32($_.Groups[1].Value,16) } | Where-Object { $_ -ge $start -and $_ -lt ($start+$size) })
if ($calls.Count -ne 1 -or ($calls[0]+3-$base) -ne 0x45b) { throw 'Completion call site mismatch. Do not Upload.' }
Write-Host ('M72 R2 completion gate verified: return PC 0x{0:x}' -f ($calls[0]+3))

Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-h','-t',$e) 'sections-symbols.txt'
Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-s','-j','.text','-j','.text1',$e) 'iram.txt'
# Export exact bytes of the SDK ESF object only, not the entire application flash.
$alloc=[regex]::Match($nm,'(?m)^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[Tt]\s+esf_buf_alloc\s*$')
$setup=[regex]::Match($nm,'(?m)^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[Tt]\s+esf_buf_setup\s*$')
if (-not $alloc.Success -or -not $setup.Success) { throw 'Missing sized ESF symbols.' }
$lo=[Convert]::ToUInt32($alloc.Groups[1].Value,16)-32
$hi=[Convert]::ToUInt32($setup.Groups[1].Value,16)+[Convert]::ToUInt32($setup.Groups[2].Value,16)
if ($lo -lt 0x40200000 -or $hi -ge 0x40300000 -or $hi -le $lo -or $hi-$lo -gt 4096) { throw 'Unexpected ESF object range. Do not Upload.' }
Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-s','-j','.irom0.text',('--start-address=0x{0:x}' -f $lo),('--stop-address=0x{0:x}' -f $hi),$e) 'pool-words.txt'
# Exact linked bytes for the clone caller and cleanup path.
$hostap=[regex]::Match($nm,'(?m)^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[Tt]\s+hostap_input\s*$')
if (-not $hostap.Success) { throw 'Missing sized hostap_input symbol. Do not Upload.' }
$ha=[Convert]::ToUInt32($hostap.Groups[1].Value,16); $hs=[Convert]::ToUInt32($hostap.Groups[2].Value,16)
if ($ha -lt 0x40200000 -or $ha -ge 0x402ff000 -or $hs -lt 0x49a -or $hs -gt 0x800) { throw 'Unexpected hostap_input range. Do not Upload.' }
Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-s','-j','.irom0.text',('--start-address=0x{0:x}' -f $ha),('--stop-address=0x{0:x}' -f ($ha+$hs)),$e) 'hostap-words.txt'
# SDK305 PP/BSS layout and beacon counters: actual linked addresses, not fixed addresses.
function Get-SizedSymbol([string]$name) {
    $m=[regex]::Match($nm,('(?m)^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[bBtTdD]\s+'+[regex]::Escape($name)+'\s*$'))
    if (-not $m.Success) { throw "Missing sized symbol: $name. Do not Upload." }
    return @{Addr=[Convert]::ToUInt32($m.Groups[1].Value,16); Size=[Convert]::ToUInt32($m.Groups[2].Value,16)}
}
# M67 roots pinned to actual linked SDK symbols, never to old addresses.
$ic=Get-SizedSymbol 'g_ic'; $wd=Get-SizedSymbol 'soft_wdt_interval'; $rx=Get-SizedSymbol 'pTxRx_150'
if ($ic.Size -ne 0x6b4 -or $wd.Size -ne 4 -or $rx.Size -ne 4 -or $rx.Addr -ne ($wd.Addr+16) -or ($ic.Addr -band 3) -ne 0) { throw 'M67 SDK layout mismatch. Do not Upload.' }
foreach ($sym in @('hostap_deliver_data','ppRxPkt','lwip_if1_task','eagle_lwip_if_alloc','netif_add','ethernet_input','__wrap_ethernet_input','__wrap_hostap_input','hostap_input','cnx_node_search','cnx_node_alloc','cnx_node_remove','ieee80211_node_pwrsave','ieee80211_set_tim','ieee80211_pwrsave','pwrsave_flushq','ppEnqueueRxq','ppDequeueRxq_Locked','scan_op_end','chm_check_same_channel')) { $null=Get-SizedSymbol $sym }
$qh=Get-SizedSymbol 'idx_to_be_use_153'; $qc=Get-SizedSymbol 'total_buffed_eb_num'; $qt=Get-SizedSymbol 'cur_idx_168'; $qa=Get-SizedSymbol 'buffed_eb_arr'
$bs=Get-SizedSymbol 'BcnWithMcastSendStart'; $bc=Get-SizedSymbol 'BcnWithMcastSendCnt'
if ($qh.Size -ne 1 -or $qc.Size -ne 1 -or $qt.Size -ne 1 -or $qa.Size -ne 40 -or $bs.Size -ne 1 -or $bc.Size -ne 1 -or $qc.Addr -ne ($qh.Addr+1) -or $qt.Addr -ne ($qh.Addr+2) -or $bc.Addr -ne ($bs.Addr+1) -or ($qh.Addr -band 3) -ne 0 -or ($qa.Addr -band 3) -ne 0 -or ($bs.Addr -band 3) -ne 1) { throw 'Unexpected queue/beacon symbol layout. Do not Upload.' }
foreach ($symbol in @($qh,$qc,$qt,$qa,$bs,$bc)) { if ($symbol.Addr -lt 0x3ffe8000 -or ($symbol.Addr+$symbol.Size) -gt 0x40000000) { throw 'Queue symbol outside DRAM. Do not Upload.' } }
function Export-Range([string]$start,[string]$end,[string]$name) {
    $first=Get-SizedSymbol $start; $last=Get-SizedSymbol $end
    $from=$first.Addr; $to=$last.Addr+$last.Size
    if ($from -lt 0x40200000 -or $to -gt 0x40300000 -or $to -le $from -or $to-$from -gt 65536) { throw "Unexpected code range for $name. Do not Upload." }
    Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-s','-j','.irom0.text',('--start-address=0x{0:x}' -f $from),('--stop-address=0x{0:x}' -f $to),$e) $name
}
Export-Range 'get_fpm_auto_sleep_flag' 'ppMapTxQueue' 'queue-words.txt'
Export-Range 'ieee80211_getmgtframe' 'ieee80211_hostapd_beacon_txcb' 'beacon-words.txt'
# Raw range covers unicast PS and TIM literal; full disassembly and IRAM
# cover node lookup, RX enqueue/dequeue and channel-wait queue.
$ps=Get-SizedSymbol 'ieee80211_psq_init'; $end=Get-SizedSymbol 'ieee80211_node_pwrsave'
Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-s','-j','.irom0.text',('--start-address=0x{0:x}' -f $ps.Addr),('--stop-address=0x{0:x}' -f ($end.Addr+$end.Size)),$e) 'ps-words.txt'
# New M72 gate: direct SDK hostap call, local callback and exact raw literals.
$rxcall=Get-SizedSymbol 'ppRxPkt'
$rxhits=@([regex]::Matches($dis,'(?m)^\s*([0-9a-fA-F]+):\s+[0-9a-fA-F]{6}\s+call0\s+[0-9a-fA-F]+\s+<__wrap_hostap_input>') | ForEach-Object { [Convert]::ToUInt32($_.Groups[1].Value,16) } | Where-Object { $_ -ge $rxcall.Addr -and $_ -lt ($rxcall.Addr+$rxcall.Size) })
if ($rxhits.Count -ne 1 -or ($rxhits[0]-$rxcall.Addr) -ne 0x8b) { throw 'RX hostap caller mismatch. Do not Upload.' }
# R2 installs one callback in SDK netif+16, so validate both the
# SDK assignment and indirect dispatch against the pinned SDK305 binary.
function Assert-RxInstruction([uint32]$address,[string]$opcode,[string]$operand) {
    $pattern='(?m)^\s*'+('{0:x}' -f $address)+':\s+'+$opcode+'\s+'+$operand+'\s*$'
    if ($dis -notmatch $pattern) { throw ('M72 R2 SDK callback layout mismatch at 0x{0:x}. Do not Upload.' -f $address) }
}
# M73: exact instruction bytes, relative to the relocated hostap_input.
$sites=@(@(0x32,'012dc2'),@(0x35,'012cc2'),@(0x2f,'49b0b6'),@(0x212,'116737'),@(0x215,'5f1092'),@(0x218,'c09a90'),@(0x21b,'0819e6'),@(0x21e,'ff9746'),@(0x227,'5f50a2'))
foreach ($site in $sites) {
    $pattern='(?m)^\s*'+('{0:x}' -f ($ha+$site[0]))+':\s+'+$site[1]+'\s+'
    if ($dis -notmatch $pattern) { throw 'M73 RX instruction gate mismatch. Do not Upload.' }
}
Write-Host 'M73 RX instruction gate verified.'
$na=Get-SizedSymbol 'netif_add'; $task=Get-SizedSymbol 'lwip_if1_task'
Assert-RxInstruction ($na.Addr+0x22) '4c29' 's32i\.n\s+a2,\s*a12,\s*16'
Assert-RxInstruction ($task.Addr+0x18) '4308' 'l32i\.n\s+a0,\s*a3,\s*16'
Assert-RxInstruction ($task.Addr+0x1c) '0000c0' 'callx0\s+a0'
Write-Host 'M72 R2 netif callback store and indirect dispatch verified.'
Export-Range 'pbuf_free' 'ethernet_input' 'sdk-rx-callback-words.txt'
Export-Range 'lwip_if1_task' 'eagle_lwip_getif' 'sdk-rx-task-words.txt'
$hd=Get-SizedSymbol 'hostap_deliver_data'
Export-Tool 'xtensa-lx106-elf-objdump.exe' @('-s','-j','.irom0.text',('--start-address=0x{0:x}' -f ($hd.Addr-4)),('--stop-address=0x{0:x}' -f ($hd.Addr+$hd.Size)),$e) 'sdk-rx-post-words.txt'
Copy-Item -LiteralPath (Join-Path $b 'M68Wpa.ino.map') -Destination $d
Get-FileHash -LiteralPath $e,(Join-Path $b 'M68Wpa.ino.bin') | Format-List | Out-File -LiteralPath (Join-Path $d 'hashes.txt') -Encoding utf8
$lib=Join-Path $core 'tools\sdk\lib\NONOSDK305'
$libs=@('libpp.a','libnet80211.a','libphy.a','libmain.a') | ForEach-Object { Join-Path $lib $_ }
Get-FileHash -LiteralPath $libs | Format-List | Out-File -LiteralPath (Join-Path $d 'sdk-hashes.txt') -Encoding utf8
$summary=@('M79 WPA R1 SDK305; M73 R2 cyclic16; M76-M78 retained; M79 all-descriptor history, IRQ dispatch, TBTT, queue controls; 27 linker wraps; stock Verify disassembly and separate patched artifact', "ELF UTC: $((Get-Item -LiteralPath $e).LastWriteTimeUtc.ToString('o'))")
$opts=Join-Path $b 'build.options.json'
if (Test-Path -LiteralPath $opts) { $o=Get-Content -LiteralPath $opts -Raw | ConvertFrom-Json; $summary += "FQBN: $($o.fqbn)" }
$summary | Out-File -LiteralPath (Join-Path $d 'build-summary.txt') -Encoding utf8

# Prepare a separate verified ELF/BIN. No installed SDK archive or Arduino build file is modified.
$python=Join-Path $env:LOCALAPPDATA 'Arduino15\packages\esp8266\tools\python3\3.7.2-post1\python3.exe'
$prepared=Join-Path $PSScriptRoot 'prepared-M79-R1'
$patch=Join-Path $PSScriptRoot 'M73R2Patch.py'
if (-not (Test-Path -LiteralPath $python -PathType Leaf)) { throw 'Missing pinned Arduino python3.' }
$gate=Join-Path $PSScriptRoot 'M76Gate.py'
$gateOutput=& $python -I $gate (Join-Path $d 'nm.txt') (Join-Path $d 'iram.txt')
if ($LASTEXITCODE -ne 0) { throw "M76 TX layout preflight failed: $gateOutput. Do NOT Upload." }
$gateOutput | Tee-Object -FilePath (Join-Path $d 'm76-gate.txt')
$gate77Output=& $python -I (Join-Path $PSScriptRoot 'M77Gate.py') (Join-Path $d 'nm.txt') (Join-Path $d 'disassembly.txt')
if ($LASTEXITCODE -ne 0) { throw "M77 linked status/RTO preflight failed: $gate77Output. Do NOT Upload." }
$gate77Output | Tee-Object -FilePath (Join-Path $d 'm77-gate.txt')
$gate78Output=& $python -I (Join-Path $PSScriptRoot 'M78Gate.py') (Join-Path $d 'nm.txt') (Join-Path $d 'disassembly.txt') (Join-Path $d 'iram.txt')
if ($LASTEXITCODE -ne 0) { throw "M78 linked IRAM boundary preflight failed: $gate78Output. Do NOT Upload." }
$gate78Output | Tee-Object -FilePath (Join-Path $d 'm78-gate.txt')
$gate79Output=& $python -I (Join-Path $PSScriptRoot 'M79Gate.py') (Join-Path $d 'nm.txt') (Join-Path $d 'disassembly.txt') (Join-Path $d 'iram.txt')
if ($LASTEXITCODE -ne 0) { throw "M79 linked full diagnostic preflight failed: $gate79Output. Do NOT Upload." }
$gate79Output | Tee-Object -FilePath (Join-Path $d 'm79-gate.txt')
& $python -I $patch --elf $e --bin (Join-Path $b 'M68Wpa.ino.bin') --core $core --tool-dir $t --out $prepared
if ($LASTEXITCODE -ne 0) { throw 'M73 R2 patch preflight failed. Do NOT Upload.' }
Copy-Item -LiteralPath (Join-Path $d 'm78-gate.txt'),(Join-Path $d 'm79-gate.txt') -Destination $prepared
Copy-Item -LiteralPath (Join-Path $prepared 'patch-report.txt'),(Join-Path $prepared 'manifest.json') -Destination $d

$files=@('m79-gate.txt','m78-gate.txt','m77-gate.txt','m76-gate.txt','patch-report.txt','manifest.json','disassembly.txt','nm.txt','sections-symbols.txt','iram.txt','pool-words.txt','hostap-words.txt','queue-words.txt','beacon-words.txt','ps-words.txt','sdk-rx-callback-words.txt','sdk-rx-task-words.txt','sdk-rx-post-words.txt','M68Wpa.ino.map','hashes.txt','sdk-hashes.txt','build-summary.txt','headers-check.txt') | ForEach-Object { Join-Path $d $_ }
Compress-Archive -LiteralPath $files -DestinationPath $z
Write-Host "Exported $z from $b. No ELF, BIN or source included. Send with successful verbose Verify output. Use only Flash-M79R1.ps1 after preflight review; NEVER Arduino IDE Upload."
