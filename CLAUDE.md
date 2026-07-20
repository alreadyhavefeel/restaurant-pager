# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A wireless restaurant/queue-pager system for ESP32, communicating over **ESP-NOW** (connectionless Wi-Fi, no router/AP). Comments are in Thai. Two independent sketches, each flashed to a different device role:

- `base_station.ino` — transmitter at the counter. Reads a queue number from the Serial Monitor and broadcasts a call/cancel. Also **listens** for acknowledge broadcasts from pagers and prints `>> คิว N กดรับทราบแล้ว`.
- `pager.ino` — receiver carried by the customer. If the broadcast's ID matches its own `PAGER_ID`, it vibrates + buzzes + blinks until the acknowledge button is pressed. Pressing the button while alerting also **broadcasts an acknowledge back** (`action = 2`) so the base knows the customer responded.

Communication is bidirectional now, but both directions are still ESP-NOW **broadcasts** filtered by content — no device stores another's MAC. Base→pager uses `action` 0/1; pager→base uses `action` 2.

## Project layout

```
restaurant-pager/
├── CLAUDE.md
├── firmware/
│   ├── base_station/base_station.ino   # counter transmitter
│   └── pager/pager.ino                 # customer receiver (flash one per device)
└── host/                               # Mac-side control tools — run these
    ├── call_queue.py  · call.sh        # terminal caller
    └── queue_server.py · web.sh · dashboard.html   # web caller (LAN-accessible)
```

Each `.ino` sits in a folder of its own name (an Arduino requirement), so arduino-cli builds them in place — no copying needed. No git repo.

## Build / flash

Standard Arduino sketches built against the **ESP32 Arduino core 3.x** (arduino-cli: `esp32:esp32@3.3.10`, FQBN `esp32:esp32:esp32`), ~68% flash. Build in place from the project root:

```
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/base_station
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/pager
```

Upload (board on `/dev/cu.usbserial-*`, a CH340/CP2102 USB-serial ESP32):

```
arduino-cli upload -p <PORT> --fqbn "esp32:esp32:esp32:UploadSpeed=115200" firmware/base_station
```

**Upload gotcha (verified on this hardware):** the default upload speed (921600) makes the chip drop mid-flash (`chip stopped responding`). Force **`UploadSpeed=115200`** as above — that succeeds reliably. If it still can't connect, hold the board's **BOOT** button during "Connecting…".

Serial Monitor runs at **115200 baud**. Flash **each pager** separately after changing its `PAGER_ID` (see below).

## Operating the base station

Over Serial Monitor (115200):
- Type a number `1–255` + Enter → call that queue (`action = 1`).
- Type `c<number>` (e.g. `c20`) → cancel that queue (`action = 0`).

**Two host-side callers in `host/` (pick one — both hold the serial port, so they can't run at the same time):**

- **CLI — `host/call_queue.py` / `host/call.sh`:** interactive Thai terminal caller (pyserial). Auto-detects the port (or pass one as `argv[1]`), sends call/cancel, tracks outstanding queues, shows 🔔 acks live.
- **Web UI — `host/queue_server.py` / `host/web.sh` + `host/dashboard.html`:** a browser dashboard (warm "service counter" design, keypad, live active-queue cards, ack toast + chime). `queue_server.py` is a stdlib-`http.server` + pyserial bridge: serves `dashboard.html`, exposes `GET /state` / `POST /call` / `POST /cancel`, parses ack lines off serial, and **binds `0.0.0.0`** so any phone/tablet on the same LAN can open `http://<host-ip>:8080` and call queues. Auto-reconnects if the board is unplugged. Run `cd host && ./web.sh` then open the printed URL. (The launchers `cd` to their own dir, so `dashboard.html` and the `.py` resolve regardless of where you invoke them.)

Both need `pyserial` (`python3 -m pip install --user pyserial`). Opening the port resets the ESP32 (base reboots each launch; ~1.5 s settle is built in).

**Serial gotchas (macOS):** only one process may hold `/dev/cu.usbserial-*` — close any IDE Serial Monitor before flashing/running. A leftover process holding the port → `lsof -t <port>` then `kill`. After heavy open/close/reset churn the CH34x port can wedge (`serial.Serial()` → `error(22 Invalid argument)` on every open while `stty` still reads it) — the only fix is physically unplugging/replugging the board.

## Architecture — the invariants that matter

These cross-file/cross-device contracts are the whole system; breaking any one silently stops pagers from responding:

1. **`PagerMessage` struct must be byte-identical in both files.** It is `{ uint8_t shopId; uint8_t pagerId; uint8_t action; }` (3 bytes). Both receivers reject any packet where `len != sizeof(PagerMessage)` (`onRecv` in each file), so changing the struct in only one file makes all packets drop — **any struct change means reflash every board (base + all pagers)**, and old/new firmware cannot interoperate during the transition. `action` values: `1` = call, `0` = cancel (base→pager); `2` = acknowledge (pager→base). Each side ignores actions it doesn't own (base filters `action != 2`; pager filters `action > 1`), and ESP-NOW doesn't loop back a device's own broadcasts, so senders never confuse themselves.

2. **`SHOP_ID` must match on the base and every pager in the same shop** (`#define SHOP_ID`, currently `1`). Both receivers drop any packet whose `shopId` differs. This is the anti-cross-talk field: a neighbouring shop's system on the same channel uses a different `SHOP_ID`, so its calls are ignored — the industry "restaurant code" pattern. Different shop = different number.

3. **`WIFI_CHANNEL` must match on base and every pager** (currently `1`, set via `esp_wifi_set_channel`). ESP-NOW peers on different channels never hear each other.

4. **Each pager needs a unique `PAGER_ID`** (`#define PAGER_ID` in `pager.ino`). It is a compile-time constant — the only way to change it is to edit and re-flash. The base station broadcasts to `FF:FF:FF:FF:FF:FF` (all pagers) and each pager filters by matching `m.pagerId == PAGER_ID`; duplicate IDs mean multiple pagers alert at once.

## Reliability: retry + acknowledge (base_station.ino)

The base does not send a call once and hope. `startPending()` enters the call into a `pending[]` table and `handleRetries()` re-broadcasts it every `RETRY_INTERVAL` (2 s) up to `CALL_ATTEMPTS` (4) times — a short burst for **delivery insurance** against lost broadcasts (broadcast frames get no MAC-layer retransmission). It is a *burst*, not retry-until-ack-forever: the pager self-sustains its own alert until the button, so only the first delivery must land; bounding the burst caps the damage if an ack is lost. Cancels retry too (`CANCEL_ATTEMPTS`).

Acks stop a call's retries early: `onRecv` sets `acked[pagerId] = true` (a per-id `volatile bool[256]` — deliberately not a single slot, so two near-simultaneous acks can't overwrite each other and strand a pending call into re-buzzing). `handleAcks()` in `loop()` clears the pending entry and prints `>> คิว N กดรับทราบแล้ว`. A late ack after the burst ended still prints (ack handling is independent of the pending table).

`onSent` prints **only on failure** — broadcast status is always `SUCCESS`, and printing every one would flood the serial line now that resends happen. Tuning knobs live at the top of `base_station.ino`.

## Pager hardware / firmware notes

- GPIO map (`pager.ino`): motor = 25, buzzer = 26, LED = 2, button = `PIN_BUTTON`.
- **`PIN_BUTTON` currently = `0` = the on-board BOOT button** — chosen so a bare ESP32 dev board works as a pager with zero external wiring (the acknowledge = press BOOT; the alert shows on the on-board LED at GPIO 2). Caveat: GPIO 0 is a strapping pin — never hold BOOT during power-on/reset (it enters flash-download mode). For a real product, wire an external button to **GPIO 27 ↔ GND** and set `PIN_BUTTON` back to `27`, plus motor (GPIO 25) and buzzer (GPIO 26) for vibrate/beep. Note: `EN`/`RST` on the board is a hardware reset, not usable as an input.
- The vibration motor **must** be driven through a transistor (with a flyback diode), never wired directly to the GPIO.
- Alert loop is **non-blocking**: `runAlertPattern()` toggles motor/buzzer/LED every 400 ms using `millis()`, while the button is debounced inline in `loop()`. Keep new work in `loop()` non-blocking — a long `delay()` would freeze the alert toggling and button response.
- `alerting` is set from the ESP-NOW receive callback (`volatile`); the callback only flips this flag, and `loop()` drives the hardware.
- **ESP32 core version (both callbacks are core-3.x-specific):**
  - `pager.ino` `onRecv` uses `(const esp_now_recv_info_t *info, ...)` — core 2.x wants `const uint8_t *mac`.
  - `base_station.ino` `onSent` uses `(const wifi_tx_info_t *info, ...)` — this changed in core **3.1+**; core ≤ 3.0 (and 2.x) want `const uint8_t *mac`. The original code shipped with the old signature and failed to compile on 3.3.10; it was updated to the 3.1+ form.
