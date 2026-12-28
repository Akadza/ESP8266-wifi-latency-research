# Reproduce the research

Two distinct tasks are supported: **numerical reproduction from the published data**, and **a new hardware experiment**. The first requires no device, private archive or credentials. The second requires an isolated ESP8266 bench.

## Numerical reproduction

From the repository root, using Python and the pinned analysis dependencies:

```sh
python -m pip install -r requirements-analysis.txt
python tools/rebuild_results.py
```

This recomputes 58 HTTP run summaries from 126,415 individual timing records, verifies all 22 selected HTTP summary rows and all 14 PHY rows from 6,000 individual intervals, and regenerates all six SVG figures. The six M79 beacon cases are separately published case measurements, not independently reconstructed from public raw PCAP. All inputs are in [data/processed](../data/processed/); see the [data dictionary](../data/README.md).

For HTTP, percentiles use linear interpolation at position (n−1)p/100. Thresholds are strictly greater than the specified duration. Curl total, connect and TTFB are distinct from UDP round-trip time or target TX duration. Missing values are not substituted by zero.

## Firmware and hardware reproduction

Run the public host checks:

```sh
bash code/experimental-m79/tests/run.sh
python -B code/experimental-m79/tests/test_patch.py
```

Then follow the complete [M79 setup, compilation, patch, flash and benchmark procedure](run-m79.md). The published source is sanitized and cannot produce the original private firmware hash. Host checks do not certify target operation; proceed only if all actual linked-image checks, flash readback and runtime gates succeed.

## Radio packet correlation

- Verify captured interface/linktype and per-interface timestamp resolution. Packet data is parsed as 802.11/radiotap, not Ethernet.
- Check WPA2 EAPOL handshake presence and verify cryptographic MIC/CCMP tags locally using private credentials; no key, passphrase or decrypted enterprise content is uploaded.
- Match both endpoints' IP/ports plus TCP SEQ/ACK, flags, payload length, initial SYN sequence and a separate IP identification field where appropriate. Ports may be reused across connections. MAC Sequence Control, retry bit, protected flag and CCMP packet number provide independent correlation only when correctly interpreted.
- Fit offset and clock drift from numerous unambiguous over-air ↔ Windows packets. Do not equate Unix clock readings of uncalibrated hosts, TSFT counters or Android/Ubuntu/Windows timestamps.
- Annotate absent monitor frames as `not observed`, not `not transmitted`. ACK address and proximity alone do not prove which transmitter generated a control ACK; do not conclude TCP delivery from MAC-layer ACK.
- Distinguish M79 PP queue wait, hardware EnableTransmit, TX_START, TX_SUCCESS, retry/failure status and application response generation. Do not assign causal CCA/NAV meaning to an unknown MMIO address.

## Evidence boundary

Numerical verification is possible using the repository alone. Raw radio captures, private session material and detailed serial traces are not distributed. Individual historical packet-level and internal SDK interpretations therefore cannot be independently reconstructed from this publication alone. See [evidence provenance](evidence.md) and [remaining limitations](missing-evidence.md).

A successful finite experiment is not a hard real-time guarantee. Do not weaken independent controller motor safety to improve latency.
