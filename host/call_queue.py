#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# ============================================================
#  เครื่องมือเรียกคิว (base station caller)
#  พิมพ์เลข -> เรียก / cเลข -> ยกเลิก
#  🔔 เมื่อลูกค้ากดปุ่มรับทราบที่ pager (base ยิงกลับมา)
#  base จะยิงซ้ำเองให้จนกว่าจะส่งถึง — tool แค่สั่งครั้งเดียว
#
#  รัน:  python3 call_queue.py            (auto-detect port)
#        python3 call_queue.py /dev/cu.usbserial-10   (ระบุ port เอง)
# ============================================================
import sys, glob, time, threading, re

try:
    import serial
except ImportError:
    sys.exit("ไม่พบ pyserial — ติดตั้งด้วย:  python3 -m pip install --user pyserial")

BAUD = 115200
WARN_AFTER = 20          # คิวค้างเกินกี่วินาทีที่ยังไม่รับทราบ -> ติด ⚠

# ----- สี ANSI -----
C = dict(r="\033[0m", b="\033[1m", dim="\033[2m",
         grn="\033[32m", red="\033[31m", ylw="\033[33m",
         cyn="\033[36m", mag="\033[35m")

def paint(s, *codes):
    return "".join(C[c] for c in codes) + s + C["r"]

PROMPT = paint("\nคิว> ", "grn", "b")
print_lock = threading.Lock()      # กันข้อความพิมพ์ชนกันระหว่าง thread
state_lock = threading.Lock()      # กัน active ถูกแก้พร้อมกัน
active = {}                        # id -> เวลาที่เรียก (ยังไม่ได้รับทราบ)

# ----- หา port ของ ESP32 -----
def find_port():
    pats = ["/dev/cu.usbserial*", "/dev/cu.wchusbserial*",
            "/dev/cu.SLAB_USBtoUART*", "/dev/cu.usbmodem*",
            "/dev/ttyUSB*", "/dev/ttyACM*"]
    hits = []
    for p in pats:
        hits += glob.glob(p)
    return sorted(set(hits))

def open_serial(port):
    ser = serial.Serial(port, BAUD, timeout=0.2)
    time.sleep(1.5)                # เปิด port -> ESP32 reset -> รอบูต
    ser.reset_input_buffer()
    return ser

def render_active():
    now = time.time()
    with state_lock:
        items = sorted(active.items())
    if not items:
        return paint("   คิวที่ค้างอยู่: (ไม่มี)", "dim")
    parts = []
    for qid, t in items:
        parts.append(("⚠" + str(qid)) if now - t > WARN_AFTER else str(qid))
    return "   " + paint("คิวที่ค้างอยู่: ", "dim") + paint(" ".join(parts), "ylw", "b")

# ----- thread อ่าน serial จาก base ต่อเนื่อง -----
def reader(ser, stop):
    buf = b""
    while not stop.is_set():
        try:
            data = ser.read(128)
        except Exception:
            break
        if not data:
            continue
        buf += data
        while b"\n" in buf:
            raw, buf = buf.split(b"\n", 1)
            s = raw.decode("utf-8", "replace").strip()
            if not s:
                continue
            if "กดรับทราบแล้ว" in s:                     # <-- บรรทัด ack จริงเท่านั้น
                mm = re.search(r"\d+", s)
                qid = int(mm.group()) if mm else None
                if qid is not None:
                    with state_lock:
                        active.pop(qid, None)             # รับทราบแล้ว -> เอาออกจากลิสต์
                line_active = render_active()
                with print_lock:
                    print("\n" + paint("  🔔 " + s, "mag", "b"))
                    print(line_active)
                    sys.stdout.write(PROMPT); sys.stdout.flush()
            else:                                         # ข้อความอื่น (บูต/error) แสดงจางๆ
                with print_lock:
                    print("   " + paint(s, "dim"))

def banner(port):
    print(paint("\n╔══════════════════════════════════════╗", "cyn"))
    print(paint("║   ", "cyn") + paint("เครื่องเรียกคิว  (Base Station)", "b") + paint("     ║", "cyn"))
    print(paint("╚══════════════════════════════════════╝", "cyn"))
    print(paint(f"  พอร์ต: {port}", "dim"))
    print()
    print("  " + paint("พิมพ์เลข", "grn", "b") + "        -> เรียกคิวนั้น   (เช่น  " + paint("20", "b") + ")")
    print("  " + paint("cเลข", "red", "b") + "            -> ยกเลิกคิวนั้น (เช่น  " + paint("c20", "b") + ")")
    print("  " + paint("l", "cyn") + "               -> ดูคิวที่ค้างอยู่")
    print("  " + paint("q", "cyn") + "               -> ออก")
    print("  " + paint("🔔", "mag") + "  ลูกค้ากดรับทราบ   " + paint("⚠", "ylw") + "  ค้างนานเกิน " + str(WARN_AFTER) + " วิ ยังไม่ตอบรับ")
    print()

def main():
    global active
    if len(sys.argv) > 1:
        port = sys.argv[1]
    else:
        ports = find_port()
        if not ports:
            sys.exit(paint("ไม่พบบอร์ด ESP32 — เสียบ USB แล้วลองใหม่ หรือระบุ port เอง", "red"))
        port = ports[0]
        if len(ports) > 1:
            print("พบหลาย port — ใช้ตัวแรก:", port, " (ตัวอื่น:", ", ".join(ports[1:]) + ")")

    try:
        ser = open_serial(port)
    except serial.SerialException as e:
        sys.exit(paint(f"เปิด port ไม่ได้: {e}", "red"))

    banner(port)

    stop = threading.Event()
    th = threading.Thread(target=reader, args=(ser, stop), daemon=True)
    th.start()

    with print_lock:
        print(render_active())

    try:
        while True:
            try:
                raw = input(PROMPT).strip()
            except EOFError:
                break
            if not raw:
                continue

            low = raw.lower()
            if low in ("q", "quit", "exit"):
                break
            if low in ("l", "list", "ls"):
                with print_lock:
                    print(render_active())
                continue
            if low in ("h", "help", "?"):
                banner(port); continue

            cancel = False
            s = raw
            if s[0] in ("c", "C"):
                cancel = True
                s = s[1:].strip()

            if not s.isdigit():
                with print_lock:
                    print(paint("   ใส่เป็นตัวเลขนะ (เช่น 20 หรือ c20)", "red"))
                continue
            n = int(s)
            if n < 1 or n > 255:
                with print_lock:
                    print(paint("   เลขต้องอยู่ระหว่าง 1-255", "red"))
                continue

            try:
                ser.write(f"{'c' if cancel else ''}{n}\n".encode())
                ser.flush()
            except serial.SerialException as e:
                with print_lock:
                    print(paint(f"   ส่งไม่ออก (บอร์ดหลุด?): {e}", "red"))
                continue

            with state_lock:
                if cancel:
                    active.pop(n, None)
                else:
                    active[n] = time.time()
            with print_lock:
                if cancel:
                    print(paint(f"   ✗ ยกเลิกคิว {n}", "red", "b"))
                else:
                    print(paint(f"   ✓ เรียกคิว {n} (base จะยิงซ้ำให้จนส่งถึง)", "grn", "b"))
                print(render_active())

    except KeyboardInterrupt:
        pass
    finally:
        stop.set()
        ser.close()
        print(paint("\nปิดการเชื่อมต่อแล้ว บาย 👋\n", "cyn"))

if __name__ == "__main__":
    main()
