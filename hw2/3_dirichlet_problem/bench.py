"""Run the Dirichlet benchmarks and regenerate the report figures."""

import argparse
import csv
import math
import os
import random
import subprocess
import tempfile
from dataclasses import asdict, dataclass, replace
from pathlib import Path
from statistics import median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

from visualize import plot_grid, read_grid


HERE = Path(__file__).resolve().parent
BUILD = HERE.parents[1] / "build"
THREADS = (1, 2, 4, 8)
GRID_SIZES = (64, 128, 256, 512, 1024)
BLOCK_SIZES = (1, 4, 8, 16, 32, 64, 128, 256, 512)
ACCURACY_SIZES = (9, 17, 33, 65)
TOLERANCES = (1e-4, 1e-6, 1e-8)
TEMPERATURE = -67.0
FIXED_SWEEPS = 96
CONVERGENCE_LIMIT = 100_000
ALGORITHM_LABELS = {
    "sequential": "Последовательный",
    "wavefront": "По узлам",
    "blocked": "По блокам",
}


@dataclass(frozen=True)
class Case:
    algorithm: str
    n: int
    threads: int = 1
    block_size: int | None = None
    eps: float = 0.0
    limit: int = FIXED_SWEEPS


@dataclass(frozen=True)
class Sample:
    seconds: float
    iterations: int
    analytical_error: float
    residual: float


def sequential_case(case):
    return replace(case, algorithm="sequential", threads=1, block_size=None)


def experiments():
    size_cases = []
    for n in GRID_SIZES:
        size_cases.extend((Case("sequential", n), Case("wavefront", n, 4), Case("blocked", n, 4, 32)))

    stop_cases = []
    for eps in TOLERANCES:
        case = Case("sequential", 65, eps=eps, limit=CONVERGENCE_LIMIT)
        stop_cases.extend((case, replace(case, algorithm="wavefront", threads=4),
                           replace(case, algorithm="blocked", threads=4, block_size=8)))

    n = GRID_SIZES[-1]
    return {
        "scaling": [Case("sequential", n)] + [
            case for p in THREADS for case in (Case("wavefront", n, p), Case("blocked", n, p, 32))
        ],
        "grid-size": size_cases,
        "block-size": [Case("sequential", n)] + [Case("blocked", n, 4, b) for b in BLOCK_SIZES],
        "accuracy": [Case("sequential", n, eps=1e-10, limit=CONVERGENCE_LIMIT) for n in ACCURACY_SIZES],
        "convergence": stop_cases,
    }


def run_case(binary, case, env, output="-"):
    command = [binary, str(case.threads), str(case.n), str(TEMPERATURE),
               str(case.block_size or 1), case.algorithm, str(case.eps), str(case.limit), str(output)]
    run = subprocess.run(command, capture_output=True, text=True, env=env)
    if run.returncode:
        raise RuntimeError(f"{case} завершился с кодом {run.returncode}\n{run.stderr.strip()}")

    fields = dict(token.split("=", 1) for token in run.stdout.split())
    actual_threads = int(fields.pop("threads"))
    sample = Sample(float(fields["seconds"]), int(fields["iterations"]),
                    float(fields["analytical_error"]), float(fields["residual"]))
    if actual_threads != case.threads:
        raise RuntimeError(f"{case} выполнился с {actual_threads} потоками")
    if not (sample.seconds > 0 and all(math.isfinite(value) for value in
                                       (sample.seconds, sample.analytical_error, sample.residual))):
        raise RuntimeError(f"Некорректные показатели для {case}: {sample}")
    correct_count = sample.iterations == case.limit if case.eps == 0 else 0 < sample.iterations < case.limit
    if not correct_count:
        raise RuntimeError(f"Неожиданное число итераций для {case}: {sample.iterations}")
    return sample


def measure(binary, groups, env, repeats):
    cases = list(dict.fromkeys(case for group in groups.values() for case in group))
    samples = {case: [] for case in cases}
    rng = random.Random(42)
    for i in range(repeats):
        rng.shuffle(cases)
        for case in cases:
            samples[case].append(run_case(binary, case, env))
        print(f"Повтор {i + 1}/{repeats}, конфигураций {len(cases)}", flush=True)

    for case, runs in samples.items():
        reference = samples[sequential_case(case)][0]
        for sample in runs:
            if (sample.iterations != reference.iterations or
                    not math.isclose(sample.analytical_error, reference.analytical_error, abs_tol=1e-10) or
                    not math.isclose(sample.residual, reference.residual, abs_tol=1e-10)):
                raise RuntimeError(f"Расхождение с последовательным решателем для {case}: {sample}")
    return samples


def write_csv(path, rows):
    with path.open("w", encoding="utf-8", newline="") as file:
        writer = csv.DictWriter(file, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def write_results(directory, groups, samples):
    medians = {case: median(sample.seconds for sample in runs) for case, runs in samples.items()}
    raw_rows = []
    summary_rows = []
    for name, cases in groups.items():
        for case in cases:
            parameters = {"experiment": name, **asdict(case), "c": TEMPERATURE, "h": 1 / (case.n - 1)}
            runs = samples[case]
            raw_rows.extend({**parameters, "repeat": i, **asdict(sample)} for i, sample in enumerate(runs, 1))
            seconds = medians[case]
            speedup = medians[sequential_case(case)] / seconds
            summary_rows.append({**parameters, **asdict(replace(runs[0], seconds=seconds)),
                                 "speedup": speedup, "efficiency": speedup / case.threads,
                                 "repeats": len(runs)})

    directory.mkdir(parents=True, exist_ok=True)
    write_csv(directory / "samples.csv", raw_rows)
    write_csv(directory / "benchmark.csv", summary_rows)
    return summary_rows


def save_plot(fig, path):
    fig.savefig(path, dpi=160)
    plt.close(fig)


def plot_scaling(rows, directory):
    fig, axes = plt.subplots(1, 3, figsize=(12, 3.8), layout="constrained")
    for name in ("wavefront", "blocked"):
        values = [row for row in rows if row["algorithm"] == name]
        for ax, key in zip(axes, ("seconds", "speedup", "efficiency")):
            ax.plot(THREADS, [row[key] for row in values], marker="o", label=ALGORITHM_LABELS[name])

    axes[0].axhline(rows[0]["seconds"], color="gray", linestyle="--", label="Последовательный")
    axes[0].set_yscale("log")
    axes[1].axhline(1, color="gray", linestyle="--")
    for ax, ylabel in zip(axes, ("Время, с", "Ускорение", "Эффективность")):
        ax.set(xlabel="Потоки", ylabel=ylabel, xticks=THREADS)
        ax.grid(alpha=0.25)
    axes[0].legend(fontsize=8)
    save_plot(fig, directory / "scaling.png")


def plot_grid_size(rows, directory):
    fig, ax = plt.subplots(figsize=(6.5, 4.1), layout="constrained")
    for name, label in ALGORITHM_LABELS.items():
        values = [row for row in rows if row["algorithm"] == name]
        ax.loglog([row["n"] for row in values], [row["seconds"] for row in values], marker="o", label=label)
    ax.set(xlabel="Размер стороны сетки N", ylabel="Время, с")
    ax.set_xticks(GRID_SIZES, labels=GRID_SIZES)
    ax.grid(alpha=0.25)
    ax.legend()
    save_plot(fig, directory / "grid-size.png")


def plot_block_size(rows, directory):
    fig, axes = plt.subplots(1, 2, figsize=(8.5, 3.8), layout="constrained")
    values = [row for row in rows if row["algorithm"] == "blocked"]
    for ax, key, ylabel in zip(axes, ("seconds", "efficiency"), ("Время, с", "Эффективность")):
        ax.semilogx(BLOCK_SIZES, [row[key] for row in values], marker="o", base=2)
        ax.set(xlabel="Размер стороны блока B", ylabel=ylabel)
        ax.set_xticks(BLOCK_SIZES, labels=BLOCK_SIZES)
        ax.grid(alpha=0.25)
    axes[0].set_yscale("log")
    axes[0].axhline(rows[0]["seconds"], color="gray", linestyle="--", label="Последовательный")
    axes[0].legend(fontsize=8)
    save_plot(fig, directory / "block-size.png")


def plot_accuracy(rows, directory):
    fig, ax = plt.subplots(figsize=(6.5, 4.1), layout="constrained")
    steps = [row["h"] for row in rows]
    errors = [row["analytical_error"] for row in rows]
    ax.loglog(steps, errors, marker="o", label="Измеренная погрешность")
    ax.loglog(steps, [errors[0] * (h / steps[0]) ** 2 for h in steps],
              linestyle="--", color="gray", label=r"Наклон $O(h^2)$")
    ax.set(xlabel="Шаг h", ylabel="Максимальная аналитическая погрешность")
    ax.grid(alpha=0.25)
    ax.legend()
    save_plot(fig, directory / "accuracy.png")


def plot_convergence(rows, directory):
    fig, axes = plt.subplots(1, 2, figsize=(8.5, 3.8), layout="constrained")
    for name, label in ALGORITHM_LABELS.items():
        values = [row for row in rows if row["algorithm"] == name]
        axes[0].loglog(TOLERANCES, [row["seconds"] for row in values], marker="o", label=label)
    reference = [row for row in rows if row["algorithm"] == "sequential"]
    axes[1].loglog(TOLERANCES, [row["analytical_error"] for row in reference], marker="o")
    for ax, ylabel in zip(axes, ("Время, с", "Максимальная аналитическая погрешность")):
        ax.set(xlabel="Порог остановки ε", ylabel=ylabel)
        ax.invert_xaxis()
        ax.grid(alpha=0.25)
    axes[0].legend(fontsize=8)
    save_plot(fig, directory / "convergence.png")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--binary", type=Path, default=BUILD / "dirichlet.elf")
    parser.add_argument("--data-dir", type=Path, default=BUILD / "dirichlet-bench")
    parser.add_argument("--plots-dir", type=Path, default=HERE / "plots")
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be at least 1")
    binary = args.binary.resolve()
    if not binary.is_file():
        parser.error(f"Build the solver first. Binary not found at {binary}")

    env = dict(os.environ, OMP_DYNAMIC="FALSE", OMP_PLACES="cores", OMP_PROC_BIND="spread")
    groups = experiments()
    samples = measure(binary, groups, env, args.repeats)
    results = write_results(args.data_dir, groups, samples)
    args.plots_dir.mkdir(parents=True, exist_ok=True)
    for name, plot in (("scaling", plot_scaling), ("grid-size", plot_grid_size), ("block-size", plot_block_size),
                       ("accuracy", plot_accuracy), ("convergence", plot_convergence)):
        plot([row for row in results if row["experiment"] == name], args.plots_dir)

    with tempfile.TemporaryDirectory() as temporary:
        path = Path(temporary) / "temperature.txt"
        example = Case("blocked", 65, 4, 8, eps=1e-10, limit=CONVERGENCE_LIMIT)
        run_case(binary, example, env, path)
        save_plot(plot_grid(read_grid(path)), args.plots_dir / "temperature.png")

    print(f"CSV · {args.data_dir}\nГрафики · {args.plots_dir}")


if __name__ == "__main__":
    main()
