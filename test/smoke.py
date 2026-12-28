#!/usr/bin/env python3
"""Behaviour checks for a built tree (scripts/build.sh): the host with the null library reloads
the example, and the Rune library draws a screen that takes a click and typing.

The window opens in a private headless sway with no session bus, never on the desktop.
Needs sway, grim and wtype.
"""

import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from input_method import InputMethod
from pointer import Pointer

ROOT = Path(__file__).resolve().parent.parent
BUILD = Path(os.environ.get("RNRUNE_BUILD", ROOT / "build")).resolve()
RED = bytes((255, 0, 0))


def bundle(entry):
    out = BUILD / "bundles" / f"{Path(entry).parent.name}.hbc"
    subprocess.run([ROOT / "scripts/bundle.sh", ROOT / entry, out], check=True)
    return out


def reloads(app):
    """The host alone: mounts the example, then reloads it."""
    env = {**os.environ, "RNRUNE_RELOADS": "20", "RNRUNE_READY": "Tasks"}
    native = BUILD / "native"
    subprocess.run([native / "rnhost", native / "librn_null.so", app], env=env, check=True,
                   timeout=60)


def wait_for(what, ready, log=None, seconds=30):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        found = ready()
        if found:
            return found
        time.sleep(0.1)
    text = log.read_text(errors="replace")[-3000:] if log else ""
    sys.exit(f"timed out waiting for {what}\n{text}")


def capture(env):
    ppm = subprocess.run(["grim", "-t", "ppm", "-"], env=env, check=True, stdout=subprocess.PIPE,
                         timeout=10).stdout
    _, size, _, pixels = ppm.split(b"\n", 3)
    return int(size.split()[0]), pixels


def pixel(env, x, y):
    width, pixels = capture(env)
    at = (y * width + x) * 3
    return pixels[at:at + 3]


def region(env, left, top, width, height):
    across, pixels = capture(env)
    starts = (((top + row) * across + left) * 3 for row in range(height))
    return [pixels[at:at + width * 3] for at in starts]


def window(app, run):
    """A click, typed text and a new window size reach React, and what it renders is drawn."""
    private = ("WAYLAND_DISPLAY", "DISPLAY", "SWAYSOCK", "HYPRLAND_INSTANCE_SIGNATURE")
    env = {k: v for k, v in os.environ.items() if k not in private}
    env["XDG_RUNTIME_DIR"] = str(run)
    env["LC_ALL"] = "C.UTF-8"  # for the dead key tables, whatever the machine speaks
    env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={run}/no-bus"
    config = run / "sway.conf"
    # grim cannot capture every width with every renderer: keep it a multiple of 4.
    config.write_text("output HEADLESS-1 resolution 400x400 scale 1\ndefault_border none\n")
    sway_log, app_log = run / "sway.log", run / "app.log"
    headless = {**env, "WLR_BACKENDS": "headless", "WLR_LIBINPUT_NO_DEVICES": "1"}
    processes = []

    def start(command, env, log):
        with log.open("wb") as out:
            processes.append(subprocess.Popen(command, env=env, stdout=out, stderr=out))

    def seen(line):
        wait_for(line, lambda: f"{line}\n" in app_log.read_text(errors="replace"), app_log)
        print(f"ok {line}")

    try:
        start(["sway", "-c", config], headless, sway_log)
        wayland = wait_for("sway", lambda: list(run.glob("wayland-*[0-9]")), sway_log)
        env["WAYLAND_DISPLAY"] = wayland[0].name
        start([ROOT / "scripts/run.sh", app, "--size", "400x400"], env, app_log)
        seen("smoke: mounted")
        wait_for("the red button", lambda: pixel(env, 200, 40) == RED, app_log)
        print("ok drawn")

        pointer = Pointer(run, env["WAYLAND_DISPLAY"], 400, 400)
        time.sleep(0.5)  # the app has yet to take up the pointer the seat now has
        # The password field has autoFocus: no click. Masked text looks the same whatever it is.
        def type_text(*args):
            subprocess.run(["wtype", "-s", "500", "-d", "30", *args], env=env, check=True,
                           timeout=20)

        def field():
            time.sleep(0.5)
            return region(env, 20, 140, 200, 40)

        empty = field()
        type_text("abcd")
        seen("smoke: secret=abcd")
        first = field()
        type_text(*["-k", "BackSpace"] * 4, "wxyz")
        seen("smoke: secret=wxyz")
        if first == empty:
            sys.exit("the password field draws nothing for what is typed")
        # Waits, as the caret blinks.
        wait_for("the same mask for other text", lambda: field() == first, app_log, seconds=5)
        print("ok masked")
        type_text("-k", "Return")
        seen("smoke: submitted=wxyz")
        seen("smoke: secret blurred")
        pointer.click(120, 220)
        seen("smoke: locked focused")
        type_text("zz")
        time.sleep(0.5)
        if "smoke: locked=" in app_log.read_text(errors="replace"):
            sys.exit("a field that is not editable took typing")
        print("ok read-only")

        pointer.click(120, 40)
        seen("smoke: presses=1")
        seen("smoke: at=100,20 of 120,40")
        pointer.click(120, 100)
        time.sleep(0.5)
        # The seat has no keyboard until wtype makes one: give the app time to take it up.
        subprocess.run(["wtype", "-s", "500", "-d", "30", "hello"], env=env, check=True, timeout=20)
        seen("smoke: text=hello")
        seen("smoke: key=h")
        seen("smoke: selection=5,5")
        type_text("-k", "Left", "-k", "Left")
        seen("smoke: selection=3,3")
        type_text("-k", "BackSpace")
        seen("smoke: key=Backspace")
        seen("smoke: text=helo")
        # The selection prop.
        pointer.click(120, 280)
        seen("smoke: selection=1,3")
        pointer.click(30, 100)
        type_text("-k", "End", "-k", "Return")
        seen("smoke: key=Enter")
        print("ok keys and selection")

        # A dead key, then the letter it accents.
        pointer.click(120, 100)
        type_text("-k", "End", "-k", "dead_acute", "-k", "e")
        seen("smoke: text=heloé")
        print("ok dead key")
        method = InputMethod(env["XDG_RUNTIME_DIR"], env["WAYLAND_DISPLAY"])
        # The seat has a keyboard only while wtype runs: keep one for the whole composition.
        keyboard = subprocess.Popen(["wtype", "-s", "500", "-k", "End", "-s", "8000"], env=env)
        processes.append(keyboard)
        time.sleep(0.3)
        pointer.click(120, 160)  # another field and back, so that it asks for the input method
        pointer.click(120, 100)
        method.activate()
        time.sleep(0.5)
        method.compose("にほ")
        method.insert("日本")
        seen("smoke: text=heloé日本")
        if "smoke: text=heloéにほ" in app_log.read_text(errors="replace"):
            sys.exit("text still being composed reached React")
        print("ok input method")
        socket = next(run.glob("sway-ipc.*.sock"))
        subprocess.run(["swaymsg", "-q", "-s", socket, "output", "HEADLESS-1", "resolution",
                        "600x400"], env=env, check=True, timeout=10)
        seen("smoke: width=600")
    finally:
        for process in reversed(processes):
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()


def main():
    reloads(bundle("example/App.tsx"))
    print("ok reloads")
    app = bundle("test/app/App.tsx")
    with tempfile.TemporaryDirectory(prefix="rnrune-") as run:
        window(app, Path(run))


if __name__ == "__main__":
    main()
