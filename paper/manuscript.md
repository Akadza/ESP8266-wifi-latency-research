# An experimental investigation of Wi-Fi and TCP/IP latency in the ESP8266

**Technical research preprint — December 2026 — version 0.2**

*Research record: Akadza / LuchClock development; formal author list and institutional affiliation to be confirmed.*

## Abstract

**Background.** Clock-controller prototypes using the ESP8266 showed highly variable TCP/HTTP latencies despite normal short responses and correct local application behavior. A delayed request can arise at numerous non-equivalent boundaries, including the client network stack, radio transmission, Espressif's NONOS SDK, lwIP, and embedded serial diagnostics. **Methods.** We combined controlled PHY/power/packet-size comparisons, one-client SoftAP experiments, Windows and radio PCAPNG, WPA2 CCMP verification, TCP four-tuple/sequence matching, target-side allocation and RX/TX instrumentation, Xtensa disassembly, static linked-code guards, and host tests. In the archived M66–M79 subset, 22 completed HTTP experiments were recalculated from original curl timing logs. **Results.** All 113,230 requests within that selected subset returned HTTP 200, but long-tail latency persisted. A broader timing-only archive contains 126,415 requests across 58 logs, including three without HTTP 200 (two in test54-A, one in SDKCompare-306-P). Distinct mechanisms were found: transient TX-buffer/descriptor occupancy, a non-cyclic ordering problem for cyclic 802.11 sequence control at the 4095-to-0 boundary, serial reporting backpressure, off-channel client behavior, and hardware MAC scheduling delays. For M79 (n=10,000), median end-to-end HTTP timing was 23.268 ms, p99 was 38.444 ms, 9 observations exceeded 100 ms, and the maximum was 2297.084 ms. **Conclusions.** Observed delays cannot be attributed to a single radio or SDK defect. Several embedded-specific issues can be mitigated, but MAC-acknowledged transmissions that never reach the client TCP capture, channel occupancy, and undocumented MAC scheduling remain incompletely observable. Results apply to the stated bench conditions, not to production deployments or ESP32 hardware.

**Keywords:** ESP8266; 802.11; lwIP; NONOS SDK; MAC retransmission; transmit descriptors; embedded networking; SoftAP; latency; reproducibility; reverse engineering.

## 1. Introduction

The original controller profile showed an HTTP handling interval of roughly 1 s with a comparable gap in encoder polling. The design concern was not merely UI responsiveness, but the independence of timing-sensitive local control. The historical symptom was an interrupted encoder-observation state after web refresh; the diagnosis was pursued through isolated application and network experiments. See [motivation and notation](../docs/motivation-and-notation.md).

A networking fault in an embedded controller is consequential not only when the network request fails but when network processing interferes with time-critical local operations. The underlying application was a tower-clock controller with encoder feedback and motor safety logic. The research firmware was separated from the controller: a bench-only HTTP endpoint and isolated network, with the motor disconnected. The objective was to determine where substantial delays arose, distinguish intrinsic SDK defects from wireless and client behavior, and avoid moving speculative modifications to the production controller.

We reject the premise that a single maximum response time measures the radio alone. An HTTP timing total comprises local client scheduling, connection establishment, request dispatch, the embedded stack's response, radio transmission, client reception, and TCP retransmission. Intermittency makes observer effects especially consequential: adding a tracing statement can create a stall that was not present in the original workload.

### Research questions

- **RQ1:** Which observed latency components occur before ESP SDK ingress, inside SDK/lwIP, after enqueueing a packet, or after successful hardware transmission?
- **RQ2:** Can the ESP8266 transmit descriptor and buffer management cause repeatable latency even with an otherwise healthy HTTP handler?
- **RQ3:** Does the vendor's handling of cyclic 802.11 Sequence Control at rollover mishandle genuine retransmissions?
- **RQ4:** Which measured delays are introduced by UART diagnostics or by the client Wi-Fi stack, and which remain in the MAC/radio environment?
- **RQ5:** Do fixed PHY rate, transmit power, and SDK version comparisons identify a conditional operating point without overstating generality?

## 2. System, instrumentation and experimental conditions

### 2.1 Distinct phases and network topology

Early UDP and rate experiments used the ESP8266 as **STA** attached to an access point and observed four logical traffic legs: Windows→AP, AP→ESP, ESP→AP, AP→Windows. Later SDK internals experiments used the ESP8266 as a **single-client SoftAP** with one Windows Realtek-based USB client. The listening Ubuntu monitor adapter was a separate receiver; Ubuntu was **not** the HTTP client. These phases are not interchangeable. External AP relaying changes forwarding, TX queue architecture, and possible interfering stations. Open SSIDs used briefly to diagnose SDK306 WPA2 failure were restricted to a motor-disconnected lab.

The later SoftAP baseline was ESP8266 Arduino core 3.1.2, Espressif NONOS SDK 3.0.5 (b29dcd3), 80 MHz CPU, 26 MHz crystal, 4 MiB flash, DIO40, 32 KiB cache / 32 KiB IRAM MMU option, MSS 1460, 802.11g, 6 Mb/s AP fixed-rate API, approximately 10 dBm requested TX power, sleep disabled, channel 1, WPA2-CCMP, one station, and a 1,072-byte HTTP response containing 973 payload bytes. These values describe the SDK305 SoftAP bench; earlier tests varied mode, channel, power and SDK and must be cited individually.

### 2.2 Measurement channels

**Host:** PowerShell/curl.exe produced request ID, status, connect, first-byte and total times. Windows PCAPNG recorded TCP sequence/acknowledgment/flags/payload lengths and retransmissions. **Observer:** Monitor-mode Ubuntu captured radiotap/802.11 frames, MAC retry flags, ACK/RTS/CTS, EAPOL/WPA2, PM/probe and beacon frames; a capture filter or driver blind spot could omit valid transmissions. **Target:** UART measurements and added guarded SDK hooks reported SYN ingress, ethernet/glue exit, allocation and recycle generations, PP descriptors, LMAC, TX status, TX_START/TX_SUCCESS, and selected beacon events. **Static verification:** linked ELF map/nm/objdump, version/hash guards, instruction offsets, IRAM boundaries and host C++/UBSan tests.

WPA2 decryption was checked through handshake material and CCMP authentication in private offline processing. Private keys and raw decrypted material are intentionally absent from the public repository. MAC ACK identifies a link-layer acknowledgment; it does not mean the host kernel delivered the corresponding TCP data. A missing frame in an independent radio capture may be a monitor loss rather than a failed transmission. Clock domains required packet-correlated offset/drift fitting rather than subtraction of unrelated timestamps.

### 2.3 Workloads and statistics

Earlier experiments included P30, A600, A1200 and independent UDP echoes (64 or 1,072 bytes). Later A10000 runs used up to 10,000 sequential HTTP requests, a nominal inter-request pause, a confirmed association and a WAIT210 period intended to reduce initial scan interference. The WAIT210 start condition changed across script revisions and was subsequently based on association confirmation. We report the exact run label; any claim that it entirely removes scanning would be false.

For the 22 archived M66–M79 HTTP series the analysis tool parses every `-http.txt` member, recognizes UTF-16 PowerShell BOMs, retains request/status/timing columns and calculates percentiles by linear interpolation of ordered samples at position `(n - 1) × p/100`. All performance results below refer to **curl total time** unless explicitly labeled `connect` or internal SDK interval. The study selected the available completed runs; it is not a randomized sample of ESP8266 operating conditions.

## 3. Chronology and methodology

### 3.1 Controller-level timing and early network fault isolation

Controller profiling preceded the specialized network sketches. The early experiments compared web handling with the control loop, examined serial/Wi-Fi/NTP behavior, and gradually moved to synchronized Windows, wired/virtual Ethernet, radio and target traces. Tests in the 40s established that a slow Windows measurement could reflect client scheduling, packet forwarding, or radio capture incompleteness, not just embedded execution. A special UDP echo endpoint separated application dispatch from transport. The early historical files retain repeated/aborted runs and important negative findings.

### 3.2 PHY-rate and power experiments 50–52

The experiment varied 11n/11g/11b mode, requested TX power and fixed outbound OFDM rates. In a 300-datagram run at nominal 10 dBm, 11g auto delivered 299/300 with 496 ACK-timeout events; 11g fixed 6 Mb/s delivered 300/300 with 101; fixed 12 Mb/s delivered 300/300 with 315; fixed 24 Mb/s delivered 274/300 with 1,176. All 14 PHY rows were independently checked against 6,000 original serial interval records and 5,968 observed unique UDP replies. MAC counts are broad experiment-interval counters and can include management frames: neither the ratio to UDP successes nor the event count is a packet error rate. The 52e 1,200-datagram 6 Mb/s run delivered 1,200/1,200, but took place on channel 8 using another monitor adapter and showed a higher ACK-timeout count than 52b. The tested fixed 6 Mb/s setting was a **conditional choice** for that bench, not the theoretical or globally optimal Wi-Fi rate. Earlier 11b at 10 dBm also had favorable results; it remains a separate mode with different PHY tradeoffs. See [PHY study](../docs/phy-rate-study.md).

![PHY delivery and MAC events](../figures/phy-delivery.svg)

### 3.3 MAC events, PP pool, and SDK comparisons 53–65

Test 53 demonstrated 1,200/1,200 UDP echoes alongside two approximately 1.25 s host round trips despite roughly 1 ms local PHY→SDK passage for matched frames. Tests 54–61 moved to MAC event callbacks, PP descriptor allocation/recycle lifetimes, SDK-specific reconstruction, and minimal comparison builds. A first unexpected source of delay was the interaction between slow data frames, retransmission, and a bounded pool of eight TX descriptors. In M60 B600, an `esf_buf_alloc(type1)` returned NULL and the subsequent output path returned an error; delivery recovered after about 524 ms. M61 observed transient failures (46 NULL in the reported 600-request full run, concentrated early) and eventual resource recovery. These observations did not establish a permanent leak.

A minimal no-custom-wrap comparison used the 2019-era SDK, NONOS SDK305 and experimental SDK306. A SDK306 OPEN test was performed to bypass an unresolved WPA2-handshake failure in that SDK build; it should **not** be promoted as a safe substitute for the WPA2 configuration. One SDK306 OPEN A600 run had 600/600 HTTP 200 and a maximum 2276.414 ms, with a notable early HTTP response retransmitted after approximately 2.3 s despite a fast initial response in the air. SDK305 OPEN short P30 also had early second-scale delays, but the small, differently timed sample was not evidence that SDK306 outperformed SDK305.

### 3.4 M62–M69: descriptor lifecycle and controlled copy mitigation

M62–M68 reconstructed individual TX descriptor generations and queue state. Significant occupancy was found in redundant broadcast-related paths under a one-client SoftAP setup. The M69 intervention prevented forwarding selected copies of broadcast ARP requests and NetBIOS UDP137/138 to the only associated client while preserving necessary local delivery. It **did not** globally suppress DHCP, ARP replies, unicast or the ESP's own traffic. Comparing selected M68 R3 and M69 R1 A1200 runs, long TX queue/holding records fell from 27 to 2, about a 92.6% reduction in that specific diagnostic class; pool peak was 5/8 in both runs and allocation failures zero in those runs. Rare long HTTP requests persisted. Thus TX retention was one real mechanism, not the unique explanation for every latency spike.

### 3.5 M70–M72: incoming SYN residence and task boundaries

Instrumented Ethernet/lwIP ingress demonstrated that most bursty connect delays were **not** spent processing SYN inside lwIP. M72 R1 initially failed a linked callback-pointer gate; R2 used a narrowly audited task-context pointer redirection and continuous consistency checks rather than an unvalidated ISR patch. M72 R2 logged matched RX descriptor transfers with no missing records in the cited runs. In its A1200 test, four consecutive slow connections had roughly 163–337 ms between Windows SYN observation and the first matched over-the-air SYN, but only around 2–5 ms of observed air SYN→SYN-ACK once the packet appeared. In a 10,000-request M72 test, the same class recurred despite waiting past the earliest association period. Disabling Windows background scan through an available WLAN API did not eliminate the burst class; a domain policy prevented the alternate global netsh configuration. The evidence supports client-side/off-channel behavior but not a specific driver bug.

### 3.6 M73 R1/R2: cyclic Sequence Control

A SDK305 path compared 802.11 Sequence Control against the previous value as an ordinary non-cyclic ordering. A retry-marked frame following sequence 4095 with next sequence 0 could be misclassified. A targeted cyclic comparison is `delta = uint16_t(current_sc - previous_sc); newer = (delta != 0 && delta < 0x8000)` when applied to the correct 16-bit Sequence Control representation and the validated SDK context. The patch was applied only to a fingerprinted linked image with stock-byte verification, binary diff, target-specific gate and flash readback; SDK archives were never silently modified. In M73 R2 a comparable wrap-boundary retry was delivered; ordinary duplicate retries remained rejectable. This was not a generic ESP8266 firmware upgrade, and the available A10000 measurements do not show elimination of all slow requests.

### 3.7 M75 R1/R2: measurement-induced UART latency

M75 expanded TCP identity matching (SYN, ACK, GET, response) and found some 50–100 ms delays adjacent to verbose UART output. A nonblocking bounded line queue in M75 R2 removed the measured >50 ms UART-correlated group while preserving other failures and delays. The companion A10000 run remained 10,000/10,000, but its maximum was 416.187 ms versus 334.848 ms for M75 R1; direct before/after median speedups were neither claimed nor supported. UART backpressure was a **separate, correctable instrumentation artifact**.

### 3.8 M76–M78: transmit scheduling and TCP recovery

M76 tracked PP queue5, LMAC, TX completion queue and descriptor generations. Two notable ~2-second events showed first HTTP responses that were observed in the radio (at least one MAC-ACKed) but absent from Windows TCP capture until retransmission. M77 added completion status and TCP retransmission observations. M78 added IRAM hooks at PP fetch, LMAC handoff, hardware EnableTransmit and enqueue-TX-Done. Long events were localized predominantly between EnableTransmit and completion, not to a long lwIP queue. Capturing all 802.11 traffic in M78 FULL did not reveal a persistent unrelated transmitter in most measured long intervals, but it could not observe un-decodable energy, hidden nodes, all CCA conditions or omitted beacons. A slow client receive-path event persisted. This phase did not prove that the ESP or Windows was individually defective.

### 3.9 M79: completion of the multi-boundary experiment

M79 combined 27 linked hooks including hardware TX events and bounded histories. In the archived 10,000-request run, target diagnostics reported 20,001 tracked TX operations, 880,551 hardware events, 13 detailed long TX records, 39 ordinary controls, no TX allocation failures, peak pool occupancy 3/8, and one recorded ESP TCP RTO. The HTTP timing dataset contained 9 requests above 100 ms and one maximum of 2297.084 ms. Six long transmissions began in close temporal proximity following delayed Beacon events. In two other cases, PP queue5 waited for an outstanding hardware descriptor and admitted the next packet promptly after the predecessor completed. Five observed long TX intervals had ACK/CTS retry events. These categories are properties of the **recorded long TX subset**; they do not characterize all radio transmissions.

The multi-second request #756 was examined with SDK serial events, Windows TCP and authenticated WPA2 frames. A first HTTP response was observed on the radio (including a MAC retransmission and ACK frames addressed to the ESP), but was not observed as accepted TCP data in Windows. After a later TCP retransmission, the client acknowledged the response. This supports a receive-side/acknowledgment-path hypothesis but cannot isolate driver firmware from OS processing. The six Beacon-correlated long events showed delayed Beacon intervals above a nominal 102.4 ms and TCP transmission following the Beacon within milliseconds. The historical event ledger is reproduced in the [six-case table](../data/processed/m79-beacon-cases.csv); these intervals are not newly computed from raw packet captures in this release.

![Beacon-linked waits](../figures/beacon-timing.svg) Direct CCA/NAV status and RF energy were not captured; an overloaded medium and a common hardware scheduling delay cannot be distinguished conclusively.

## 4. Quantitative findings

### 4.1 Complete archived M66–M79 subset

The accompanying `data/processed/http-benchmarks.csv` includes **22 selected completed runs from the research handoff**: 11 runs with exactly 1,200 requests, one P30 gate, and 10 runs with 10,000 requests (counts should always be read from the CSV rather than inferred from the label). The total is 113,230 measured requests, all HTTP 200; **139** exceeded 100 ms and **526** exceeded 50 ms. These counts sum across firmware variants, unequal lengths, changing instrumentation, different association periods, and a full-capture configuration. They are **not a controlled pooled failure-rate estimate**.

The selected later 10,000-request runs include:

| Version | HTTP 200 | Median (ms) | p99 (ms) | Maximum (ms) | >100 ms |
|---|---:|---:|---:|---:|---:|
| M72 R2 WAIT210 | 10,000/10,000 | 18.476 | 39.037 | 365.392 | 7 |
| M73 R1 | 10,000/10,000 | 18.675 | 39.737 | 397.637 | 6 |
| M73 R2 | 10,000/10,000 | 18.563 | 39.748 | 352.684 | 12 |
| M75 R1 | 10,000/10,000 | 19.660 | 41.470 | 334.848 | 8 |
| M75 R2 | 10,000/10,000 | 19.735 | 39.639 | 416.187 | 12 |
| M76 R1 | 10,000/10,000 | 21.149 | 42.424 | 2335.832 | 9 |
| M77 R1 | 10,000/10,000 | 22.675 | 41.892 | 345.758 | 8 |
| M78 R1 | 10,000/10,000 | 23.081 | 38.053 | 345.303 | 8 |
| M78 FULL | 10,000/10,000 | 23.837 | 42.500 | 1033.798 | 9 |
| M79 R1 | 10,000/10,000 | 23.268 | 38.444 | 2297.084 | 9 |

![p99 latency across ten thousand request experiments](../figures/http-p99.svg)

![Requests with HTTP total greater than 100 ms](../figures/http-outliers.svg)





These later runs do not establish linear optimization progress: new hooks, memory use, host scan conditions, and outlier rarity differ. A single observed 2.3 s delay can dominate the maximum without changing p99 materially. A >100 ms request is a latency observation, not an HTTP failure.

### 4.2 Broader archive and negative results

The newly exported timing-only dataset comprises **58 individual logs, 126,415 request records and 126,412 HTTP 200 responses**. The remaining three status-000 records are two timeouts in test54-A (1,198/1,200), and one in the aborted SDKCompare-306-P probe. This inventory includes short, exploratory, multicast-stress and open-network runs. No aggregate latency percentile across them is interpreted as a controlled performance result. Blank connect/TTFB fields mean unrecorded, not zero. Test54-A had p99 996.241 ms, 393 requests above 50 ms, and a 5,013.079 ms maximum including timeouts. SDK305 A600 had p99 635.735 ms; SDK306 OPEN A600 had p99 265.175 ms and maximum 2,276.414 ms, while its OPEN R2 repeat had p99 30.922 ms. These large between-run differences support keeping security mode and association history explicit, not claiming a universal SDK ranking.

![Empirical distributions from the original timings](../figures/latency-distributions.svg)

### 4.3 Physical rate observations

The early PHY matrix supports 6 Mb/s as the best **observed** fixed 11g outgoing rate among 6/12/24 Mb/s on the selected bench. It does not show that greater TX power always improves reliability, nor that 6 Mb/s is optimum for another access point, hardware module, RF domain or application. Full numeric rows, including unsuccessful trials and corrected experimental labels, are in `data/processed/phy-udp-tests.csv`. MAC event counters include non-UDP traffic.

### 4.4 Packet timing decomposition

When possible, the analysis used the sequence of `Windows SYN → observed radio SYN → SDK ingress → lwIP → SDK output → air SYNACK → Windows SYNACK`, and similarly `GET → embedded HTTP generation → PP/LMAC/EnableTransmit → TX_START/Done → air DATA → client TCP ACK`. This decomposition prevents falsely attributing Windows-side seconds to lwIP. Inferred points and monitor-missing frames were annotated separately from directly recorded events.

## 5. Mitigations and their scope

| Intervention | Scope | What is supported | What is not established |
|---|---|---|---|
| M69 filtered one-client forwarding | Selected ARP/NetBIOS copies | Large reduction of a specific class of held TX records | End-to-end elimination of stalls; safe generic network filter |
| M73 R2 cyclic ordering | Fingerprinted SDK305 retry branch | Specific 4095→0 case delivered with duplicate rejection retained | Compatibility with other SDK builds; general correctness of binary patch |
| M75 R2 nonblocking UART | Serial reporting in bench firmware | Removes one class of measurement-induced wait | Fix for all MAC/client delays |
| M72/M76–M79 tracing | Lab-only capture and correlation | Assigns many stalls to pre-air client path or hardware TX phases | Proof of all CCA/NAV/driver causes |
| Fixed 6 Mb/s in early tests | Outbound STA PHY in selected conditions | Improved delivery among tested fixed rates | Universal optimum, control of peer's rate |

## 6. Threats to validity and alternative explanations

**Selection and sample size.** The longest tests had 10,000 requests, but slow events can cluster; 10,000 successes cannot establish absence of failures under other loads. Selected completed archives exclude some aborted trials and early network environments; readers must not extrapolate aggregate figures as population reliability.

**Instrumentation overhead and observer effects.** Additional hooks, UART reports and ring buffers altered RAM usage and timing. M75 demonstrated that serial tracing itself could cause latency. Comparison of two versions with different instrumentation is not controlled attribution.

**Non-equivalent network topology and operating mode.** STA with external AP and SoftAP with one client are qualitatively different. Some SDK comparisons used an open network because of handshake problems; open/WPA2 results are not directly interchangeable.

**Radio visibility.** Monitor adapters can drop frames, miss ACKs and fail to decode CCA-held medium energy or packets from other devices. Absence of frames during a quiet interval does not establish an idle channel. A MAC ACK does not prove subsequent TCP delivery. Windows PCAP sees the OS network stack, not the radio transceiver's entire history.

**Clock synchronization.** PCAP timestamps originate in multiple machines and interfaces. Drift/offset fits require multiple unique packet identities. Unmatched packets cannot be placed on a common absolute timeline with sub-millisecond certainty.

**Vendor internals.** The underlying NONOS firmware is partly closed. Hook targets, Xtensa assembly, internal structures and sequence-control semantics were verified only for fingerprinted compiled versions. Direct CCA/NAV was not established; no speculative MMIO writes were made.

**Interventions and control.** The physical test environment changed over days and working hours. No randomized channel-switch A/B trial was executed. Repeated observer activity and association scans can coincide with outliers; correlation is not proof of causation. Motor/encoder safety under this benchmark firmware was not revalidated.

## 7. Conclusion

The study found multiple independent causes and correlates of ESP8266 Wi-Fi/TCP latency rather than a single fault. Some are actionable inside the embedded SDK integration: unnecessary transmit retention, a specific cyclic sequence-control comparison, and blocking diagnostics. Remaining observed delays include client-side off-channel/receive effects, MAC retry/timeout behavior and hardware scheduling near delayed beacons. These remaining cases do not justify inventing a singular RF explanation: without direct CCA/NAV measurements or controlled RF isolation, mechanism attribution is incomplete.

For the later isolated one-client SoftAP workload, most requests completed within tens of milliseconds and all selected M66–M79 HTTP requests returned status 200. This is compatible with a network-dependent UI, but **does not by itself establish hard real-time safety**. The independent motor/encoder controller must remain fail-safe even during seconds-long radio or TCP operations. Future ESP32 work is a separate implementation and should be benchmarked without assuming its Wi-Fi tail latency will disappear.

## 8. Data/code availability and ethics

Aggregated timing data, a timing-only per-request archive, the extraction and figure-generation scripts and a sanitized snapshot of experimental source are provided. All 22 selected summaries were independently checked against the new timing-only archive. Raw WPA handshakes, session keys, enterprise identifiers, client MACs/IPs and unrelated over-the-air communications remain private. Underlying vendor SDK archives are not included. Firmware source has replaced embedded credentials with an explicit local placeholder, so the public snapshot is **not byte-identical** to the validated experiment build and cannot be flashed as-is. Rebuilds require independent binary fingerprint checks and local flash readback. See `docs/reproducibility.md` and `NOTICE.md`.

## References and primary evidence

1. Akadza, *LuchClock*, research branch `experiment/async-http`: [source](https://github.com/Akadza/LuchClock/tree/experiment/async-http).
2. Akadza, *LuchClock network test snapshots*: [contemporaneous evidence ledger](https://github.com/Akadza/LuchClock/blob/experiment/async-http/docs/network-test-snapshots.md).
3. Akadza, *LuchClock performance and PHY experiments*: [contemporaneous ledger](https://github.com/Akadza/LuchClock/blob/experiment/async-http/docs/09-performance.md).
4. ESP8266 Arduino core 3.1.2 documentation: [project](https://arduino-esp8266.readthedocs.io/en/3.1.2/).
5. Espressif Systems, *ESP8266 NONOS SDK*: [upstream repository](https://github.com/espressif/ESP8266_NONOS_SDK).
6. IEEE 802.11 MAC and physical-layer specifications (consult the applicable licensed standard for normative definitions).
7. Paxson et al., *Computing TCP's Retransmission Timer*, RFC 6298: https://www.rfc-editor.org/rfc/rfc6298.

**Publication note:** This is a technical research preprint based on bench records and a publicly documented methodology; not an externally replicated or peer-reviewed scientific result. Formal author details and licensing remain to be confirmed.
