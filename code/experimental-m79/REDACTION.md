# Sanitized final source

This directory contains the final M79 R1 laboratory source and supporting tools for Arduino ESP8266 core 3.1.2 / NONOS SDK 3.0.5. Vendor objects, binaries, earlier standalone builds and private captures are excluded.

The experiment SSID/password and hardware identifiers are replaced with placeholders. The ordinary isolated SoftAP address 192.168.4.1 is retained because the test runner must reach the firmware's actual default endpoint. Use the private-copy configurator and [complete run guide](../../docs/run-m79.md). The public source is not bit-identical to the original experiment image.

Host tests do not establish target compatibility. Do not disable pinned checks; require actual linked-image gates, flash readback and runtime verification.
