# Reproduction protocol

## Recompute measurements
Use Python 3.10+ and the standard library. Obtain authorized original curl logs from the study custodian; do not upload private captures. Extract only the relevant *-http.txt file from each results archive. Run:

```sh
python tools/analyze_http.py path/to/run-http.txt
```

The parser accepts UTF-16 BOM or UTF-8 logs with five fields: request index, HTTP status, connect seconds, TTFB seconds, total seconds. It rejects duplicate or noncontiguous indices, reports HTTP status counts, and uses linear interpolation at (n-1)p/100. Compare the output with the published CSV. The A10000 table rounds latency to three decimal places. A run must have its expected count before being considered complete.

## Hardware replication
Use an isolated ESP8266 test board, Arduino core 3.1.2, NONOS SDK 3.0.5, 80 MHz CPU, 26 MHz crystal, 4 MB flash, DIO 40 MHz and higher-bandwidth lwIP. Disconnect actuators. Use locally configured test WPA2 credentials. Do not substitute SDK306. Later experiments used a single SoftAP client, channel 1 HT20, Windows curl and a separate authorized monitor adapter. Wait 210 seconds after confirmed association, then run 10,000 requests with the original benchmark cadence and payload. The exact benchmark scripts and sanitized firmware are in the prepared source bundle, not yet published in this repository.

Verify the actual linked image, library hashes, callsites and IRAM boundaries before any low-level patch. Use only a test board; verify patched flash by 4096-byte readback and startup guards. Do not bypass failed checks. Capture serial at 115200 baud and correlate Windows and radio captures by TCP sequence/acknowledgment and ports, accounting for clock offset and drift. Never equate MAC ACK with TCP delivery.

For PHY replication use station mode, record actual rate, power, channel, receiver readiness, and count unique UDP indices. Run repeated randomized configurations under comparable conditions; record peer rate independently.

## Scope
Public aggregate data are sufficient to inspect figures, not independently verify every raw measurement. Full hardware reproduction requires the original scripts, verified source and authorized captures. No proprietary SDK archives, keys or raw enterprise captures are redistributed. 
