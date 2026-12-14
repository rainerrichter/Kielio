#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
# SPDX-License-Identifier: Apache-2.0
"""Check persistent configuration, setup access boundaries and pairing replies."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
json_path = next((root / '.pio/libdeps' / env / 'ArduinoJson/src' for env in ('ws43b','ws43b-demo-tls','ws43b-demo')
                  if (root / '.pio/libdeps' / env / 'ArduinoJson/src').exists()), None)
if json_path is None:
    raise SystemExit('Build firmware first to install ArduinoJson')
source = r'''
#include "device_settings.h"
#include <cassert>
using namespace kielio;
int main() {
  DeviceSettings s;
  s.clientId="6c3e0123-89ab-4567-89ab-0123456789ab"; s.setupPassword="ExamplePassword123";
  assert(validateSettings(s,true)==nullptr);
  s.ssid="Boat WiFi";s.password="ExamplePass123";s.host="boat.local";
  s.ca="-----BEGIN CERTIFICATE-----\ntest\n-----END CERTIFICATE-----";
  assert(validateSettings(s)==nullptr);
  std::string serialized=encodeSettings(s);DeviceSettings roundtrip;
  assert(decodeSettings(serialized.data(),serialized.size(),roundtrip));
  assert(roundtrip.password==s.password && roundtrip.clientId==s.clientId && roundtrip.language=="de");
  s.language="en";serialized=encodeSettings(s);
  assert(decodeSettings(serialized.data(),serialized.size(),roundtrip) && roundtrip.language=="en");
  {
    // Settings stored before the language option still load, as German.
    JsonDocument old;deserializeJson(old,serialized);old.remove("language");
    std::string legacy;serializeJson(old,legacy);
    assert(decodeSettings(legacy.data(),legacy.size(),roundtrip) && roundtrip.language=="de");
    old["language"]="fr";legacy.clear();serializeJson(old,legacy);assert(!decodeSettings(legacy.data(),legacy.size(),roundtrip));
    old["language"]=1;legacy.clear();serializeJson(old,legacy);assert(!decodeSettings(legacy.data(),legacy.size(),roundtrip));
  }
  s.language="de";
  assert(!decodeSettings("{}",2,roundtrip));
  assert(!decodeSettings(serialized.data(),serialized.size()-1,roundtrip));
  assert(!decodeSettings(serialized.data(),MAX_SETTINGS_BYTES+1,roundtrip));
  auto bad=s;bad.host="https://boat.local";assert(validateSettings(bad));
  bad=s;bad.ca=std::string(4097,'a');assert(validateSettings(bad));
  bad=s;bad.password="short";assert(validateSettings(bad));
  bad=s;bad.ssid=std::string(33,'a');assert(validateSettings(bad));
  bad=s;bad.token="a\r\nX:test";assert(validateSettings(bad));
  bad=s;bad.host=std::string("boat\0evil",9);assert(validateSettings(bad));
  bad=s;bad.ntp="https://boat.local";assert(validateSettings(bad));
  assert(validPendingPath("/signalk/v1/access/requests/abcd-1234"));
  const std::string nonce(48,'a');
  assert(setupRequestAllowed(true,"http://192.168.4.1",nonce,nonce));
  assert(!setupRequestAllowed(false,"http://192.168.4.1",nonce,nonce));
  assert(!setupRequestAllowed(true,"https://evil.example",nonce,nonce));
  assert(!setupRequestAllowed(true,"http://192.168.4.1","",nonce));
  assert(!setupRequestAllowed(true,"http://192.168.4.1",std::string(48,'b'),nonce));
  for(const char *path:{"https://evil.example/access/requests/a","//evil/a","/signalk/v1/requests/../a","/signalk/v1/requests/a?token=x","/signalk/v1/requests/a%2fb"}) assert(!validPendingPath(path));
  JsonDocument reply;s.enrollment=Enrollment::Requested;
  reply["href"]="https://evil.example/a";assert(applyEnrollmentReply(s,202,reply.as<JsonVariantConst>())==EnrollmentReply::Invalid);
  reply["href"]="/signalk/v1/requests/abcd-1234";
  assert(applyEnrollmentReply(s,202,reply.as<JsonVariantConst>())==EnrollmentReply::Changed);
  serialized=encodeSettings(s);assert(decodeSettings(serialized.data(),serialized.size(),roundtrip));
  assert(roundtrip.enrollment==Enrollment::Pending && roundtrip.pendingPath==s.pendingPath);
  reply.clear();reply["state"]="PENDING";assert(applyEnrollmentReply(s,200,reply.as<JsonVariantConst>())==EnrollmentReply::Waiting);
  reply.clear();reply["accessRequest"]["permission"]="APPROVED";reply["accessRequest"]["token"]="test.token.signature";
  assert(applyEnrollmentReply(s,200,reply.as<JsonVariantConst>())==EnrollmentReply::Changed);
  assert(s.enrollment==Enrollment::Idle && s.pendingPath.empty() && s.token=="test.token.signature");
  serialized=encodeSettings(s);assert(decodeSettings(serialized.data(),serialized.size(),roundtrip));assert(roundtrip.token==s.token);
  s.enrollment=Enrollment::Pending;s.pendingPath="/signalk/v1/requests/test";
  reply.clear();assert(applyEnrollmentReply(s,403,reply.as<JsonVariantConst>())==EnrollmentReply::Denied);
  s.enrollment=Enrollment::Requested;reply.clear();reply["statusCode"]=400;assert(applyEnrollmentReply(s,200,reply.as<JsonVariantConst>())==EnrollmentReply::Denied);
  assert(s.enrollment==Enrollment::Denied && s.token.empty() && s.pendingPath.empty());
}
'''
with tempfile.TemporaryDirectory(prefix='kielio-settings-') as temp:
    folder=Path(temp); (folder/'test.cpp').write_text(source)
    subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(root/'src'),'-I'+str(root/'include'),'-I'+str(json_path),str(folder/'test.cpp'),'-o',str(folder/'test')],check=True)
    subprocess.run([str(folder/'test')],check=True)
print('Settings/pairing: persistence roundtrip, invalid configuration, AP/Origin/CSRF gates, bounded local request paths and approval/denial OK')
