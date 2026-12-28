import json
import re
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

RESULTS = ROOT / "benchmarks" / "results"

KINDS = ("benchmark", "optimizations")


@dataclass
class Device:
    folder: Path
    name: str
    system: dict
    benchmark: dict | None
    optimizations: dict | None


def clean_name(name):
    return re.sub(r"\((R|TM)\)", "", name)


def short_cpu(name):
    name = re.sub(r"@.*|\bw/.*|\bwith\b.*", "", clean_name(name))
    name = re.sub(r"\d+\w\w Gen|\d+-Cores?|\b(Intel|AMD|CPU|Processor)\b", "", name)

    return " ".join(name.split()) or "Unknown CPU"


def kind_of(data):
    if "system" in data:
        if "results" in data:
            return "benchmark"

        if "studies" in data:
            return "optimizations"

    raise ValueError("not a result of the benchmark programs")


def read_folder(folder):
    return {
        kind: json.loads(path.read_text())
        for kind in KINDS
        if (path := folder / f"{kind}.json").exists()
    }


def read_folders():
    folders = {path: read_folder(path) for path in sorted(RESULTS.glob("*/"))}

    return {path: files for path, files in folders.items() if files}


def load_devices():
    folders = read_folders()
    names = {}
    systems = {}

    for path, files in folders.items():
        systems[path] = {
            key: value for data in files.values() for key, value in data["system"].items()
        }
        names[path] = short_cpu(systems[path]["cpu"])

    totals = Counter(names.values())
    names = {
        path: f"{name} ({systems[path]['os']})" if totals[name] > 1 else name
        for path, name in names.items()
    }
    totals = Counter(names.values())
    seen = Counter()
    devices = []

    for path, files in folders.items():
        name = names[path]

        if totals[name] > 1:
            seen[name] += 1
            name = f"{name.removesuffix(')')}, {seen[name]})"

        devices.append(
            Device(path, name, systems[path], files.get("benchmark"), files.get("optimizations"))
        )

    return devices


def hardware(system):
    return system["cpu"], system["os"], sorted(system["gpus"])


def find_folder(system):
    for path, files in read_folders().items():
        if any(hardware(data["system"]) == hardware(system) for data in files.values()):
            return path

    slug = re.sub(r"[^a-z0-9]+", "-", short_cpu(system["cpu"]).lower()).strip("-")
    path = RESULTS / slug
    number = 2

    while path.exists():
        path = RESULTS / f"{slug}-{number}"
        number += 1

    return path


def store(data):
    kind = kind_of(data)
    path = find_folder(data["system"]) / f"{kind}.json"

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, indent=2) + "\n", newline="\n")

    return path
