// ============================================================
//  BASE STATION (ตัวส่ง) — วางที่เคาน์เตอร์  [เวอร์ชัน standalone]
//  ปล่อย WiFi hotspot + เสิร์ฟหน้าเว็บเอง -> มือถือกดเรียกคิวได้โดยไม่ต้องมีคอม
//  (จ่ายไฟ base ด้วย powerbank ก็พอ) ยังรับคำสั่งทาง Serial ได้ด้วย (สำรอง)
//
//  ต่อมือถือ WiFi ชื่อ AP_SSID แล้วเปิด http://192.168.4.1
//
//  ฟีเจอร์: SHOP_ID กันชนร้านอื่น, ยิงซ้ำกันสัญญาณหาย, รับ ack จาก pager
// ============================================================
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <WebServer.h>
#include "index_html.h"

// ===== ตั้งค่าร้าน (ต้องตรงกับ pager ทุกตัว) =====
#define SHOP_ID       1
#define WIFI_CHANNEL  1            // ต้องตรงกับ pager (softAP จะคุม channel ให้)

// ===== WiFi hotspot ของ base =====
#define AP_SSID       "Pager-Shop1"
#define AP_PASS       "pager1234"  // >= 8 ตัวอักษร (ตั้งเป็น "" ถ้าอยากเปิดแบบไม่มีรหัส)

// ===== การยิงซ้ำ =====
#define RETRY_INTERVAL   2000
#define CALL_ATTEMPTS    4
#define CANCEL_ATTEMPTS  3
#define MAX_PENDING      20

// ===== state สำหรับหน้าเว็บ =====
#define MAX_ACTIVE   20
#define WARN_AFTER   20            // วินาที
#define LOG_SIZE     15

uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

typedef struct {
  uint8_t shopId;
  uint8_t pagerId;
  uint8_t action;    // 1=เรียก, 0=ยกเลิก, 2=รับทราบ(จาก pager)
} PagerMessage;
PagerMessage msg;

// ---- คิวที่กำลังยิงซ้ำ ----
typedef struct {
  bool active; uint8_t pagerId; uint8_t action; uint8_t attempts; unsigned long lastSend;
} Pending;
Pending pending[MAX_PENDING];

// ---- ธงรับ ack (ตั้งใน callback, จัดการใน loop) ----
volatile bool acked[256];
volatile bool anyAck = false;

// ---- state หน้าเว็บ: คิวที่ค้าง + log ----
typedef struct { bool used; uint8_t id; unsigned long called; } Active;
Active active[MAX_ACTIVE];
typedef struct { unsigned long eid; uint8_t id; uint8_t type; unsigned long t; } LogE; // type 0=call 1=ack 2=cancel
LogE logbuf[LOG_SIZE]; int logN = 0;
unsigned long eidCounter = 0;

WebServer server(80);

// ============ ESP-NOW ============
void broadcastMsg(uint8_t pagerId, uint8_t action) {
  msg.shopId = SHOP_ID; msg.pagerId = pagerId; msg.action = action;
  esp_now_send(broadcastAddress, (uint8_t *)&msg, sizeof(msg));
}
void onSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  if (status != ESP_NOW_SEND_SUCCESS) Serial.println("  -> ส่งไม่ออก");
}
void onRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(PagerMessage)) return;
  PagerMessage m; memcpy(&m, data, sizeof(m));
  if (m.shopId != SHOP_ID) return;
  if (m.action != 2) return;
  acked[m.pagerId] = true; anyAck = true;
}

// ============ pending (ยิงซ้ำ) ============
int findPending(uint8_t id) {
  for (int i = 0; i < MAX_PENDING; i++) if (pending[i].active && pending[i].pagerId == id) return i;
  return -1;
}
void removePending(uint8_t id) { int i = findPending(id); if (i >= 0) pending[i].active = false; }
void startPending(uint8_t id, uint8_t action) {
  int i = findPending(id);
  if (i < 0) for (int j = 0; j < MAX_PENDING; j++) if (!pending[j].active) { i = j; break; }
  if (i < 0) return;
  pending[i] = { true, id, action, 1, millis() };
  broadcastMsg(id, action);
}

// ============ state หน้าเว็บ ============
void activeAdd(uint8_t id) {
  for (int i = 0; i < MAX_ACTIVE; i++) if (active[i].used && active[i].id == id) { active[i].called = millis(); return; }
  for (int i = 0; i < MAX_ACTIVE; i++) if (!active[i].used) { active[i] = { true, id, millis() }; return; }
}
void activeRemove(uint8_t id) {
  for (int i = 0; i < MAX_ACTIVE; i++) if (active[i].used && active[i].id == id) active[i].used = false;
}
void logAdd(uint8_t id, uint8_t type) {
  LogE e = { ++eidCounter, id, type, millis() };
  if (logN < LOG_SIZE) logbuf[logN++] = e;
  else { for (int i = 1; i < LOG_SIZE; i++) logbuf[i-1] = logbuf[i]; logbuf[LOG_SIZE-1] = e; }
}

// ============ action รวม (ใช้ทั้ง serial และ web) ============
void callQueue(uint8_t id)   { acked[id] = false; startPending(id, 1); activeAdd(id); logAdd(id, 0); Serial.printf("เรียก คิว %d\n", id); }
void cancelQueue(uint8_t id) { acked[id] = false; startPending(id, 0); activeRemove(id); logAdd(id, 2); Serial.printf("ยกเลิก คิว %d\n", id); }

// ============ web handlers ============
int extractInt(const String &s) {   // ดึงเลขจาก body เช่น {"id":5}
  long n = -1; bool in = false;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c >= '0' && c <= '9') { if (!in) { n = 0; in = true; } n = n*10 + (c-'0'); if (n > 100000) break; }
    else if (in) break;
  }
  return (int)n;
}
int reqId() {
  if (server.hasArg("id")) return server.arg("id").toInt();
  if (server.hasArg("plain")) return extractInt(server.arg("plain"));
  return -1;
}
void handleRoot()  { Serial.println("[HTTP] page served"); server.sendHeader("Cache-Control", "no-store"); server.send_P(200, "text/html", INDEX_HTML); }
void handleState() {
  unsigned long now = millis();
  String j = "{\"connected\":true,\"warn_after\":"; j += WARN_AFTER; j += ",\"active\":[";
  bool first = true;
  for (int i = 0; i < MAX_ACTIVE; i++) if (active[i].used) {
    unsigned long el = (now - active[i].called) / 1000;
    if (!first) j += ","; first = false;
    j += "{\"id\":"; j += active[i].id; j += ",\"elapsed\":"; j += el;
    j += ",\"warn\":"; j += (el > WARN_AFTER ? "true" : "false"); j += "}";
  }
  j += "],\"log\":[";
  first = true;
  for (int i = logN - 1; i >= 0; i--) {           // ใหม่สุดก่อน
    const char *t = logbuf[i].type == 1 ? "ack" : (logbuf[i].type == 2 ? "cancel" : "call");
    if (!first) j += ","; first = false;
    j += "{\"eid\":"; j += logbuf[i].eid; j += ",\"id\":"; j += logbuf[i].id;
    j += ",\"type\":\""; j += t; j += "\",\"ago\":"; j += (now - logbuf[i].t) / 1000; j += "}";
  }
  j += "]}";
  server.send(200, "application/json", j);
}
void handleCall() {
  int id = reqId();
  if (id < 1 || id > 255) { server.send(400, "application/json", "{\"ok\":false,\"err\":\"range\"}"); return; }
  Serial.printf("[HTTP] /call %d\n", id);
  callQueue((uint8_t)id);
  server.send(200, "application/json", "{\"ok\":true}");
}
void handleCancel() {
  int id = reqId();
  if (id < 1 || id > 255) { server.send(400, "application/json", "{\"ok\":false,\"err\":\"range\"}"); return; }
  Serial.printf("[HTTP] /cancel %d\n", id);
  cancelQueue((uint8_t)id);
  server.send(200, "application/json", "{\"ok\":true}");
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
  delay(300);

  // --- WiFi SoftAP (คุม channel เอง อย่าเรียก esp_wifi_set_channel ทับ) ---
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS, WIFI_CHANNEL);
  esp_wifi_set_ps(WIFI_PS_NONE);

  // --- ESP-NOW (ส่งผ่าน interface AP) ---
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW init ล้มเหลว"); return; }
  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onRecv);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcastAddress, 6);
  peer.channel = WIFI_CHANNEL;
  peer.ifidx   = WIFI_IF_AP;        // ส่ง ESP-NOW ผ่าน AP interface
  peer.encrypt = false;
  esp_now_add_peer(&peer);

  // --- web server ---
  server.on("/", handleRoot);
  server.on("/state", handleState);
  server.on("/call", HTTP_POST, handleCall);
  server.on("/cancel", HTTP_POST, handleCancel);
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();

  Serial.printf("\nพร้อมใช้งาน (ร้าน #%d) — โหมด standalone\n", SHOP_ID);
  Serial.printf("  WiFi: \"%s\"  รหัส: \"%s\"  channel: %d\n", AP_SSID, AP_PASS, WiFi.channel());
  Serial.print(  "  เปิดเว็บ: http://"); Serial.println(WiFi.softAPIP());
  Serial.println("  หรือพิมพ์เลขทาง Serial ก็ได้ (เช่น 20 / c20)");
}

// ============ loop ============
void handleAcks() {
  if (!anyAck) return;
  anyAck = false;
  for (int id = 1; id < 256; id++) {
    if (!acked[id]) continue;
    acked[id] = false;
    removePending((uint8_t)id);
    activeRemove((uint8_t)id);
    logAdd((uint8_t)id, 1);
    Serial.printf(">> คิว %d กดรับทราบแล้ว\n", id);
  }
}
void handleRetries() {
  unsigned long now = millis();
  for (int i = 0; i < MAX_PENDING; i++) {
    if (!pending[i].active) continue;
    if (now - pending[i].lastSend < RETRY_INTERVAL) continue;
    uint8_t maxA = (pending[i].action == 1) ? CALL_ATTEMPTS : CANCEL_ATTEMPTS;
    if (pending[i].attempts >= maxA) { pending[i].active = false; continue; }
    broadcastMsg(pending[i].pagerId, pending[i].action);
    pending[i].attempts++; pending[i].lastSend = now;
  }
}
void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n'); line.trim();
  if (line.length() == 0) return;
  uint8_t action = 1;
  if (line[0] == 'c' || line[0] == 'C') { action = 0; line = line.substring(1); }
  int id = line.toInt();
  if (id <= 0 || id > 255) { Serial.println("เลขต้องอยู่ระหว่าง 1-255"); return; }
  if (action) callQueue((uint8_t)id); else cancelQueue((uint8_t)id);
}

void loop() {
  server.handleClient();
  handleAcks();
  handleRetries();
  handleSerial();
}
