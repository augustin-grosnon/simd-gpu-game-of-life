import math

import matplotlib

matplotlib.use("svg")

import matplotlib.pyplot as plt

from studies import fastest_runs, relative_speeds, size_name, sizes_of, step_gains

ENGINE_COLORS = {
    "CPU AVX-512": "#257de0",
    "GPU": "#f47230",
    "CPU AVX2": "#00b894",
    "CPU 64-bit": "#f2a600",
    "CPU 64-bit, 1 thread": "#ee7fac",
}

SIZE_COLORS = ("#257de0", "#f47230")

INK = "#191919"
MUTED = "#666666"
LINE = "#c2c2c2"

PANELS_PER_ROW = 4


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

    plt.rcParams.update({"font.size": 10, "svg.hashsalt": "game-of-life"})

    figure, panels = plt.subplots(1, len(sizes), figsize=(10, 4.2), sharey=True, squeeze=False)

    for position, (size, axes) in enumerate(zip(sizes, panels[0])):
        speeds = fastest_runs(study, position)
        cells = [speed * size[0] * size[1] / 1e9 for speed in speeds]

        axes.plot(cells, names, color=SIZE_COLORS[0], linewidth=2, marker="o", markersize=8,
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

    plt.rcParams.update({"font.size": 10, "svg.hashsalt": "game-of-life"})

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
                color=SIZE_COLORS[position],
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


def draw_speeds(results, path):
    plt.rcParams.update({"font.size": 11, "svg.hashsalt": "game-of-life"})

    sizes = sorted({size for speeds in results.values() for size in speeds})

    figure, axes = plt.subplots(figsize=(9, 4.8))

    for engine, speeds in results.items():
        axes.plot(
            [sizes.index(size) for size in speeds],
            [speed * width * height / 1e9 for (width, height), speed in speeds.items()],
            color=ENGINE_COLORS[engine],
            label=engine,
            linewidth=2,
            marker="o",
            markersize=8,
            markeredgecolor="white",
            markeredgewidth=2,
        )

    axes.set_xticks(range(len(sizes)), [size_name(size).replace("x", "\nx") for size in sizes])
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

    save_chart(figure, path)
