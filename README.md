# ESP8266 Wi-Fi and TCP/IP latency research

**Technical preprint · December 2026 · experimental research, not a production firmware release.**

This study began with an embedded tower-clock controller: ordinary web activity could interfere with timely encoder observation. We progressively isolated application blocking, client-side and over-the-air behavior, ESP8266 SDK resource lifetimes, sequence rollover, serial observation effects and hardware TX scheduling. The aim was to explain *where* latency arose and correct supported mechanisms, not to manufacture a universal worst-case guarantee.

## Main results

| Scope | Observation |
|---|---:|
| Public timing-only archive | 58 logs / 126,415 requests |
| HTTP 200 in full timing-only archive | 126,412 (includes early failed trials) |
| Selected M66–M79 cohort | 113,230 / 113,230 HTTP 200 |
| PHY interval archive | 6,000 intervals; 5,968 UDP replies |
| Final M79 A10000 | 10,000 / 10,000 HTTP 200 |
| M79 median / p99 | 23.268 / 38.444 ms |
| M79 total >50 / >100 ms | 30 / 9 |
| M79 maximum | 2,297.084 ms |

![Empirical distributions](figures/latency-distributions.svg)

The bulk of later HTTP requests finished within tens of milliseconds. Added diagnostics changed the median and rare delays remained. Neither 100% success in a finite run nor a favorable p99 proves a hard real-time latency bound.

![Quantile and maximum comparison](figures/http-p99.svg)

## What was corrected — and what was not

- **M69:** selected redundant forwarding copies on a one-client AP; the specific long descriptor-hold record count fell from 27 to 2. That is not a 92.6% reduction in all latency.
- **M73 R2:** SDK305 retry handling at cyclic sequence rollover, validated for the linked SDK image. Equal retries are still rejected.
- **M75 R2:** nonblocking diagnostic output eliminated the observed UART-correlated class, not all network delays.
- **M79:** MAC start, queue predecessor, completion and beacon evidence localized residual long TX intervals. Six waits ended shortly after beacon completion; correlation does not establish CCA/NAV causality. One response acknowledged at the link layer was not observed as TCP data in Windows until retransmission.
- **PHY tests 50–52:** fixed 6 Mb/s was a favorable **outbound** rate at requested 10 dBm in the studied STA configuration; it is not a universal recommendation.

![Tail counts](figures/http-outliers.svg)

![PHY delivery and MAC activity](figures/phy-delivery.svg)

![Beacon-related delays](figures/beacon-timing.svg)

![Final M79 ordered latency timeline](figures/m79-run-timeline.svg)

For the precise modified SDK function, instruction offsets, binary patch verification and source excerpts, see [Low-level changes: code and machine-instruction walkthrough](docs/low-level-changes.md).

## Read the study

| Resource | Purpose |
|---|---|
| [Full manuscript](paper/manuscript.md) | Scientific narrative, methods, results and limitations |
| [Motivation, notation and negative findings](docs/motivation-and-notation.md) | Why the research began |
| [Chronology](docs/chronology.md) | Progression of experiments |
| [Mechanisms and evidence](docs/mechanisms.md) | Defects, mitigations and evidentiary boundaries |
| [PHY study](docs/phy-rate-study.md) | Rate and TX power comparison |
| [Interpretation](docs/interpretation.md) | Recommendations and residual latency |
| [Evidence provenance](docs/evidence.md) | Measured vs historical vs unresolved |
| [Reproduction protocol](docs/reproducibility.md) | Numerical replication and evidence boundaries |
| [Run M79 step by step](docs/run-m79.md) | Download, configure, Verify, patch, flash, capture and test |
| [Data dictionary](data/README.md) | Archive, summary and units |
| [Experimental M79 source](code/README.md) | Sanitized full source, build scripts, host fixtures |

## Reproduce the numerical results

The public timing archive contains only run labels, request indices, status and durations. No MAC, private addresses, absolute timestamps or payloads are exported. No original PCAP is required to reproduce the HTTP figures.

```sh
git clone https://github.com/Akadza/ESP8266-wifi-latency-research.git
cd ESP8266-wifi-latency-research
python -m pip install -r requirements-analysis.txt
python tools/rebuild_results.py
```

This rebuilds the full 58-log summary and six SVG figures, and checks all 22 selected aggregate rows against the public per-request data. The PHY figure uses independently checked interval counts; the beacon figure uses a separately identified historical case table; the HTTP figures use complete empirical samples. Use `bash code/experimental-m79/tests/run.sh` and `python -B code/experimental-m79/tests/test_patch.py` for host checks. Hardware replication requires a clean isolated ESP8266 bench, [fresh private configuration](code/README.md#prepare-a-fresh-local-research-kit) and the [pinned build and verification procedure](docs/run-m79.md).

## Publication status

No proprietary SDK archive, prepatched image or private radio capture is distributed. The sanitized source is a scientific artifact, **not an immediately flashable kit**; fresh local configuration and source/linked-image guards must be verified. No license grant or DOI has been assigned. See [NOTICE](NOTICE.md), [citation metadata](CITATION.cff) and [evidence gaps](docs/missing-evidence.md).

