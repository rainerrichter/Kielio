#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
# SPDX-License-Identifier: Apache-2.0
"""Create a private local CA, server certificate and readonly Signal K token."""
import argparse
import base64
import hashlib
import hmac
import ipaddress
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import time
import uuid

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--host", required=True, help="Demo computer IPv4 address or DNS name")
parser.add_argument("--force", action="store_true", help="Replace existing demo credentials and local device security header")
parser.add_argument("--token-days", type=int, default=0, help="Optional token expiry in days; default 0 = permanent, revocable device token")
args = parser.parse_args()
if args.token_days < 0:
    parser.error("Token lifetime must not be negative")
if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9.-]{0,252}", args.host):
    parser.error("Host must be a DNS name or IPv4 address, without URL/port")
runtime = root / ".pio/signalk-demo-tls"
header = root / "src/signalk_security.h"
if not args.force and (header.exists() or (runtime / "provision.json").exists()):
    parser.error("Local credentials already exist; use --force only to deliberately replace them")
os.umask(0o077)
runtime.mkdir(parents=True, exist_ok=True)
os.chmod(runtime, 0o700)

def openssl(*arguments):
    subprocess.run(["openssl", *arguments], cwd=runtime, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

openssl("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", "ca-key.pem")
openssl("req", "-new", "-x509", "-key", "ca-key.pem", "-sha256", "-days", "3650",
        "-subj", "/CN=Kielio Local Demo CA", "-addext", "basicConstraints=critical,CA:TRUE",
        "-addext", "keyUsage=critical,keyCertSign,cRLSign", "-out", "ca.pem")
openssl("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", "ssl-key.pem")
openssl("req", "-new", "-key", "ssl-key.pem", "-subj", f"/CN={args.host}", "-out", "server.csr")
try:
    address = ipaddress.IPv4Address(args.host)
    host_san = f"IP:{address}"
except ipaddress.AddressValueError:
    host_san = f"DNS:{args.host}"
(runtime / "server.ext").write_text("basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\n"
                                    f"subjectAltName={host_san},IP:127.0.0.1,DNS:localhost\n")
openssl("x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca-key.pem",
        "-CAcreateserial", "-days", "365", "-sha256", "-extfile", "server.ext", "-out", "ssl-cert.pem")
secret = secrets.token_hex(32)
client_id = str(uuid.uuid4())
issued = int(time.time())
expires = issued + args.token_days * 86400 if args.token_days else None
def encode(value):
    return base64.urlsafe_b64encode(json.dumps(value, separators=(",", ":")).encode()).decode().rstrip("=")
payload = {"device": client_id, "iat": issued}
if expires is not None:
    payload["exp"] = expires
unsigned = encode({"alg": "HS256", "typ": "JWT"}) + "." + encode(payload)
signature = base64.urlsafe_b64encode(hmac.new(secret.encode(), unsigned.encode(), hashlib.sha256).digest()).decode().rstrip("=")
token = unsigned + "." + signature
provision = {"host": args.host, "clientId": client_id, "secretKey": secret, "token": token, "expiresAt": expires}
(runtime / "provision.json").write_text(json.dumps(provision, indent=2) + "\n")
ca = (runtime / "ca.pem").read_text()
header.write_text('// Generated local TLS demo credentials. Never commit or publish this file or firmware.\n#pragma once\n'
                  f'#define SK_AUTH_TOKEN "{token}"\n#define SK_CA_CERT R"KIELIOPEM({ca})KIELIOPEM"\n')
os.chmod(header, 0o600)
print("TLS demo prepared under .pio/signalk-demo-tls; local device credentials in src/signalk_security.h")
print(f"Token: readonly device, {'expires in '+str(args.token_days)+' days' if expires else 'permanent and revocable'}. Server certificate: valid for 365 days.")
print("Start: KIELIO_DEMO_TLS=1 node tools/signalk_demo.cjs")
print(f"Firmware: ws43b-demo-tls, SK_HOST={args.host}; choose a reachable NTP server in platformio.local.ini.")
