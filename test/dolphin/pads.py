"""Two scripted remotes for Dolphin: a local DSU ("cemuhook") server, 127.0.0.1 only."""
import socket, struct, threading, time, zlib

BITS = {"left": 0x80, "down": 0x40, "right": 0x20, "up": 0x10, "plus": 0x08, "minus": 0x01,
        "1": 0x8000, "a": 0x4000, "b": 0x2000, "2": 0x1000, "home": 0x0800}

class Pads:
    def __init__(self, port=26760):
        self.buttons = [set(), set()]
        self.stick = [(0.0, 0.0), (0.0, 0.0)]  # player 1: pointer, player 2: x is the tilt
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", port))
        self.sock.settimeout(0.005)
        self.clients, self.count, self.sent, self.sent_at = {}, 0, None, 0
        threading.Thread(target=self.run, daemon=True).start()

    def send(self, kind, body, to):
        data = struct.pack("<I", kind) + body
        head = lambda crc: struct.pack("<4sHHII", b"DSUS", 1001, len(data), crc, 4711)
        self.sock.sendto(head(zlib.crc32(head(0) + data)) + data, to)

    def state(self, slot):
        return struct.pack("<BBBB6sB", slot, 2, 2, 1, bytes([2, 0, 0, 0, 0, slot + 1]), 5)

    def run(self):
        while True:
            try:
                msg, addr = self.sock.recvfrom(1024)
                kind = struct.unpack_from("<I", msg, 16)[0]
                if kind == 0x100001:
                    for slot in msg[24:24 + struct.unpack_from("<I", msg, 20)[0]]:
                        if slot < 2:
                            self.send(kind, self.state(slot) + b"\0", addr)
                elif kind == 0x100002:
                    self.clients[msg[21] if msg[20] & 1 else 0] = addr  # every pad has a socket of its own
                    self.sent = None
            except (socket.timeout, ConnectionResetError):
                pass
            now = (set(self.buttons[0]), set(self.buttons[1]), *self.stick)
            # only changes and a slow heartbeat: Dolphin queues whatever comes faster than it reads
            if self.clients and (now != self.sent or time.time() - self.sent_at > 0.25):
                self.sent, self.sent_at = now, time.time()
                for slot, addr in self.clients.items():
                    self.count += 1
                    b = sum(BITS[k] for k in self.buttons[slot])
                    on = lambda k: 255 if k in self.buttons[slot] else 0
                    x, y = (int(128 + 127 * max(-1, min(1, v))) for v in self.stick[slot])
                    body = self.state(slot) + struct.pack("<BIBBBB4B", 1, self.count, b & 255, b >> 8, 0, 0, x, y, 128, 128)
                    body += bytes(on(k) for k in ("left", "down", "right", "up", "1", "a", "b", "2", "home")) + bytes(3)
                    body += bytes(12) + struct.pack("<Q6f", int(time.time() * 1e6), 0, 0, 0, 0, 0, 0)
                    try:
                        self.send(0x100002, body, addr)
                    except OSError:
                        pass
