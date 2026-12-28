"""The little of the Wayland wire protocol that the test's stand-in devices need. Standard library
only."""

import socket
import struct


def string(value):
    data = value.encode() + b"\0"
    return struct.pack("=I", len(data)) + data + b"\0" * (-len(data) % 4)


class Wayland:
    def __init__(self, runtime_dir, display):
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(10)
        self.sock.connect(f"{runtime_dir}/{display}")
        self.last_id, self.globals = 1, {}
        self.registry = self.new_id()
        self.send(1, 1, struct.pack("=I", self.registry))
        self.roundtrip()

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

    def event(self):
        """The next event: the object it is for, its number and its arguments."""
        obj, word = struct.unpack("=II", self.read(8))
        body = self.read((word >> 16) - 8)
        opcode = word & 0xFFFF
        if obj == 1 and opcode == 0:
            raise RuntimeError(f"Wayland error: {body[12:]!r}")
        if obj == self.registry and opcode == 0:
            name, length = struct.unpack_from("=II", body)
            self.globals[body[8:8 + length - 1].decode()] = name
        return obj, opcode, body

    def roundtrip(self):
        """Waits for the compositor to have handled everything sent."""
        callback = self.new_id()
        self.send(1, 0, struct.pack("=I", callback))
        while True:
            obj, opcode, _ = event = self.event()
            if obj == callback:
                return
            self.on_event(*event)

    def on_event(self, obj, opcode, body):
        """For a device that listens."""

    def bind(self, interface):
        obj = self.new_id()
        number = struct.pack("=I", self.globals[interface])
        self.send(self.registry, 0, number + string(interface) + struct.pack("=II", 1, obj))
        return obj
