# ESP8266 Wi-Fi and TCP/IP Latency Research

An experimental investigation of PHY configuration, SDK internals, transmit resource retention, cyclic sequence control, UART backpressure and hardware MAC scheduling.

**Status:** Technical preprint, December 2026. Not peer reviewed. Experimental firmware is not a production release.

## Results at a glance

The final M79 experiment completed 10,000/10,000 HTTP requests with status 200. Median latency was 23.268 ms, p99 was 38.444 ms, 9 requests exceeded 100 ms and the maximum was 2297.084 ms. The ten published A10000 series contain 100,000 successful responses. These finite observational runs do not establish a guaranteed latency bound.

![HTTP p99](figures/http-p99.svg)

![HTTP long-tail counts](figures/http-outliers.svg)

## Findings

- Fixed outbound 6 Mb/s was favorable in the tested station-mode UDP configuration; 24 Mb/s lost 26 of 300 responses. This is not a universal optimum.
- M69 reduced a specific descriptor-retention class from 27 to 2 records in a paired comparison.
- M73 R2 corrected a version-specific cyclic sequence-control comparison.
- M75 R2 removed the observed UART-correlated latency class.
- M79 localized residual delays to hardware scheduling, MAC retries and preceding descriptors. Beacon correlation is established; CCA/NAV causality is not.
- Client-side scanning and missing TCP delivery after apparent MAC acknowledgment remain relevant.

![PHY delivery loss](figures/phy-delivery.svg)

## Research materials

| Material | Purpose |
|---|---|
| [Manuscript](paper/manuscript.md) | Methods, findings, discussion and limitations |
| [Early PHY/UDP data](data/processed/phy-udp-tests.csv) | Tests 50–52 |
| [Early HTTP data](data/processed/early-http.csv) | M58–M61 |
| [A10000 data](data/processed/a10000.csv) | Ten long runs |
| [Evidence provenance](docs/evidence.md) | Raw-derived versus historical measurements |
| [Reproduction protocol](docs/reproducibility.md) | Hardware and analysis procedure |

## Reproduce the analysis

Install Python 3.10 or later. No third-party Python packages are needed for the HTTP parser.

```sh
git clone https://github.com/Akadza/ESP8266-wifi-latency-research.git
cd ESP8266-wifi-latency-research
python tools/analyze_http.py /path/to/authorized/run-http.txt
```

The input is an original five-column curl timing log (request index, status, connect, TTFB, total in seconds). Compare the output against the CSV tables, allowing for rounding. Original logs are available from the study custodian subject to authorization; they are not public here.

For hardware replication, use Arduino ESP8266 core 3.1.2 and SDK305 on an isolated test board. See the [full protocol](docs/reproducibility.md) before attempting any SDK patch. Exact firmware and benchmark scripts are prepared but not yet uploaded; the current public repository is a partial reproducibility release.

## Privacy and citation

No private WPA credentials, raw enterprise captures or proprietary SDK binaries are distributed. See [NOTICE](NOTICE.md) and [CITATION.cff](CITATION.cff). No open-source license or DOI has been assigned.

Historical source: [LuchClock research branch](https://github.com/Akadza/LuchClock/tree/experiment/async-http).

## Extended results and interpretation

- [Complete 22-run dataset (113,230 requests)](data/processed/http-benchmarks.csv)
- [Experimental chronology](docs/chronology.md)
- [Detailed interpretation and recommended configurations](docs/interpretation.md)
- [Cyclic sequence helper and host test](code/README.md)

![Beacon timing](figures/beacon-timing.svg)

The figure contrasts millisecond-scale waiting with microsecond-scale separation after beacon completion. It is an association, not proof of a beacon-caused stall.

## Motivation and empirical distributions

[Original engineering problem, negative results and notation](docs/motivation-and-notation.md)

![Empirical latency distributions](figures/latency-distributions.svg)

The [threshold counts](data/processed/latency-exceedance.csv) are recomputed from 40,000 original measurements. M79 has a higher median than M72 R2 but fewer observations above 50 ms (30 versus 36); its rare extreme remains. Lines connect sampled empirical thresholds, not fitted distributions. Instrumentation and conditions differ, so no causal performance ranking follows.
