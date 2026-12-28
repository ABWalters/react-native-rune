#!/usr/bin/env python3
"""Measures this project beside other stacks with native-eval's stress harness, in one session.

usage: NATIVE_EVAL=<checkout> bench/measure.py [--runs N] [--out FILE] [--scenario S]... [STACK ...]

Stacks: ours (default), react-native (GTK), gpui, rune. Build each one first; see README.md.
Runs take turns between the stacks, so that a change in the machine's load touches all of them.
"""
import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
EVAL = Path(os.environ.get("NATIVE_EVAL") or sys.exit("set NATIVE_EVAL to native-eval")).resolve()
sys.path[:0] = [str(EVAL / "harness/stress"), str(EVAL / "harness")]
import run  # noqa: E402
from isolate import isolate  # noqa: E402

# Where each stack's `stack.sh` is, and the name it knows the stack by.
STACKS = {
    "ours": (HERE, "ours"),
    "react-native": (EVAL / "harness/stress", "react-native"),
    "rune": (EVAL / "harness/stress", "rune"),
    "gpui": (EVAL / "experiments/react-native-gpui", "gpui"),
}
IDLE_SETTLE, IDLE_SECONDS = 5, 10


def cpu_seconds(pid):
    ticks = 0
    for p in run.base.process_tree(pid):
        try:
            fields = Path(f"/proc/{p}/stat").read_text().rsplit(") ", 1)[1].split()
        except FileNotFoundError:
            continue
        ticks += int(fields[11]) + int(fields[12])  # utime, stime
    return ticks / os.sysconf("SC_CLK_TCK")


def idle_cpu(desktop, stack):
    """Percent of one core used by the long list once nothing is happening."""
    directory, name = STACKS[stack]
    app = run.base.App.__new__(run.base.App)  # only its way of stopping a process tree is wanted
    app.process = subprocess.Popen([str(directory / "stack.sh"), "exec", name, "list"],
                                   env=desktop.env, stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL, start_new_session=True)
    try:
        time.sleep(IDLE_SETTLE)
        before = cpu_seconds(app.process.pid)
        time.sleep(IDLE_SECONDS)
        if app.process.poll() is not None:
            raise RuntimeError("the app quit")
        return round(100 * (cpu_seconds(app.process.pid) - before) / IDLE_SECONDS, 2)
    finally:
        app.stop()


def measure(desktop, stack, scenario):
    if scenario == "idle":
        return {"cpu_percent": idle_cpu(desktop, stack)}
    directory, name = STACKS[stack]
    run.HERE = directory  # run_once starts `HERE/stack.sh exec <stack> <scenario>`
    return run.run_once(desktop, name, scenario, False)


def main():
    scenarios = [*run.SCENARIOS, "idle"]
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("stacks", nargs="*", default=["ours"])
    parser.add_argument("--scenario", action="append", choices=scenarios)
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--out", type=Path, help="also write every run as JSON")
    args = parser.parse_args()
    if unknown := set(args.stacks) - set(STACKS):
        parser.error(f"unknown stacks: {', '.join(unknown)}")
    os.environ.setdefault("WLR_RENDERER", "vulkan")
    isolate()
    results, failed = {}, False
    with run.base.Desktop() as desktop:
        for scenario in args.scenario or scenarios:
            runs = {stack: [] for stack in args.stacks}
            for _ in range(args.runs):
                for stack in args.stacks:
                    try:
                        runs[stack].append(measure(desktop, stack, scenario))
                    except Exception as error:  # report it and measure the rest
                        failed = True
                        print(scenario, stack, "failed:", error, flush=True)
            for stack, done in runs.items():
                if done:
                    median = run.merge(done)
                    results.setdefault(scenario, {})[stack] = {"median": median, "runs": done}
                    print(scenario, stack, json.dumps(median), flush=True)
            if args.out:
                args.out.write_text(json.dumps(results, indent=2) + "\n")
    sys.exit(failed)


if __name__ == "__main__":
    main()
