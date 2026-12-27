"""A virtual pointer for a headless compositor, which has none of its own: the little of the
Wayland wire protocol that needs (wlr-virtual-pointer). Standard library only."""

import socket
import struct
import time

BTN_LEFT = 0x110


class Pointer:
    def __init__(self, runtime_dir, display, width, height):
        self.width, self.height = width, height
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(10)
        self.sock.connect(f"{runtime_dir}/{display}")
        self.last_id, self.globals = 1, {}
        registry = self.new_id()
        self.send(1, 1, struct.pack("=I", registry))
        self.roundtrip(registry)
        seat = self.bind(registry, "wl_seat")
        manager = self.bind(registry, "zwlr_virtual_pointer_manager_v1")
        self.pointer = self.new_id()
        self.send(manager, 0, struct.pack("=II", seat, self.pointer))
        self.roundtrip(registry)

    def new_id(self):
        self.last_id += 1
        return self.last_id

    def send(self, obj, opcode, body=b""):
        self.sock.sendall(struct.pack("=II", obj, (8 + len(body)) << 16 | opcode) + body)

    def read(self, size):
        data = b""
        while len(data) < size:
            part = self.sock.recv(size - len(data))
            if not part:
                raise RuntimeError("the compositor closed the connection")
            data += part
        return data

    def roundtrip(self, registry):
        """Waits for the compositor to have handled everything sent, noting its globals."""
        callback = self.new_id()
        self.send(1, 0, struct.pack("=I", callback))
        while True:
            obj, word = struct.unpack("=II", self.read(8))
            body = self.read((word >> 16) - 8)
            if obj == 1 and word & 0xFFFF == 0:
                raise RuntimeError(f"Wayland error: {body[12:]!r}")
            if obj == registry and word & 0xFFFF == 0:
                name, length = struct.unpack_from("=II", body)
                self.globals[body[8:8 + length - 1].decode()] = name
            if obj == callback:
                return

    def bind(self, registry, interface):
        obj = self.new_id()
        name = interface.encode() + b"\0"
        text = struct.pack("=I", len(name)) + name + b"\0" * (-len(name) % 4)
        number = struct.pack("=I", self.globals[interface])
        self.send(registry, 0, number + text + struct.pack("=II", 1, obj))
        return obj

    def frame(self, opcode, body):
        self.send(self.pointer, opcode, body)
        self.send(self.pointer, 4)
        time.sleep(0.1)

    def click(self, x, y):
        now = int(time.monotonic() * 1000) & 0xFFFFFFFF
        self.frame(1, struct.pack("=IIIII", now, x, y, self.width, self.height))
        for down in (1, 0):
            self.frame(2, struct.pack("=III", now, BTN_LEFT, down))
