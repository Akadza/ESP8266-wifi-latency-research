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
