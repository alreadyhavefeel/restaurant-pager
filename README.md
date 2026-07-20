# restaurant-pager

ระบบเรียกคิว/เพจเจอร์ไร้สายสำหรับร้านอาหาร ทำงานบน **ESP32** สื่อสารกันด้วย **ESP‑NOW** — ไม่ต้องมี router หรือ WiFi ของร้านเลย เปิดเครื่องแล้วใช้งานได้ทันที

A wireless restaurant/queue‑pager system for ESP32, talking over ESP‑NOW (connectionless Wi‑Fi — no router, no access point). Comments in the code are in Thai.

---

## ทำงานยังไง / How it works

มีเฟิร์มแวร์ 2 ตัว flash ลง ESP32 คนละบทบาท:

| Device | ไฟล์ | หน้าที่ |
|--------|------|---------|
| **Base station** (ตัวส่ง) | `firmware/base_station/base_station.ino` | วางที่เคาน์เตอร์ — สั่งเรียก/ยกเลิกคิว และรับสัญญาณ "รับทราบ" กลับจาก pager |
| **Pager** (ตัวรับ) | `firmware/pager/pager.ino` | ลูกค้าถือไป — ถ้าเลขคิวตรงกับตัวเอง จะ **สั่น + ร้อง + ไฟกระพริบ** จนกดปุ่มรับทราบ |

การสื่อสารเป็นแบบ **broadcast สองทาง** กรองด้วยเนื้อหาข้อความ (ไม่มีการเก็บ MAC ของกันและกัน):
`base → pager` ใช้ `action` 0/1 (ยกเลิก/เรียก) · `pager → base` ใช้ `action` 2 (รับทราบ)

## สั่งเรียกคิวได้ 3 ทาง / Three ways to call a queue

1. **หน้าเว็บของ base เอง (standalone)** — base ปล่อย WiFi hotspot ชื่อ `Pager-Shop1` เอง; ต่อมือถือเข้า WiFi นั้นแล้วเปิด `http://192.168.4.1` จ่ายไฟ base ด้วย powerbank ก็พอ ไม่ต้องมีคอม
2. **Serial Monitor** — พิมพ์เลข `1–255` + Enter เพื่อเรียก, `c<เลข>` (เช่น `c20`) เพื่อยกเลิก
3. **เครื่องมือฝั่ง Mac ใน `host/`** (ต่อ base เข้าคอมผ่าน USB):
   - `host/call.sh` → caller บนเทอร์มินัล (Python)
   - `host/web.sh` → เว็บ dashboard เปิดให้ทุกเครื่องในวง LAN กดเรียกคิวได้ที่ `http://<ip>:8080`

## ฟีเจอร์ / Features

- **ยิงซ้ำกันสัญญาณหาย** — base ยิงคำสั่งซ้ำเป็นชุด (ทุก 2 วิ สูงสุด 4 ครั้ง) เพราะ broadcast ไม่มี retransmission ระดับ MAC
- **รับทราบ (ack)** — กดปุ่มที่ pager แล้วมันยิงกลับมาบอก base; base หยุดยิงซ้ำและขึ้น `>> คิว N กดรับทราบแล้ว`
- **กันชนร้านอื่น** — `SHOP_ID` ทำให้ระบบร้านข้าง ๆ บน channel เดียวกันไม่รบกวนกัน
- **หน้าเว็บออกแบบสวย** — keypad, การ์ดคิวที่รออยู่แบบ real‑time, แจ้งเตือน ack (toast + เสียง), รองรับ dark mode

## ฮาร์ดแวร์ / Hardware

- ESP32 dev board (USB‑serial CH340/CP2102) อย่างละ 1 ตัวต่อ base และต่อ pager แต่ละตัว
- Pager: มอเตอร์สั่น (GPIO 25 — **ต้องผ่านทรานซิสเตอร์ + flyback diode ห้ามต่อตรง**), buzzer (GPIO 26), LED (GPIO 2), ปุ่มรับทราบ

| ขา / Pin | Pager |
|----------|-------|
| Motor | GPIO 25 (ผ่านทรานซิสเตอร์) |
| Buzzer | GPIO 26 |
| LED | GPIO 2 (LED บนบอร์ด) |
| Button | GPIO 0 = ปุ่ม BOOT (ค่าเริ่มต้น ไม่ต้องต่อสายเลย) — ถ้าต่อปุ่มนอกใช้ GPIO 27 ↔ GND |

> ค่าเริ่มต้นใช้ปุ่ม BOOT + LED บนบอร์ด เพื่อให้ ESP32 เปล่า ๆ ทำงานเป็น pager ได้โดยไม่ต้องต่อสายอะไรเลย

## Build & flash

สร้างด้วย **arduino-cli** + ESP32 Arduino core **3.x** (`esp32:esp32@3.3.10`, FQBN `esp32:esp32:esp32`):

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/base_station
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/pager

# upload — สังเกต UploadSpeed=115200 (สำคัญ)
arduino-cli upload -p <PORT> --fqbn "esp32:esp32:esp32:UploadSpeed=115200" firmware/base_station
```

> **Gotcha:** ความเร็ว upload ปกติ (921600) ทำให้ชิปหลุดกลางคัน (`chip stopped responding`) — บังคับ **`UploadSpeed=115200`** จะ flash ผ่านชัวร์ ถ้ายังต่อไม่ติด กดค้างปุ่ม **BOOT** ตอนขึ้น "Connecting…"

Serial Monitor ที่ **115200 baud**. flash pager **แต่ละตัว** แยกกันหลังเปลี่ยน `PAGER_ID`

## เครื่องมือฝั่ง host / Host tools

ต้องมี `pyserial`:

```bash
python3 -m pip install --user pyserial
cd host
./call.sh          # CLI caller (auto-detect port)
./web.sh           # web dashboard บน LAN (port 8080)
```

## การตั้งค่าที่ต้องตรงกันทุกเครื่อง / Config that must match

แก้ที่ `#define` บนหัวไฟล์ แล้ว flash ใหม่:

| ค่า | ที่ไหน | กติกา |
|-----|--------|-------|
| `SHOP_ID` | base + pager ทุกตัว | ต้องเท่ากันในร้านเดียวกัน; คนละร้านใช้คนละเลข |
| `WIFI_CHANNEL` | base + pager ทุกตัว | ต้องเท่ากัน มิฉะนั้นไม่ได้ยินกัน |
| `PAGER_ID` | pager แต่ละตัว | **ต้องไม่ซ้ำกัน** (1–255) |
| `AP_SSID` / `AP_PASS` | base | ชื่อ/รหัส WiFi hotspot ของ base — **แนะนำให้เปลี่ยนรหัสก่อนใช้งานจริง** |

รายละเอียดเชิงสถาปัตยกรรม (invariants, การ retry/ack, หมายเหตุเรื่อง ESP32 core version) อยู่ใน [`CLAUDE.md`](CLAUDE.md)

## โครงสร้าง / Layout

```
restaurant-pager/
├── firmware/
│   ├── base_station/base_station.ino   # counter transmitter (+ standalone web UI)
│   └── pager/pager.ino                 # customer receiver (flash one per device)
└── host/                               # Mac-side control tools
    ├── call_queue.py · call.sh         # terminal caller
    └── queue_server.py · web.sh · dashboard.html   # LAN web caller
```
