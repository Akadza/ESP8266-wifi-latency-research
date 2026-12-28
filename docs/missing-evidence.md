# Remaining evidence gaps

The complete desktop archive has been received and the 58 standalone HTTP timing logs are now processed. The public dataset is sufficient to independently recompute the HTTP statistical tables and distributions. Receiver totals and MAC counters for all 14 selected tests 50–52 were independently recomputed from 6,000 original interval records and receiver sequence indices. All matched the ledger.

Remaining scientific limitations:

- Early controller, UDP and packet-level findings are partly preserved in historical documentation, not uniformly reprocessed from all original capture files.
- Raw PCAP and serial telemetry are private, so third parties cannot independently verify every individual MAC/SDK correlation solely from this repository.
- No direct calibrated CCA/NAV or RF energy measurements; no randomized channel comparison, independent hardware replicate or validated Debian client comparison.
- Sanitized M79 source passes host-level tests, but requires fresh local configuration, strict linked-image verification and actual target validation; the public copy is not bit-identical.
- Formal author details, release license and external review are separate decisions. No claim of peer review or universal real-time guarantee is made.
