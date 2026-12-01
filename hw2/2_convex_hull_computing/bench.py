"""Run the convex-hull benchmarks and regenerate the report figures."""

import argparse
import os
import random
import re
import subprocess
import tempfile
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

from gen_data import generate_points


HERE = Path(__file__).resolve().parent
EXE = HERE.parents[1] / "build" / "convex_hull_computing.elf"
PLOTS = HERE / "plots"
THREAD_COUNTS = (1, 2, 4, 6, 8)
SIZES = (10_000, 100_000, 1_000_000)
TIME_LINE = re.compile(r"^Convex hull time: (\d+\.\d+) s$", re.MULTILINE)


def make_input(path, shape, count):
    random.seed(42)
    if shape == "square":
        generate_points(count, -1000, 1000, path)
        return

    # Each point on the integer parabola is a hull vertex.
    xs = list(range(count))
    random.shuffle(xs)
    with path.open("w") as output:
        output.write(f"{count}\n")
        for x in xs:
            output.write(f"{x} {x*x}\n")


def run_hull(path, threads):
    env = dict(os.environ, OMP_DYNAMIC="FALSE", OMP_PLACES="threads", OMP_PROC_BIND="spread")
    with path.open("rb") as points:
        run = subprocess.run(
            [EXE, str(threads)], stdin=points, capture_output=True, env=env, check=True
        )
    match = TIME_LINE.search(run.stderr.decode())
    if match is None:
        raise RuntimeError(f"Missing timing line: {run.stderr!r}")
    return float(match[1]), run.stdout


def benchmark(path, repeats):
    timings = {p: [] for p in THREAD_COUNTS}
    reference = None
    # Rotate the order of thread counts between rounds.
    for i in range(repeats):
        offset = i % len(THREAD_COUNTS)
        for p in THREAD_COUNTS[offset:] + THREAD_COUNTS[:offset]:
            seconds, hull = run_hull(path, p)
            if reference is None:
                reference = hull
            if hull != reference:
                raise RuntimeError(f"Hull differs at p={p} for {path.name}")
            timings[p].append(seconds)
    vertices = int(reference.split(b"\n", 1)[0])
    return {p: min(samples) for p, samples in timings.items()}, vertices


def plot_scaling(results):
    fig, axes = plt.subplots(1, 3, figsize=(13, 4.2), layout="constrained")
    for ((shape, count), times), marker in zip(results.items(), ("o", "s", "^", "D")):
        label = f"{'Квадрат' if shape == 'square' else 'Парабола'}, N = {count:,}".replace(",", " ")
        speedup = [times[1] / times[p] for p in THREAD_COUNTS]
        efficiency = [s / p for s, p in zip(speedup, THREAD_COUNTS)]
        for ax, values in zip(axes, (list(times.values()), speedup, efficiency)):
            ax.plot(THREAD_COUNTS, values, marker=marker, label=label)

    for ax, ylabel in zip(axes, ("Время, с", "Ускорение", "Эффективность")):
        ax.set(xlabel="Потоки", ylabel=ylabel, xticks=THREAD_COUNTS)
        ax.grid(alpha=0.25)
    axes[0].set_yscale("log")
    axes[1].axhline(1, color="gray", linestyle=":", linewidth=1)
    axes[2].legend(fontsize=8)
    fig.savefig(PLOTS / "scaling.png", dpi=160)
    plt.close(fig)


def plot_size(results):
    fig, ax = plt.subplots(figsize=(6.5, 4.2), layout="constrained")
    for p, marker in zip((1, 4, 8), ("o", "s", "^")):
        values = [results["square", count][p] for count in SIZES]
        ax.loglog(SIZES, values, marker=marker, label=f"p = {p}")
    ax.set(xlabel="Число точек N", ylabel="Время, с")
    ax.grid(alpha=0.25)
    ax.legend()
    fig.savefig(PLOTS / "time-vs-size.png", dpi=160)
    plt.close(fig)


def plot_example(path):
    _, result = run_hull(path, 4)
    points = [tuple(map(float, line.split())) for line in path.read_text().splitlines()[1:]]
    hull = [tuple(map(float, line.split())) for line in result.splitlines()[1:]]
    hull.append(hull[0])
    fig, ax = plt.subplots(figsize=(5.3, 5.0), layout="constrained")
    ax.scatter(*zip(*points), s=9, alpha=0.6, label="Исходные точки")
    ax.plot(*zip(*hull), marker="o", color="tab:orange", label="Выпуклая оболочка")
    ax.set(xlabel="x", ylabel="y", aspect="equal")
    ax.legend()
    fig.savefig(PLOTS / "hull-example.png", dpi=160)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repeats", type=int, default=5)
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be at least 1")

    PLOTS.mkdir(exist_ok=True)
    results = {}
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "points.txt"
        datasets = [("square", n) for n in SIZES] + [("parabola", SIZES[-1])]
        for shape, count in datasets:
            make_input(path, shape, count)
            times, vertices = benchmark(path, args.repeats)
            results[shape, count] = times
            print(f"{shape} N={count} hull={vertices}:", flush=True)
            for p, seconds in times.items():
                speedup = times[1] / seconds
                print(f"| {p} | {seconds:.6f} | {speedup:.2f} | {speedup / p:.2f} |", flush=True)

        make_input(path, "square", 150)
        plot_example(path)
    plot_scaling(results)
    plot_size(results)


if __name__ == "__main__":
    main()
