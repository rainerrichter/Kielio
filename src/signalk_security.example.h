// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
// Copy to ignored src/signalk_security.h. Never commit your token or firmware.
// Device token from Signal K: raw token only, without "Bearer " or "JWT ".
// Grant readonly access for this display; it does not send control commands.
#define SK_AUTH_TOKEN ""

// Public root CA certificate of your server, including BEGIN/END lines.
// Example syntax (replace the empty body with the actual PEM certificate):
#define SK_CA_CERT R"PEM()PEM"
