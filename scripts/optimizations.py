#!/usr/bin/env python3

import argparse
import json
import math
import statistics
import sys

from benchmark import ROOT, measure, save
from report import clean_name, plt, size_name, update_readme, write_site_data

FOLDER = ROOT / "benchmarks" / "results" / "optimizations"

COLORS = ("#257de0", "#f47230")

INK = "#191919"
MUTED = "#666666"
LINE = "#c2c2c2"

PANELS_PER_ROW = 4


def sizes_of(data):
    return [(row["width"], row["height"]) for row in data["studies"][0]["variants"][0]["speeds"]]


def fastest_runs(study, position):
    return [variant["speeds"][position]["maximum"] for variant in study["variants"]]


def relative_speeds(study, position):
    speeds = fastest_runs(study, position)
    used = next(i for i, variant in enumerate(study["variants"]) if variant["isUsed"])

    return [speed / speeds[used] for speed in speeds]


def slowdown(data):
    return statistics.median(
        1 - row["median"] / row["maximum"]
        for study in data["studies"]
        for variant in study["variants"]
        for row in variant["speeds"]
    )


def gain_text(gain):
    return f"{gain:.2f}x" if gain < 2 else f"{gain:.1f}x"


def step_gains(speeds):
    return ["", *(gain_text(after / before) for before, after in zip(speeds, speeds[1:]))]


def print_studies(data):
    sizes = sizes_of(data)
    header = "".join(f"{size_name(size):>24}" for size in sizes)

    for study in data["studies"]:
        print(f"\n{study['engine']} - {study['name']}")
        print(" " * 34 + header)

        columns = []

        for position in range(len(sizes)):
            speeds = fastest_runs(study, position)

            if study["isCumulative"]:
                notes = step_gains(speeds)
            else:
                notes = [f"{speed:.0%}" for speed in relative_speeds(study, position)]

            columns.append([f"{speed:,.4g}" if speed < 100 else f"{speed:,.0f}" for speed in speeds])
            columns.append(notes)

        for row, variant in enumerate(study["variants"]):
            mark = "*" if variant["isUsed"] and not study["isCumulative"] else " "
            cells = "".join(
                f"{column[row]:>{17 if i % 2 == 0 else 7}}" for i, column in enumerate(columns)
            )
            print(f"{mark} {variant['name']:<32}{cells}")

    print("\nGenerations per second. Steps show the gain over the previous step.")
    print("Other studies show the speed relative to the setting the program uses, marked with *.")


def clean_axes(axes):
    axes.set_axisbelow(True)
    axes.tick_params(which="both", length=0, colors=MUTED)
    axes.spines[["top", "right", "left"]].set_visible(False)
    axes.spines["bottom"].set_color(LINE)


def save_chart(figure, path):
    figure.savefig(path, bbox_inches="tight", facecolor="white", metadata={"Date": None})
    plt.close(figure)


def draw_steps(data, path):
    study = next(study for study in data["studies"] if study["isCumulative"])
    names = [variant["name"] for variant in study["variants"]]
    sizes = sizes_of(data)

    figure, panels = plt.subplots(1, len(sizes), figsize=(10, 4.2), sharey=True, squeeze=False)

    for position, (size, axes) in enumerate(zip(sizes, panels[0])):
        speeds = fastest_runs(study, position)
        cells = [speed * size[0] * size[1] / 1e9 for speed in speeds]

        axes.plot(cells, names, color=COLORS[0], linewidth=2, marker="o", markersize=8,
                  markeredgecolor="white", markeredgewidth=2)

        for row, (value, gain) in enumerate(zip(cells, step_gains(speeds))):
            axes.annotate(gain, (value, row), xytext=(8, 3), textcoords="offset points",
                          va="bottom", color=INK, fontsize=10)

        axes.set_xscale("log")
        axes.set_xlim(min(cells) / 2, max(cells) * 5)
        axes.xaxis.set_major_formatter(lambda value, _: f"{value:g}")
        axes.set_title(size_name(size), loc="left", color=INK, fontsize=11)
        axes.set_xlabel("Billion cells per second", color=MUTED)
        axes.grid(axis="x", color="#e7e7e7", linewidth=1)
        clean_axes(axes)

    panels[0][0].invert_yaxis()
    panels[0][0].tick_params(axis="y", colors=INK)
    figure.tight_layout()
    save_chart(figure, path)


def draw_settings(data, path):
    studies = [study for study in data["studies"] if not study["isCumulative"]]
    sizes = sizes_of(data)
    rows = math.ceil(len(studies) / PANELS_PER_ROW)

    figure, panels = plt.subplots(
        rows, PANELS_PER_ROW, figsize=(12, 2.5 * rows), sharey=True, squeeze=False
    )

    width = 0.8 / len(sizes)

    for axes in panels.flat[len(studies):]:
        axes.set_visible(False)

    for study, axes in zip(studies, panels.flat):
        for position, size in enumerate(sizes):
            axes.bar(
                [x + (position - (len(sizes) - 1) / 2) * width for x in range(len(study["variants"]))],
                [100 * speed for speed in relative_speeds(study, position)],
                width,
                color=COLORS[position],
                edgecolor="white",
                linewidth=1,
                label=size_name(size),
            )

        axes.set_xticks(range(len(study["variants"])), [v["name"] for v in study["variants"]])
        axes.set_title(f"{study['engine']} - {study['name']}", loc="left", color=INK, fontsize=10.5)
        axes.axhline(100, color=LINE, linewidth=1, zorder=0)
        axes.yaxis.set_major_formatter(lambda value, _: f"{value:g}%")
        clean_axes(axes)

        for label, variant in zip(axes.get_xticklabels(), study["variants"]):
            if variant["isUsed"]:
                label.set(color=INK, fontweight="bold")

    figure.tight_layout()
    figure.legend(*panels[0][0].get_legend_handles_labels(), loc="lower left",
                  bbox_to_anchor=(0.03, 1.0), ncols=len(sizes), frameon=False)
    save_chart(figure, path)


def report(data, machine):
    print_studies(data)

    plt.rcParams.update({"font.size": 10, "svg.hashsalt": "game-of-life"})
    draw_steps(data, FOLDER / f"{machine}-steps.svg")
    draw_settings(data, FOLDER / f"{machine}-settings.svg")

    hardware = data["system"]["cpu"]

    if "gpu" in data:
        hardware += " and " + clean_name(data["gpu"])

    print(f"\n{hardware}")

    if slowdown(data) > 0.1:
        print("Unstable results: close other programs and run it again", file=sys.stderr)

    write_site_data(FOLDER.parent)

    link = f"benchmarks/results/optimizations/{machine}"

    update_readme(
        f"{machine} optimizations",
        "Each row adds one CPU optimization to the rows above it.\n\n"
        f"![Speed after each optimization]({link}-steps.svg)\n\n"
        "The next charts change one setting at a time. "
        "100% is the speed of the program, and the setting it uses is in bold.\n\n"
        f"![Speed with each setting]({link}-settings.svg)\n\n"
        f"Each value is the fastest of {data['settings']['runs']} short runs, "
        "because other programs only slow a run down.",
    )


def main():
    parser = argparse.ArgumentParser(description="Measure the impact of each optimization.")
    parser.add_argument("machine", help="a machine listed in README.md, such as laptop")
    parser.add_argument(
        "--report", action="store_true", help="redraw the saved results without measuring"
    )
    arguments = parser.parse_args()

    path = FOLDER / f"{arguments.machine}.json"

    if not arguments.report:
        save(measure("benchmark-optimizations"), path)

    report(json.loads(path.read_text()), arguments.machine)


if __name__ == "__main__":
    main()
