#!/usr/bin/env python3
"""
Wio-E5 / LoRa-E5 AT-command simulator on a real serial port.

Use it to run the LoRa-E5 library on a real board without the radio module:
the board talks to this script over UART exactly as it would to a Wio-E5.

  ESP32 / XIAO ESP32S3: the library uses UART0, which is the USB port, so
  plug the board in and point the simulator at its COM port. No wiring.
  Other boards (Nano 33 BLE, XIAO SAMD/nRF): the library uses Serial1 pins;
  connect a 3.3 V USB-UART adapter (TX->RX, RX->TX, GND) and use its port.

Examples
  python wioe5_sim.py --list                      # show serial ports
  python wioe5_sim.py --port COM7                 # module at 9600 baud
  python wioe5_sim.py --port COM7 --baud 115200   # module already set to 115200
  python wioe5_sim.py --port COM7 --extra-bytes 700   # oversized responses (B02)
  python wioe5_sim.py --port COM7 --join-fail --ack-lost
  python wioe5_sim.py --pty                       # Linux/WSL: creates a virtual port
  python wioe5_sim.py --selftest                  # no hardware; checks the model

The behaviour mirrors test/sim/WioE5Sim.cpp (the host-test simulator). Keep
both in step when you change one. "VERIFY" marks responses whose exact text
should be confirmed on a real module.
"""
import argparse
import heapq
import math
import os
import sys
import threading
import time

BANDS = ["EU434", "EU433", "EU868", "US915", "US915HYBRID", "US915OLD", "AU915", "AS923",
         "CN470", "CN779", "KR920", "CN470PREQUEL", "STE920", "IN865", "RU864"]
US = {"US915", "US915HYBRID", "US915OLD"}
BAUDS = {9600, 14400, 19200, 38400, 57600, 76800, 115200, 230400}


def dr_info(band, dr):
    """Return (sf, bw_khz, fsk) or None if the data rate is not valid for the band."""
    if band in US:
        if 0 <= dr <= 3: return (10 - dr, 125, False)
        if dr == 4: return (8, 500, False)
        if 8 <= dr <= 13: return (12 - (dr - 8), 500, False)
        return None
    if band == "AU915":
        if 0 <= dr <= 5: return (12 - dr, 125, False)
        if dr == 6: return (8, 500, False)
        if 8 <= dr <= 13: return (12 - (dr - 8), 500, False)
        return None
    max_dr = 5 if band in ("KR920", "CN470", "CN470PREQUEL") else 7
    if not 0 <= dr <= max_dr: return None
    if dr <= 5: return (12 - dr, 125, False)
    if dr == 6: return (7, 250, False)
    return (0, 0, True)


def is_hex(s):
    return len(s) > 0 and all(c in "0123456789abcdefABCDEF" for c in s)


def unquote(s):
    s = s.strip()
    return s[1:-1] if len(s) >= 2 and s[0] == s[-1] == '"' else s


def colon_pairs(h):
    h = h.upper()
    return ":".join(h[i:i + 2] for i in range(0, len(h), 2))


class WioE5:
    """The module model. Feed bytes with on_byte(); responses go to send(text, delay_s)."""

    def __init__(self, send, opts):
        self.send_raw = send
        self.o = opts
        self.baud = opts.baud
        self.pending_baud = opts.baud
        self.on_reset = None        # callback(new_baud) when AT+RESET changes the UART speed
        self.line = bytearray()
        self.lp = "OFF"             # OFF, SLEEP, AUTOON
        self.awake = False
        self.discard = False
        self.factory()
        self.ids = {"DevAddr": "260B4E2C", "DevEui": "2CF7F12032304B2F", "AppEui": "8000000000000006"}
        self.keys = {k: "2B7E151628AED2A6ABF7158809CF4F3C" for k in ("APPKEY", "NWKSKEY", "APPSKEY")}
        self.joined = False
        self.rx_listen = False

    def factory(self):
        self.mode, self.band, self.dr = "LWOTAA", "EU868", 0
        self.adr, self.power, self.port, self.cls = True, 14, 8, "A"

    # ---- output ----
    def reply(self, text, after_s=0.0):
        if self.o.silent:
            return
        self.send_raw(text + "\r\n", self.o.latency + after_s)

    # ---- input ----
    def on_byte(self, b):
        if self.lp == "SLEEP":
            self.lp = "OFF"
            self.discard = b != 0x0A
            self.reply("+LOWPOWER: WAKEUP")
            return
        if b == 0xFF:
            self.awake = True
            return
        if b == 0x0D:
            return
        if b != 0x0A:
            self.line.append(b)
            return
        raw = self.line.decode("latin-1").strip()
        self.line.clear()
        if self.discard:
            self.discard = False
            return
        if not raw:
            return
        if not raw.upper().startswith("AT"):
            log("board", raw)        # the sketch's own Serial.print text on a shared UART
            return
        if self.lp == "AUTOON" and not self.awake:
            log("sim", f"ignored (asleep, no 0xFF wake bytes): {raw}")
            return
        self.awake = False
        log("<<", raw)
        self.command(raw)
        if self.o.extra_bytes:
            self.reply("#" * self.o.extra_bytes)

    # ---- commands ----
    def command(self, line):
        u = line.upper()
        if len(line) > 528:
            return self.reply("+AT: ERROR(-21)")
        if u in ("AT", "AT+"):
            return self.reply("+AT: OK")
        if not u.startswith("AT+"):
            return self.reply("+AT: ERROR(-10)")
        body = line[3:]
        cmd, eq, arg = body.partition("=")
        cmd = cmd.strip().upper()
        has_arg = bool(eq)
        if has_arg and self.o.strict and arg.startswith(" ") and cmd != "UART":
            return self.reply(f"+{cmd}: ERROR(-11)")          # VERIFY
        handler = getattr(self, "c_" + cmd, None)
        if handler:
            return handler(cmd, arg.strip(), has_arg)
        if cmd in ("DELAY", "RXWIN1", "RXWIN2", "RETRY", "REPT", "LOG", "RXWIN1TRY"):
            return self.reply(f"+{cmd}: {arg.strip().upper()}")
        self.reply(f"+{cmd}: ERROR(-10)")

    def c_VER(self, c, a, h): self.reply("+VER: 4.0.11")

    def c_RESET(self, c, a, h):
        self.reply("+RESET: OK")
        self.lp, self.joined, self.rx_listen = "OFF", False, False
        if self.pending_baud != self.baud:
            self.baud = self.pending_baud
            if self.on_reset:
                self.on_reset(self.baud)

    def c_FDEFAULT(self, c, a, h):
        self.reply("+FDEFAULT: OK")
        self.factory()
        self.joined = False

    def c_UART(self, c, a, h):
        p = [x.strip() for x in a.split(",")]
        if len(p) == 1 and p[0].upper() == "BR":
            return self.reply(f"+UART: BR, {self.baud}")
        if len(p) == 2 and p[0].upper() == "BR" and p[1].isdigit() and int(p[1]) in BAUDS:
            self.pending_baud = int(p[1])
            return self.reply(f"+UART: BR, {self.pending_baud}")
        self.reply("+UART: ERROR(-1)")

    def c_LOWPOWER(self, c, a, h):
        a = a.upper()
        if not a:
            self.reply("+LOWPOWER: SLEEP"); self.lp = "SLEEP"
        elif a == "AUTOON":
            self.reply("+LOWPOWER: AUTOON"); self.lp = "AUTOON"
        elif a == "AUTOOFF":
            self.reply("+LOWPOWER: AUTOOFF"); self.lp = "OFF"
        elif a.isdigit() and int(a) > 0:
            self.reply("+LOWPOWER: SLEEP"); self.lp = "SLEEP"
            self.reply("+LOWPOWER: WAKEUP", int(a) / 1000)            # VERIFY
            threading.Timer(self.o.latency + int(a) / 1000, self._timed_wake).start()
        else:
            self.reply("+LOWPOWER: ERROR(-1)")

    def _timed_wake(self):
        if self.lp == "SLEEP":
            self.lp = "OFF"

    def c_MODE(self, c, a, h):
        if not h:
            return self.reply(f"+MODE: {self.mode}")
        a = a.upper()
        if a not in ("LWOTAA", "LWABP", "TEST"):
            return self.reply("+MODE: ERROR(-1)")
        self.mode, self.rx_listen = a, False
        self.reply(f"+MODE: {a}")

    def c_ID(self, c, a, h):
        show = lambda n: self.reply(f"+ID: {n}, {colon_pairs(self.ids[n])}")
        if not a:
            for n in ("DevAddr", "DevEui", "AppEui"):
                show(n)
            return
        p = [x.strip() for x in a.split(",", 1)]
        name = next((n for n in self.ids if n.upper() == p[0].upper()), None)
        if not name:
            return self.reply("+ID: ERROR(-1)")
        if len(p) == 1:
            return show(name)
        v = unquote(p[1]).replace(" ", "").replace(":", "")
        if not is_hex(v) or len(v) != (8 if name == "DevAddr" else 16):
            return self.reply("+ID: ERROR(-1)")
        self.ids[name] = v.upper()
        show(name)

    def c_KEY(self, c, a, h):
        p = [x.strip() for x in a.split(",", 1)]
        n = p[0].upper()
        if len(p) != 2 or n not in self.keys:
            return self.reply("+KEY: ERROR(-1)")
        v = unquote(p[1]).replace(" ", "")
        if not is_hex(v) or len(v) != 32:
            return self.reply("+KEY: ERROR(-1)")
        self.keys[n] = v.upper()
        self.reply(f"+KEY: {n} {self.keys[n]}")                         # VERIFY: upper-case echo

    def dr_line(self):
        sf, bw, fsk = dr_info(self.band, self.dr)
        if fsk:
            return f"+DR: {self.band} DR{self.dr} FSK 50kbps"
        return f"+DR: {self.band} DR{self.dr} SF{sf} BW{bw}K"

    def c_DR(self, c, a, h):
        if not a:
            self.reply(f"+DR: DR{self.dr}"); return self.reply(self.dr_line())
        a = a.upper()
        if a[0].isdigit():
            dr = int("".join(ch for ch in a if ch.isdigit()))
            if dr_info(self.band, dr) is None:
                return self.reply("+DR: ERROR(-1)")
            self.dr = dr
            self.reply(f"+DR: DR{dr}"); return self.reply(self.dr_line())
        if a == "SCHEME":
            return self.reply(f"+DR: {self.band}")
        if a in BANDS:
            self.band = a
            if dr_info(a, self.dr) is None:
                self.dr = 0
            return self.reply(f"+DR: {a}")
        self.reply("+DR: ERROR(-1)")

    def c_ADR(self, c, a, h):
        a = a.upper()
        if h and a not in ("ON", "OFF"):
            return self.reply("+ADR: ERROR(-1)")
        if h:
            self.adr = a == "ON"
        self.reply(f"+ADR: {'ON' if self.adr else 'OFF'}")

    def _int_setting(self, name, a, h, lo, hi):
        if h:
            try:
                n = int(a)
            except ValueError:
                return self.reply(f"+{name}: ERROR(-1)")
            if not lo <= n <= hi:
                return self.reply(f"+{name}: ERROR(-1)")
            setattr(self, name.lower(), n)
        self.reply(f"+{name}: {getattr(self, name.lower())}")

    def c_POWER(self, c, a, h): self._int_setting("POWER", a, h, -1, 22)
    def c_PORT(self, c, a, h): self._int_setting("PORT", a, h, 1, 223)

    def c_CLASS(self, c, a, h):
        a = a.upper()
        if h and a not in ("A", "B", "C"):
            return self.reply("+CLASS: ERROR(-1)")
        if h:
            self.cls = a
        self.reply(f"+CLASS: {self.cls}")

    def c_CH(self, c, a, h):
        eu = [868100000, 868300000, 868500000]
        if not a:
            return self.reply("+CH: 3; " + "; ".join(f"{i},{f},DR0,DR5" for i, f in enumerate(eu)))  # VERIFY
        p = [x.strip() for x in a.split(",")]
        ch = int(p[0]) if p[0].isdigit() else -1
        if len(p) == 1:
            return self.reply(f"+CH: {ch},{eu[ch]},DR0,DR5" if 0 <= ch < 3 else f"+CH: {ch}")
        mhz = float(p[1] or 0)
        if mhz == 0:
            return self.reply(f"+CH: {ch} off")                          # VERIFY
        d0 = int(p[2]) if len(p) > 2 else 0
        d1 = int(p[3]) if len(p) > 3 else d0
        self.reply(f"+CH: {ch},{round(mhz * 1e6)},DR{d0},DR{d1}")

    def c_JOIN(self, c, a, h):
        if self.mode != "LWOTAA":
            return self.reply("+JOIN: ERROR(-12)")
        if self.joined and a.upper() != "FORCE":
            return self.reply("+JOIN: Joined already")
        self.reply("+JOIN: Start"); self.reply("+JOIN: NORMAL")
        if self.o.join_fail:
            self.reply("+JOIN: Join failed", 8); self.reply("+JOIN: Done", 8)
        else:
            self.joined = True
            for t in ("Network joined", "NetID 000013 DevAddr 26:01:5F:66", "Done"):
                self.reply(f"+JOIN: {t}", 5)

    def max_payload(self):
        if self.band in US:
            return [11, 53, 125, 242, 242][self.dr] if self.dr <= 4 else 242
        return 51 if self.dr <= 2 else 115 if self.dr == 3 else 222

    def airtime_s(self, n):
        sf, bw, fsk = dr_info(self.band, self.dr)
        if fsk:
            return ((n + 13) * 8 / 50.0 + 1) / 1000
        tsym = (2 ** sf) / bw
        de = 1 if sf >= 11 and bw == 125 else 0
        nsym = 8 + max(math.ceil((8 * n - 4 * sf + 28 + 16) / (4 * (sf - 2 * de))) * 5, 0)
        return math.ceil((12.25 + nsym) * tsym) / 1000

    def uplink(self, tag, a, hexa, confirmed):
        payload = unquote(a)
        if hexa:
            payload = payload.replace(" ", "")
            if payload and (not is_hex(payload) or len(payload) % 2):
                return self.reply(f"+{tag}: ERROR(-1)")
        n = len(payload) // 2 if hexa else len(payload)
        if self.mode == "TEST":
            return self.reply(f"+{tag}: ERROR(-12)")
        if self.mode == "LWOTAA" and not self.joined:
            return self.reply(f"+{tag}: Please join network first")   # VERIFY
        if n > self.max_payload():
            return self.reply(f"+{tag}: Length error 0")              # VERIFY
        log("sim", f"uplink {tag} {payload!r} ({n} bytes, DR{self.dr})")
        air = self.airtime_s(n)
        self.reply(f"+{tag}: Start")
        if not confirmed:
            return self.reply(f"+{tag}: Done", air + 2.1)
        self.reply(f"+{tag}: Wait ACK", air)
        if self.o.ack_lost:
            return self.reply(f"+{tag}: Done", air + 2.1)
        self.reply(f"+{tag}: ACK Received", air + 1.05)
        self.reply(f"+{tag}: RXWIN1, RSSI -45, SNR 9.0", air + 1.05)
        self.reply(f"+{tag}: Done", air + 1.1)

    def c_MSG(self, c, a, h): self.uplink("MSG", a, False, False)
    def c_MSGHEX(self, c, a, h): self.uplink("MSGHEX", a, True, False)
    def c_CMSG(self, c, a, h): self.uplink("CMSG", a, False, True)
    def c_CMSGHEX(self, c, a, h): self.uplink("CMSGHEX", a, True, True)
    def c_PMSG(self, c, a, h): self.uplink("PMSG", a, False, False)
    def c_PMSGHEX(self, c, a, h): self.uplink("PMSGHEX", a, True, False)

    def c_TEST(self, c, a, h):
        if self.mode != "TEST":
            return self.reply("+TEST: ERROR(-12)")                      # VERIFY
        p = [x.strip() for x in a.split(",")]
        sub = p[0].upper()
        if sub == "RFCFG":
            if len(p) < 7:
                return self.reply("+TEST: ERROR(-1)")
            sf = p[2].upper()
            if not sf.startswith("SF"):
                if self.o.strict:
                    return self.reply("+TEST: ERROR(-1)")               # VERIFY: numeric SF accepted?
                sf = "SF" + sf
            f = float(p[1])
            hz = round(f * 1e6) if f < 10000 else int(f)
            extra = [x.upper() for x in p[7:10]] + ["ON", "OFF", "OFF"][len(p[7:10]):]
            return self.reply(f"+TEST: RFCFG F:{hz}, {sf}, BW{p[3]}K, TXPR:{p[4]}, RXPR:{p[5]}, "
                              f"POW:{p[6]}dBm, CRC:{extra[0]}, IQ:{extra[1]}, NET:{extra[2]}")
        if sub in ("TXLRPKT", "TXLRSTR"):
            data = unquote(a.split(",", 1)[1]) if "," in a else ""
            hexa = sub == "TXLRPKT"
            if hexa and (not is_hex(data.replace(" ", "")) or len(data.replace(" ", "")) % 2):
                return self.reply("+TEST: ERROR(-1)")
            self.rx_listen = False
            log("sim", f"P2P {sub} {data!r}")
            self.reply(f'+TEST: {sub} "{data}"')
            return self.reply("+TEST: TX DONE", self.airtime_s(len(data) // 2 if hexa else len(data)))  # VERIFY
        if sub == "RXLRPKT":
            self.rx_listen = True
            return self.reply("+TEST: RXLRPKT")
        if sub == "STOP":
            self.rx_listen = False
            return self.reply("+TEST: STOP")
        self.reply("+TEST: ERROR(-1)")

    def p2p_packet(self, hexdata, rssi=-40, snr=10):
        if self.mode == "TEST" and self.rx_listen:
            self.reply(f"+TEST: LEN:{len(hexdata) // 2}, RSSI:{rssi}, SNR:{snr}")
            self.reply(f'+TEST: RX "{hexdata.upper()}"')


# ---------------------------------------------------------------------------
T0 = time.monotonic()


def log(kind, text):
    print(f"{time.monotonic() - T0:9.3f}  {kind:<5} {text}", flush=True)


class Scheduler:
    """Writes responses to the port at their due time, from one thread."""

    def __init__(self, write):
        self.write = write
        self.q = []
        self.n = 0
        self.lock = threading.Condition()
        threading.Thread(target=self.run, daemon=True).start()

    def add(self, text, delay_s):
        with self.lock:
            self.n += 1
            heapq.heappush(self.q, (time.monotonic() + delay_s, self.n, text))
            self.lock.notify()

    def run(self):
        while True:
            with self.lock:
                while not self.q or self.q[0][0] > time.monotonic():
                    self.lock.wait(None if not self.q else self.q[0][0] - time.monotonic())
                _, _, text = heapq.heappop(self.q)
            for ln in text.splitlines():
                log(">>", ln if len(ln) < 120 else ln[:117] + "...")
            self.write(text.encode("latin-1"))


def selftest(opts):
    out = []
    sim = WioE5(lambda t, d: out.append(t), opts)
    def ask(cmd):
        out.clear()
        for b in (cmd + "\r\n").encode():
            sim.on_byte(b)
        return "".join(out)
    checks = [
        ("AT", "+AT: OK\r\n"),
        ("AT+DR=US915", "+DR: US915\r\n"),
        ("AT+DR=2", "+DR: DR2\r\n+DR: US915 DR2 SF8 BW125K\r\n"),
        ("AT+DR=AU915", "+DR: AU915\r\n"),
        ("AT+POWER=10", "+POWER: 10\r\n"),
        ("AT+MODE=LWABP", "+MODE: LWABP\r\n"),
        ('AT+CMSGHEX="0102"', None),
    ]
    ok = True
    for cmd, want in checks:
        got = ask(cmd)
        good = want is None or got == want
        ok &= good
        print(f"{'ok  ' if good else 'FAIL'} {cmd!r:24} -> {got!r}")
    good = "Wait ACK" in got and "ACK Received" in got and got.rstrip().endswith("Done")
    ok &= good
    print(f"{'ok  ' if good else 'FAIL'} confirmed uplink sequence")
    print("selftest", "passed" if ok else "FAILED")
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port, e.g. COM7 or /dev/ttyUSB0")
    ap.add_argument("--baud", type=int, default=9600, help="module UART speed (default 9600)")
    ap.add_argument("--pty", action="store_true", help="Linux/WSL: create a virtual serial port")
    ap.add_argument("--list", action="store_true", help="list serial ports and exit")
    ap.add_argument("--selftest", action="store_true", help="check the model without hardware")
    ap.add_argument("--latency", type=float, default=0.005, help="seconds before the first response line")
    ap.add_argument("--silent", action="store_true", help="never answer (module missing)")
    ap.add_argument("--extra-bytes", type=int, default=0, help="add N junk bytes after every response")
    ap.add_argument("--join-fail", action="store_true", help="AT+JOIN always fails")
    ap.add_argument("--ack-lost", action="store_true", help="confirmed uplinks never get an ACK")
    ap.add_argument("--strict", action="store_true", help="reject 'AT+X= arg' and numeric SF in RFCFG")
    ap.add_argument("--p2p-every", type=float, default=0, help="in TEST/RXLRPKT, receive a packet every N s")
    opts = ap.parse_args()

    if opts.selftest:
        sys.exit(selftest(opts))

    try:
        import serial
        import serial.tools.list_ports
    except ImportError:
        sys.exit("pyserial is missing: pip install pyserial")

    if opts.list:
        for p in serial.tools.list_ports.comports():
            print(f"{p.device:12} {p.description}")
        return

    if opts.pty:
        import pty
        import tty
        master, slave = pty.openpty()
        tty.setraw(master)
        print(f"virtual port: {os.ttyname(slave)}  (open it from your client at any baud)")
        import select
        def read():
            r, _, _ = select.select([master], [], [], 0.01)
            try:
                return os.read(master, 256) if r else b""
            except OSError:          # client closed the port; wait for it to reopen
                time.sleep(0.05)
                return b""
        write = lambda b: os.write(master, b)
        reopen = lambda baud: None
    elif opts.port:
        ser = serial.Serial()
        ser.port, ser.baudrate, ser.timeout = opts.port, opts.baud, 0.01
        ser.dtr = ser.rts = False   # do not hold an ESP32 in reset or in its bootloader
        ser.open()
        read = lambda: ser.read(256)
        write = ser.write
        def reopen(baud):
            time.sleep(0.05)
            ser.baudrate = baud
            log("sim", f"module now at {baud} baud")
    else:
        ap.error("give --port, --pty, --list or --selftest")

    sched = Scheduler(write)
    sim = WioE5(sched.add, opts)
    sim.on_reset = reopen
    log("sim", f"Wio-E5 simulator ready at {opts.baud} baud. Ctrl+C to stop.")
    next_p2p = time.monotonic() + opts.p2p_every if opts.p2p_every else None
    try:
        while True:
            data = read()
            for b in data or b"":
                sim.on_byte(b)
            if next_p2p and time.monotonic() >= next_p2p:
                sim.p2p_packet("48656C6C6F")
                next_p2p += opts.p2p_every
    except KeyboardInterrupt:
        log("sim", "stopped")


if __name__ == "__main__":
    main()
