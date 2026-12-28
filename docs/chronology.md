# Experimental chronology

| Phase | Question | Outcome |
|---|---|---|
| Initial controller profiling | Does network handling block controller work? | Isolated network bench to avoid actuator changes. |
| 40–45 | Radio vs Windows timing | Packet identity and clock alignment required. |
| 46–49 | UDP echo and MAC status | Separate application, SDK and radio timing. |
| 50–52 | PHY, power, fixed rate | 6 Mb/s favorable in tested STA setting. |
| 53–54 | Longer UDP runs | Rare long RTT despite short ingress path. |
| M58–M61 | SoftAP and TX descriptors | Seconds-long tails; transient resource pressure. |
| SDK comparison | 2019 SDK, 305, 306 | 306 WPA2 integration issue in tested build. |
| M62–M68 | Descriptor lifetime and SYN trace | Multiple mechanisms, not just pool pressure. |
| M69 | Gated forwarding mitigation | Long-hold records 27 to 2. |
| M70–M72 | RX queue and client scan controls | Delay often before first observed air SYN. |
| M73 | Sequence rollover | Guarded cyclic comparison. |
| M75 | UART backpressure | Nonblocking reporting. |
| M76–M77 | TX completion and TCP RTO | Localize rare retransmission episodes. |
| M78–M79 | MAC start and beacon history | Hardware wait localized; CCA/NAV unresolved. |

See the manuscript and interpretation for evidence limits. Early dates and individual build hashes remain incomplete.

## Earlier controller and minimal-network experiments (historical ledger)

The following records are based on the contemporary project journal rather than a new packet-by-packet reanalysis. They preserve the relevant negative results leading to the later SDK305 experiments.

| Test or phase | Observation | Interpretation |
|---|---|---|
| P01–P03, Dec 1 | Blocking web handling accompanied >1 s local polling gaps; P03-reset 116/120 completed | Local control scheduling and transport failures required separate investigation |
| P03-nettrace, Dec 2 | 179/180 successful, with incomplete response segments reported | Network behavior was not fixed by simple handler changes |
| P05 raw lwIP / ESPAsync | Async work investigated to preserve loop timing; transport failures remained in subsequent observations | An asynchronous API does not guarantee network delivery |
| Persistent WebSocket | Connection count decreased (3,237 to 601), but free heap declined (20,416 to 13,320 bytes) and observed RTOs increased (3 to 7) | Fewer connections did not independently demonstrate a reliability improvement |
| Second board | Similar rare stalls observed | Not confined to one original module |
| 25 | Minimal HTTP without controller/async libraries: 1,736/1,741 successful, 5 connect timeouts and 13 successful requests above 1 s | Original app libraries not necessary for the symptom |
| 30–34 | SDK 190703/191122 and MSS 536 vs 1460; 1,072-byte response split vs single segment | Fewer segments did not sustainably remove tail delays |
| 36 | ESP SoftAP: 888/888 HTTP; one second-scale SYN retry | Corporate AP not necessary |
| 37 | Windows mobile hotspot: 282/284 HTTP; two connect timeouts | Changing AP topology alone not sufficient |
| 38 | 280/282 HTTP, 15 successful >=1 s; MAC timeout counters recorded | Link TX status and TCP completion differ |
| 39 | 259/266 HTTP; matched RX0→RX1 max 9,767 µs, RX1→RX2 max 126 µs; diagnostic gaps | Logged RX stages did not explain seconds-long delay; missing trace limits inference |
| 40 | 243/254 HTTP; absent first SYN in both retransmission and no-retransmission groups | Monitor blind spots must not be interpreted as definitive loss |
| 41–45 | Payload-size tests and additional UDP/radio/host capture; test44 1,191/1,200 and test45 1,199/1,200 | UDP reduced TCP-specific effects but delivery was not perfect |
| 46–49 | Autonomous UDP and hardware event/ACK correlation | Some apparent ACK observations coincided with SDK timeout status; sender-side reception not proven |
| 50–52 | 14 selected PHY configurations; 6,000 intervals now reconstructed and checked | 6 Mb/s favorable conditionally; all 14 MAC interval sums verified |
| 53 | 1,200/1,200 UDP RTT; maximum 1,253.030 ms | Rare host RTT delay remains without HTTP |
| 54 | A1200 raw log: 1,198/1,200 HTTP 200 | Early performance and incomplete requests retained in public timing archive |

Original ledger: [performance experiments](https://github.com/Akadza/LuchClock/blob/experiment/async-http/docs/09-performance.md) and [network test snapshots](https://github.com/Akadza/LuchClock/blob/experiment/async-http/docs/network-test-snapshots.md). These are not a complete reconstruction of each numbered test: gaps are deliberate rather than inferred.
