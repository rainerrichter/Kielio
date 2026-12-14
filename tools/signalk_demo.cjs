// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
// Startet den vorhandenen Signal-K-Server mit simulierten Kielio-Daten.
// Aufruf: node tools/signalk_demo.cjs [Pfad/zum/signalk-server]
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { randomBytes } = require('node:crypto');

const serverDir = path.resolve(process.argv[2] || process.env.KIELIO_SIGNALK_SERVER || path.join(__dirname, '../.pio/signalk-server/node_modules/signalk-server'));
const useTls = process.env.KIELIO_DEMO_TLS === '1';
const runtimeDir = path.resolve(__dirname, useTls ? '../.pio/signalk-demo-tls' : '../.pio/signalk-demo');
fs.mkdirSync(runtimeDir, { recursive: true });
let provision;
if (useTls) {
  provision = JSON.parse(fs.readFileSync(path.join(runtimeDir, 'provision.json'), 'utf8'));
  if (provision.expiresAt != null && provision.expiresAt <= Date.now() / 1000) console.warn('Old compile-time demo token expired; use device enrollment for a new readonly grant.');
}
// Eigene Konfiguration; der vorhandene Server und ~/.signalk bleiben unveraendert.
process.env.SIGNALK_NODE_CONFIG_DIR = runtimeDir;
process.env.SIGNALK_DISABLE_SERVER_UPDATES = '1';
const previous = useTls && fs.existsSync(path.join(runtimeDir,'security.json')) ? JSON.parse(fs.readFileSync(path.join(runtimeDir,'security.json'),'utf8')) : {};
const securityConfig = {
  ...previous,
  immutableConfig: !useTls,
  allow_readonly: !useTls,
  allowNewUserRegistration: false,
  allowDeviceAccessRequests: useTls,
  // Human login lifetime stays finite; device approvals explicitly choose NEVER.
  expiration: useTls ? '1h' : '1d',
  secretKey: useTls ? provision.secretKey : randomBytes(32).toString('hex'),
  users: useTls ? (previous.users || []) : [],
  devices: useTls ? (previous.devices || [{ clientId: provision.clientId, permissions: 'readonly', description: 'Kielio TLS demo' }]) : []
};
if (useTls && !securityConfig.users.some(user => user.username === 'kielio-demo-admin')) {
  const bcrypt = require(require.resolve('bcryptjs',{paths:[serverDir]}));
  securityConfig.users.push({username:'kielio-demo-admin',type:'admin',password:bcrypt.hashSync(randomBytes(32).toString('hex'),10)});
}
fs.writeFileSync(path.join(runtimeDir, 'security.json'), JSON.stringify(securityConfig), { mode: 0o600 });

const Server = require(serverDir);
// Read security.json through the normal server path so approvals are persisted.
// Passing securityConfig as an argument would keep all later changes in RAM only.
const server = new Server({
  config: {
    appPath: serverDir,
    configPath: runtimeDir,
    settings: {
      port: useTls ? 3444 : 3000,
      ssl: useTls,
      sslport: 3443,
      mdns: false,
      pipedProviders: [],
      interfaces: { plugins: false, tcp: false, 'nmea-tcp': false },
      security: { strategy: './tokensecurity' }
    },
    defaults: { vessels: { self: {
      name: 'Kielio DEMO',
      uuid: 'urn:mrn:signalk:uuid:bd430000-0000-4000-8000-000000000001'
    } } }
  }
});

const startedAt = Date.now();
const highTime = new Date(startedAt + (2 * 60 + 14) * 60000).toISOString();
const lowTime = new Date(startedAt + (8 * 60 + 27) * 60000).toISOString();
function publish() {
  const phase = (Date.now() - startedAt) / 1000;
  const stw = 3.05 + 0.1 * Math.sin(phase / 12);
  const aws = 7.2 + 0.4 * Math.sin(phase / 7);
  const awa = (-45 + 5 * Math.sin(phase / 9)) * Math.PI / 180;
  // Synthetic wind triangle over water (no leeway), for the demo only.
  const trueForward = aws * Math.cos(awa) - stw;
  const trueSide = aws * Math.sin(awa);
  const values = {
    'navigation.datetime': new Date().toISOString(),
    'navigation.position': { latitude: 53.8721, longitude: 8.7065 },
    'navigation.speedOverGround': 2.83 + 0.15 * Math.sin(phase / 8),
    'navigation.speedThroughWater': stw,
    'navigation.courseOverGroundTrue': (245 + 3 * Math.sin(phase / 12)) * Math.PI / 180,
    'environment.depth.belowTransducer': 6.4 + 0.3 * Math.sin(phase / 10),
    'environment.wind.speedApparent': aws,
    'environment.wind.angleApparent': awa,
    'environment.wind.speedTrue': Math.hypot(trueForward, trueSide),
    'environment.wind.angleTrueWater': Math.atan2(trueSide, trueForward),
    'environment.outside.pressure': 101320,
    'environment.water.temperature': 281.75,
    'environment.tide.stationName': 'DEMO Cuxhaven',
    'environment.tide.heightHigh': 3.42,
    'environment.tide.heightLow': 0.31,
    'environment.tide.heightNow': 2.08,
    'environment.tide.timeHigh': highTime,
    'environment.tide.timeLow': lowTime
  };
  for (const [id, name, voltage, current, soc, temperature, remaining] of [
    ['service', 'Verbraucher', 12.65, 6.4, 0.78, 296.15, 46800],
    ['starter', 'Starter', 14.15, -0.8, 0.99, 295.15, null],
    ['bow', 'Bugstrahl', 12.82, 0.4, 0.91, 294.15, 108000]
  ]) {
    const prefix = `electrical.batteries.${id}`;
    values[`${prefix}.name`] = name;
    values[`${prefix}.voltage`] = voltage + 0.02 * Math.sin(phase / 11);
    values[`${prefix}.current`] = current + 0.1 * Math.sin(phase / 8);
    values[`${prefix}.capacity.stateOfCharge`] = soc;
    values[`${prefix}.temperature`] = temperature;
    values[`${prefix}.capacity.timeRemaining`] = remaining;
  }
  for (const [id, name, rpm, hours] of [
    ['port', 'Motor BB', 2200, 1234.5], ['starboard', 'Motor StB', 2180, 1228.3]
  ]) {
    const prefix = `propulsion.${id}`;
    values[`${prefix}.label`] = name;
    values[`${prefix}.state`] = 'started';
    values[`${prefix}.revolutions`] = (rpm + 25 * Math.sin(phase / 10)) / 60;
    values[`${prefix}.coolantTemperature`] = 355.15 + Math.sin(phase / 18);
    values[`${prefix}.temperature`] = 357.15;
    values[`${prefix}.oilPressure`] = 280000 + 5000 * Math.sin(phase / 15);
    values[`${prefix}.alternatorVoltage`] = 14.2;
    values[`${prefix}.runTime`] = hours * 3600 + phase;
  }
  for (const [type, name, capacity, baseLevel] of [
    ['fuel', 'Diesel', 0.150, 0.71],
    ['freshWater', 'Trinkwasser', 0.240, 0.38],
    ['blackWater', 'Faekalientank', 0.060, 0.64]
  ]) {
    const prefix = `tanks.${type}.0`;
    const level = baseLevel + 0.02 * Math.sin(phase / 25);
    values[`${prefix}.name`] = name;
    values[`${prefix}.capacity`] = capacity;
    values[`${prefix}.currentLevel`] = level;
    values[`${prefix}.currentVolume`] = capacity * level;
  }
  server.app.handleMessage('Kielio-Demo', {
    context: 'vessels.self',
    updates: [{ timestamp: new Date().toISOString(), values: Object.entries(values).map(([path, value]) => ({ path, value })) }]
  });
}

let timer;
server.start().then(() => {
  publish();
  timer = setInterval(publish, 1000);
  console.log('Kielio DEMO: simulierte Daten jede Sekunde; keine Navigationsdaten.');
  for (const addresses of Object.values(os.networkInterfaces())) {
    for (const address of addresses || []) {
      if (address.family === 'IPv4' && !address.internal) console.log(`Demo-Server: ${useTls ? 'https' : 'http'}://${address.address}:${useTls ? 3443 : 3000}`);
    }
  }
}).catch(error => { console.error(error); process.exit(1); });

for (const signal of ['SIGINT', 'SIGTERM']) {
  process.on(signal, async () => {
    clearInterval(timer);
    await server.stop();
    process.exit(0);
  });
}
