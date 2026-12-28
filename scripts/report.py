#!/usr/bin/env python3

import argparse
import json
import re
import sys
from pathlib import Path

from charts import draw_settings, draw_speeds, draw_steps
from devices import ROOT, clean_name, load_devices, store
from studies import gain_text, size_name, spread

ENGINES = ("CPU AVX-512", "GPU", "CPU AVX2", "CPU 64-bit", "CPU 64-bit, 1 thread")

COMPARED_SIZE = (16384, 16384)

PROFILE_KEYS = {
    "CPU": ("threadCount", "generationsPerPass", "rowsPerTile"),
    "GPU": ("generationsPerPass", "itemsPerGroup", "rowsPerItem"),
}

SETTINGS = {
    "CPU": {
        "Threads": lambda settings: settings["threadCount"],
        "Generations per pass": lambda settings: settings["generationsPerPass"],
        "Rows per tile": lambda settings: settings["rowsPerTile"],
    },
    "GPU": {
        "Generations per pass": lambda settings: settings["generationsPerPass"],
        "Rows per work-group": lambda settings: settings["itemsPerGroup"] * settings["rowsPerItem"],
        "Rows per work-item": lambda settings: settings["rowsPerItem"],
    },
}


def fastest_gpu(data):
    rows = [row for row in data["results"] if row["engine"].startswith("GPU ")]
    fastest = max(rows, key=lambda row: row["median"] * row["width"] * row["height"], default=None)

    return fastest and fastest["engine"]


def speeds_by_engine(data):
    gpu = fastest_gpu(data)
    results = {}

    for row in data["results"]:
        engine = "GPU" if row["engine"] == gpu else row["engine"]
        results.setdefault(engine, {})[row["width"], row["height"]] = row["median"]

    return {engine: results[engine] for engine in ENGINES if engine in results}


def gpu_name(device):
    if device.benchmark and (gpu := fastest_gpu(device.benchmark)):
        return clean_name(gpu.removeprefix("GPU "))

    if device.optimizations and "gpu" in device.optimizations:
        return clean_name(device.optimizations["gpu"])

    return None


def cores_text(system):
    efficiency = system.get("efficiencyCores", 0)
    cores = system["physicalCores"]

    if efficiency:
        return f"{cores - efficiency} performance and {efficiency} efficiency"

    return str(cores)


def table(header, rows, text_columns=1):
    numbers = len(header) - text_columns
    lines = [header, ["---"] * text_columns + ["---:"] * numbers, *rows]

    return "\n".join(f"| {' | '.join(line)} |" for line in lines)


def speed_text(speed):
    if speed is None:
        return "-"

    return f"{speed:,.1f}" if speed < 10 else f"{speed:,.0f}"


def device_link(device):
    return f"[{device.name}]({device.folder.relative_to(ROOT).as_posix()})"


def cpu_table(devices):
    measured = [(device, speeds_by_engine(device.benchmark)) for device in devices]
    engines = [
        engine
        for engine in ENGINES
        if engine != "GPU" and any(engine in speeds for _, speeds in measured)
    ]
    rows = [
        [
            device_link(device),
            cores_text(device.system),
            *(speed_text(speeds.get(engine, {}).get(COMPARED_SIZE)) for engine in engines),
        ]
        for device, speeds in measured
    ]
    names = [engine.removeprefix("CPU ") for engine in engines]

    return table(["CPU", "Cores", *names], rows, text_columns=2)


def gpu_table(devices):
    measured = [
        (row["median"], clean_name(row["engine"].removeprefix("GPU ")), device_link(device))
        for device in devices
        for row in device.benchmark["results"]
        if row["engine"].startswith("GPU ") and (row["width"], row["height"]) == COMPARED_SIZE
    ]
    rows = [
        [name, device, speed_text(speed)] for speed, name, device in sorted(measured, reverse=True)
    ]

    return rows and table(["GPU", "Device", "Speed"], rows, text_columns=2)


def comparison(devices):
    measured = [device for device in devices if device.benchmark]
    others = [device for device in devices if not device.benchmark]
    parts = []

    if measured:
        parts += [
            f"Median generations per second on a {size_name(COMPARED_SIZE)} grid. "
            "Each device is named after its CPU and links to its results for every grid size.",
            cpu_table(measured),
            gpu_table(measured),
        ]

    if others:
        parts += [
            "Only the optimizations were measured on these devices:",
            "\n".join(f"- {device_link(device)}" for device in others),
        ]

    return "\n\n".join(filter(None, parts))


def tuning_of(device):
    return (device.optimizations or {}).get("tuning", [])


def tuning_table(tuning):
    columns = SETTINGS[tuning["engine"]]
    rows = []

    for row in tuning["sizes"]:
        cells = [
            f"**{value(row['settings'])}**"
            if value(row["settings"]) != value(tuning["defaults"])
            else str(value(row["settings"]))
            for value in columns.values()
        ]
        gain = row["tuned"]["median"] / row["default"]["median"]
        rows.append([size_name((row["width"], row["height"])), *cells, gain_text(gain)])

    return table(["Grid", *columns, "Speed"], rows)


def profile_text(device):
    lines = ["# Generated by scripts/report.py", f"cpu {device.optimizations['system']['cpu']}"]

    if "gpu" in device.optimizations:
        lines.append(f"gpu {device.optimizations['gpu']}")

    for tuning in tuning_of(device):
        kind = f"{tuning['engine'].lower()}-settings"
        keys = PROFILE_KEYS[tuning["engine"]]
        lines += ["", f"# {kind} gridSize {' '.join(keys)}"]
        lines += [
            " ".join(map(str, (kind, row["width"], *(row["settings"][key] for key in keys))))
            for row in tuning["sizes"]
        ]

    return "\n".join(lines) + "\n"


def device_page(device):
    system = device.system
    gpu = gpu_name(device)
    parts = [
        f"# {device.name}",
        "\n".join(
            [
                f"- CPU: {system['cpu']}",
                f"- Cores: {cores_text(system)}",
                *([f"- GPU: {gpu}"] if gpu else []),
                f"- System: {system['os']}",
            ]
        ),
    ]

    if device.benchmark:
        results = speeds_by_engine(device.benchmark)
        sizes = sorted({size for speeds in results.values() for size in speeds})
        rows = [
            [size_name(size), *(speed_text(speeds.get(size)) for speeds in results.values())]
            for size in sizes
        ]

        parts += [
            "## Speed by grid size",
            f"Median generations per second of {device.benchmark['settings']['runs']} runs. "
            f"Every run was within {spread(device.benchmark):.0%} of its median.",
            table(["Grid", *results], rows),
            "![Cells per second by grid size](speeds.svg)",
        ]

    if device.optimizations:
        parts += [
            "## Impact of each optimization",
            "Each row adds one CPU optimization to the rows above it.",
            "![Speed after each optimization](steps.svg)",
            "The next charts change one setting at a time. "
            "100% is the speed of the program, and the setting it uses is in bold.",
            "![Speed with each setting](settings.svg)",
            f"Each value is the fastest of {device.optimizations['settings']['runs']} runs.",
        ]

    if tuning_of(device):
        parts += [
            "## Settings tuned for this device",
            "The fastest settings for each grid size, saved in [profile.txt](profile.txt) for "
            "the `--profile` option. The ones that differ from the defaults are in bold, and the "
            "speed is compared with the defaults.",
        ]

        for tuning in tuning_of(device):
            parts += [f"### {tuning['engine']}", tuning_table(tuning)]

    return "\n\n".join(parts) + "\n"


def write_device(device):
    if device.benchmark:
        draw_speeds(speeds_by_engine(device.benchmark), device.folder / "speeds.svg")

    if device.optimizations:
        draw_steps(device.optimizations, device.folder / "steps.svg")
        draw_settings(device.optimizations, device.folder / "settings.svg")

    if tuning_of(device):
        (device.folder / "profile.txt").write_text(profile_text(device), newline="\n")

    (device.folder / "README.md").write_text(device_page(device), newline="\n")


def write_site_data(devices):
    data = [
        {
            "id": device.folder.name,
            "name": device.name,
            "system": device.system,
            "benchmark": device.benchmark
            and {key: device.benchmark[key] for key in ("settings", "results")},
            "optimizations": device.optimizations
            and {
                "settings": device.optimizations["settings"],
                "studies": device.optimizations["studies"],
                "tuning": tuning_of(device),
            },
        }
        for device in devices
    ]

    text = "window.DEVICES = " + json.dumps(data, indent=2) + ";\n"
    (ROOT / "docs" / "benchmarks.js").write_text(text, newline="\n")


def update_readme(content):
    path = ROOT / "README.md"
    start, end = "<!-- results -->", "<!-- end results -->"
    text, count = re.subn(
        f"{start}.*?{end}", lambda _: f"{start}\n{content}\n{end}", path.read_text(), flags=re.S
    )

    if count != 1:
        sys.exit("README.md has no results section")

    path.write_text(text, newline="\n")


def write_report():
    devices = load_devices()

    for device in devices:
        write_device(device)

    write_site_data(devices)
    update_readme(comparison(devices))


def main():
    parser = argparse.ArgumentParser(
        description="Rebuild the charts, the tables and the page data from the saved results."
    )
    parser.add_argument(
        "files", nargs="*", type=Path, help="results measured on another device, to add first"
    )

    for path in parser.parse_args().files:
        try:
            print(f"Saved {store(json.loads(path.read_text())).relative_to(ROOT)}")
        except ValueError as error:
            sys.exit(f"{path}: {error}")

    write_report()


if __name__ == "__main__":
    main()
