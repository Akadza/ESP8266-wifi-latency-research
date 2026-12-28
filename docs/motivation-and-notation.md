# Research motivation, negative results and notation

## Origin of the investigation
LuchClock was developed as an embedded tower-clock controller with encoder observation and a web interface. On 30 November 2026, refreshing the web interface on firmware 1.20-dev coincided with an "Observation interrupted" state and loss of the inferred hour, while uptime continued and encoder readings remained unchanged. This was an application timing and state-observation problem, not initially a throughput benchmark. A synchronous HTTP handler was suspected of blocking the cooperative application loop. A stopped-observation gap of at least 500 ms was relevant to the original state logic. The research therefore sought bounded application service latency and a defensible explanation of network stalls.

Asynchronous HTTP was investigated during the initial controller development. Yielding to Wi-Fi does not restart the application loop; asynchronous transport can avoid application-level waiting but does not by itself correct SDK resource ownership or radio scheduling. The subsequent UDP and minimal HTTP experiments isolated network behavior from clock mechanics. The original controller was not the target of later binary patches.

## Negative results and revised hypotheses

| Intervention or hypothesis | Observation | Interpretation |
|---|---|---|
| Replace synchronous HTTP with asynchronous transport | Network investigation continued in isolated UDP and HTTP benches | Application architecture alone did not establish the cause of network tails |
| External Internet path as sole cause | Local radio and SoftAP experiments still exhibited delays | Internet routing is not necessary for the observed phenomenon |
| Higher PHY rate is always preferable | Fixed 24 Mb/s delivered 274/300 versus 300/300 at 6 and 12 Mb/s | Throughput and reliability are different objectives |
| SDK306 substitution | WPA2 integration unsuccessful in tested build | Not a validated replacement; not a universal SDK306 defect |
| TX pool exhaustion explains all tails | M69 reduced retention records 27 to 2; tails remained | Multiple mechanisms |
| Slow lwIP SYN processing | M70–M72 showed fast processing after observed ingress | Does not explain pre-air delays |
| Disable Windows background scan | Native WLAN API readback confirmed disabled; four-request burst persisted | Setting alone did not eliminate observed bursts |
| Wait 210 seconds after association | Short run clean; later A10000 contained another burst | Association-age control is not a permanent cure |
| PP queue5 independent stall | M79 two long waits ended after predecessor completion | No independent queue defect demonstrated in those cases |
| Beacon alone causes DATA stall | Beacon itself was delayed | Shared transmit-opportunity hypothesis remains plausible |
| All residual delay is RF interference | Direct CCA/NAV unavailable | Not established |

Historical observations are drawn from project notes and prior experiment discussions; not every early event has independently reprocessed raw evidence. Failed builds and unsuccessful interventions are not silently excluded from the narrative.

## Notation and definitions

| Symbol / term | Definition |
|---|---|
| N | Number of measured requests in a run |
| T_conn | curl time_connect, elapsed from request start to TCP connection completion |
| T_first | curl time_starttransfer, elapsed from request start to first response byte |
| T_total | curl time_total, elapsed from request start to completion |
| Q_p | Empirical p-th percentile, linear interpolation at index (N-1)p/100 |
| n_100 | Count of requests with T_total strictly greater than 100 ms |
| SC | 16-bit IEEE 802.11 Sequence Control: 12-bit sequence number and 4-bit fragment number |
| delta | (SC_current - SC_previous) modulo 65536; cyclic comparison specific to examined SDK path |
| PP / LMAC | SDK packet-processing and lower MAC boundaries |
| EB | SDK transmit buffer/descriptor object, not necessarily one TCP segment |
| RTO | TCP retransmission timeout, distinct from MAC retry timeout |
| TBTT / TSF | Target beacon transmission time / timing synchronization function |
| CCA / NAV | Physical clear-channel assessment / virtual carrier-sense reservation |
| A1200 / A10000 | Benchmark series of 1200 / 10000 requests |
| Mxx Rn | Experimental build identifier and revision, not a standardized SDK version |
| WAIT210 | Intended 210-second association-age control; earlier scripts did not always anchor it to actual association |
| FULL | Full radio capture rather than pair-filtered capture |

Units: ms = milliseconds; µs = microseconds; Mb/s = megabits per second (not MB of memory); dBm = logarithmic transmit power. MAC ACK is not TCP ACK. Observed air time is not necessarily the first actual transmission when capture coverage is incomplete.
