#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# ============================================================
#  Queue Web Server — สะพานเชื่อม base station (serial) <-> เว็บ UI
#  เปิดหน้า dashboard.html ให้ทุกเครื่องในวง LAN สั่งเรียกคิวได้
#
#  รัน:  python3 queue_server.py            (auto-detect port, พอร์ต 8080)
#        python3 queue_server.py /dev/cu.usbserial-10 9000
#  แล้วเปิดเบราว์เซอร์:  http://localhost:8080
# ============================================================
import sys, os, glob, time, json, threading, re, socket
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

try:
    import serial
except ImportError:
    sys.exit("ไม่พบ pyserial — ติดตั้ง:  python3 -m pip install --user pyserial")

BAUD = 115200
WARN_AFTER = 20                     # คิวค้างเกินกี่วินาที -> ⚠
HERE = os.path.dirname(os.path.abspath(__file__))

# ---------- state (แชร์ระหว่าง thread) ----------
lock       = threading.Lock()
active     = {}                     # id -> เวลาที่เรียก (epoch)
log        = []                     # [{eid,id,type,epoch}]
_eid       = [0]
connected  = [False]
ser_ref    = [None]
write_lock = threading.Lock()
running    = [True]                 # ตั้ง False ตอนปิด เพื่อให้ serial thread หยุด + คืน port

def add_log(qid, typ):
    _eid[0] += 1
    log.append({"eid": _eid[0], "id": qid, "type": typ, "epoch": time.time()})
    while len(log) > 40:
        log.pop(0)

# ---------- serial ----------
def find_ports():
    pats = ["/dev/cu.usbserial*", "/dev/cu.wchusbserial*", "/dev/cu.SLAB_USBtoUART*",
            "/dev/cu.usbmodem*", "/dev/ttyUSB*", "/dev/ttyACM*"]
    hits = []
    for p in pats:
        hits += glob.glob(p)
    return sorted(set(hits))

def serial_manager(fixed_port):
    """เปิด/อ่าน serial ตลอด, บอร์ดหลุดก็ลองเชื่อมใหม่เอง"""
    buf = b""
    while running[0]:
        port = fixed_port or (find_ports()[0] if find_ports() else None)
        if not port:
            connected[0] = False; time.sleep(2); continue
        try:
            ser = serial.Serial(port, BAUD, timeout=0.2)
        except Exception:
            connected[0] = False; time.sleep(2); continue
        ser_ref[0] = ser; connected[0] = True; buf = b""
        print(f"[serial] เชื่อมต่อ {port}")
        try:
            while running[0]:
                data = ser.read(128)
                if not data:
                    continue
                buf += data
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    s = raw.decode("utf-8", "replace").strip()
                    if "กดรับทราบแล้ว" in s:            # base แจ้ง ack
                        m = re.search(r"\d+", s)
                        if m:
                            qid = int(m.group())
                            with lock:
                                active.pop(qid, None)
                                add_log(qid, "ack")
        except Exception:
            pass
        finally:
            connected[0] = False; ser_ref[0] = None
            try: ser.close()
            except Exception: pass
            print("[serial] หลุด — จะลองเชื่อมใหม่")
        time.sleep(1)

def send_serial(text):
    ser = ser_ref[0]
    if not ser:
        return False
    try:
        with write_lock:
            ser.write(text.encode()); ser.flush()
        return True
    except Exception:
        return False

# ---------- state snapshot ----------
def snapshot():
    t = time.time()
    with lock:
        act = [{"id": i, "elapsed": int(t - c), "warn": (t - c) > WARN_AFTER}
               for i, c in sorted(active.items())]
        lg  = [{"eid": e["eid"], "id": e["id"], "type": e["type"], "ago": int(t - e["epoch"])}
               for e in log[-15:]]
    return {"connected": connected[0], "warn_after": WARN_AFTER,
            "active": act, "log": list(reversed(lg))}

# ---------- HTTP ----------
class Handler(BaseHTTPRequestHandler):
    def _send(self, code, body, ctype="application/json; charset=utf-8"):
        b = body if isinstance(body, bytes) else body.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(b)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        path = urlparse(self.path).path
        if path in ("/", "/index.html"):
            try:
                with open(os.path.join(HERE, "dashboard.html"), "rb") as f:
                    self._send(200, f.read(), "text/html; charset=utf-8")
            except Exception:
                self._send(500, "ไม่พบ dashboard.html")
        elif path == "/state":
            self._send(200, json.dumps(snapshot()))
        else:
            self._send(404, json.dumps({"ok": False}))

    def do_POST(self):
        u = urlparse(self.path); q = parse_qs(u.query)
        n = int(self.headers.get("Content-Length", 0) or 0)
        raw = self.rfile.read(n) if n else b""
        try: data = json.loads(raw) if raw else {}
        except Exception: data = {}
        qid = data.get("id", q.get("id", [None])[0])
        try: qid = int(qid)
        except Exception: return self._send(400, json.dumps({"ok": False, "err": "bad id"}))
        if not (1 <= qid <= 255):
            return self._send(400, json.dumps({"ok": False, "err": "range"}))

        if u.path == "/call":
            ok = send_serial(f"{qid}\n")
            with lock:
                active[qid] = time.time(); add_log(qid, "call")
            self._send(200, json.dumps({"ok": ok}))
        elif u.path == "/cancel":
            ok = send_serial(f"c{qid}\n")
            with lock:
                active.pop(qid, None); add_log(qid, "cancel")
            self._send(200, json.dumps({"ok": ok}))
        else:
            self._send(404, json.dumps({"ok": False}))

    def log_message(self, *a):        # เงียบ log HTTP
        pass

def lan_ips():
    ips = []
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80)); ips.append(s.getsockname()[0]); s.close()
    except Exception:
        pass
    return ips

def main():
    fixed = None; http_port = 8080
    args = sys.argv[1:]
    for a in args:
        if a.isdigit(): http_port = int(a)
        else: fixed = a

    threading.Thread(target=serial_manager, args=(fixed,), daemon=True).start()

    srv = ThreadingHTTPServer(("0.0.0.0", http_port), Handler)
    print("\n  \033[1mเครื่องเรียกคิว (เว็บ)\033[0m พร้อมใช้งาน")
    print(f"    บนเครื่องนี้ : \033[36mhttp://localhost:{http_port}\033[0m")
    for ip in lan_ips():
        print(f"    จากมือถือ   : \033[36mhttp://{ip}:{http_port}\033[0m  (ต้องอยู่ WiFi วงเดียวกัน)")
    print("    หยุด: Ctrl+C\n")
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        running[0] = False                 # ให้ serial thread ออกจาก loop
        try: srv.server_close()
        except Exception: pass
        time.sleep(0.3)                    # รอ read timeout รอบสุดท้าย
        s = ser_ref[0]
        if s:
            try: s.close()                 # คืน port ทันที
            except Exception: pass
        print("\nปิด server แล้ว บาย 👋")

if __name__ == "__main__":
    main()
