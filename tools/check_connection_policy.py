#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
# SPDX-License-Identifier: Apache-2.0
"""Exercise the firmware's credential/downgrade/time gates on the host."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = r'''
#include "connection_policy.h"
#include <cassert>
#include <string>
using namespace kielio;
int main() {
  const char *ca = "-----BEGIN CERTIFICATE-----\ntest\n-----END CERTIFICATE-----";
  const char *token = "eyJhbGci.test.signature";
  constexpr int64_t validTime = 1800000000;
  assert(checkConnection(true, "boat.local", ca, token, validTime) == ConnectionIssue::None);
  assert(checkConnection(true, "192.168.9.1", ca, token, validTime) == ConnectionIssue::None);
  assert(checkConnection(true, "boat.local", "", token, validTime) == ConnectionIssue::MissingCertificate);
  assert(checkConnection(true, "boat.local", ca, "", validTime) == ConnectionIssue::MissingToken);
  assert(checkConnection(true, "boat.local", ca, token, 0) == ConnectionIssue::ClockMissing);
  for (const char *host : {"https://boat.local", "user@boat.local", "boat.local/path", "boat.local:3443", "boat.local\r\nX:1", ""})
    assert(checkConnection(true, host, ca, token, validTime) == ConnectionIssue::InvalidHost);
  for (const char *bad : {"Bearer abc", "abc\r\nX:1", "a b", "a\tb", "YOUR_TOKEN!"})
    assert(checkConnection(true, "boat.local", ca, bad, validTime) == ConnectionIssue::InvalidToken);
  std::string huge(2049, 'a');
  assert(checkConnection(true, "boat.local", ca, huge.c_str(), validTime) == ConnectionIssue::InvalidToken);
  assert(checkConnection(false, "boat.local", "", "", 0) == ConnectionIssue::None);
  assert(checkConnection(false, "boat.local", ca, token, validTime) == ConnectionIssue::PlaintextToken);
  CertificateDate from{2026, 12, 8, 10, 0, 0}, until{2027, 12, 8, 10, 0, 0};
  assert(certificateDateValid(from, until, from));
  assert(certificateDateValid(from, until, until));
  assert(!certificateDateValid(from, until, {2026, 12, 8, 9, 59, 59}));
  assert(!certificateDateValid(from, until, {2027, 12, 8, 10, 0, 1}));
  assert(!certificateDateValid(from, until, {2025, 12, 8, 10, 0, 0}));
  assert(!certificateDateValid(from, until, {2028, 1, 1, 0, 0, 0}));
}
'''
with tempfile.TemporaryDirectory(prefix="kielio-policy-") as temp:
    folder = Path(temp)
    (folder / "test.cpp").write_text(source)
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I" + str(root / "src"), "-I" + str(root / "include"),
                    str(folder / "test.cpp"), "-o", str(folder / "test")], check=True)
    subprocess.run([str(folder / "test")], check=True)
print("Connection policy: TLS credentials, clock gate, header injection and plaintext-token rejection OK")
