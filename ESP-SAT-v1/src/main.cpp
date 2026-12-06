#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <esp_system.h>
#include <cstring>
#include <cmath>

// Private educational testbed; no connection to real spacecraft.
constexpr uint8_t CHANNEL = 6;
const uint8_t SAT[] = {0xd4,0x05,0x92,0x79,0x91,0xf8};
const uint8_t GND[] = {0xd4,0xe9,0xf4,0xfb,0x01,0x74};
const uint8_t SEC[] = {0x30,0xed,0xa0,0x65,0xa7,0xd4};
constexpr uint32_t MAGIC = 0x45534154;
const char* node = ROLE==1 ? "SAT-01" : ROLE==2 ? "GND-01" : "SEC-01";
struct __attribute__((packed)) Packet {
  uint32_t magic, session, seq, uptime;
  uint16_t battery, altitude;
  int16_t temp;
};
static_assert(sizeof(Packet)==22,"packet layout changed");
struct Rx { uint8_t mac[6]; Packet p; };
QueueHandle_t queueRx;
bool ready=false, seen=false, stale=false;
uint32_t lastBeat=0,lastTx=0,lastRx=0,lastSeq=0,lastSession=0, gaps=0, count=0, seq=0, session=0;
void event(const char* name){ Serial.printf("{\"node\":\"%s\",\"event\":\"%s\"}\n",node,name); }
void telemetry(const Packet& p,const char* name){
  Serial.printf("{\"node\":\"%s\",\"event\":\"%s\",\"session\":%lu,\"seq\":%lu,\"battery\":%.1f,\"temperature\":%.1f,\"altitude\":%u,\"uptime\":%lu,\"received\":%lu,\"gaps\":%lu}\n",node,name,(unsigned long)p.session,(unsigned long)p.seq,p.battery/10.0,p.temp/10.0,(unsigned)p.altitude,(unsigned long)p.uptime,(unsigned long)count,(unsigned long)gaps);
}
void receive(const uint8_t* mac,const uint8_t* data,int len){
  if(!queueRx || len != sizeof(Packet) || memcmp(mac,SAT,6)!=0) return;
  Rx r; memcpy(r.mac,mac,6); memcpy(&r.p,data,sizeof(Packet));
  xQueueSend(queueRx,&r,0);
}
bool addPeer(const uint8_t* mac){
  esp_now_peer_info_t p={}; memcpy(p.peer_addr,mac,6); p.channel=CHANNEL; p.ifidx=WIFI_IF_STA; p.encrypt=false;
  return esp_now_add_peer(&p)==ESP_OK;
}
void setup(){
  Serial.begin(115200); delay(1200);
  queueRx=xQueueCreate(16,sizeof(Rx));
  if(!queueRx){event("queue_error"); return;}
  WiFi.mode(WIFI_STA); WiFi.disconnect(); WiFi.setSleep(false);
  if(esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE)!=ESP_OK){event("channel_error");return;}
  uint8_t actual[6]; esp_wifi_get_mac(WIFI_IF_STA,actual);
  const uint8_t* expected=ROLE==1?SAT:ROLE==2?GND:SEC;
  Serial.printf("{\"node\":\"%s\",\"event\":\"radio_identity\",\"mac\":\"%02x:%02x:%02x:%02x:%02x:%02x\"}\n",node,actual[0],actual[1],actual[2],actual[3],actual[4],actual[5]);
  if(memcmp(actual,expected,6)!=0){event("mac_mismatch");return;}
  if(esp_now_init()!=ESP_OK){event("espnow_error");return;}
  if(ROLE==1){if(!addPeer(GND)||!addPeer(SEC)){event("peer_error");return;}}
  else if(esp_now_register_recv_cb(receive)!=ESP_OK){event("callback_error");return;}
  session=esp_random(); ready=true; event("ready");
}
void loop(){
  const uint32_t now=millis();
  if(now-lastBeat>=2000){lastBeat=now;event(ready?"heartbeat":"not_ready");}
  if(!ready){delay(50);return;}
  if(ROLE==1 && now-lastTx>=1000){
    lastTx=now;
    Packet p={MAGIC,session,++seq,now/1000,(uint16_t)(920+40*sin(now/60000.0)),550,(int16_t)(310+35*sin(now/20000.0))};
    auto a=esp_now_send(GND,(const uint8_t*)&p,sizeof(p));
    delay(15);
    auto b=esp_now_send(SEC,(const uint8_t*)&p,sizeof(p));
    telemetry(p,"tx_queued");
    if(a!=ESP_OK||b!=ESP_OK)event("send_queue_error");
  }
  if(ROLE!=1){
    Rx r;
    while(xQueueReceive(queueRx,&r,0)==pdTRUE){
      const Packet& p=r.p;
      if(p.magic!=MAGIC||p.battery>1000||p.altitude!=550||p.temp< -600||p.temp>1000){event("invalid_packet");continue;}
      if(seen&&lastSession==p.session){
        if(p.seq<=lastSeq){event("duplicate_or_out_of_order");continue;}
        if(p.seq-lastSeq>1){gaps+=p.seq-lastSeq-1;event("sequence_gap");}
      } else if(seen){event("satellite_restarted");}
      if(stale)event("link_restored");
      seen=true;stale=false;lastRx=now;lastSession=p.session;lastSeq=p.seq;++count;
      telemetry(p,"rx");
    }
    if(seen&&!stale&&now-lastRx>5000){stale=true;event("link_timeout");}
  }
  delay(5);
}
