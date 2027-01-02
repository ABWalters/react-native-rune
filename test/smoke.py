#!/usr/bin/env python3
"""Behaviour checks for a built tree (scripts/build.sh): the host with the null library reloads
the example, and the Rune library draws a screen that takes a click and typing.

The window opens in a private headless sway with no session bus, never on the desktop.
Needs sway, grim and wtype.
"""

import base64
import http.server
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

from input_method import InputMethod
from pointer import Pointer
from start import BUILD, ROOT, bundle, reloads

RED = bytes((255, 0, 0))
# Two by two pixels of red.
RED_PNG = base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAIAAAD91JpzAAAAEElEQVR4nGP4z8AARAwQCgAf7gP9"
                           "i18U1AAAAABJRU5ErkJggg==")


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


def screen_reader(env, run, seen, processes, click):
    """What a screen reader is told about the screen, and activating a button and a checkbox."""
    quiet = {"stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
    launcher = next(p for p in ("/usr/lib/at-spi-bus-launcher", "/usr/libexec/at-spi-bus-launcher")
                    if Path(p).exists())
    processes.append(subprocess.Popen([launcher, "--launch-immediately"], env=env, **quiet))

    def call(*command):
        return subprocess.run(command, env=env, capture_output=True, text=True, check=True,
                              timeout=30).stdout

    call("gdbus", "wait", "--session", "--timeout", "10", "org.a11y.Bus")
    bus = ["gdbus", "call", "--session", "--dest", "org.a11y.Bus", "--object-path", "/org/a11y/bus"]
    address = call(*bus, "--method", "org.a11y.Bus.GetAddress").split("'")[1]
    # The private accessibility bus cannot activate its registry: start it by hand.
    registry = launcher.replace("at-spi-bus-launcher", "at-spi2-registryd")
    private = {**env, "AT_SPI_BUS_ADDRESS": address}
    processes.append(subprocess.Popen([registry], env=private, **quiet))
    # Apps publish their tree only when a screen reader has switched accessibility on.
    call(*bus, "--method", "org.freedesktop.DBus.Properties.Set", "org.a11y.Status", "IsEnabled",
         "<true>")

    def reader(*args):
        # The system's Python, which is the one with the AT-SPI bindings.
        try:
            return call("/usr/bin/python3", ROOT / "test/atspi.py", *args)
        except subprocess.CalledProcessError as error:
            sys.exit(error.stderr)

    wait_for("the accessibility tree", lambda: "'Agree'" in reader())
    tree = reader()
    print(tree)
    checkbox = "check box 'Agree' hint='Accepts the terms'"
    for expected in ("panel 'Press'", "button 'Select'", checkbox, "'Name'"):
        if expected not in tree:
            sys.exit(f"the screen reader is not told {expected!r}")
    if not any("'Name'" in line and " busy" in line for line in tree.splitlines()):
        sys.exit("the screen reader is not told a field's state")
    if "Decoration" in tree:
        sys.exit("the screen reader is told about hidden content")
    reader("Agree")
    seen("smoke: agreed=true")
    wait_for("the checked box", lambda: "'Agree' hint='Accepts the terms' checked" in reader())
    reader("Press")
    seen("smoke: presses=2")
    print("ok screen reader")
    # The keyboard: Tab to a button and press it. A click puts the focus somewhere known first.
    click(120, 40)
    seen("smoke: presses=3")
    subprocess.run(["wtype", "-s", "500", "-k", "Return", "-s", "200", "-k", "space"], env=env,
                   check=True)
    seen("smoke: presses=5")
    print("ok keyboard press")
    # Tab reaches controls: back from the first field is the first button.
    click(120, 100)
    subprocess.run(["wtype", "-s", "500", "-M", "shift", "-k", "Tab", "-m", "shift", "-s", "200",
                    "-k", "Return"], env=env, check=True)
    seen("smoke: presses=6")
    print("ok tab")


def fast_refresh(env, run, start):
    """Saved changes show in the app running from Metro: in place, or by reloading it."""
    app = run / "dev-app/App.tsx"
    app.parent.mkdir()
    source = (ROOT / "test/dev/App.tsx").read_text()
    app.write_text(source)
    (app.parent / "blue.png").write_bytes((ROOT / "test/images/blue.png").read_bytes())
    with socket.socket() as probe:
        probe.bind(("localhost", 0))
        port = str(probe.getsockname()[1])
    log = run / "dev.log"
    start([ROOT / "scripts/dev.sh", app, "--size", "400x400"],
          {**env, "RNRUNE_METRO_PORT": port}, log)

    def shows(version, colour):
        pattern = rf"version={version} state=(\d+)"
        found = wait_for(f"version {version}", lambda: re.search(pattern, log.read_text()), log,
                         seconds=180)
        wait_for(f"version {version} drawn", lambda: pixel(env, 200, 40) == colour, log)
        return found[1]

    first = shows(1, RED)
    blue = bytes((0, 0, 255))
    wait_for("the image Metro serves", lambda: pixel(env, 20, 250) == blue, log)
    time.sleep(2)  # for Metro to be watching
    edited = source.replace("version=1", "version=2").replace("#ff0000", "#00ff00")
    app.write_text(edited)
    if shows(2, bytes((0, 255, 0))) != first:
        sys.exit("fast refresh lost the component's state")
    print("ok fast refresh")
    # A file that exports more than components cannot be refreshed in place.
    app.write_text(edited.replace("version=2", "version=3").replace("#00ff00", "#0000ff")
                   + "export const extra = 1;\n")
    if shows(3, bytes((0, 0, 255))) == first:
        sys.exit("the app was not reloaded")
    print("ok full reload")


def expect(env, log):
    """Waits for a colour on the screen, and for lines in an app's log."""

    def shows(what, x, y, colour):
        end = time.monotonic() + 30
        while pixel(env, x, y) != bytes(colour) and time.monotonic() < end:
            time.sleep(0.1)
        saw = list(pixel(env, x, y))
        if saw != list(colour):
            # The whole screen, which CI keeps: one pixel seldom says what went wrong.
            subprocess.run(["grim", ROOT / "build/failure.png"], env=env, check=True, timeout=10)
        wait_for(f"{what} (saw {saw})", lambda: pixel(env, x, y) == bytes(colour), log, seconds=5)

    def said(line, times=1):
        wait_for(line, lambda: log.read_text(errors="replace").count(f"{line}\n") >= times, log)

    return shows, said


def output(run, *settings):
    sway = next(run.glob("sway-ipc.*.sock"))
    subprocess.run(["swaymsg", "-q", "-s", sway, "output", "HEADLESS-1", *settings], check=True,
                   timeout=10)


def images(env, run, start):
    """<Image> loads bundled and inline files, draws them as its resize mode says, and reports."""
    log = run / "images.log"
    start([BUILD / "native/rnhost", BUILD / "rune/release/librn_rune.so",
           bundle("test/images/App.tsx"), "--size", "400x400"],
          {**env, "RNRUNE_FONTS": str(BUILD / "fonts")}, log)
    shows, said = expect(env, log)
    blue, white = (0, 0, 255), (255, 255, 255)
    shows("a contained image", 50, 50, blue)
    shows("the space it leaves", 50, 10, white)
    shows("a covering image", 150, 5, blue)
    shows("a stretched, tinted image", 250, 5, (255, 0, 0))
    shows("an image at its own size", 350, 50, blue)
    shows("the space around it", 350, 25, white)
    shows("an inline image", 50, 150, (0, 255, 0))
    shows("a repeated image", 105, 105, blue)
    shows("its repeats", 195, 195, blue)
    shows("an image inside padding", 350, 150, blue)
    shows("the padding", 350, 110, white)
    shows("a source's scale", 50, 250, (0, 255, 0))
    shows("around the scaled source", 10, 250, white)
    shows("a changed source", 150, 250, blue)
    shows("the file for this screen's scale", 250, 250, (255, 255, 0))
    said("images: ratio=1")
    for line in ("images: swap 8x8", "images: swap 40x20", "images: started", "images: loaded 8x8", "images: ended", "images: failed"):
        said(line)
    print("ok images")


def late_scale(app):
    """A scale learnt after React Native started still reaches JavaScript."""
    command = [BUILD / "native/rnhost", BUILD / "native/librn_null.so", app]
    env = {**os.environ, "RNRUNE_NULL_LATE_SCALE": "2"}
    try:
        said = subprocess.run(command, env=env, capture_output=True, text=True, timeout=20).stderr
    except subprocess.TimeoutExpired as running:
        said = (running.stderr or b"").decode(errors="replace")
    if "images: ratio=2\n" not in said:
        sys.exit(f"a late scale was lost:\n{said}")
    print("ok late scale")


def dense_screen(env, run, start):
    """On a screen with two pixels a point, the app knows, and `@2x` files are picked."""
    log = run / "dense.log"
    output(run, "resolution", "800x800", "scale", "2")
    start([BUILD / "native/rnhost", BUILD / "rune/release/librn_rune.so",
           bundle("test/images/App.tsx"), "--size", "400x400"],
          {**env, "RNRUNE_FONTS": str(BUILD / "fonts")}, log)
    shows, said = expect(env, log)
    shows("the @2x file", 500, 500, (255, 0, 255))
    shows("points twice as large", 190, 100, (0, 0, 255))
    said("images: ratio=2")
    output(run, "resolution", "400x400", "scale", "1")
    print("ok dense screen")


class Server(http.server.BaseHTTPRequestHandler):
    """What test/network/App.tsx asks for."""

    def log_message(self, *args):
        pass

    def answer(self, body, status=200, **headers):
        self.send_response(status)
        for name, value in headers.items():
            self.send_header(name.replace("_", "-"), value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/json":
            self.answer(json.dumps({"word": "héllo"}).encode(), Content_Type="application/json",
                        X_Test="yes")
        elif self.path == "/words":
            self.answer("é€😀".encode(), X_Test="yes")
        elif self.path == "/broken":
            # An overlong "/", a surrogate, a character cut short, then "a".
            self.answer(b"\xc0\xaf\xed\xa0\x80\xe2\x82a")
        elif self.path == "/bytes":
            self.answer(bytes([0, 255, 128, 10]))
        elif self.path == "/moved":
            self.answer(b"", 302, Location="/json")
        elif self.path == "/red.png":
            self.answer(RED_PNG, Content_Type="image/png")
        elif self.path == "/slow":
            time.sleep(3)
            try:
                self.answer(b"late")
            except OSError:
                pass  # the app gave up, as asked
        else:
            self.answer(b"no", 404)

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        kind = self.headers["Content-Type"].split(";")[0]
        if kind == "multipart/form-data":
            sent = (b'name="a field"\r\n\r\nvalue' in body
                    and b'filename="a.txt"' in body and b"\r\n\r\nfrom a file\r\n" in body)
            body = b"form" if sent else body
        self.answer(f"{self.headers['X-Sent']} {kind} ".encode() + body)


def network(env, run, start):
    """`fetch`, `XMLHttpRequest` and images reach a server."""
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Server)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    address = f"http://127.0.0.1:{server.server_port}"
    source = run / "network.tsx"
    (run / "a.txt").write_text("from a file")
    text = (ROOT / "test/network/App.tsx").read_text().replace("SERVER", address)
    text = text.replace("FILE", (run / "a.txt").as_uri())
    entry = ROOT / "test/network/.App.tsx"
    entry.write_text(text)
    try:
        js = bundle("test/network/.App.tsx")
    finally:
        entry.unlink()
    log = run / "network.log"
    start([BUILD / "native/rnhost", BUILD / "rune/release/librn_rune.so", js, "--size", "400x400"],
          {**env, "RNRUNE_FONTS": str(BUILD / "fonts")}, log)
    shows, said = expect(env, log)
    for line in ["json 200 héllo yes", "moved héllo", "bytes 0,255,128,10", "missing 404 false",
                 "post a text/plain sent é", "xhr é€😀 yes", "words é€😀",
                 "broken fffd fffd fffd fffd fffd fffd 61",
                 "form b multipart/form-data form", "aborted AbortError",
                 "timed out", "refused TypeError", "image 2x2"]:
        said(f"network: {line}")
    shows("an image from the server", 50, 50, (255, 0, 0))
    server.shutdown()
    print("ok network")


def animation(env, run, start):
    """Both drivers move a view, at the screen's pace, and frames stop when nothing moves."""
    log = run / "animation.log"
    app = start([BUILD / "native/rnhost", BUILD / "rune/release/librn_rune.so",
                 bundle("test/animation/App.tsx"), "--size", "400x400"],
                # Rune's CPU renderer, its choice with no GPU, does not scale or turn.
                {**env, "RNRUNE_FONTS": str(BUILD / "fonts"), "RUNE_CPU_FIRST": "0"}, log)
    shows, said = expect(env, log)
    said("animation: half way")
    # The stretch from 100 to 200 across is each box's, half-way and nowhere else.
    for name, y, colour in [("native", 50, (255, 0, 0)), ("JavaScript", 150, (0, 0, 255))]:
        shows(f"the box of the {name} driver half-way", 190, y, colour)
        shows("nothing behind it", 90, y, (255, 255, 255))
    for what, x, y, colour in [
        ("the middle of the scaled box", 50, 250, (255, 0, 0)),
        ("nothing round the scaled box", 10, 210, (255, 255, 255)),
        ("the point of the turned box", 150, 190, (255, 0, 0)),
        ("nothing at the turned box's old corner", 105, 205, (255, 255, 255)),
        ("the box before it fades", 250, 250, (255, 0, 0)),
    ]:
        shows(what, x, y, colour)
    pointer = Pointer(run, env["WAYLAND_DISPLAY"], 400, 400)
    time.sleep(0.5)
    pointer.click(300, 350)
    said("animation: pressed")

    said("animation: done true")
    for y, colour in [(50, (255, 0, 0)), (150, (0, 0, 255))]:
        shows("a box at the end", 290, y, colour)
    shows("the box faded out", 250, 250, (255, 255, 255))

    def busy():
        stat = Path(f"/proc/{app.pid}/stat").read_text().rsplit(")", 1)[1].split()
        return (int(stat[11]) + int(stat[12])) / os.sysconf("SC_CLK_TCK")

    def quiet():
        before = busy()
        time.sleep(1)
        return busy() - before < 0.1

    # A software GPU goes on working for a moment; frames that never stop go on for good.
    wait_for("frames to stop once nothing moves", quiet, log, seconds=15)
    frames = int(re.search(r"animation: frames (\d+)", log.read_text()).group(1))
    if not 20 <= frames <= 75:
        sys.exit(f"{frames} frames in a second")
    if "cancelled frame ran" in log.read_text():
        sys.exit("a cancelled frame ran")
    print(f"ok animation ({frames} frames/s)")


def addon(env, run, start):
    """An add-on's component draws, keeps its state, and talks to React both ways."""
    source = ROOT / "test/addon/App.tsx"
    library = subprocess.check_output(["bash", ROOT / "scripts/addons.sh", source], text=True)
    log = run / "addon.log"
    start([BUILD / "native/rnhost", library.strip(), bundle("test/addon/App.tsx"), "--size",
           "400x400"], {**env, "RNRUNE_FONTS": str(BUILD / "fonts")}, log)

    shows, said = expect(env, log)

    # Colours are read away from the pointer, which a compositor may draw into the screenshot.
    shows("the add-on's box", 200, 50, (255, 0, 0))
    shows("React's child in it", 5, 5, (0, 0, 0))
    pointer = Pointer(run, env["WAYLAND_DISPLAY"], 400, 400)
    time.sleep(0.5)
    pointer.click(300, 50)
    said("addon: presses=1")
    shows("the prop React changed", 200, 50, (0, 255, 0))
    pointer.click(300, 50)
    said("addon: presses=2")
    pointer.click(300, 150)  # React sends the reset command
    time.sleep(0.5)
    pointer.click(300, 50)
    said("addon: presses=1", times=2)
    print("ok add-on")


def controls(env, run, start, portal):
    """A switch toggles through React, a spinner turns and stops, and a modal covers the window."""
    log = run / "controls.log"
    # Stand-ins for the desktop's programs: one handler, for https, and an opener that takes notes.
    tools, opened = run / "tools", run / "opened"
    tools.mkdir()
    for name, body in [("xdg-mime", '[ "$3" != x-scheme-handler/https ] || echo a.desktop'),
                       ("xdg-open", f"printf '%s' \"$1\" > '{opened}'")]:
        (tools / name).write_text(f"#!/bin/sh\n{body}\n")
        (tools / name).chmod(0o755)
    env = {**env, "PATH": f"{tools}:{env['PATH']}"}
    start([BUILD / "native/rnhost", BUILD / "rune/release/librn_rune.so",
           bundle("test/controls/App.tsx"), "--size", "400x400"],
          {**env, "RNRUNE_FONTS": str(BUILD / "fonts")}, log)
    shows, said = expect(env, log)
    for line in ("controls: https=true", "controls: unheard=false", "controls: opened",
                 "controls: refused", "controls: unhandled"):
        said(line)
    url = "https://example.com/?a=1&b=$(id)"
    wait_for("the URL as it was given", lambda: opened.exists() and opened.read_text() == url, log)

    def spinner():
        return region(env, 250, 20, 36, 36)

    shows("the button under the modal", 70, 225, (0, 0, 255))
    first = spinner()
    wait_for("the spinner to turn", lambda: spinner() != first, log, seconds=5)
    off = region(env, 20, 20, 51, 31)
    pointer = Pointer(run, env["WAYLAND_DISPLAY"], 400, 400)
    time.sleep(0.5)
    pointer.move(330, 225)
    said("controls: hover in")
    pointer.move(270, 225)
    said("controls: child entered")
    if "hover out" in log.read_text():
        sys.exit("moving onto a child left the view")
    pointer.move(270, 300)
    said("controls: hover out")
    pointer.move(275, 325)
    said("controls: image entered")
    pointer.move(275, 370)
    pointer.click(145, 35)  # the disabled switch
    pointer.click(45, 35)
    said("controls: on=true")
    wait_for("the switch to move", lambda: region(env, 20, 20, 51, 31) != off, log)
    pointer.click(60, 220)
    said("controls: shown")
    shows("the modal over the window", 70, 225, (0, 255, 0))
    # The button under it had the focus: the modal takes the keyboard from it.
    subprocess.run(["wtype", "-s", "500", "-k", "Return", "-s", "200", "-M", "shift", "-k", "Tab",
                    "-m", "shift", "-s", "200", "-k", "Return"], env=env, check=True, timeout=20)
    said("controls: dismissed")
    shows("the window again", 70, 225, (0, 0, 255))
    if "disabled changed" in log.read_text():
        sys.exit("a disabled switch changed")
    if log.read_text().count("controls: opening") != 1:
        sys.exit("the keyboard reached a button under the modal")
    pointer.click(60, 220)
    shows("the modal again", 70, 225, (0, 255, 0))
    subprocess.run(["wtype", "-s", "500", "-k", "Escape"], env=env, check=True, timeout=20)
    said("controls: close requested")
    shows("the window after Escape", 70, 225, (0, 0, 255))
    said("controls: scheme=light")
    portal.stdin.write("1\n")  # the desktop turns dark
    portal.stdin.flush()
    said("controls: scheme=dark")
    portal.stdin.write("2\n")
    portal.stdin.flush()
    yellow = (255, 255, 0)
    shows("the button that asks", 175, 225, yellow)
    pointer.click(175, 225)
    wait_for("the alert's dimming", lambda: pixel(env, 70, 225) != (0, 0, 255), log, seconds=5)
    pointer.click(70, 225)  # a button under the alert
    pointer.move(70, 300)  # out of the way: CI's screenshots show the pointer
    subprocess.run(["wtype", "-s", "500", "-k", "Escape"], env=env, check=True, timeout=20)
    said("controls: kept")
    wait_for("the app's own dark", lambda: log.read_text().count("controls: scheme=dark") == 2, log)
    shows("the window after the alert", 70, 225, (0, 0, 255))
    pointer.click(175, 225)
    wait_for("the alert again", lambda: pixel(env, 70, 225) != (0, 0, 255), log, seconds=5)
    # Keep, the first button, has the keyboard as the alert opens, so Tab reaches Delete.
    subprocess.run(["wtype", "-s", "500", "-k", "Tab", "-s", "200", "-k", "Return"], env=env,
                   check=True, timeout=20)
    said("controls: deleted")
    if log.read_text().count("controls: opening") != 2:
        sys.exit("something under the alert was pressed")
    if "image error" in log.read_text():
        sys.exit("hovering an image said that it failed to load")
    print("ok controls")


def text_styles(env, run, start):
    """Lines through text, colour behind and under it, and where a long line is cut."""
    log = run / "text.log"
    start([BUILD / "native/rnhost", BUILD / "rune/release/librn_rune.so",
           bundle("test/text/App.tsx"), "--size", "400x400"],
          # Rune's CPU renderer, its choice with no GPU, draws no text shadows.
          {**env, "RNRUNE_FONTS": str(BUILD / "fonts"), "RUNE_CPU_FIRST": "0"}, log)
    shows, said = expect(env, log)
    shows("the text screen", 70, 325, (255, 0, 0))

    def holds(what, colour, *area):
        wanted = bytes(colour)
        wait_for(what, lambda: any(wanted == row[i:i + 3] for row in region(env, *area)
                                   for i in range(0, len(row), 3)), log, seconds=5)

    holds("the line through", (0, 0, 255), 20, 20, 150, 32)
    holds("the colour behind a span", (0, 255, 0), 20, 70, 60, 30)
    holds("the shadow", (255, 0, 255), 20, 160, 150, 32)

    holds("the second line", (255, 128, 0), 150, 320, 200, 28)
    if bytes((255, 128, 0)) in b"".join(region(env, 150, 350, 200, 45)):
        sys.exit("clipped text draws past its line limit")

    def long_line():
        time.sleep(0.5)
        return region(env, 20, 220, 220, 32)

    pointer = Pointer(run, env["WAYLAND_DISPLAY"], 400, 400)
    seen = [long_line()]
    for mode in ("head", "middle", "clip"):
        pointer.click(70, 325)
        said(f"text: {mode}")
        drawn = long_line()
        if drawn in seen:
            sys.exit(f"ellipsizeMode {mode} draws like another")
        seen.append(drawn)
    print("ok text styles")


def window(app, idle, run):
    """A click, typed text and a new window size reach React, and what it renders is drawn."""
    private = ("WAYLAND_DISPLAY", "DISPLAY", "SWAYSOCK", "HYPRLAND_INSTANCE_SIGNATURE")
    env = {k: v for k, v in os.environ.items() if k not in private}
    env["XDG_RUNTIME_DIR"] = str(run)
    env["LC_ALL"] = "C.UTF-8"  # for the dead key tables, whatever the machine speaks
    env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={run}/bus"
    config = run / "sway.conf"
    # grim cannot capture every width with every renderer: keep it a multiple of 4.
    config.write_text("output HEADLESS-1 resolution 400x400 scale 1\ndefault_border none\n")
    sway_log, app_log = run / "sway.log", run / "app.log"
    headless = {**env, "WLR_BACKENDS": "headless", "WLR_LIBINPUT_NO_DEVICES": "1"}
    processes = []

    def start(command, env, log):
        with log.open("wb") as out:
            processes.append(subprocess.Popen(command, env=env, stdout=out, stderr=out))
        return processes[-1]

    def seen(line):
        wait_for(line, lambda: f"{line}\n" in app_log.read_text(errors="replace"), app_log)
        print(f"ok {line}")

    try:
        start(["dbus-daemon", "--session", "--nofork", f"--address=unix:path={run}/bus"], env,
              run / "dbus.log")
        # The desktop's settings, owned first so that nothing starts the real portal.
        wait_for("the bus", (run / "bus").exists, run / "dbus.log")
        portal_log = run / "portal.log"
        with portal_log.open("wb") as out:
            portal = subprocess.Popen(["/usr/bin/python3", ROOT / "test/portal.py", "2"], env=env,
                                      stdin=subprocess.PIPE, stdout=out, stderr=out, text=True)
        processes.append(portal)
        wait_for("the portal", lambda: "ready" in portal_log.read_text(), portal_log)
        start(["sway", "-c", config], headless, sway_log)
        wayland = wait_for("sway", lambda: list(run.glob("wayland-*[0-9]")), sway_log)
        env["WAYLAND_DISPLAY"] = wayland[0].name
        idle_log = run / "idle.log"
        start([ROOT / "scripts/run.sh", idle], env, idle_log)
        # React Native's console.warn, as the host prints it.
        wait_for("onLayout after a timer", lambda: "laid out 20" in idle_log.read_text(), idle_log)
        print("ok onLayout while idle")
        processes[-1].terminate()
        processes[-1].wait(timeout=5)
        fast_refresh(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        images(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        dense_screen(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        addon(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        network(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        animation(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        controls(env, run, start, portal)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
        text_styles(env, run, start)
        processes[-1].terminate()
        processes[-1].wait(timeout=15)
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
        screen_reader(env, run, seen, processes, pointer.click)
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
    reloads(bundle("example/App.tsx"), BUILD / "native/librn_null.so")
    print("ok reloads")
    late_scale(bundle("test/images/App.tsx"))
    app = bundle("test/app/App.tsx")
    # The desktop portal a test can wake leaves a mount behind for a moment.
    with tempfile.TemporaryDirectory(prefix="rnrune-", ignore_cleanup_errors=True) as run:
        window(app, bundle("test/idle/App.tsx"), Path(run))


if __name__ == "__main__":
    main()
