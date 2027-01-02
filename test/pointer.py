"""A virtual pointer for a headless compositor, which has none of its own
(wlr-virtual-pointer)."""

import struct
import time

from wayland import Wayland

BTN_LEFT = 0x110


class Pointer(Wayland):
    def __init__(self, runtime_dir, display, width, height):
        super().__init__(runtime_dir, display)
        self.width, self.height = width, height
        seat = self.bind("wl_seat")
        manager = self.bind("zwlr_virtual_pointer_manager_v1")
        self.pointer = self.new_id()
        self.send(manager, 0, struct.pack("=II", seat, self.pointer))
        self.roundtrip()

    def frame(self, opcode, body):
        self.send(self.pointer, opcode, body)
        self.send(self.pointer, 4)
        time.sleep(0.1)

    def move(self, x, y):
        now = int(time.monotonic() * 1000) & 0xFFFFFFFF
        self.frame(1, struct.pack("=IIIII", now, x, y, self.width, self.height))

    def click(self, x, y):
        now = int(time.monotonic() * 1000) & 0xFFFFFFFF
        self.move(x, y)
        for down in (1, 0):
            self.frame(2, struct.pack("=III", now, BTN_LEFT, down))
