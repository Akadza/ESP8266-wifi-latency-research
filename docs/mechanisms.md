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
