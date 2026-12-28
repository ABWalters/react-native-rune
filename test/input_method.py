"""A stand-in input method, as for Chinese or Japanese typing (input-method-unstable-v2): it
composes and commits the text it is told to."""

import struct
import time

from wayland import Wayland, string

ACTIVATE, DEACTIVATE, DONE = 0, 1, 5


class InputMethod(Wayland):
    def __init__(self, runtime_dir, display):
        self.method, self.active, self.serial = None, False, 0
        super().__init__(runtime_dir, display)
        seat = self.bind("wl_seat")
        manager = self.bind("zwp_input_method_manager_v2")
        self.method = self.new_id()
        self.send(manager, 0, struct.pack("=II", seat, self.method))

    def on_event(self, obj, opcode, body):
        if obj != self.method:
            return
        if opcode in (ACTIVATE, DEACTIVATE):
            self.active = opcode == ACTIVATE
        elif opcode == DONE:
            self.serial += 1

    def activate(self):
        """Waits for a field that takes composed text to have the keyboard."""
        while not (self.active and self.serial):
            self.on_event(*self.event())

    def commit(self):
        self.roundtrip()  # the serial is the count of everything heard so far
        self.send(self.method, 3, struct.pack("=I", self.serial))
        self.roundtrip()
        time.sleep(0.2)

    def compose(self, text):
        """Shows text as still being composed."""
        length = len(text.encode())
        self.send(self.method, 1, string(text) + struct.pack("=ii", length, length))
        self.commit()

    def insert(self, text):
        self.send(self.method, 0, string(text))
        self.commit()
