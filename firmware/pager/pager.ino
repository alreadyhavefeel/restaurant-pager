// ============================================================
//  PAGER (ตัวรับ) — ถือโดยลูกค้า
//  รับ broadcast จาก base ถ้า ID ตรงกับตัวเอง -> สั่น + ร้อง + ไฟกระพริบ
//  กดปุ่มเพื่อรับทราบ (หยุดเตือน)
//
//  *** flash แต่ละตัวด้วย PAGER_ID ที่ไม่ซ้ำกัน ***
// ============================================================
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

// ===== ตั้งค่าต่อเครื่อง =====
#define SHOP_ID      1     // <<< รหัสร้าน ต้องตรงกับ base และ pager ทุกตัวในร้านเดียวกัน
#define PAGER_ID     1     // <<< เปลี่ยนเลขนี้ให้ไม่ซ้ำในแต่ละตัว
#define WIFI_CHANNEL 1     // ต้องตรงกับ base

// ===== ขา GPIO =====
#define PIN_MOTOR   25     // ผ่านทรานซิสเตอร์ขับมอเตอร์สั่น (ห้ามต่อตรง!)
#define PIN_BUZZER  26     // active buzzer
#define PIN_LED     2      // LED บนบอร์ด (หรือ external)
#define PIN_BUTTON  0      // ปุ่มรับทราบ = ปุ่ม BOOT บนบอร์ด (GPIO0). ถ้าต่อปุ่มนอกใช้ 27. ห้ามกดค้างตอนบูต

// broadcast กลับไปหา base (ใช้ตอนกดรับทราบ)
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

typedef struct {
  uint8_t shopId;    // รหัสร้าน — ต้องตรงกัน
  uint8_t pagerId;
  uint8_t action;    // 1 = เรียก, 0 = ยกเลิก, 2 = รับทราบ (ส่งกลับ base)
} PagerMessage;

volatile bool alerting = false;

void stopAlert() {
  alerting = false;
  digitalWrite(PIN_MOTOR, LOW);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);
}

// ยิงกลับไปบอก base ว่าลูกค้ากดปุ่มรับทราบแล้ว
void sendAck() {
  PagerMessage m;
  m.shopId  = SHOP_ID;
  m.pagerId = PAGER_ID;
  m.action  = 2;             // 2 = รับทราบ
  esp_now_send(broadcastAddress, (uint8_t *)&m, sizeof(m));
}

// --- callback: ESP32 Arduino core 3.x ---
// ถ้าใช้ core 2.x ให้เปลี่ยน parameter แรกเป็น: const uint8_t *mac
void onRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(PagerMessage)) return;

  PagerMessage m;
  memcpy(&m, data, sizeof(m));

  if (m.shopId != SHOP_ID) return;       // ไม่ใช่ร้านเรา -> เงียบ
  if (m.pagerId != PAGER_ID) return;     // ไม่ใช่เลขเรา -> เงียบ
  if (m.action > 1) return;              // 2 = ack (ไม่เกี่ยวกับ pager)
  alerting = (m.action == 1);
  if (!alerting) stopAlert();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_MOTOR,  OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED,    OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  stopAlert();

  WiFi.mode(WIFI_STA);
  esp_wifi_set_ps(WIFI_PS_NONE);      // ปิด power-save: รับ ESP-NOW ได้ชัวร์ (best practice)
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init ล้มเหลว");
    return;
  }
  esp_now_register_recv_cb(onRecv);

  // เพิ่ม peer broadcast เพื่อ "ยิงกลับ" ตอนกดรับทราบ
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcastAddress, 6);
  peer.channel = WIFI_CHANNEL;
  peer.encrypt = false;
  esp_now_add_peer(&peer);

  Serial.printf("Pager #%d (ร้าน #%d) พร้อมใช้งาน\n", PAGER_ID, SHOP_ID);
}

// รูปแบบเตือน: สั่น+ร้อง+ไฟ กระพริบเป็นจังหวะ
void runAlertPattern() {
  static unsigned long last = 0;
  static bool on = false;
  if (millis() - last >= 400) {   // สลับ on/off ทุก 400ms
    last = millis();
    on = !on;
    digitalWrite(PIN_MOTOR,  on);
    digitalWrite(PIN_BUZZER, on);
    digitalWrite(PIN_LED,    on);
  }
}

void loop() {
  // ปุ่มรับทราบ -> หยุดเตือน
  if (digitalRead(PIN_BUTTON) == LOW) {
    delay(30);                                   // debounce
    if (digitalRead(PIN_BUTTON) == LOW) {
      bool wasAlerting = alerting;
      stopAlert();
      if (wasAlerting) sendAck();                        // บอก base ว่ากดรับทราบแล้ว
      while (digitalRead(PIN_BUTTON) == LOW) delay(10);  // รอปล่อยปุ่ม
    }
  }

  if (alerting) runAlertPattern();
}
