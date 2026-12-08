# Security

Do not post Wi-Fi passwords, access tokens, firmware dumps or configuration backups
in public issues. `src/secrets.h`, `src/signalk_security.h`, `platformio.local.ini`
and `.pio/` are excluded from Git. Compiled firmware can contain Wi-Fi credentials
and device tokens; do not publish personal
builds containing them.

Kielio defaults to CA-verified HTTPS/WSS, including server-name and certificate
validity checks in Kielio's shared secure client. The pinned SDK disables
`CONFIG_MBEDTLS_HAVE_TIME_DATE`; `KielioSecureClient` supplements its CA/name checks
with CA- and peer-chain date validation before application headers can be sent.
The WebSocket library uses the same client through its custom-network adapter.
A device token is required and sent only
in the Authorization header. An unset clock or missing credentials blocks the
connection. There is no automatic HTTP fallback and no insecure TLS option.
An explicitly enabled HTTP legacy mode rejects any configured token.

Use a separate, revocable readonly token per display. No control commands are
implemented. Future switching needs separately reviewed write permissions;
authentication alone is not authorization for every actuator.

Configure a reachable onboard NTP server for offline cold starts. Standard NTP is
not authenticated; secure the local network and its time source. Certificate
checks are never bypassed to obtain time from the Signal K connection itself.
Token renewal is currently manual. Physical extraction of credentials from
personal firmware is not prevented by transport encryption.

Setup and local security tests: [docs/secure_connection.md](docs/secure_connection.md).

For a suspected vulnerability, use this repository's private vulnerability-reporting
feature when available, or contact the maintainer privately before publishing
sensitive details. General bug reports belong in Issues.
