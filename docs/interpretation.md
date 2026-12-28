# Interpretation and engineering recommendations

## Separate reliability, typical latency and tail latency
The 22 completed late runs contain 113,230 HTTP 200 responses. This is a selected completed-run cohort, not all attempts. Across ten A10000 runs, p99 spans 38.053–42.500 ms, while maxima span 334.848–2335.832 ms. M79 has 9/10,000 responses above 100 ms (0.09%). The rare tail is not captured by p99. The nominal binomial Wilson 95% interval for 9/10,000 is approximately 0.047–0.171%; clustered scan events violate independence, so this interval is descriptive only.

## Which configuration is best?
For the tested STA environment, 802.11g fixed outbound 6 Mb/s at 10 dBm is the best supported candidate among the three fixed-rate trials: 300/300 delivered, versus 300/300 at 12 and 274/300 at 24. Historical ACK timeout counts are 101, 315 and 1176, respectively. Lower modulation rate can improve link robustness at the expense of airtime and throughput. Zero observed losses in 300 packets does not establish zero loss probability. The 1200-packet 6 Mb/s run had 751 ACK timeouts despite complete delivery, illustrating that delivery and MAC retry cost differ. These results do not establish an optimum for SoftAP, a different client, or a congested deployment.

For the later single-client SoftAP study, retain SDK305, the narrowly scoped M69 mitigation, guarded M73 rollover correction and nonblocking diagnostics. Do not retain all 27 diagnostic hooks in production. M79 is an instrument, not a recommended deployment image. SDK306 WPA2 integration was unsuccessful in the tested configuration; this is not a general verdict on SDK306.

## Mechanism-specific effects
M69: 27 to 2 long-hold/queue records (-92.6%), not a global latency reduction. M73: observed wrap retries rejected 5/5 before intervention, accepted 1/1 in the next run; equal retries remained rejected. Sample counts are small and unequal. M75: 20 UART-associated slow requests before, none after; reporting windows changed from median 48.39 to 14.84 ms near report start. This is evidence of an observer effect, not proof of elimination of all >50 ms delays.

## Residual hardware delays
M79 captured 13 long TX histories: six beacon-associated, five ACK/CTS-timeout dominated, two waiting for a predecessor. In six beacon-associated cases, SDK DATA start followed beacon completion by 40–149 microseconds, while the initial wait was 20.835–47.229 ms. The beacon itself was late (111.397–158.091 ms observed interval versus nominal 102.4). A shared wait for transmit opportunity is consistent with the data; direct CCA/NAV readings are absent. Do not claim RF interference as established cause.

## Future ESP32 comparison
Use the same payload, cadence, client, channel and association-age protocol; randomize repeated runs; record firmware versions and RF conditions. Compare success, p50/p95/p99/p99.9, >100 ms frequency, retries and memory. Keep STA and SoftAP separate. A different radio architecture is not a guarantee of lower tail latency.
