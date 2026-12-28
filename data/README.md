# Data provenance and dictionary

### `processed/http-benchmarks.csv`

Source: **22** archived completed M66–M79 `*-results.zip` HTTP log members, decoded from PowerShell UTF-16 or UTF-8 by `tools/analyze_http_benchmarks.py`. Metrics:

- `test`: exact archive label, minus `-results.zip`.
- `requests`: unique integer request identifiers found in the HTTP log.
- `http_200`: number of observed HTTP status 200 values.
- `median_total_ms`, `p95_total_ms`, `p99_total_ms`, `p99_9_total_ms`, `max_total_ms`: curl **total** times in milliseconds; interpolated percentile of the sorted sample.
- `total_over_50_ms`, `total_over_100_ms`, `total_over_1000_ms`: strictly greater-than thresholds, not greater-than-or-equal.
- `max_connect_ms`: maximum curl connect timing, which is not the same variable as total duration.

**Selected subset count:** 113,230 completed HTTP requests; 113,230 HTTP 200; 526 with total >50 ms; 139 with total >100 ms. This pooling is descriptive, not an estimate of a production fault probability. No per-request identifiers/connection information or raw private PCAPs are published.

### `processed/phy-udp-tests.csv`

Source: experiment 50–52 comparative table in the LuchClock contemporaneous performance journal, independently verified against original serial and receiver observations in revision 0.2. Values are `udp_received`/`udp_sent` and non-packet-specific MAC event counters within each test interval. The 52e full trial was on a different channel/monitor; see `docs/phy-rate-study.md`.

### `processed/http-measurements.csv.gz` and `processed/all-http-runs.csv`

The public timing-only archive has 58 logs, 126,415 measurements and 126,412 HTTP 200 results. Each row has run label, original request index, integer HTTP status (0 means curl did not obtain an HTTP status), connect, TTFB and total in integer microseconds. The 60 earliest timing records that lack connect/TTFB have blank fields. Absolute times, ports, network names and payloads are omitted. Scope is every standalone -http.txt file in the supplied desktop ZIP, not every experiment ever performed. The summary includes failures and exploratory runs. `coverage.txt` inventories parsed rows and HTTP 200 counts. `tools/rebuild_results.py` independently checks the selected 22-run table.

### `processed/m79-beacon-cases.csv`

Six previously correlated beacon/TCP wait cases from the event ledger. The two target intervals use the ESP cycle-counter clock; the two radio intervals use the monitor clock. The table is not a claim that the clocks are identical, or that a beacon caused the wait. Raw capture not distributed.

### `processed/phy-events.csv`

6,000 normalized request intervals from 14 selected tests 50–52. Each row has an ordinal index within the run, observed UDP delivery indicator, TX start/success, ACK/CTS timeouts, RTS and error counters. These interval counts can include unrelated management traffic. They are not per-frame attempt probabilities. All delivery and four principal MAC totals match the historical table exactly. Source extraction is implemented in `tools/export_phy_events.py` and uses only the locally authorized desktop ZIP. No raw receiver timestamps or radio identities are published.
