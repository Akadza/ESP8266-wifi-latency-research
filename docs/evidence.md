# Evidence provenance

The repository publishes three classes of evidence, with different reproducibility levels.

| Evidence | Public material | What can be independently checked |
|---|---|---|
| HTTP timings | [126,415 individual rows](../data/processed/http-measurements.csv.gz) and [58 run summaries](../data/processed/all-http-runs.csv) | Counts, status, percentiles, tails, all HTTP figures and 22 selected summaries |
| STA PHY experiments | [6,000 intervals](../data/processed/phy-events.csv), [14-row comparison](../data/processed/phy-udp-tests.csv) | UDP delivery indicators and MAC event totals; settings are recorded experimental labels |
| M79 beacon correlations | [Six case measurements](../data/processed/m79-beacon-cases.csv) | Published interval comparisons, not independent packet matching |
| Historical mechanisms | [Chronology](chronology.md), [mechanisms](mechanisms.md), final diagnostic source | Reported observations and implementation; original packet-level captures are not public |

All 58 available standalone HTTP timing logs were normalized, preserving two non-200 records in test54-A and one in SDKCompare-306-P. The 22 selected aggregate rows matched to within 0.0000011 ms. The PHY delivery and four principal MAC totals were independently recomputed from normalized intervals and matched all 14 comparisons. Interrupted or misconfigured PHY trials are excluded from that comparison and identified in [the PHY study](phy-rate-study.md).

The recorded six beacon cases are based on the original experiment's correlation work. They are not a new independent packet-level reanalysis. The public numerical inputs are sufficient to rebuild the plots; they are not a release of every historical raw observation.
