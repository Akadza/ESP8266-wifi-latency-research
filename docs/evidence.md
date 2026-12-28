# Evidence provenance

The desktop archive LuchClock-async-trace.zip contains 1,096 entries. The early HTTP table was recomputed from twelve individual M58–M61 curl logs. UDP delivery totals were checked against original receiver SUMMARY records; MAC interval counts and configuration labels in the PHY table are historical journal values, pending independent serial recomputation. The interrupted 52e run and misconfigured runs are not included in the comparison. The first 50a receiver missed the first 233 packets; this is not evidence of radio loss. The first 51c run used the wrong power setting. The final 52e run used a different channel and monitor, preventing a clean causal comparison. Raw captures and credentials are withheld from public release.

## Expansion in v0.2

All 58 standalone HTTP logs in the desktop archive were parsed to timing-only public data, preserving failures. All 22 selected M66–M79 aggregate values matched to within 0.0000011 ms. The two non-200 records in test54-A and one in SDKCompare-306-P are retained. The six-case beacon table is derived from the contemporary M79 correlation ledger and is not an independent packet-level reanalysis in this publication step.
