#!/usr/bin/env python3

import ctypes
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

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


def main():
    if len(sys.argv) != 2:
        sys.exit("Usage: benchmark.py <machine>, with a machine listed in README.md such as laptop")

    machine = sys.argv[1]

    if on_battery():
        sys.exit("Plug in the machine first, the battery limits its speed")

    preset = "release-windows" if IS_WINDOWS else "release"
    program = ROOT / "build" / "release" / ("benchmark.exe" if IS_WINDOWS else "benchmark")

    run("cmake", "--preset", preset, "-DGAME_OF_LIFE_BUILD_VIEWER=OFF")
    run("cmake", "--build", "--preset", preset, "--target", "benchmark")

    output = subprocess.run([str(program)], cwd=ROOT, check=True, stdout=subprocess.PIPE, text=True)
    data = json.loads(output.stdout)

    folder = ROOT / "benchmarks" / "results"
    folder.mkdir(parents=True, exist_ok=True)
    (folder / f"{machine}.json").write_text(json.dumps(data, indent=2) + "\n", newline="\n")

    run(sys.executable, "scripts/report.py", machine)


if __name__ == "__main__":
    main()
