# Security

Do not post Wi-Fi passwords, access tokens, firmware dumps or configuration backups
in public issues. `src/secrets.h`, `platformio.local.ini` and `.pio/` are excluded
from Git. Compiled firmware can contain Wi-Fi credentials; do not publish personal
builds containing them.

Kielio currently connects to Signal K over unencrypted HTTP/WebSocket on the local
network and expects read-only access. Authentication tokens and TLS are not yet
implemented in the device client. Use an appropriate trusted onboard network.

For a suspected vulnerability, use this repository's private vulnerability-reporting
feature when available, or contact the maintainer privately before publishing
sensitive details. General bug reports belong in Issues.
