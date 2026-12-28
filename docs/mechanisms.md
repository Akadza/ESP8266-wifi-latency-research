# Mechanisms and evidence classification

| Mechanism | Evidence | Classification | Modification status | Unsupported extrapolation |
|---|---|---|---|---|
| TX descriptor retention / transient exhaustion | M60 alloc NULL; M61 46 alloc failures early in A600; M65–M68 8-slot records; recovery observed | **Observed** | M69 selected-copy suppression reduced one problematic class | Not all delays or a proven permanent leak |
| Broadcast ARP and NetBIOS forwarding in one-client AP | Records of long redundant copies and M69 before/after | **Observed and mitigated in narrow case** | M69 restricts selected copies; no global broadcast disable | Not safe to generalize to multi-client AP or normal routed use |
| 802.11 Sequence Control boundary retry | M73 R1 rejection with retry at 4095→0; R2 acceptance with guarded cyclic comparison | **Observed in fingerprinted SDK305 build** | Linked-only patch, flash readback required | Not a generic patch across ESP8266 versions |
| UART diagnostic backpressure | M75 UART-correlated latency vs. M75 R2 bounded queue | **Observed in this test** | Nonblocking bounded reporting used | Not the source of every spike |
| Windows client off-channel/PM probing | Connect clusters with delayed first observed SYN, Probe/PM transitions, fast air SYN→SYNACK | **Strong correlational evidence** | No vendor OS/driver fix established | No proof of a specific Windows driver defect |
| RX ingress and lwIP processing | M72 descriptor tracking, matched target ingress/egress | **Negative finding for tested packets** | No unnecessary lwIP changes | Does not exclude every future packet/SDK state |
| PP queue5 waiting | M79 two long cases correlated with predecessor completion, rapid subsequent LMAC admission | **Mechanism observed** | No queue scheduler rewrite | Not an independent PP bug in those cases |
| MAC transmit delay near Beacon | M78/M79 long EnableTransmit→TX_START/Done spans; delayed Beacon and fast following TCP TX | **Correlation, location observed** | No unverified MMIO changes | CCA/NAV interference causality not proven |
| ACK/CTS timeout & MAC retry | SDK completion status and air retry fragments | **Observed** | No universal retry-limit tweak | Retry count != observed frame count; cannot infer loss rate directly |
| MAC-ACKed response absent from Windows TCP | M76/M78/M79 identity matches, first response captured in air, TCP retry later | **Observed mismatch; interpretation probable** | No client OS remedy implemented | MAC ACK alone never proves host TCP receipt |
| SDK306 WPA2 association | M1/M2 present; M3/M4 absent in contemporary problematic test | **Observed in specific experiment** | Returned to SDK305 WPA2 bench; OPEN used only for diagnosis | Does not prove SDK306 unusable in all configurations |

**Decision rule:** Do not create a new vendor-stack patch without a reproduced fault, proven ABI guard, demonstrable improvement under matched conditions, and no regression of motor/encoder local safety. The research phase ended with unresolved causal questions explicitly recorded.

### Additional historical case-level observations

The M71 R3 A1200 experiment returned 1,200/1,200 HTTP 200 without observed TX pool exhaustion. Request 465 involved eight observed SYN retries and an AP SYN-ACK 72.367 ms after the first observed frame; SDK Ethernet ingress followed the last observed retry by approximately 0.12 ms. Requests 743–746 exhibited excess Windows-to-first-observed-SYN intervals of approximately 182–309 ms with PM/Probe activity; air SYN-to-SYN-ACK intervals were approximately 2.8–2.9 ms. Request 784 had an over-air SYN-ACK after 2.309 ms, not observed in the Windows TCP capture until retransmission roughly one second later. The M71 linked path also revealed that hostap input and lwIP Ethernet input execute through separate asynchronous callbacks, motivating M72's bounded correlation and callback gate.

M73 R1 A10000 returned 10,000/10,000 HTTP 200. Its six >100 ms requests were 6312–6315, 6693 and 8716. The last two were separately correlated to retransmissions after approximately 222 and 219 ms, respectively. Five observed wrap retry frames following SC fff0 had no matched SDK Ethernet delivery; authenticated radio coverage was imperfect. This motivated the guarded cyclic comparator. These observations describe recorded cases, not a reconstruction from the public timing rows alone.
