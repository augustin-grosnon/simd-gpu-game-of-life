#!/usr/bin/env python3

import json
import re
import sys
from pathlib import Path

import matplotlib

matplotlib.use("svg")

import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]

COLORS = {
    "CPU AVX-512": "#257de0",
    "GPU": "#f47230",
    "CPU AVX2": "#00b894",
    "CPU 64-bit": "#f2a600",
    "CPU 64-bit, 1 thread": "#ee7fac",
}


def read_results(path):
    data = json.loads(path.read_text())
    results = {}
    spreads = []

    for row in data["results"]:
        size = (row["width"], row["height"])
        results.setdefault(row["engine"], {})[size] = row["median"]

        for limit in ("minimum", "maximum"):
            spreads.append(abs(row[limit] / row["median"] - 1))

    gpus = [engine for engine in results if engine.startswith("GPU ")]
    fastest = max(gpus, key=lambda engine: list(results[engine].values())[-1], default=None)

    if fastest:
        results["GPU"] = results[fastest]

    ordered = {engine: results[engine] for engine in COLORS if engine in results}

    return ordered, fastest, max(spreads), data["system"]


def clean_name(name):
    return name.replace("(R)", "").replace("(TM)", "")


def size_name(size):
    return f"{size[0]}x{size[1]}"


def draw_chart(results, path):
    plt.rcParams.update({"font.size": 11, "svg.hashsalt": "game-of-life"})

    figure, axes = plt.subplots(figsize=(9, 4.8))

    for engine, speeds in results.items():
        axes.plot(
            [size_name(size).replace("x", "\nx") for size in speeds],
            [speed * width * height / 1e9 for (width, height), speed in speeds.items()],
            color=COLORS[engine],
            label=engine,
            linewidth=2,
            marker="o",
            markersize=8,
            markeredgecolor="white",
            markeredgewidth=2,
        )

    axes.set_yscale("log")
    axes.yaxis.set_major_locator(matplotlib.ticker.LogLocator(subs=(1, 2, 5)))
    axes.yaxis.set_major_formatter(matplotlib.ticker.FuncFormatter(lambda value, _: f"{value:g}"))
    axes.yaxis.set_minor_formatter(matplotlib.ticker.NullFormatter())
    axes.set_title("Billion cells per second", loc="left", color="#191919", pad=34)
    axes.legend(
        loc="lower left",
        bbox_to_anchor=(-0.01, 1.0),
        ncols=len(results),
        frameon=False,
        fontsize=10,
        columnspacing=1.2,
        handlelength=2.2,
    )
    axes.grid(axis="y", color="#e7e7e7", linewidth=1)
    axes.set_axisbelow(True)
    axes.tick_params(which="both", length=0, colors="#666666")
    axes.spines[["top", "right", "left"]].set_visible(False)
    axes.spines["bottom"].set_color("#c2c2c2")

    figure.savefig(path, bbox_inches="tight", facecolor="white", metadata={"Date": None})


def write_site_data(folder):
    machines = {
        path.stem: json.loads(path.read_text()) for path in sorted(folder.glob("*.json"))
    }

    for machine, data in machines.items():
        path = folder / "optimizations" / f"{machine}.json"

        if path.exists():
            data["optimizations"] = json.loads(path.read_text())

    text = "window.BENCHMARKS = " + json.dumps(machines, indent=2) + ";\n"
    (ROOT / "docs" / "benchmarks.js").write_text(text, newline="\n")


def format_table(results):
    sizes = list(next(iter(results.values())))
    lines = [
        "| Grid | " + " | ".join(results) + " |",
        "| --- |" + " ---: |" * len(results),
    ]

    for size in sizes:
        speeds = (f"{speeds[size]:,.0f}" for speeds in results.values())
        lines.append(f"| {size_name(size)} | " + " | ".join(speeds) + " |")

    return "\n".join(lines)


def update_readme(machine, content):
    path = ROOT / "README.md"
    start, end = f"<!-- {machine} -->", f"<!-- end {machine} -->"
    text, count = re.subn(
        f"{start}.*?{end}", lambda _: f"{start}\n{content}\n{end}", path.read_text(), flags=re.S
    )

    if count != 1:
        sys.exit(f"README.md has no section for '{machine}'")

    path.write_text(text, newline="\n")


def main():
    if len(sys.argv) != 2:
        sys.exit("Usage: report.py <machine>")

    machine = sys.argv[1]
    folder = ROOT / "benchmarks" / "results"
    results, gpu, spread, system = read_results(folder / f"{machine}.json")

    if spread > 0.1:
        print(
            f"Unstable results: a run was {spread:.0%} away from its median, run it again",
            file=sys.stderr,
        )

    draw_chart(results, folder / f"{machine}.svg")

    hardware = system["cpu"]

    if gpu:
        hardware += " and " + clean_name(gpu.removeprefix("GPU "))

    write_site_data(folder)

    update_readme(
        machine,
        f"{hardware}, median generations per second. "
        f"Every run was within {spread:.0%} of its median.\n\n"
        f"{format_table(results)}\n\n"
        f"![Cells per second by grid size](benchmarks/results/{machine}.svg)",
    )


if __name__ == "__main__":
    main()
