# Reproducibility protocol and privacy boundary

## Two evidence tiers

**Tier A — recomputed raw numeric data:** M66–M79 completed HTTP timing from the available original ZIPs, parsed by `tools/analyze_http_benchmarks.py`; no historical hand-entered percentiles were used. M79 traces and capture analysis were contemporaneously reported but raw WPA data is private. **Tier B — contemporaneous research ledgers:** tests 40–61, the 50–52 PHY study and disassembly observations, linked to the LuchClock GitHub history. Some underlying per-packet raw archives are not currently present in this publication workspace and have not been independently reprocessed for this release. Their numerical provenance is indicated.

## How to reproduce M66–M79 aggregates

1. Obtain the two private source bundles from the study custodian: `LuchClock-HANDOFF-20261221(1).zip` (M66–M69 plus nested M64/M65 evidence) and individual `M70…M79 *-results.zip` archives. Store **outside** this public repository.
2. Place the handoff and result ZIPs in one local input directory. Only the archive members named `-http.txt` are read; raw PCAPNG, passwords and serial telemetry are neither required nor copied.
3. Run `python3 tools/analyze_http_benchmarks.py --input /path/to/private-input --csv /tmp/http-benchmarks.csv`.
4. Diff the CSV with `data/processed/http-benchmarks.csv`. The implementation uses UTF-16 BOM detection, strict numerical fields, duplicate request index rejection and `(n-1)p/100` linear interpolation; it accepts response `200` and other codes without filtering. No rows from incomplete runs are added silently.
5. Consider hashes, labels, hardware setup, field names, test cadence and payload-size differences before aggregating or contrasting.

For archived A10000 runs, `Connect`, `TTFB`, and `Total` are curl times. `Total` includes all client and network activity. Neither a UDP RTT nor a target-side TX stage can be compared numerically to `Total` without clarifying the metric definition.

## Radio packet correlation methodology

- Verify captured interface/linktype and per-interface timestamp resolution. Packet data is parsed as 802.11/radiotap, not Ethernet.
- Check WPA2 EAPOL handshake presence and verify cryptographic MIC/CCMP tags locally using private credentials; no key, passphrase or decrypted enterprise content is uploaded.
- Match both endpoints' IP/ports plus TCP SEQ/ACK, flags, payload length, initial SYN sequence and a separate IP identification field where appropriate. Ports may be reused across connections. MAC Sequence Control, retry bit, protected flag and CCMP packet number provide independent correlation only when correctly interpreted.
- Fit offset and clock drift from numerous unambiguous over-air ↔ Windows packets. Do not equate Unix clock readings of uncalibrated hosts, TSFT counters or Android/Ubuntu/Windows timestamps.
- Annotate absent monitor frames as `not observed`, not `not transmitted`. ACK address and proximity alone do not prove which transmitter generated a control ACK; do not conclude TCP delivery from MAC-layer ACK.
- Distinguish M79 PP queue wait, hardware EnableTransmit, TX_START, TX_SUCCESS, retry/failure status and application response generation. Do not assign causal CCA/NAV meaning to an unknown MMIO address.

## Safe build and flashing

The original M79 experimental source snapshot is intentionally **sanitized**, and therefore produces a **different firmware hash** from the archived test. No public `*.bin`/`*.elf`, proprietary `NONOSDK*.a`, or WPA password is included. Experimental low-level hooks assume the pinned SDK305 binary ABI, Arduino ESP8266 core 3.1.2 and verified Xtensa target addresses. A laboratory should separately:

1. Supply its own test-only WPA2 password and SSID locally.
2. Validate every library hash and all linked callsites/branch targets, IRAM boundaries and offset-dependent reads for the *actual* compilation.
3. Run host tests and target Verify, then offline export/patch validation.
4. Program only an isolated test board, not the production clock controller; perform flash **readback comparison** of the changed sector (4 KiB, zero byte differences), startup guard inspection, then a short smoke test before long A10000.
5. Capture serial and packets only on networks where recording is authorized.

Do **not** override version/hash gates or blindly apply the M73 patch to a different linked image. Do **not** use SDK306 interchangeably with SDK305; their ABI and WPA2 behaviors differed in this study. Do **not** weaken the clock motor's independent safety system to improve HTTP timing.

## What the public release intentionally omits

Private hardware addresses and IPs, proprietary SDK archives, flash images, WPA passphrases/PMK/PTK/TK, raw radio frames of bystanders, credential-bearing IDE sketches, full serial/Windows PCAPNG traces. Ask the authors for access to particular redacted experiments, not for unfiltered capture archives.

## Experimental completion criteria

The original project accepted a research-stop point once: (a) internal pool saturation, cyclic comparison and self-inflicted UART blocking were specifically addressed; (b) the remainder could be separated into external client behavior, MAC retries and hardware scheduling without a supported safe fix; and (c) no missed HTTP 200 occurred in the selected completed 10k runs. This is **not** a demonstration that rare 100 ms+ waits cannot occur, that all RF causes were characterized, or that a clock controller can safely depend on an HTTP request meeting a deadline.

## Public timing-only replication (v0.2)

The desktop ZIP has now been supplied. `data/processed/http-measurements.csv.gz` contains 126,415 records from all 58 matching standalone -http.txt members in that ZIP. This includes failed and incomplete exploratory tests. The original identifiers, absolute timestamps and endpoint data are excluded. The 22-row previously reported cohort was checked independently against these measurements; M67 START-P30 maps to M67-WPA-R1-P30. No failed test is silently relabeled a complete A10000.

```sh
python -m pip install -r requirements-analysis.txt
python tools/rebuild_results.py
bash code/experimental-m79/tests/run.sh
python code/experimental-m79/tests/test_patch.py
```

The Python analysis recomputes 58 rows and all five figures. PHY MAC counters are now independently reconstructed from 6,000 original serial intervals and receiver identities; the public analysis checks all 14 rows. M79 beacon timing cases remain archived ledger-derived evidence, not recomputed from public per-packet data. To independently extract the timing-only archive from an authorized copy of the original desktop ZIP, run `python tools/export_measurements.py /private/LuchClock-async-trace.zip /tmp/http-measurements.csv.gz`.

The M79 source tree includes the original 27-wrap platform flags, target link preflight/export/flash tools, C++ test fixtures, and the original WAIT210 benchmark runner. The driver uses 200 ms inter-request sleep, 5 s connect timeout, 10 s maximum curl duration, 1,072 response bytes (973 payload). The public archive uses placeholder SSID, password and client identifiers. The original installer/export hashes pin the original private source and may intentionally reject the sanitized copy; do not bypass their checks. A locally configured build needs a new reviewed manifest and actual linked-image checks. No target compilation of the sanitized version or independent hardware repetition has been performed here.

For the PHY study, independently reproduce the numeric interval dataset using the authorized desktop archive: `python tools/export_phy_events.py /private/LuchClock-async-trace.zip /tmp/phy-events.csv`. The selection map explicitly excludes earlier interrupted and misconfigured runs. `rebuild_results.py` verifies all 14 PHY rows from the public 6,000-interval file without the private archive.

### Fresh local M79 preparation (optional)

A reviewed local-copy configurator is now provided; see [code preparation](../code/README.md#prepare-a-fresh-local-research-kit). It checks a manifest of the public byte-exact archive, preserves the original 27-linker-wrap configuration, and pins the sole intentionally changed firmware file (the sketch with local credentials). Other expected source hashes, SDK library hashes, all linked gates, runtime gates and physical flash verification are retained. The locally configured artifact must not be published inadvertently. The host smoke test verified preparation and source checks, not ESP8266 execution. After preparation, install the flags, restart Arduino, Verify only, then export. Follow the dedicated-board flash/readback flow only after all guards succeed. Use exactly the isolated AP and adapter parameters you configured; correct any example monitor commands to your own hardware.
