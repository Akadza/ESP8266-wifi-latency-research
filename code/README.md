# Experimental source snapshot: M79, SDK305

`experimental-m79/` contains the **original laboratory-authored C++ headers, sketch, Python/PowerShell helpers and unit fixtures** from the final M79 R1 experiment kit, subject to a security redaction pass. The original build included test-only Wi-Fi credentials; the public sketch is intentionally changed to a placeholder. Do **not** flash without a fresh, validated target build and private local configuration.

**All vendor SDK archives, prepatched firmware binaries, HEX/ELF files, and raw `*.pcap*` are excluded.** The included Python binary patcher/gates describe a technique designed for a specifically fingerprinted linked image; it is not safe to run on a different SDK or automatically installed core.

The source intentionally retains low-level symbols to make the experiment reviewable, but it is **research code, not a supported library or production firmware**. The main LuchClock firmware does not inherit M76–M79 tracing by implication. UART hooks and descriptor polling can perturb timing; memory budgets change with added hooks.

Read `../docs/reproducibility.md` before building. All testing must be performed on an isolated bench with motor outputs disconnected.

## Host checks and compiler configuration

The published snapshot includes the 27-wrap `platform.local.txt`, C++ host fixtures and Python patch tests. Run from the repository root:

```sh
bash code/experimental-m79/tests/run.sh
python code/experimental-m79/tests/test_patch.py
```

The redacted snapshot passed the host fixture suite in normal and UBSan configurations and all five Python patch tests. The original Windows guards pin private source hashes; fresh local configuration changes the source identity. The public source is intentionally archival: do not disable assertions, bypass source checks or upload with the stock IDE button. Target compilation and flashing are not certified by host tests.

## Prepare a fresh local research kit

The public tree is immutable and deliberately redacted. A separate configurator verifies every archived file against [the public byte manifest](m79-public.sha256), writes a new copy outside the repository, sets the isolated SSID and password, updates only the configured sketch's pinned SHA-256 in the original installer/export tools, and configures the runner's station and AP identifiers. All SDK library checks, callsite/layout guards, patch verification and flash readback remain unchanged.

```powershell
python tools/configure_m79.py --destination "$env:USERPROFILE\Downloads\M79-local" --ssid ESP8266-LAB-01 --client-mac 02:00:00:00:00:01 --ap-bssid 02:00:00:00:00:02
```

Replace the example MAC addresses with your isolated client and actual AP BSSID; password is prompted privately. This is a new local research build, not a byte-identical recreation. The original source itself is unchanged; do not commit the generated copy. Verify using precisely the pinned core/SDK, then offline export. Use the runner's `-Adapter` parameter explicitly. If a target check fails, stop. The configurator passed a temporary-directory smoke test; the resulting target firmware has not been compiled or run for this publication.
