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
