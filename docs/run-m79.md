# Running the final M79 R1 experiment

This is a fresh laboratory replication, not an identical reconstruction of the original binary. Only the final M79 firmware is supplied. The older numbered headers are dependencies of this final build, not separate firmware versions. Use a dedicated ESP8266EX development board with no actuator connected, an isolated Wi-Fi network and an authorized monitor. Never use an operational clock.

## 1. Prerequisites

- Windows PowerShell 5.1, Arduino IDE 2, ESP8266 Arduino core **3.1.2** installed through Boards Manager, NONOS SDK **3.0.5** (not 3.0.6), USB serial driver and Python 3.10+ on PATH.
- Wireshark with Npcap, including `dumpcap.exe` in the default Program Files installation. Administrator PowerShell for the capture.
- ESP8266 Generic Module, 4 MB flash, 26 MHz crystal, CPU 80 MHz, DIO flash, flash clock 40 MHz; upload speed 115200, NodeMCU reset, lwIP high-bandwidth configuration (`hb2f`), SDK305, MMU 32 KB cache + 32 KB IRAM. Debug and exception/stack-smash options disabled; erase none. The board must match these physical characteristics.
- A single active Windows Wi-Fi client adapter with a stable MAC (disable random hardware addresses for this isolated profile). No conflicting route to 192.168.4.0/24. For radio correlation, a separate Linux monitor-mode adapter in range.

The pinned Arduino configuration is:

```text
esp8266:esp8266:generic:led=2,baud=115200,xtal=80,CrystalFreq=26,eesz=4M,FlashMode=dio,FlashFreq=40,ResetMethod=nodemcu,dbg=Disabled,lvl=None____,ip=hb2f,vt=flash,exception=disabled,stacksmash=disabled,wipe=none,sdk=nonosdk305,ssl=all,mmu=3232,non32xfer=fast
```

This is the configuration used in the preceding verified SDK305 build series; verify the actual options and gates for your new compilation.

## 2. Download, unpack and configure

Download [the repository ZIP](https://github.com/Akadza/ESP8266-wifi-latency-research/archive/refs/heads/main.zip) to Downloads using GitHub's Code → Download ZIP. For an exact revision, use GitHub's commit-specific ZIP or clone and record the commit hash. The commands below assume the main ZIP with its original filename; do not overwrite an existing working tree.

```powershell
Expand-Archive -LiteralPath "$env:USERPROFILE\Downloads\ESP8266-wifi-latency-research-main.zip" -DestinationPath "$env:USERPROFILE\Downloads"
```

```powershell
$root="$env:USERPROFILE\Downloads\ESP8266-wifi-latency-research-main"; Set-Location -LiteralPath $root; Get-NetAdapter -Physical | Format-Table Name,InterfaceDescription,MacAddress,Status
```

```powershell
$adapter=Read-Host 'Wi-Fi adapter name'; $client=(Get-NetAdapter -Name $adapter -ErrorAction Stop).MacAddress; $kit="$env:USERPROFILE\Downloads\M79-local"; python -B "$root\tools\configure_m79.py" --destination "$kit" --ssid ESP8266-LAB-01 --client-mac "$client"
```

Enter a new test-only password when prompted (12–63 characters; letters, digits and supported punctuation). The configurator checks the public manifest, copies the source, replaces the placeholders and updates the expected sketch hash. It does not relax SDK, binary or runtime checks. The output must be a new directory outside the repository. Never publish this configured copy.

## 3. Install linker flags and compile

Close Arduino IDE before installing the 27 linker wraps:

```powershell
powershell -ExecutionPolicy Bypass -File "$kit\Install-M68Wpa-Wraps.ps1"
```

The installer verifies source hashes and accepts only known linker configurations. If it refuses, stop; use a clean pinned core rather than overriding the checks. Open the following sketch:

```powershell
Start-Process "$kit\M68Wpa\M68Wpa.ino"
```

In Arduino IDE select the board and settings from step 1. Enable verbose compilation in Preferences. Press **Verify** (checkmark), not Upload. Keep the successful compilation output and locate the full path of `M68Wpa.ino.elf` from it. The stock Verify image does not yet include the protected SDK sequence comparison patch.

## 4. Export analysis and prepare the patched image

```powershell
$build=Read-Host 'Full directory containing M68Wpa.ino.elf'; powershell -ExecutionPolicy Bypass -File "$kit\Export-M68Wpa.ps1" -BuildDir "$build"
```

Require exit code zero. This verifies the actual linked image, SDK library hashes, M72–M79 instruction/layout/IRAM checks and the exact stock bytes; it produces a separate patched ELF/BIN and manifest in `prepared-M79-R1`. No installed vendor SDK library or stock build artifact is silently patched. The analysis ZIP on Desktop contains symbol/disassembly reports and hashes. If an earlier export already exists, preserve it under a different name before repeating.

```powershell
Get-ChildItem -LiteralPath "$kit\prepared-M79-R1"; Get-Content -LiteralPath "$kit\prepared-M79-R1\patch-report.txt"
```

If any gate fails or the manifest is missing, **do not flash**.

## 5. Flash the prepared binary and verify readback

Close Arduino Serial Monitor and any program using the COM port. List ports and choose the correct test board.

```powershell
[IO.Ports.SerialPort]::GetPortNames(); $port=Read-Host 'ESP8266 COM port'; powershell -ExecutionPolicy Bypass -File "$kit\Flash-M79R1.ps1" -Port $port -TestBoard
```

The script verifies the prepared ELF/BIN hashes and patch bytes, flashes the prepared BIN (no full erase), then reads back the affected flash sector(s). Require `M79 R1 FLASH MATCH: 4096 bytes, 0 differences` (8192 if the patch crosses a sector boundary) and a valid receipt:

```powershell
Get-Content -LiteralPath "$kit\prepared-M79-R1\flash-verified.json"
```

Open Serial Monitor at 115200, reset once, and inspect startup: `M79Wpa-SoftAP v1`, `305-m79-r1-wpa2`, `[M73R2GATE] ok=1 comparator=cyclic16 sdk305=1`, M72 callback gate and M76–M79 gates/ready markers. Any failure or reset loop is a stop condition. The actual BSSID is printed by the firmware; note it. An Arduino IDE Upload after this step overwrites the patched image; do not use it.

Connect Windows to ESP8266-LAB-01 using the configured password. Confirm channel 1, WPA2, AP identity and connectivity:

```powershell
netsh wlan show interfaces; ping -n 4 192.168.4.1; curl.exe --noproxy '*' -s -o NUL -w "HTTP %{http_code} bytes=%{size_download} total=%{time_total} s" http://192.168.4.1/
```

Expect HTTP 200. Close Serial Monitor again. The runner will open its own serial capture and requires a fresh reset, not the previously observed startup.

## 6. Optional independent radio capture (required for MAC correlation)

On a separate Ubuntu/Linux monitor host, identify the dedicated adapter. The commands intentionally do not guess your interface name or alter any other network interface.

```bash
iw dev
```

```bash
read -r -p 'Dedicated monitor interface: ' iface; sudo ip link set "$iface" down && sudo iw dev "$iface" set type monitor && sudo ip link set "$iface" up && sudo iw dev "$iface" set channel 1 HT20 && iw dev "$iface" info
```

Start capture immediately before the Windows runner (before its manual reset). Full capture of the isolated, authorized lab channel is preferred for management/control context; do not capture third-party traffic. For A10000:

```bash
sudo dumpcap -i "$iface" -B 64 -s 0 -a duration:3360 -w /tmp/M79-WPA-R1-WAIT210-A10000-radio.pcapng
```

For A1200 use duration 780 and an A1200 filename instead. If other networks share the channel, use a restricted capture filter for your own AP/client addresses; that sacrifices visibility of some management and control frames. Capture the WPA2 association handshake; missing frames must not be interpreted as absence from the air. Record drop counters, channel, adapter and duration. Numerical HTTP reproduction does not require the monitor.

## 7. Run the benchmark

In administrator PowerShell (same variables from earlier steps), confirm the actual AP BSSID displayed by Windows / boot log:

```powershell
$bssid=Read-Host 'Actual lab AP BSSID (colon-separated)'; powershell -ExecutionPolicy Bypass -File "$kit\Run-M79R1.ps1" -Port $port -Adapter "$adapter" -ApBssid "$bssid" -Count 1200
```

Follow the prompt: reset once, reconnect to the isolated AP and press Enter within 75 seconds. The runner starts Windows capture and serial logging before reset, waits 210 seconds after association, checks the fresh startup markers and AP identity, then generates HTTP requests with a 200 ms delay (5 s connect timeout, 10 s maximum per request). Leave normal Windows scanning enabled, as in the final published run. Allow up to 12 minutes for A1200. Do not start another serial or Windows capture on top of the runner.

After a successful short test, run the long experiment:

```powershell
powershell -ExecutionPolicy Bypass -File "$kit\Run-M79R1.ps1" -Port $port -Adapter "$adapter" -ApBssid "$bssid" -Count 10000
```

Allow up to 55 minutes; the runner stops rather than silently exceeding its capture deadline. Start the corresponding radio capture anew. Never run both tests simultaneously. Move previous same-name outputs before repeating.

## 8. Inspect and preserve results

The runner writes Desktop files with prefix `M79-WPA-R1-WAIT210-A10000`: HTTP timing text, serial text, Windows PCAPNG, and results ZIP containing those files and the physical flash receipt. A1200 uses its own prefix.

```powershell
$p="$env:USERPROFILE\Desktop\M79-WPA-R1-WAIT210-A10000"; Get-ChildItem "$p*"; Get-Content "$p-http.txt" -Tail 4; python -B "$root\tools\analyze_http.py" "$p-http.txt"; python -B "$kit\Decode-M79.py" "$p-serial.txt" | Out-File "$p-decoded.txt" -Encoding utf8
```

Require COMPLETED 10000, 10,000 unique numbered rows and separately count HTTP 200. Preserve partial/failed records as such; do not relabel them completed. Inspect lost/err counts and incomplete capture flags in the decoded trace. Use [the data dictionary](../data/README.md) for units and [correlation methodology](reproducibility.md#radio-packet-correlation) for analysis.

On Linux, optionally compress the finished capture:

```bash
gzip -k /tmp/M79-WPA-R1-WAIT210-A10000-radio.pcapng
```

Keep the local configuration, flash receipt, build analysis and captures privately. Share only redacted numerical data unless all sensitive content has been reviewed.

## 9. Return the bench to normal

Close Arduino and remove the experiment's linker flags using the supplied script (it refuses unknown flags). This is not a restore of every prior custom setting. Reinstall the stock core if necessary; independently restore known-good firmware. Do not use the experiment on production hardware.

```powershell
powershell -ExecutionPolicy Bypass -File "$kit\Disable-M62-Wraps.ps1"
```

To return a dedicated Linux monitor adapter to managed mode:

```bash
sudo ip link set "$iface" down && sudo iw dev "$iface" set type managed && sudo ip link set "$iface" up
```
