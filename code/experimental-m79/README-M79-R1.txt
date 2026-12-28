M79 WPA R1: one combined diagnostic experiment, SDK305, 80MHz.
No change to the tested HTTP service, channel 1, WPA2, fixed PHY/rate,
M73 R2 cyclic16 fix, M62-M78 diagnostics, or WAIT210. Not a latency fix.
Use dedicated bench only. The public sanitized copy has not been independently target-validated.
Linked instructions and callsites must be checked for each new build. Export must pass all linked gates before flashing.

M79 adds 12 linker wraps to the 15 existing (27 total).
- wDev_Get_Next_TBTT: three cross-object calls in AP send/callback/attach,
  SDK return (ms until next timer), CCOUNT at return, latest snapshot on arm.
  Actual beacon transmission time is from the radio pcap, not the SDK timer.
- lmacIsIdle: ppProcessTxQ+0x11 cross-object, return 0/1; queue 5 head,
  current EB and eight LMAC state nibbles. ppProcessTxQ's initial search
  is inside pp.o, not directly intercepted. Same-object lmacTxDone bypasses wrap.
- Existing Fetch/LMAC/Enable/Done hooks now trace ALL observed descriptors,
  not just TCP. LMAC/Fetch/Done raw descriptor W0 and candidate FC+duration word
  from checked DRAM EB+36 and EB+16 (SDK duration store at header+2).
  An inaccessible/unaligned pointer yields ffffffff. Candidate FC must be
  checked against radio; hardware-generated control frames may bypass these.
- wDev FIQ dispatch calls to lmacProcessTXStartData, lmacProcessTxSuccess,
  lmacProcessTxError, lmacProcessAckTimeout, lmacProcessCtsTimeout,
  lmacProcessAllTxTimeout, lmacProcessCollisions, lmacProcessRtsStart,
  lmacProcessTxRtsError; current global EB/q for success/error/ACK/RTS error.
  Raw arguments retained; do not treat handler entry as exact hardware timestamp.
- wDev_GetTxqCollisions: records original return, no extra destructive read.
- Hardware control: task-context read-only snapshot of 2 high bits of queue
  control words for q0..7, known SDK RMW base/stride/offset. No writes or
  extra reading of IRQ status. NOT actual RF-busy indication. No validated
  direct CCA/NAV register interpretation, so use collision, retry, CTS/ACK,
  start/success intervals and independent radio evidence as proxies.
- Existing exact target traces are preserved. No new direct FIQ entry hook,
  no undocumented memory offsets outside those gated from SDK code.
  FIQ dispatch coverage excludes same-object calls; missing event isn't
  proof of absence. q=10 special start is mapped through current LMAC.
  q=255 unknown/global; 254 is a special event marker, not a physical queue.
  State snapshot records low nibbles; raw facts not proof of actual transmission.
- One 64-entry rolling ring and two 64-entry frozen captures, about 4.7 KB
  added static memory plus small scalars. Each target >=20ms and every 512th
  target freezes context; no serial formatting, dynamic memory or allocation
  in IRAM. Captures drain in loop context. Extra timing cost is possible.
  IRQ mask save/restore does not guarantee exclusion of NMI or FIQ preemption.
  Verify both boot heap and no crashes/loss; compare distributions to M78.

M79CAP slot gen baseCycle armUs spanCycle firstIndex headIndex armIndex count flags
All hex except slot/count/flags. Flags bit0 slow, bit1 arm overwritten.
M79EV index cycle tag p a b states (all hex). tag: kind low8, queue next8,
PS low5 at bits16..20. states q0 low nibble, ... q7 high nibble.
Kind:
1 arm p=EB a=gen b=M78 base CCOUNT; 2 fetch, 3 LMAC, 5 done p=EB,
 a=raw FC/duration candidate b=raw TX descriptor word 0;
4 enable p=owner a,b=SDK args; 6 idle p=owner a=result;
7 start; 8 success; 9 error; 10 ACK timeout; 11 CTS timeout; 12 all timeout;
13 collisions (q254 means original getter return in a); 14 RTS start;
15 RTS error; 16 TBTT (q255 a=SDK ms, q254 p=last schedule cycle a=ms);
17 queue state (q5 p=PP5 head, a=LMAC5 owner, b=2 raw bits per hw queue;
q254 a=raw beacon state word); 18 end b=M78 end cycle.
Cycle deltas signed modulo 2^32 /80us. Capture order is journal insertion order.
M79STAT targets/slow/baseline/sent/lost/err/events/pending.
Expect targets == M78 done, slow+baseline == sent, zero lost/err,
pending=0 after drain; flags bit1 or malformed index means incomplete history.
Decode-M79.py gives per-capture timeline. Join exact slot/gen M78TX and M77TX,
then IPID/seq/ack in Windows/radio. Compare radio timing, retries, beacon phase,
queue state, hardware control bits, FIQ handlers; do not infer CCA/NAV
or conclude RF root cause solely from missing journal events.
Test same channel, same Windows adapter, normal background scan ON.
No Debian migration in this experiment.


INSTALL AND RUN: see ../../docs/run-m79.md for the complete public procedure.
