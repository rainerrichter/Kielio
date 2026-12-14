// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
// Integration checks against the separately installed, running TLS demo.
// Reads local credentials without printing them. Never use against a real boat.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const https = require('node:https');
const crypto = require('node:crypto');
const { createRequire } = require('node:module');
const { execFileSync } = require('node:child_process');
const runtime = path.resolve(__dirname, '../.pio/signalk-demo-tls');
const provision = JSON.parse(fs.readFileSync(path.join(runtime, 'provision.json')));
const ca = fs.readFileSync(path.join(runtime, 'ca.pem'));
const serverDir = process.argv[2] || path.resolve(__dirname, '../.pio/signalk-server/node_modules/signalk-server');
const WebSocket = createRequire(path.join(serverDir, 'package.json'))('ws');
const endpoint = '/signalk/v1/api/vessels/self/environment/tide';

function request({ token, port = 3443, servername = 'localhost', trust = ca, method = 'GET', url = endpoint } = {}) {
  return new Promise((resolve, reject) => {
    const req = https.request({ host: '127.0.0.1', port, servername, ca: trust, method, path: url,
      headers: token ? { Authorization: `Bearer ${token}`, 'Content-Type': 'application/json' } : {} }, res => {
      res.resume(); res.on('end', () => resolve(res.statusCode));
    });
    req.setTimeout(5000, () => req.destroy(new Error('timeout')));
    req.on('error', reject);
    req.end(method === 'PUT' ? JSON.stringify({ value: true }) : undefined);
  });
}
function stream(token, trust = ca, servername = 'localhost') {
  return new Promise((resolve, reject) => {
    const ws = new WebSocket('wss://127.0.0.1:3443/signalk/v1/stream?subscribe=none', {
      ca: trust, servername, headers: token ? { Authorization: `Bearer ${token}` } : {}
    });
    let finished = false;
    let opened = false, hello = false;
    const done = (error, value) => {
      if (finished) return;
      finished = true; clearTimeout(timer); ws.terminate(); error ? reject(error) : resolve(value);
    };
    const timer = setTimeout(() => {
      // Signal K permits a token-free socket for in-band login, but no data.
      if (!token && opened && hello) done(null, 'no-data');
      else done(new Error('WebSocket timeout'));
    }, 3500);
    ws.on('open', () => { opened = true; ws.send(JSON.stringify({ context: 'vessels.self', subscribe: [{ path: 'environment.depth.belowTransducer', period: 1000, policy: 'instant' }] })); });
    ws.on('message', raw => {
      const message = JSON.parse(raw);
      if (message.name === 'signalk-server') hello = true;
      if ((message.updates || []).some(update => (update.values || []).some(value => value.path === 'environment.depth.belowTransducer' && Number.isFinite(value.value)))) done(null, 200);
    });
    ws.on('unexpected-response', (_, res) => { res.resume(); done(null, res.statusCode); });
    ws.on('error', error => done(error));
  });
}
function expiredToken() {
  const enc = object => Buffer.from(JSON.stringify(object)).toString('base64url');
  const body = enc({ alg: 'HS256', typ: 'JWT' }) + '.' + enc({ device: provision.clientId, iat: 1, exp: 2 });
  return body + '.' + crypto.createHmac('sha256', provision.secretKey).update(body).digest('base64url');
}
async function main() {
  assert.equal(await request({ token: provision.token }), 200);
  assert.equal(await stream(provision.token), 200);
  for (const token of [undefined, 'invalid.token.signature', expiredToken()]) {
    assert([401, 403].includes(await request({ token })));
    const result = await stream(token);
    assert(token ? [401, 403].includes(result) : result === 'no-data');
  }
  assert([401, 403].includes(await request({ token: provision.token, method: 'PUT', url: '/signalk/v1/api/vessels/self/electrical/switches/kielioSecurityTest/state' })));
  await assert.rejects(request({ token: provision.token, trust: [] }), /certificate|verify|issuer/i);
  await assert.rejects(request({ token: provision.token, servername: 'wrong.kielio.invalid' }), /Hostname|IP does not match/i);
  await assert.rejects(stream(provision.token, []), /certificate|verify|issuer/i);
  await assert.rejects(stream(provision.token, ca, 'wrong.kielio.invalid'), /Hostname|IP does not match/i);

  // Sign an expired leaf with the SAME trusted CA, so only its date is wrong.
  const fixture = path.join(runtime, 'expired-fixture');
  fs.mkdirSync(fixture, { recursive: true, mode: 0o700 });
  fs.writeFileSync(path.join(fixture, 'index'), '');
  fs.writeFileSync(path.join(fixture, 'serial'), Date.now().toString(16).padStart(16, '0') + '\n');
  const config = `[ca]\ndefault_ca=demo\n[demo]\ndatabase=${fixture}/index\nserial=${fixture}/serial\nnew_certs_dir=${fixture}\ndefault_md=sha256\npolicy=policy\n[policy]\ncommonName=supplied\n[server]\n` + fs.readFileSync(path.join(runtime, 'server.ext'), 'utf8');
  fs.writeFileSync(path.join(fixture, 'openssl.cnf'), config);
  execFileSync('openssl', ['ca', '-batch', '-config', path.join(fixture, 'openssl.cnf'), '-cert', path.join(runtime, 'ca.pem'),
    '-keyfile', path.join(runtime, 'ca-key.pem'), '-in', path.join(runtime, 'server.csr'), '-out', path.join(fixture, 'expired.pem'),
    '-extensions', 'server', '-startdate', '20200101000000Z', '-enddate', '20210101000000Z'], { stdio: 'pipe' });
  const expiredServer = https.createServer({ key: fs.readFileSync(path.join(runtime, 'ssl-key.pem')), cert: fs.readFileSync(path.join(fixture, 'expired.pem')) }, (_, res) => res.end('unexpected'));
  await new Promise(resolve => expiredServer.listen(0, '127.0.0.1', resolve));
  try { await assert.rejects(request({ port: expiredServer.address().port }), /expired/i); }
  finally { await new Promise(resolve => expiredServer.close(resolve)); }
  console.log('TLS demo: authenticated HTTPS/WSS, missing/invalid/expired tokens, readonly PUT rejection, untrusted CA, wrong hostname and expired certificate OK');
}
main().catch(error => { console.error(error.message); process.exitCode = 1; });
