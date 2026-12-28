#!/usr/bin/env python3
"""Does a built tree start? The host mounts the example and reloads it, first with the null
library and then with the Rune library. The Rune library opens a window, so it runs only in CI
(where CI is set), never on a developer's own desktop.

Runs on every platform. On Linux, test/smoke.py checks far more, in a private compositor.
"""

import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = Path(os.environ.get("RNRUNE_BUILD", ROOT / "build")).resolve()
SUFFIX = {"darwin": "dylib", "win32": "dll"}.get(sys.platform, "so")
PREFIX = "" if sys.platform == "win32" else "lib"


def bash():
    """Git's bash on Windows, where plain `bash` starts the Linux subsystem's."""
    if sys.platform != "win32":
        return "bash"
    # <Git>/mingw64/libexec/git-core
    core = subprocess.check_output(["git", "--exec-path"], text=True).strip()
    return Path(core).parents[2] / "bin/bash.exe"


def bundle(entry):
    out = BUILD / "bundles" / f"{Path(entry).parent.name}.hbc"
    subprocess.run([bash(), "scripts/bundle.sh", entry, out.as_posix()], cwd=ROOT, check=True)
    return out


def reloads(app, library, times=20):
    """Mounts the example, then reloads it."""
    env = {**os.environ, "RNRUNE_RELOADS": str(times), "RNRUNE_READY": "Tasks",
           "RNRUNE_FONTS": str(BUILD / "fonts")}
    subprocess.run([BUILD / "native/rnhost", library, app], env=env, check=True, timeout=120)


def main():
    app = bundle("example/App.tsx")
    reloads(app, BUILD / f"native/{PREFIX}rn_null.{SUFFIX}")
    print("ok host", flush=True)
    if not os.environ.get("CI"):
        print("skipped Rune: it would open a window on your desktop")
        return
    reloads(app, BUILD / f"rune/release/{PREFIX}rn_rune.{SUFFIX}", 2)
    print("ok Rune")


if __name__ == "__main__":
    main()
