# An Experimental Investigation of Wi-Fi and TCP/IP Latency in ESP8266

Technical preprint, December 2026. Research account: Akadza. Not peer reviewed.

## Abstract
Intermittent latency in an ESP8266 embedded controller was investigated using UDP delivery measurements, HTTP timing, SDK instrumentation, linked-image inspection and synchronized 802.11 and host captures. Three embedded-side mechanisms were identified and mitigated: transmit descriptor retention, incorrect cyclic sequence-control comparison and blocking diagnostic output. Residual delays were associated with client behavior, MAC retries and hardware scheduling. In the final M79 run, all 10,000 HTTP requests returned status 200; median latency was 23.268 ms, p99 was 38.444 ms, and nine requests exceeded 100 ms. The maximum was 2297.084 ms. The investigation does not establish a universal latency bound.

## Introduction and motivation
The investigation originated in a tower-clock controller, not a synthetic throughput benchmark. On 30 November 2026, refreshing the web interface coincided with an interrupted encoder-observation state and loss of inferred hour without reboot or changed encoder readings. The initial hypothesis concerned synchronous HTTP blocking a cooperative application loop. Asynchronous transport was investigated, followed by isolated network experiments to distinguish application scheduling, SDK resource retention and radio behavior. The objective evolved from preserving controller timing to identifying and mitigating distinct network latency mechanisms.

See [motivation, negative results and notation](../docs/motivation-and-notation.md) for the intervention ledger and definitions.

## Research questions
1. Which PHY settings improve delivery in the tested environment?
2. Which delays originate inside the embedded network stack?
3. Can version-specific interventions remove identified mechanisms without changing the production controller?
4. Which residual delays can be localized but not causally explained?

## Methods
Early station-mode UDP experiments varied PHY, outbound rate and transmit power. Later single-client SoftAP experiments used Arduino ESP8266 core 3.1.2, NONOS SDK 3.0.5, 80 MHz CPU, WPA2 and channel 1. HTTP timing was measured using curl. Connect, TTFB and total are distinct metrics. SDK hooks recorded descriptor generations, ingress, PP, LMAC, transmit enable, MAC start/completion and TCP retransmission. Serial timestamps and packet captures were correlated by TCP sequence/acknowledgment, ports and frame identifiers. WPA2 authentication was checked locally. Missing monitor frames were not assumed to be missing transmissions.

## Results
### PHY experiments
Tests 50–52 compared b/g/n, power and fixed OFDM rates. At 10 dBm, fixed 6 and 12 Mb/s each delivered 300/300 UDP datagrams, while 24 Mb/s delivered 274/300. The 6 Mb/s run had fewer reported ACK timeouts than 12 Mb/s (101 versus 315); these counters are historical journal values. A longer 6 Mb/s run delivered 1200/1200, under changed capture/channel conditions. No universal optimum is inferred.

### Early HTTP baseline
M58–M61 demonstrated occasional approximately one- to two-second tails even with successful HTTP delivery. See the early HTTP CSV for individual runs. The investigation progressed from application-level timing to resource ownership and SDK boundaries.

### Descriptor retention
M69 restricted selected forwarding paths in a single-client SoftAP. In the M68 R3 versus M69 R1 comparison, long descriptor/queue records decreased from 27 to 2, while both completed 1200 requests. This is a mechanism-specific observation, not a 92.6% reduction in all latency.

### Sequence-control rollover
M73 R1 observed retry-marked frames rejected at the 4095-to-0 boundary. A guarded linked-image patch in M73 R2 used cyclic 16-bit ordering: delta = (current - previous) modulo 65536; newer iff 0 < delta < 32768. Equal retries remained rejected. The result is specific to the examined SDK path and is not a general 802.11 replay policy.

### Observer effect
M75 R2 removed blocking UART reporting. The prior 20 UART-correlated >50 ms cases were absent in the next run. Other latency classes remained. Diagnostic builds consume memory and change timing.

### Hardware scheduling and client effects
M78 separated PP-to-LMAC, enable-to-start and completion. M79 recorded 13 long TX cases: six associated with delayed beacon transmission, five dominated by ACK/CTS retry events, two waiting for a preceding descriptor. In the latter cases queue progress followed descriptor release. Beacon and TCP resumed close together; CCA/NAV were not measured directly. The observed association does not establish that beacon scheduling causes the wait.

In M79 request 756, the first HTTP response and a MAC retry were observed with authenticated CCMP, followed by ACK frames addressed to the ESP. The response was absent from the Windows TCP capture. The ESP retransmitted after TCP RTO and the client acknowledged the later response. This supports a receive-path hypothesis but does not identify a driver or firmware defect.

## Discussion
The ten A10000 runs all returned 10,000 HTTP 200 responses each. Their p99 values were approximately 38–43 ms, with 6–12 requests above 100 ms per run. These are observational results, not randomized treatment comparisons. Client association age, RF conditions and instrumentation changed. Success in a finite run is not proof of reliability in deployment.

## Limitations
Single principal hardware/client setup; incomplete monitor coverage; unknown CCA/NAV state; proprietary SDK internals; nonuniform instrumentation; historical MAC counters not all independently recomputed; no independent replication. Public raw radio captures are withheld for privacy. This is not a production firmware release.

## Conclusion
The evidence supports three specific embedded-side mitigations and localization of remaining delays. Further SDK changes are not justified without a demonstrated defect. ESP32 should be investigated separately using the same measurement definitions.

## References and evidence
- [Early PHY data](../data/processed/phy-udp-tests.csv)
- [Early HTTP data](../data/processed/early-http.csv)
- [Long HTTP runs](../data/processed/a10000.csv)
- [Evidence provenance](../docs/evidence.md)
- [Arduino ESP8266 core 3.1.2](https://arduino-esp8266.readthedocs.io/en/3.1.2/)
- [Espressif NONOS SDK](https://github.com/espressif/ESP8266_NONOS_SDK)
