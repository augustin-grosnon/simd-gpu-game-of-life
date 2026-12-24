import statistics

from devices import clean_name


def size_name(size):
    return f"{size[0]}x{size[1]}"


def sizes_of(data):
    return [(row["width"], row["height"]) for row in data["studies"][0]["variants"][0]["speeds"]]


def fastest_runs(study, position):
    return [variant["speeds"][position]["maximum"] for variant in study["variants"]]


def relative_speeds(study, position):
    speeds = fastest_runs(study, position)
    used = next(i for i, variant in enumerate(study["variants"]) if variant["isUsed"])

    return [speed / speeds[used] for speed in speeds]


def spread(benchmark):
    return max(
        abs(row[limit] / row["median"] - 1)
        for row in benchmark["results"]
        for limit in ("minimum", "maximum")
    )


def slowdown(optimizations):
    return statistics.median(
        1 - row["median"] / row["maximum"]
        for study in optimizations["studies"]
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

    print(clean_name(" and ".join([data["system"]["cpu"], *filter(None, [data.get("gpu")])])))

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
