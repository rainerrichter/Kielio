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
A permanent, revocable readonly device grant avoids scheduled token renewal.
Expired or revoked finite grants require an explicit new request in Setup;
Kielio never approves itself and never stores server administrator credentials.

Setup is an AP-only boot mode, entered through physical UI confirmation or USB.
The random WPA2 password is shown on the display. Its HTTP portal is restricted
to the AP interface and protects writes with an Origin check and random nonce.
There is no setup web server in normal operation. Passwords and tokens are never
returned by its configuration API. Transfer the public CA through a trusted path.

Settings, including credentials, are stored in **unencrypted NVS**. Secure Boot
and flash encryption are not enabled. Physical flash/NVS extraction remains
possible; transport encryption does not protect a stolen device or flash dump.
Normal firmware updates preserve NVS; chip erase removes it. Changing the server
or CA clears the device token and requires administrator approval again.

Setup and local security tests: [docs/secure_connection.md](docs/secure_connection.md).

For a suspected vulnerability, use this repository's private vulnerability-reporting
feature when available, or contact the maintainer privately before publishing
sensitive details. General bug reports belong in Issues.
