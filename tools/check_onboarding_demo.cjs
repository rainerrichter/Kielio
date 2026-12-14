// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
// Local disposable TLS demo only. Never print tokens or run against a boat server.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const https = require('node:https');
const crypto = require('node:crypto');
const root = path.resolve(__dirname, '../.pio/signalk-demo-tls');
const provision = JSON.parse(fs.readFileSync(path.join(root, 'provision.json')));
const ca = fs.readFileSync(path.join(root, 'ca.pem'));
const encode = value => Buffer.from(JSON.stringify(value)).toString('base64url');
const unsigned = encode({alg:'HS256',typ:'JWT'}) + '.' + encode({id:'kielio-demo-admin',exp:Math.floor(Date.now()/1000)+300});
const admin = unsigned + '.' + crypto.createHmac('sha256',provision.secretKey).update(unsigned).digest('base64url');
function request(method, url, body, token) {
  return new Promise((resolve,reject) => {
    const req = https.request({host:'localhost',port:3443,path:url,method,ca,
      headers:{'Content-Type':'application/json',...(token?{Authorization:'Bearer '+token}:{})}},res => {
      let raw='';res.on('data',part=>{raw+=part;if(raw.length>65536)req.destroy(Error('Response too large'));});
      res.on('end',()=>{let data;try{data=JSON.parse(raw);}catch{data=raw;}resolve({code:res.statusCode,data});});
    });
    req.on('error',reject);req.setTimeout(5000,()=>req.destroy(Error('Timeout')));
    req.end(body?JSON.stringify(body):undefined);
  });
}
const id=crypto.randomUUID();
const control='/skServer/security/access/requests/'+id;
const dataPath='/signalk/v1/api/vessels/self/environment/depth/belowTransducer';
(async()=>{
  let created=false;
  try {
    const initial=await request('POST','/signalk/v1/access/requests',{clientId:id,description:'Kielio disposable onboarding test',permissions:'readonly'});
    assert.equal(initial.code,202);assert.equal(initial.data.state,'PENDING');
    assert.match(initial.data.href,/^\/signalk\/v1\/(access\/)?requests\/[a-zA-Z0-9_-]+$/);
    assert.equal((await request('GET',initial.data.href)).data.state,'PENDING');
    assert.equal((await request('PUT',control+'/approved',{permissions:'readonly',expiration:'NEVER'},admin)).code,200);created=true;
    const reply=await request('GET',initial.data.href);
    assert.equal(reply.data.accessRequest.permission,'APPROVED');
    const token=reply.data.accessRequest.token;
    const payload=JSON.parse(Buffer.from(token.split('.')[1],'base64url'));
    assert.equal(payload.device,id);assert.equal(payload.exp,undefined);
    assert.equal((await request('GET',dataPath,null,token)).code,200);
    assert([401,403].includes((await request('PUT','/signalk/v1/api/vessels/self/electrical/switches/kielioOnboardingTest/state',{value:true},token)).code));
    assert.equal((await request('DELETE','/skServer/security/devices/'+id,null,admin)).code,200);created=false;
    assert([401,403].includes((await request('GET',dataPath,null,token)).code));
    console.log('Onboarding demo: pending → readonly NEVER approval → data → denied write → revoked token OK.');
  } finally {
    if(created) await request('DELETE','/skServer/security/devices/'+id,null,admin);
  }
})().catch(error=>{console.error(error.message);process.exitCode=1;});
