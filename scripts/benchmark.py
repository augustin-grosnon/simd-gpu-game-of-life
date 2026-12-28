#!/usr/bin/env python3

import argparse
import ctypes
import json
import subprocess
import sys
from pathlib import Path

from devices import KINDS, ROOT, store
from studies import print_studies, slowdown, spread

TARGETS = {"benchmark": "benchmark", "optimizations": "benchmark-optimizations"}

IS_WINDOWS = sys.platform == "win32"


def on_battery():
    if IS_WINDOWS:

        class PowerStatus(ctypes.Structure):
            _fields_ = [
                ("ACLineStatus", ctypes.c_ubyte),
                ("BatteryFlag", ctypes.c_ubyte),
                ("BatteryLifePercent", ctypes.c_ubyte),
                ("SystemStatusFlag", ctypes.c_ubyte),
                ("BatteryLifeTime", ctypes.c_ulong),
                ("BatteryFullLifeTime", ctypes.c_ulong),
            ]

        status = PowerStatus()
        ctypes.windll.kernel32.GetSystemPowerStatus(ctypes.byref(status))

        return status.ACLineStatus == 0

    return any(
        path.read_text().strip() == "Discharging"
        for path in Path("/sys/class/power_supply").glob("BAT*/status")
    )


def run(*command):
    subprocess.run(command, cwd=ROOT, check=True)


def measure(target):
    if on_battery():
        sys.exit("Plug in the machine first, the battery limits its speed")

    preset = "release-windows" if IS_WINDOWS else "release"
    program = ROOT / "build" / "release" / (f"{target}.exe" if IS_WINDOWS else target)

    run("cmake", "--preset", preset, "-DGAME_OF_LIFE_BUILD_VIEWER=OFF")
    run("cmake", "--build", "--preset", preset, "--target", target)

    output = subprocess.run([str(program)], cwd=ROOT, check=True, stdout=subprocess.PIPE, text=True)

    return json.loads(output.stdout)


def main():
    parser = argparse.ArgumentParser(
        description="Measure this device, save the results and update the README and the page."
    )
    parser.add_argument(
        "kinds",
        nargs="*",
        metavar="benchmark | optimizations",
        help="what to measure, both by default",
    )
    kinds = parser.parse_args().kinds or KINDS

    if unknown := set(kinds) - set(KINDS):
        parser.error(f"unknown measurement: {', '.join(sorted(unknown))}")

    for kind in kinds:
        data = measure(TARGETS[kind])

        print(f"Saved {store(data).relative_to(ROOT)}")

        if kind == "optimizations":
            print_studies(data)

        if (spread(data) if kind == "benchmark" else slowdown(data)) > 0.1:
            print("Unstable results: close other programs and run it again", file=sys.stderr)

    run(sys.executable, "scripts/report.py")


if __name__ == "__main__":
    main()
