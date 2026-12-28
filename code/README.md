# Final experimental firmware: M79 R1

The complete sanitized research source for the final ESP8266 SDK305 experiment is in [experimental-m79](experimental-m79/). Earlier numbered headers are **dependencies of the final sketch**, not separate released firmware versions. The repository provides historical numerical results without publishing every earlier test build.

| File / directory | Purpose |
|---|---|
| [M68Wpa](experimental-m79/M68Wpa/) | Final M79 sketch and all required implementation headers; the legacy directory name is retained for Arduino compatibility |
| [platform.local.txt](experimental-m79/platform.local.txt) | 27 linker wraps |
| [Install-M68Wpa-Wraps.ps1](experimental-m79/Install-M68Wpa-Wraps.ps1) | Verify source and install flags |
| [Export-M68Wpa.ps1](experimental-m79/Export-M68Wpa.ps1) | Export linked analysis, validate SDK and patch a separate image |
| [M73R2Patch.py](experimental-m79/M73R2Patch.py) | Guarded cyclic-sequence comparator patch |
| [Flash-M79R1.ps1](experimental-m79/Flash-M79R1.ps1) | Flash prepared image, physically read back affected sectors |
| [Run-M79R1.ps1](experimental-m79/Run-M79R1.ps1) | Capture serial and Windows packets; WAIT210 A1200/A10000 HTTP load |
| [Decode-M79.py](experimental-m79/Decode-M79.py) | Decode diagnostic journal |
| [tests](experimental-m79/tests/) | Host regression fixtures |
| [configure_m79.py](../tools/configure_m79.py) | Generate a private, locally configured copy while retaining mandatory guards |
| [m79-public.sha256](m79-public.sha256) | Byte manifest of the public M79 directory |

## What actually changes at the SDK level

See [the low-level change walkthrough](../docs/low-level-changes.md): M69 forwarding guard, M73 R2 exact machine-instruction replacement, M75 R2 nonblocking reporting, and diagnostic-only hooks. The project includes the checked patch and instruction fingerprints, not a complete proprietary SDK decompilation.

## Prepare a fresh local research kit

Follow **[the complete step-by-step M79 guide](../docs/run-m79.md)**. The guide covers download, configuration, Arduino board settings, Verify, export/patch, guarded flash readback, runtime gates, captures, A1200/A10000 commands and cleanup.

No proprietary SDK archive, binary, ELF, raw packet capture or live credentials is shipped. The public sketch has placeholders; the configurator replaces them in a separate directory and updates only the expected sketch identity. Do not disable the gates or use Arduino Upload in place of the prepared-image flasher.

The host regression suite and patch fixtures are provided for review. The public sanitized source and updated runner have not been independently compiled/flashed on a physical board for this revision. Use an isolated bench and stop on any gate failure.

See [M79 diagnostic fields](experimental-m79/README-M79-R1.txt) and [redaction scope](experimental-m79/REDACTION.md).
