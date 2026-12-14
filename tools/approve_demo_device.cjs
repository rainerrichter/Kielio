// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
// Local test helper ONLY. Uses the private demo signing key; never prints tokens.
const fs=require('node:fs');const path=require('node:path');const https=require('node:https');const crypto=require('node:crypto');
const runtime=path.resolve(__dirname,'../.pio/signalk-demo-tls');
const provision=JSON.parse(fs.readFileSync(path.join(runtime,'provision.json'),'utf8'));
const encode=value=>Buffer.from(JSON.stringify(value)).toString('base64url');
const now=Math.floor(Date.now()/1000);
const unsigned=encode({alg:'HS256',typ:'JWT'})+'.'+encode({id:'kielio-demo-admin',iat:now,exp:now+300});
const adminToken=unsigned+'.'+crypto.createHmac('sha256',provision.secretKey).update(unsigned).digest('base64url');
function request(method,url,body){return new Promise((resolve,reject)=>{
  const req=https.request({hostname:'localhost',port:3443,path:url,method,ca:fs.readFileSync(path.join(runtime,'ca.pem')),headers:{Authorization:'Bearer '+adminToken,'Content-Type':'application/json'}},res=>{
    let response='';res.on('data',part=>{response+=part;if(response.length>65536)req.destroy(Error('Demo response too large'));});
    res.on('end',()=>{if(res.statusCode!==200)return reject(Error('Demo HTTP '+res.statusCode));try{resolve(response.startsWith('{')||response.startsWith('[')?JSON.parse(response):response);}catch{reject(Error('Invalid demo response'));}});
  });req.on('error',reject);req.setTimeout(5000,()=>req.destroy(Error('Demo timeout')));req.end(body?JSON.stringify(body):undefined);
});}
(async()=>{
  const pending=await request('GET','/skServer/security/access/requests');
  if(!Array.isArray(pending))throw Error('Unexpected request list');
  const list=pending.map(item=>({clientId:item.accessIdentifier,description:item.accessDescription,permissions:item.permissions}));
  if(!process.argv[2]||process.argv[2]==='--list'){console.log(JSON.stringify(list,null,2));return;}
  const selected=list.find(item=>item.clientId===process.argv[2]);
  if(!selected||selected.permissions!=='readonly')throw Error('Select an existing readonly demo request by clientId');
  await request('PUT','/skServer/security/access/requests/'+encodeURIComponent(selected.clientId)+'/approved',{permissions:'readonly',expiration:'NEVER'});
  console.log('Demo device approved: readonly, permanent, revocable. No token printed.');
})().catch(error=>{console.error(error.message);process.exitCode=1;});
