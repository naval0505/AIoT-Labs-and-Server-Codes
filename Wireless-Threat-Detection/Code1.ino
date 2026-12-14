#include <WiFi.h>
#include <WebServer.h>

// Change these three settings before uploading.
const char* DASH_PASSWORD = "ChangeMe-Guard-2026";
const char* LAB_SSID = "ESP-GUARD-LAB";
const char* TRUSTED_BSSID = ""; // e.g. AA:BB:CC:DD:EE:FF, from your own router
const char* DASH_SSID = "ESP-GUARD";
const uint32_t SCAN_INTERVAL = 20000;

WebServer server(80);
String snapshot = "{\"state\":\"waiting\",\"total\":0,\"open\":0,\"protected\":0,\"alerts\":0,\"lab\":[],\"scans\":0}";
uint32_t lastScan = 0, scanCount = 0;
bool scanning = false, firstScan = true, apReady = false;
String scanState = "waiting";

String authName(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN: return "Open";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2 Enterprise";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    default: return "Other";
  }
}

// Escape strings before placing them in JSON.
String quoteJSON(const String& s) {
  String out = "\"";
  for (unsigned int i = 0; i < s.length(); ++i) {
    unsigned char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
    else if (c < 32 || c >= 127) { char buf[7]; snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c); out += buf; }
    else out += (char)c;
  }
  return out + "\"";
}

// Only the chosen lab SSID is listed. Other network identities are discarded.
void publishScan(int16_t n) {
  unsigned int open = 0, alerts = 0, listed = 0, matched = 0, labOpen = 0, unfamiliar = 0;
  bool configured = strlen(TRUSTED_BSSID) != 0;
  String rows = "[";
  for (int16_t i = 0; i < n; ++i) {
    wifi_auth_mode_t auth = WiFi.encryptionType(i);
    if (auth == WIFI_AUTH_OPEN) ++open;
    if (WiFi.SSID(i) != LAB_SSID) continue;
    ++matched;
    String bssid = WiFi.BSSIDstr(i);
    bool known = configured && bssid.equalsIgnoreCase(TRUSTED_BSSID);
    String status = !configured ? "Unverified" : known ? "Trusted BSSID" : "Review BSSID";
    bool insecure = auth == WIFI_AUTH_OPEN;
    bool unknown = configured && !known;
    if (insecure) { ++labOpen; status += " / OPEN WIFI"; }
    if (unknown) ++unfamiliar;
    if (insecure || unknown) ++alerts; // Count affected lab APs once.
    if (listed >= 32) continue;
    if (listed++) rows += ',';
    rows += "{\"bssid\":" + quoteJSON(bssid);
    rows += ",\"rssi\":" + String(WiFi.RSSI(i));
    rows += ",\"channel\":" + String(WiFi.channel(i));
    rows += ",\"auth\":" + quoteJSON(authName(auth));
    rows += ",\"status\":" + quoteJSON(status) + "}";
  }
  rows += ']';
  ++scanCount;
  snapshot = "{\"state\":\"ready\",\"total\":" + String(n);
  snapshot += ",\"open\":" + String(open);
  snapshot += ",\"protected\":" + String(n - open);
  snapshot += ",\"alerts\":" + String(alerts);
  snapshot += ",\"matched\":" + String(matched);
  snapshot += ",\"labOpen\":" + String(labOpen);
  snapshot += ",\"unfamiliar\":" + String(unfamiliar);
  snapshot += ",\"configured\":"; snapshot += configured ? "true" : "false";
  snapshot += ",\"ssid\":" + quoteJSON(LAB_SSID);
  snapshot += ",\"scans\":" + String(scanCount);
  snapshot += ",\"lab\":" + rows + "}";
  Serial.printf("Scan %lu: %d APs, %u lab matches, %u lab AP alerts\n", (unsigned long)scanCount, n, matched, alerts);
  WiFi.scanDelete();
}

const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP-GUARD v1.1</title><style>
*{box-sizing:border-box}body{margin:0;background:#10151e;color:#e8edf5;font:15px system-ui,sans-serif}main{max-width:950px;margin:auto;padding:28px 18px}header{display:flex;align-items:center;justify-content:space-between;gap:10px}h1{font-size:28px;margin:0;color:#74e8bc}h2{font-size:18px}p{line-height:1.5;color:#a9b7ca}small{color:#a9b7ca}.cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(125px,1fr));gap:12px;margin:24px 0}.card,.panel{background:#192332;border:1px solid #354258;border-radius:12px;padding:16px}.card strong{display:block;font-size:32px;margin-top:6px}.warning{color:#ffba66}.good{color:#74e8bc}.tablewrap{overflow:auto}table{border-collapse:collapse;width:100%;text-align:left;white-space:nowrap}th,td{padding:12px 9px;border-bottom:1px solid #354258}th{color:#a9b7ca;font-size:12px}#message{padding:12px;border-left:3px solid #74e8bc;background:#101923}#state{font-size:12px}footer{margin-top:20px}</style></head>
<body><main><header><div><h1>ESP-GUARD v1.1</h1><small>Passive wireless security monitor</small></div><span id="state">Connecting...</span></header>
<div class="cards"><div class="card">APs observed<strong id="total">-</strong></div><div class="card">Open<strong id="open">-</strong></div><div class="card">Non-open<strong id="protected">-</strong></div><div class="card">Review alerts<strong class="warning" id="alerts">-</strong></div></div>
<section class="panel"><h2>Lab access points</h2><p id="labname">Waiting for first scan...</p><p id="message">Scanning broadcasts. No client traffic is captured.</p><div class="tablewrap"><table><thead><tr><th>BSSID</th><th>Signal</th><th>Channel</th><th>Security</th><th>Status</th></tr></thead><tbody id="rows"></tbody></table></div><p><small>Only the configured lab SSID is listed. A different BSSID is a review signal, not proof of a rogue AP. Non-open does not mean secure.</small></p></section>
<footer><small id="count">No completed scans</small><p>2.4 GHz only | Local dashboard | No internet required</p></footer></main>
<script>
const el=id=>document.getElementById(id);
function render(d){
  for(const k of ['total','open','protected','alerts']) el(k).textContent=d[k];
  el('count').textContent='Completed scans: '+d.scans;
  if(!d.scans)return;
  el('labname').textContent='Monitored SSID: '+d.ssid;
  const messages=[];
  if(d.labOpen)messages.push('WARNING: '+d.labOpen+' monitored access point(s) are open (no Wi-Fi encryption).');
  if(d.unfamiliar)messages.push('Review: '+d.unfamiliar+' unfamiliar BSSID(s) for the lab SSID.');
  if(!d.matched)messages.push('Lab SSID not observed in this scan.');
  if(!d.configured)messages.push('BSSID baseline not configured; open-network checks are still active.');
  if(!messages.length)messages.push('No open or unfamiliar lab access points observed.');
  if(d.open)messages.push('Total open APs observed in scan: '+d.open+' (including non-lab networks, if any).');
  const msg=messages.join(' ');
  el('message').textContent=msg;
  el('message').style.borderColor=d.alerts?'#ffba66':'#74e8bc';
  el('rows').replaceChildren();
  for(const r of d.lab){const tr=document.createElement('tr');for(const v of [r.bssid,r.rssi+' dBm',r.channel,r.auth,r.status]){const td=document.createElement('td');td.textContent=v;tr.appendChild(td);}tr.lastChild.className=r.status==='Trusted BSSID'?'good':'warning';el('rows').appendChild(tr);}
  if(d.matched>d.lab.length)el('message').textContent+=' Showing first '+d.lab.length+' matches.';
}
async function refresh(){try{const response=await fetch('/api/status',{cache:'no-store'});if(!response.ok)throw Error('HTTP');const data=await response.json();render(data.snapshot);el('state').textContent=data.scanState==='scanning'?'Scanning... (last completed results)':data.scanState==='error'?'Scan failed; results may be stale':data.scanState==='ready'?'Online':'Waiting';}catch(e){el('state').textContent='Disconnected; results may be stale';}finally{setTimeout(refresh,3000);}}
refresh();
</script></body></html>)HTML";

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP_STA);
  // No WiFi.begin(): never associate with the monitored network.
  apReady = WiFi.softAP(DASH_SSID, DASH_PASSWORD);
  if (!apReady) { Serial.println("Dashboard AP failed; check settings and reboot."); return; }
  Serial.print("Dashboard: http://"); Serial.println(WiFi.softAPIP());
  server.on("/", HTTP_GET, [](){ server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/api/status", HTTP_GET, [](){
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", "{\"scanState\":" + quoteJSON(scanState) + ",\"snapshot\":" + snapshot + "}");
  });
  server.begin();
}

void loop() {
  if (!apReady) { delay(1000); return; }
  server.handleClient();
  if (scanning) {
    int16_t n = WiFi.scanComplete();
    if (n >= 0) { publishScan(n); scanning = false; scanState = "ready"; lastScan = millis(); }
    else if (n != WIFI_SCAN_RUNNING) { WiFi.scanDelete(); scanning = false; scanState = "error"; lastScan = millis(); }
  } else if (firstScan || (uint32_t)(millis() - lastScan) >= SCAN_INTERVAL) {
    firstScan = false;
    // async=true, show_hidden=false, passive=true, max dwell=300ms/channel
    int16_t result = WiFi.scanNetworks(true, false, true, 300);
    if (result == WIFI_SCAN_RUNNING) { scanning = true; scanState = "scanning"; }
    else if (result >= 0) { publishScan(result); scanState = "ready"; lastScan = millis(); }
    else { scanState = "error"; lastScan = millis(); }
  }
  delay(5);
}
