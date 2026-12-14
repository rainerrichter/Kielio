// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <Arduino.h>
// Setup form in German and English. Texts live in the T table below; elements
// name their text with data-t (content) or data-p (placeholder).
static const char KIELIO_SETUP_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Kielio</title><style>
:root{color-scheme:dark;font:16px system-ui;background:#0b1118;color:#edf3f8}body{max-width:680px;margin:0 auto;padding:24px 18px 48px}h1{font-size:30px;margin-bottom:8px}p{color:#bac7d3;line-height:1.55}.card{background:#121d28;border:1px solid #293d50;border-radius:16px;padding:22px;margin-top:22px}label{display:block;font-weight:600;margin:18px 0 7px}input,textarea,button,select{box-sizing:border-box;width:100%;font:inherit;border-radius:8px;padding:12px;border:1px solid #3c5266;background:#0b141e;color:#edf3f8}textarea{font:12px monospace;min-height:120px}button{background:#4fc3f7;color:#07141b;font-weight:700;cursor:pointer;margin-top:18px;border:0}button.secondary{background:#243648;color:#edf3f8}small{display:block;color:#aab8c5;margin-top:6px;line-height:1.5}.status{border-left:3px solid #4fc3f7;padding:12px;background:#172b3b;white-space:pre-wrap;overflow-wrap:anywhere}#fingerprint{font:12px monospace;overflow-wrap:anywhere}input[type=checkbox]{width:auto;margin-right:8px}details{margin-top:20px}button:disabled{opacity:.5;cursor:wait}.top{display:flex;gap:16px;align-items:flex-end;justify-content:space-between}.top select{width:auto}
</style></head><body><div class="top"><h1 data-t="title"></h1><select id="language" aria-label="Sprache / Language"><option value="de">Deutsch</option><option value="en">English</option></select></div><p data-t="intro"></p>
<div id="status" class="status"></div>
<form id="form" class="card"><h2 data-t="hWifi"></h2>
<label for="ssid" data-t="lSsid"></label><input id="ssid" maxlength="32" required autocomplete="off">
<label for="password" data-t="lPassword"></label><input id="password" type="password" maxlength="64" autocomplete="new-password"><small id="passwordNote"></small>
<label for="host" data-t="lHost"></label><input id="host" required maxlength="253" data-p="pHost"><small data-t="nHost"></small>
<label for="port">HTTPS-Port</label><input id="port" type="number" min="1" max="65535" value="3443" required>
<label for="file" data-t="lFile"></label><input id="file" type="file" accept=".pem,.crt,.cer,text/plain"><small data-t="nFile"></small>
<label for="ca" data-t="lCa"></label><textarea id="ca" maxlength="4096" required spellcheck="false" placeholder="-----BEGIN CERTIFICATE-----"></textarea><small id="fingerprint"></small>
<details><summary data-t="sTime"></summary><label for="ntp" data-t="lNtp"></label><input id="ntp" maxlength="253" data-p="pNtp"><label for="fallback">NTP-Fallback</label><input id="fallback" maxlength="253" value="pool.ntp.org"><small data-t="nTime"></small></details>
<button id="save" type="submit" data-t="bSave"></button><button id="pair" type="button" class="secondary" data-t="bPair"></button>
<small data-t="nSave"></small>
</form><div class="card"><h2 data-t="hStored"></h2><p data-t="pStored"></p><small id="identity"></small></div>
<script nonce="@@NONCE@@">
const T={de:{title:'Kielio einrichten',intro:'Einmal verbinden. Danach meldet sich dein Display selbst am Bordserver an.',loading:'Einstellungen werden geladen …',
hWifi:'WLAN und Bordserver',lSsid:'Bord-WLAN',lPassword:'WLAN-Passwort',pwNew:'Dein WLAN-Passwort bleibt auf dem Display.',pwKeep:'Leer lassen, um das gespeicherte Passwort für dieses WLAN zu behalten.',
lHost:'Signal-K-Host',pHost:'z. B. 10.10.10.1 oder signalk.bord',nHost:'Nur IP-Adresse oder DNS-Name, ohne https:// und ohne Pfad.',
lFile:'CA-Zertifikat des Bordservers',nFile:'Die öffentliche CA-Datei über einen vertrauenswürdigen Weg vom Server übernehmen. Kein privater Schlüssel.',lCa:'CA-Zertifikat (PEM)',
sTime:'Zeitquelle',lNtp:'NTP-Server an Bord',pNtp:'Leer = Signal-K-Host',nTime:'Für Offline-Betrieb einen lokalen Zeitserver verwenden. Ein leeres Fallback-Feld schaltet öffentliche Zeitserver ab.',
bSave:'Speichern und verbinden',bPair:'Gerätefreigabe neu anfordern',nSave:'Der Bildschirm startet kurz neu. Danach am Signal-K-Server die Anfrage „Kielio“ mit Leserechten genehmigen. Für ein festes Display dort die Gültigkeit „NEVER / nie“ wählen.',
hStored:'Was wird gespeichert?',pStored:'WLAN, Server, CA, Gerätefreigabe und Sprache bleiben bei normalen Firmwareupdates erhalten. Passwörter und Tokens werden hier nicht angezeigt. Eine Freigabe lässt sich am Server jederzeit widerrufen.',
fingerprint:'Gespeicherte CA (SHA-256): ',identity:'Geräte-ID: ',paired:'Display bereits freigegeben. Bei unverändertem Server bleibt die Freigabe erhalten.',unpaired:'Nach dem Speichern am Signal-K-Server die Geräteanfrage genehmigen.',
offline:'Verbindung zum Display fehlgeschlagen. Seite neu laden.',caLarge:'CA-Datei zu groß.',saveFailed:'Speichern fehlgeschlagen',saving:'Wird gespeichert. Kielio startet neu und verbindet sich mit dem Bord-WLAN.\nJetzt am Signal-K-Server die Geräteanfrage genehmigen. Den weiteren Status siehst du auf dem Display.'},
en:{title:'Set up Kielio',intro:'Connect once. Your display then registers itself with the boat server.',loading:'Loading settings …',
hWifi:'Wi-Fi and boat server',lSsid:'Boat Wi-Fi',lPassword:'Wi-Fi password',pwNew:'Your Wi-Fi password stays on the display.',pwKeep:'Leave empty to keep the stored password for this Wi-Fi.',
lHost:'Signal K host',pHost:'e.g. 10.10.10.1 or signalk.boat',nHost:'IP address or DNS name only, without https:// and without a path.',
lFile:'CA certificate of the boat server',nFile:'Copy the public CA file from the server over a trusted path. Never a private key.',lCa:'CA certificate (PEM)',
sTime:'Time source',lNtp:'On-board NTP server',pNtp:'Empty = Signal K host',nTime:'Use a local time server for offline operation. An empty fallback field disables public time servers.',
bSave:'Save and connect',bPair:'Request device approval again',nSave:'The screen restarts briefly. Then approve the “Kielio” request on the Signal K server with read-only permission. For a fixed display choose the timeout “NEVER”.',
hStored:'What is stored?',pStored:'Wi-Fi, server, CA, device approval and language survive normal firmware updates. Passwords and tokens are not shown here. An approval can be revoked on the server at any time.',
fingerprint:'Stored CA (SHA-256): ',identity:'Device ID: ',paired:'Display already approved. The approval is kept as long as the server stays the same.',unpaired:'After saving, approve the device request on the Signal K server.',
offline:'Could not reach the display. Reload the page.',caLarge:'CA file too large.',saveFailed:'Saving failed',saving:'Saving. Kielio restarts and connects to the boat Wi-Fi.\nNow approve the device request on the Signal K server. The display shows further status.'}};
let state={},nonce='',lang=(navigator.language||'').startsWith('de')?'de':'en',statusKey='loading',statusText='';
const $=id=>document.getElementById(id),t=key=>T[lang][key];
const status=(key,text)=>{statusKey=key;statusText=text||'';$('status').textContent=key?t(key):statusText;};
function render(){document.documentElement.lang=lang;$('language').value=lang;document.title=t('title');
document.querySelectorAll('[data-t]').forEach(e=>e.textContent=t(e.dataset.t));document.querySelectorAll('[data-p]').forEach(e=>e.placeholder=t(e.dataset.p));
$('passwordNote').textContent=t(state.passwordSet?'pwKeep':'pwNew');$('fingerprint').textContent=state.fingerprint?t('fingerprint')+state.fingerprint:'';
$('identity').textContent=state.clientId?t('identity')+state.clientId:'';status(statusKey,statusText);}
$('language').onchange=()=>{lang=$('language').value;render();};render();
fetch('/api/config',{cache:'no-store'}).then(r=>r.json()).then(data=>{state=data;nonce=data.nonce;if(T[data.language])lang=data.language;for(const key of ['ssid','host','port','ca','ntp','fallback'])$(key).value=data[key]??'';statusKey=data.paired?'paired':'unpaired';render();}).catch(()=>status('offline'));
$('file').onchange=async()=>{const file=$('file').files[0];if(file){if(file.size>4096){status('caLarge');return;}$('ca').value=await file.text();}};
async function save(repair){if(!$('form').reportValidity())return;const body={};for(const key of ['ssid','password','host','ca','ntp','fallback'])body[key]=$(key).value;body.port=Number($('port').value);body.keepPassword=!body.password&&body.ssid===state.ssid&&state.passwordSet;body.repair=repair;body.language=lang;$('save').disabled=$('pair').disabled=true;try{const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json','X-Kielio-Setup':nonce},body:JSON.stringify(body)});const result=await r.json();if(!r.ok)throw Error(result.error||t('saveFailed'));status('saving');}catch(error){status('',error.message);$('save').disabled=$('pair').disabled=false;}}
$('form').onsubmit=event=>{event.preventDefault();save(false);};$('pair').onclick=()=>save(true);
</script></body></html>)HTML";
