import subprocess
import csv
import os
import json
import argparse
import statistics
from pathlib import Path

try:
    import matplotlib.pyplot as plt
except Exception:
    plt = None

ROOT = Path(__file__).resolve().parents[2]
BENCH_BIN = ROOT / 'build' / 'sim-bench'
BENCH_SRC = 'tools/bench/simBench.cpp'
CONFIG = Path(__file__).resolve().parents[0] / 'config.json'


def run(cmd, **kwargs):
    return subprocess.run(cmd, check=True, **kwargs)


def build_bench(defines: str):
    root = ROOT
    extra = []
    if isinstance(defines, list):
        extra = defines
    elif isinstance(defines, str) and defines:
        extra = defines.split()
    norm = []
    for tok in extra:
        if tok.startswith('-D') or tok.startswith('-'):
            norm.append(tok)
        else:
            norm.append(f'-D{tok}')
    extra = norm
    env = os.environ.copy()
    if len(extra) != 0:
        print('Using EXTRA_DEFINES:', ' '.join(extra))
    run(['make', 'fclean'], cwd=root, env=env, stdout=subprocess.DEVNULL)
    run(['make', 'build_bench', f'EXTRA_DEFINES={" ".join(extra)}'], cwd=root, env=env, stdout=subprocess.DEVNULL)


def parse_bench_output(out: str):
    median = None
    mean = None
    for tok in out.split():
        if tok.startswith('median_sps='):
            median = int(tok.split('=', 1)[1])
        if tok.startswith('mean_sps='):
            mean = int(tok.split('=', 1)[1])
    return median, mean


def run_bench(iterations: int, species: int):
    p = subprocess.run([str(BENCH_BIN), str(iterations), str(species)], capture_output=True, text=True)
    if p.returncode != 0:
        print('bench failed:')
        print(p.stdout)
        print(p.stderr)
        raise SystemExit(1)
    return parse_bench_output(p.stdout + ' ' + p.stderr)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--iter', type=int, default=10000)
    ap.add_argument('--repeats', type=int, default=5)
    ap.add_argument('--species', type=int, default=10)
    ap.add_argument('--out', type=str, default='tools/bench/results.csv')
    ap.add_argument('--plot', type=str, default='tools/bench/results.png')
    args = ap.parse_args()

    if not CONFIG.exists():
        print('Missing config.json at', CONFIG)
        raise SystemExit(1)
    cfg = json.loads(CONFIG.read_text())
    tests = cfg.get('tests', [])

    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)

    fieldnames = ['test', 'defines', 'run', 'median_sps', 'mean_sps']
    with open(out_path, 'w', newline='') as csvf:
        writer = csv.DictWriter(csvf, fieldnames=fieldnames)
        writer.writeheader()

        all_stats = {}
        for t in tests:
            name = t.get('name')
            defines = t.get('defines', '')
            if len(defines) != 0:
                print('Building bench for', name, 'with', defines)
            else:
                print('Building bench for', name, 'with no extra defines')
            build_bench(defines)
            if not BENCH_BIN.exists():
                print('Error: bench binary not found at', BENCH_BIN)
                raise SystemExit(1)
            medians = []
            means = []
            for r in range(1, args.repeats + 1):
                print(f'Run {r}/{args.repeats} for {name}')
                med, mea = run_bench(args.iter, args.species)
                if med is None or mea is None:
                    print('Failed to parse bench output; aborting')
                    raise SystemExit(1)
                medians.append(med)
                means.append(mea)
                writer.writerow({'test': name, 'defines': defines, 'run': r, 'median_sps': med, 'mean_sps': mea})
                csvf.flush()
            all_stats[name] = {
                'median_of_medians': statistics.median(medians),
                'mean_of_means': statistics.mean(means),
                'medians': medians,
                'means': means,
            }

    print('Wrote CSV to', out_path)

    try:
        import matplotlib.pyplot as plt
        names = list(all_stats.keys())
        medvals = [all_stats[n]['median_of_medians'] for n in names]
        plt.figure(figsize=(9, 5))
        plt.bar(names, medvals, color='C0')
        plt.ylabel('median SPS')
        plt.xticks(rotation=20)
        plt.tight_layout()
        plot_path = Path(args.plot)
        plot_path.parent.mkdir(parents=True, exist_ok=True)
        plt.savefig(plot_path)
        print('Wrote plot to', plot_path)
    except Exception as e:
        print('matplotlib not available or plotting failed:', e)
        print('CSV is available at', out_path)


if __name__ == '__main__':
    main()
