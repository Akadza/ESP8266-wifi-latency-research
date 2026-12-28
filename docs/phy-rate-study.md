# PHY mode, power and fixed transmit-rate experiments

## Scope and denominator

Tests 50–52 (December 2026) were **STA-mode** UDP echo tests. They used one datagram per second, alternating 64- and 1072-byte payloads, with 300-request short and 1200-request extended runs. Receive success is from the receiver's SUMMARY; hardware event counts are taken from the test interval and may include management frames. This is not a universal Wi-Fi throughput benchmark. **6 Mb/s means six megabits per second radio PHY rate, not six megabytes or flash/RAM size.**

## Selected numeric matrix

| Experiment | PHY / TX rate | Requested dBm | UDP replies | MAC start | MAC success | ACK timeout | CTS timeout |
|---|---|---:|---:|---:|---:|---:|---:|
| 50a repeat | 11n auto | 20.5 | 299/300 | 825 | 304 | 521 | 83 |
| 50b | 11g auto | 20.5 | 299/300 | 819 | 302 | 517 | 104 |
| 50c corrected | 11b auto | 20.5 | 300/300 | 473 | 302 | 171 | 81 |
| 50c extended | 11b auto | 20.5 | 1200/1200 | 1917 | 1205 | 712 | 270 |
| 50d | 11n auto | 20.5 | 299/300 | 867 | 303 | 564 | 150 |
| 51a | 11b auto | 15 | 298/300 | 515 | 301 | 214 | 102 |
| 51b | 11b auto | 10 | 300/300 | 363 | 302 | 61 | 0 |
| 51c corrected | 11b auto | 5 | 300/300 | 406 | 302 | 104 | 1 |
| 51d control | 11b auto | 20.5 | 300/300 | 386 | 302 | 84 | 3 |
| 52a | 11g auto | 10 | 299/300 | 798 | 302 | 496 | 65 |
| 52b | 11g fixed **6 Mb/s** | 10 | 300/300 | 403 | 302 | 101 | 0 |
| 52c | 11g fixed **12 Mb/s** | 10 | 300/300 | 618 | 303 | 315 | 21 |
| 52d | 11g fixed **24 Mb/s** | 10 | 274/300 | 1451 | 275 | 1176 | 223 |
| 52e extended | 11g fixed 6 Mb/s | 10 | 1200/1200 | 1954 | 1203 | 751 | 283 |

The results are reproduced verbatim from the project's contemporary `docs/09-performance.md` experiment 50–52 comparison, with the comments below. The desktop archive now contains original serial/receiver logs. Receiver SUMMARY counts, unique received sequence indices and all four MAC interval counts were independently recomputed in revision 0.2. All 14 rows matched exactly. The public phy-events.csv preserves 6,000 per-interval records; PHY/power labels are from the contemporaneous configuration ledger.

## Experiment corrections preserved

- Exclude the *first* 50a 67/300 partial session; table 50a refers to its repeat.
- Exclude an erroneously compiled first 50c build with PHY2; use the corrected 11b setting.
- The first 51c recording actually used 10 dBm, not the intended 5 dBm; the table uses the corrected run.
- The first 52e was interrupted and had VPN enabled, so is not a complete or fair 6 Mb/s reference. The completed 52e used **channel 8** and a different RTL8192EU monitor: the run has 1200/1200 but increased retransmission counts relative to 52b. This change in radio conditions prevents a strict controlled comparison between them.

## Interpretation

The 52b 6 Mb/s run had 101 ACK timeout events, compared with 315 at 12 Mb/s and 1,176 at 24 Mb/s, with corresponding deliveries of 300/300, 300/300 and 274/300. This supports a practical **conditional preferred TX rate of 6 Mb/s** among the fixed rates tested at that time. The 11b power experiments do not establish a monotonic power→quality relationship. Power is requested, not proof of calibrated radiated output.

The project called `wifi_set_user_fixed_rate(FIXED_RATE_MASK_STA, PHY_RATE_6)` in STA operation, and a distinct AP mask was used in later SoftAP versions. Only the local ESP outbound rate is affected. Different channels, traffic sizes, client hardware, interference, management frames, scan state and supported rates can reverse the ranking. Avoid globally forcing 6 Mb/s without revisiting those conditions.
