# Low-level modifications: code and machine-instruction walkthrough

This page distinguishes the **actual behavior changes** from instrumentation. The final [M79 source](../code/experimental-m79/) is all the project-authored code needed for the laboratory build. It is not a full decompilation or redistribution of Espressif's proprietary SDK. The published patch contains exact expected and replacement instruction bytes; its checker describes the original and revised instruction sequences. A new local build produces its own before/after disassembly and hashes.

## 1. M69: suppress redundant station-originated forwarding copies

**Location:** [M63Core.h](../code/experimental-m79/M68Wpa/M63Core.h), [M63Probe.h](../code/experimental-m79/M68Wpa/M63Probe.h), [Tx60Probe.h](../code/experimental-m79/M68Wpa/Tx60Probe.h).

The identified path is a forwarding-only clone in the pinned SDK305 `hostap_input`, not a generic network output filter. The checked call is at function-relative offset `+0x47f`; the return address is `+0x482`. Startup verifies both the call target and the SDK cleanup path, and requires AP-only WPA2 with maximum one station. The classifier checks the old SDK buffer layout and frame headers before admitting a redundant IPv4/IPv6 multicast copy or the added M69 broadcast ARP request and NetBIOS UDP 137/138 cases. Unknown layout or caller means pass through.

The actual interception in `Tx60Probe.h`:

```cpp
if(!Tx60::rec.active && Tx60::taskContext() &&
   M63::suppress(TX60_CALLER, netif, pbuf)) return 1;
// Otherwise the original SDK output is invoked.
```

Return 1 here is the verified failure/cleanup convention of that particular clone caller; the SDK frees its own redundant copy. The wrapper does not free the original received frame, block local ARP, disable multicast globally, or change all traffic originating from the ESP. The caller gate is critical: the old SDK buffer is not an lwIP2 pbuf.

Recorded count for the problematic long-hold class fell from 27 to 2, not a 92.6% reduction in all latency. This mitigation deliberately excludes multi-station forwarding and arbitrary networks.

## 2. M73 R2: repair cyclic Sequence Control comparison

**Location:** [M73R2Patch.py](../code/experimental-m79/M73R2Patch.py), [M73Core.h](../code/experimental-m79/M68Wpa/M73Core.h), [M73Probe.h](../code/experimental-m79/M68Wpa/M73Probe.h), [regression tests](../code/experimental-m79/tests/test_patch.py).

The SDK305 `hostap_input` retry path compares the full 16-bit IEEE 802.11 Sequence Control (12-bit sequence + 4-bit fragment). At the 4095 → 0 sequence wrap, ordinary integer ordering can reject a newer Retry-marked frame. The tested host-side C++ model expresses the changed comparison:

```cpp
static inline bool newer(uint16_t cur, uint16_t prev) {
    const uint16_t d = uint16_t(cur - prev);
    return d != 0 && d < 0x8000u;
}
```

| Previous SC | Current SC | Ordinary ordering on retry | Cyclic comparison |
|---|---|---|---|
| 0xfff0 | 0x0000 | Reject | Newer |
| 0xfff0 | 0x0010 | Reject | Newer |
| 0x0010 | 0x0010 | Reject | Not newer |
| 0x0000 | 0xfff0 | Accept | Older |
| 0x0000 | 0x8000 | Accept | Ambiguous / not newer |

This C++ expression documents and tests the predicate; it does not itself replace the proprietary SDK function. The offline Python patch performs the actual machine-code replacement.

### Exact binary location and instruction change

The patch resolves the unique linked `hostap_input` symbol (expected size `0x4bb`) and verifies the ELF executable section `.irom0.text`. Its range is `[hostap_input + 0x205, hostap_input + 0x22a)`: 37 bytes, of which 22 differ. The final three-byte SC store is unchanged. The full stock and replacement bytes are the `STOCK` and `PATCH` constants in the linked script, and its `verify_dis()` checks the mnemonics, operands and branches.

Selected instructions from those checks (offsets relative to the resolved symbol; not a full decompiled function):

| Stock | Patched | Meaning |
|---|---|---|
| +0x215 `l16ui a9,a0,190` | unchanged | Load prior SC from the already computed per-node slot |
| +0x218 `sub a9,a10,a9` | unchanged | Compute current minus prior |
| — | +0x21b `slli a9,a9,16` | Move the difference's low 16-bit word to the signed high half |
| +0x21b `bgei a9,1,+0x227` | +0x21e `bgei a9,1,+0x227` | Accept only a positive signed result |
| +0x21e `j +0x7f` | +0x221 `j +0x7f` | Existing rejection path |
| +0x227 `s16i a10,a0,190` | unchanged | Existing SC update |

The preceding instructions are rearranged within the same block to make space. The patched unknown-node branch skips to the original store, and the original non-Retry branch still bypasses the comparison. The unreachable bytes at +0x224 are padding; both paths branch before them. See the full byte and control-flow checks in the patcher rather than treating this table as an independent assembly program. This is a narrow correction to observed ordering, not a new WPA replay algorithm or a general rewrite of 802.11 security.

### How to inspect the actual locally linked instructions

Follow [the build guide](run-m79.md), particularly steps 3–5. Verify the stock image, then run `Export-M68Wpa.ps1`. Its patcher verifies all four pinned SDK library hashes, old instructions, branch destinations, symbol size and section mapping; rejects unexpected branches into the changed interior; verifies exact stock ELF→BIN round-trip; and emits a separate patched ELF/BIN. The local `prepared-M79-R1/patch-report.txt` includes **STOCK and PATCHED disassembly**, while `manifest.json` includes both pairs of hashes, binary offsets and bytes. Neither artifact requires a private historical archive.

`Flash-M79R1.ps1` verifies and flashes the prepared image, then compares the affected physical flash sector(s). Startup `[M73R2GATE] ok=1 comparator=cyclic16 sdk305=1` verifies the actual mapped instructions. Never substitute stock IDE Upload, bypass gates or apply these offsets to another SDK/SoC.

Five host patch tests include all 65,536 possible cyclic deltas for seven representative prior values, rejection of a modified stock image, and section/branch checks. Host tests are not physical validation. The historical M73 R1 observations were followed by a matched rollover delivery under R2; the limited sample does not establish a universal packet-delivery guarantee.

## 3. M75 R2: remove UART reporting backpressure

**Location:** [M75Report.h](../code/experimental-m79/M68Wpa/M75Report.h), [Pool61Probe.h](../code/experimental-m79/M68Wpa/Pool61Probe.h), [M68Wpa.ino](../code/experimental-m79/M68Wpa/M68Wpa.ino).

The previous burst of formatted serial output correlated with slow HTTP requests. M75 R2 separates report creation from drain. The fixed queue holds at most 8 lines × 128 bytes plus metadata; while an old report is pending, the new report is skipped and counted. A report drains one complete line per call, only if UART capacity is available:

```cpp
if (Serial.availableForWrite() < n) return WAIT;
return Serial.write(reinterpret_cast<const uint8_t*>(line), size_t(n))
       == size_t(n) ? SENT : WRITE_ERROR;
```

This is a bounded foreground mechanism, not a promise that every Serial operation elsewhere is nonblocking. Formatting failures and write errors are counted. The measured UART-correlated class disappeared in the next test, but other latency mechanisms remained. The pattern is portable; the actual UART/RTOS implementation must be reviewed on the new platform.

## 4. Other low-level research instruments, not latency fixes

| Boundary | Published implementation | Behavior / evidence |
|---|---|---|
| Pool, lwIP ingress, SYN/SYN-ACK, SDK TX return | [M62Probe.h](../code/experimental-m79/M68Wpa/M62Probe.h), [Tx60Probe.h](../code/experimental-m79/M68Wpa/Tx60Probe.h), [Pool61Probe.h](../code/experimental-m79/M68Wpa/Pool61Probe.h) | Bounded allocation and packet records; distinguish pre-air ingress, allocation, output return and recycling |
| SDK Ethernet callback, asynchronous RX crossing | [M72Probe.h](../code/experimental-m79/M68Wpa/M72Probe.h), [M72Core.h](../code/experimental-m79/M68Wpa/M72Core.h) | Guarded AP netif callback replacement at verified slot +16, calls original callback, correlates descriptor identity across callbacks; periodically verifies installation |
| PP / LMAC / hardware enable / completion and TCP RTO | [M76Probe.h](../code/experimental-m79/M68Wpa/M76Probe.h), [M77Probe.h](../code/experimental-m79/M68Wpa/M77Probe.h), [M78Probe.h](../code/experimental-m79/M68Wpa/M78Probe.h) | Distinguishes queue waiting from post-enable delay and TCP retransmission; linked gates reject mismatched layout and unsafe IRAM boundaries |
| IRQ observations, Beacon/TBTT, queue history | [M79Probe.h](../code/experimental-m79/M68Wpa/M79Probe.h), [M79Core.h](../code/experimental-m79/M68Wpa/M79Core.h), [M79Gate.py](../code/experimental-m79/M79Gate.py) | Bounded 64-entry history, two captures, 80 MHz cycle counter, guarded read-only observations, slow histories and periodic controls; no verified direct CCA/NAV decoding |

A typical observation-only wrapper calls the original entry point and preserves its return value (from M79):

```cpp
extern "C" uint32_t __real_wDev_Get_Next_TBTT();
extern "C" __attribute__((noinline)) uint32_t __wrap_wDev_Get_Next_TBTT() {
    uint32_t r = __real_wDev_Get_Next_TBTT();
    M79::event(M79::Tbtt, 255, 0, r, 0);
    return r;
}
```

The [27 linker wraps](../code/experimental-m79/platform.local.txt) redirect eligible linked references, not every possible call; same-object paths may bypass a wrap. No direct CCA/NAV value or RF causality was established. These instruments add overhead and must not be copied wholesale into a production controller.

## 5. Portable configuration versus device-specific work

The final SoftAP requests 802.11g, fixed outbound AP 6 Mb/s, 10 dBm power limit, channel 1, WPA2, sleep disabled and one client; the sketch checks the fixed-rate set/get return values. The separate [STA PHY experiment](phy-rate-study.md) favors 6 Mb/s under its measured conditions only. These are comparison settings, not a universal optimum.

For ESP32, retain the experimental method (short smoke tests, repeatable workloads, complete timing distributions, bounded diagnostics, measured memory and explicit causality). Rebuild transport and hardware adapters for the chosen ESP32 framework. ESP8266 Xtensa LX106 code bytes, SDK305 addresses, private layouts and linker wraps must never be reused blindly on ESP32. No ESP32 latency, resource, or safety result has yet been obtained in this research.
