"""Build the option-pricing benchmark figures from its CSV."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


GENERATORS = {"MCG59": ("MCG59", "#2166ac"), "Sobol": ("Соболь", "#bc4a24")}
TIMES = (
    ("computation_time_s", "Вычислительное ядро"),
    ("total_time_s", "Генерация и вычисления"),
)


def load_results(path):
    experiments = defaultdict(list)
    integer_fields = ("n", "threads", "repeats")
    numeric_fields = (
        "s0", "k", "r", "sigma", "t", "abs_error", "generation_time_s", "computation_time_s",
        "total_time_s", "compute_speedup", "compute_efficiency", "total_speedup", "total_efficiency",
    )
    with path.open(encoding="utf-8", newline="") as source:
        for row in csv.DictReader(source):
            for field in integer_fields:
                row[field] = int(row[field])
            for field in numeric_fields:
                row[field] = float(row[field]) if row[field] else None
            experiments[row["experiment"]].append(row)
    for name in ("accuracy", "thread_count", "sample_count"):
        if not experiments[name]:
            raise ValueError(f"no rows for experiment {name!r}")
    return experiments


def model_label(row):
    return (f"S₀ = {row['s0']:g}   K = {row['k']:g}   r = {row['r']:g}   "
            f"σ = {row['sigma']:g}   T = {row['t']:g} г.")


def save_figure(fig, directory, filename, title, row):
    fig.suptitle(f"{title}\n{model_label(row)}", fontsize=13)
    fig.savefig(directory / filename, dpi=160)
    plt.close(fig)


def sample_axis(ax, counts):
    ax.set_xscale("log", base=2)
    labels = [f"$2^{{{n.bit_length() - 1}}}$" if n & (n - 1) == 0 else str(n) for n in counts]
    ax.set_xticks(counts, labels)
    ax.set_xlabel("Число сценариев N")


def plot_accuracy(rows, directory):
    fig, ax = plt.subplots(figsize=(8.3, 5.0), layout="constrained")
    counts = sorted({row["n"] for row in rows})
    mcg_errors = defaultdict(dict)
    sobol_errors = {}
    for row in rows:
        errors = mcg_errors[row["seed"]] if row["rng"] == "MCG59" else sobol_errors
        errors[row["n"]] = row["abs_error"]

    trials = np.array([[series[n] for n in counts] for series in mcg_errors.values()])
    rmse = np.sqrt(np.mean(trials ** 2, axis=0))
    sobol = np.array([sobol_errors[n] for n in counts])
    positive_errors = [row["abs_error"] for row in rows if row["abs_error"] > 0]
    zero_level = min(positive_errors, default=1e-15) / 3

    def draw_errors(errors, color, **style):
        positive = errors > 0
        ax.plot(counts, np.where(positive, errors, np.nan), color=color, **style)
        if not positive.all():
            ax.scatter(np.array(counts)[~positive], np.full((~positive).sum(), zero_level),
                       marker="v", color=color, alpha=style.get("alpha", 1), zorder=4)

    mcg_color = GENERATORS["MCG59"][1]
    for index, errors in enumerate(trials):
        label = "MCG59, отдельные запуски" if index == 0 else None
        draw_errors(errors, mcg_color, linewidth=1, alpha=0.22, label=label)
    draw_errors(rmse, mcg_color, marker="o", linewidth=2, label=f"MCG59, RMSE ({len(trials)} запусков)")
    draw_errors(sobol, GENERATORS["Sobol"][1], marker="s", linewidth=2, label="Соболь, абсолютная ошибка")
    if np.any(rmse > 0):
        index = np.flatnonzero(rmse > 0)[0]
        reference = rmse[index] * np.sqrt(counts[index] / np.array(counts))
        ax.plot(counts, reference, color="#6b7280", linestyle="--", label=r"Ориентир $N^{-1/2}$")
    if len(positive_errors) < len(rows):
        ax.scatter([], [], marker="v", color="#475569", label="Нулевая ошибка (условная отметка)")

    sample_axis(ax, counts)
    ax.set_yscale("log")
    ax.set_ylabel("Ошибка цены, ден. ед.")
    ax.legend()
    save_figure(fig, directory, "accuracy.png", "Точность оценки европейского колл-опциона", rows[0])


def plot_scaling(rows, directory, metrics, filename, title, ylabel, scale=1, ideal=None):
    parallel = [row for row in rows if row["mode"] == "openmp"]
    counts = sorted({row["threads"] for row in parallel})
    fig, axes = plt.subplots(1, 2, figsize=(10.6, 4.6), layout="constrained")
    for ax, (metric, label) in zip(axes, metrics):
        for rng, (name, color) in GENERATORS.items():
            series = sorted((row for row in parallel if row["rng"] == rng), key=lambda row: row["threads"])
            ax.plot([row["threads"] for row in series], [scale * row[metric] for row in series],
                    marker="o", color=color, label=name)
        if ideal is not None:
            ax.plot(counts, ideal(counts), color="#6b7280", linestyle="--", label="Идеал")
        ax.set_xticks(counts)
        ax.set_xlabel("Число потоков OpenMP")
        ax.set_ylabel(ylabel)
        ax.set_title(label, fontsize=11)
        ax.legend()

    n, repeats = rows[0]["n"], rows[0]["repeats"]
    save_figure(fig, directory, filename, f"{title} · N = {n:,} · {repeats} повторов", rows[0])


def plot_sample_count(rows, directory):
    fig, axes = plt.subplots(1, 2, figsize=(11.4, 4.8), layout="constrained")
    counts = sorted({row["n"] for row in rows})
    parallel_threads = sorted({row["threads"] for row in rows if row["mode"] == "openmp"})
    workers = ", ".join(map(str, parallel_threads))
    modes = (("sequential", "последовательно", "-", "o"), ("openmp", "OpenMP", "--", "s"))
    for ax, (metric, title) in zip(axes, TIMES):
        for rng, (name, color) in GENERATORS.items():
            for mode, label, line, marker in modes:
                series = sorted((row for row in rows if row["rng"] == rng and row["mode"] == mode),
                                key=lambda row: row["n"])
                ax.plot([row["n"] for row in series], [1e3 * row[metric] for row in series],
                        color=color, linestyle=line, marker=marker, label=f"{name}, {label}")
        sample_axis(ax, counts)
        ax.set_yscale("log")
        ax.set_title(title, fontsize=11)
        ax.set_ylabel("Время, мс")
        ax.legend()
    save_figure(fig, directory, "sample-count.png", f"Время по размеру выборки · потоки OpenMP: {workers}", rows[0])


def plot_generation_vs_computation(rows, directory):
    largest = max(row["n"] for row in rows)
    data = {row["rng"]: row for row in rows if row["mode"] == "openmp" and row["n"] == largest}
    fig, ax = plt.subplots(figsize=(7.9, 4.6), layout="constrained")
    x = np.arange(len(GENERATORS))
    width = 0.24
    metrics = (
        ("generation_time_s", "Генерация", "#43867c"),
        ("computation_time_s", "Вычисления", "#2166ac"),
        ("total_time_s", "Полное время", "#7b608b"),
    )
    for index, (metric, label, color) in enumerate(metrics):
        ax.bar(x + (index - 1) * width, [1e3 * data[rng][metric] for rng in GENERATORS], width,
               color=color, label=label)
    ax.set_xticks(x, [label for label, _ in GENERATORS.values()])
    ax.set_ylabel("Время, мс")
    ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=3)
    workers = ", ".join(map(str, sorted({row["threads"] for row in data.values()})))
    save_figure(fig, directory, "generation-vs-computation.png",
                f"Время этапов OpenMP · N = {largest:,} · потоки: {workers}", rows[0])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path, nargs="?", default=Path("results/benchmarks.csv"))
    parser.add_argument("--output-dir", type=Path, help="figure directory (default: alongside the CSV)")
    args = parser.parse_args()
    directory = args.output_dir or args.csv.parent
    try:
        data = load_results(args.csv)
        directory.mkdir(parents=True, exist_ok=True)
    except (KeyError, OSError, ValueError) as error:
        parser.error(str(error))

    plt.rcParams.update({"axes.grid": True, "axes.axisbelow": True, "grid.alpha": 0.23,
                         "axes.spines.top": False, "axes.spines.right": False, "legend.frameon": False})
    plot_accuracy(data["accuracy"], directory)
    scaling = data["thread_count"]
    plot_scaling(scaling, directory, TIMES, "execution-time.png", "Медианное время OpenMP", "Время, мс", scale=1e3)
    plot_scaling(scaling, directory, (("compute_speedup", TIMES[0][1]), ("total_speedup", TIMES[1][1])),
                 "speedup.png", "Ускорение относительно последовательной версии", "Ускорение", ideal=lambda p: p)
    plot_scaling(scaling, directory, (("compute_efficiency", TIMES[0][1]), ("total_efficiency", TIMES[1][1])),
                 "efficiency.png", "Эффективность OpenMP", "Эффективность, %", scale=100,
                 ideal=lambda p: np.full(len(p), 100))
    plot_sample_count(data["sample_count"], directory)
    plot_generation_vs_computation(data["sample_count"], directory)
    print(f"Figures: {directory}")


if __name__ == "__main__":
    main()
