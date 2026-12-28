# Research artifact changelog

## 0.3 — 2026-12-28

- Redesigned six reproducible figures, including an ordered final M79 latency timeline and normalized PHY event comparison.
- Added a public end-to-end M79 laboratory replication guide and corrected the runner's SoftAP endpoint and association checks.
- Removed dependencies on unavailable private archives from reader-facing reproduction instructions; separated public numerical evidence from historical packet-level findings.
- Retained only the final firmware and its required source, setup and test tools.

## 0.2 — 2026-12-28

- Expanded scientific manuscript, motivation, negative results, chronology and interpretive limitations.
- Added 58-log timing-only archive (126,415 observations), preserving three non-200 records.
- Independently reproduced all 22 selected HTTP summary rows and all 14 PHY rows; exported 6,000 MAC/UDP intervals.
- Regenerate five publication plots from public data with pinned analysis dependencies.
- Published sanitized M79 source, 27-wrap linker config, host fixtures and historical patch/verification workflow. Host suite and five Python tests passed; no target validation of redacted snapshot.
- Raw radio and enterprise data, vendor binaries and Wi-Fi credentials remain private.
- Restored the byte-exact unmodified M66TraceCore header, added an archival byte manifest and a private local-copy configurator that preserves all SDK/linked-image gates. Configuration smoke test passed; target compilation is outstanding.
