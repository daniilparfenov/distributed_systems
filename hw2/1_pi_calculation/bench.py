import math
import re
import subprocess
from pathlib import Path
import matplotlib.pyplot as plt

# ==================== НАСТРОЙКИ ====================
BINARY = "./build/pi_calculation.elf"   # Путь к скомпилированному бинарнику
RUNS = 5                                    # Количество запусков для выбора min времени
OUTPUT_DIR = Path("plots_task1")

# Сценарий 1: фиксированное N, разное число потоков p
EXP1_N = 1_000_000_000          # Подбери так, чтобы на 1 потоке считалось ~1-3 сек
EXP1_THREADS = [1, 2, 4, 6, 8]

# Сценарий 2: фиксированное число потоков p, разное N
EXP2_THREADS = 4              # Число физических ядер
EXP2_N_LIST = [10**5, 10**6, 10**7, 10**8, 10**9]
# ===================================================


def run_once(threads: int, n: int) -> tuple[float, float]:
    """Один запуск бинарника, возвращает (pi, time)."""
    res = subprocess.run(
        [BINARY, str(threads), str(n)],
        capture_output=True,
        text=True,
        check=True,
    )
    pi_match = re.search(r"pi\s*=\s*([0-9.eE+-]+)", res.stdout)
    time_match = re.search(r"time\s*=\s*([0-9.eE+-]+)", res.stdout)
    if not pi_match or not time_match:
        raise ValueError(f"Не удалось распарсить вывод:\n{res.stdout}")
    return float(pi_match.group(1)), float(time_match.group(1))


def measure(threads: int, n: int, runs: int) -> tuple[float, float]:
    """Запускает программу runs раз, возвращает (pi_от_быстрейшего_запуска, min_time)."""
    best_time = float("inf")
    best_pi = 0.0
    for _ in range(runs):
        pi_val, t = run_once(threads, n)
        if t < best_time:
            best_time = t
            best_pi = pi_val
    return best_pi, best_time


def run_experiment_1() -> list[dict]:
    print(f"=== Эксперимент 1: N = {EXP1_N:,}, потоки = {EXP1_THREADS}, запусков = {RUNS} ===")
    if 1 not in EXP1_THREADS:
        raise ValueError("В EXP1_THREADS обязательно должен присутствовать 1 поток для расчёта T(1).")

    raw = {}
    for p in EXP1_THREADS:
        pi_val, t_min = measure(p, EXP1_N, RUNS)
        raw[p] = (pi_val, t_min)
        print(f"  p={p}: min_time={t_min:.6f} s, pi={pi_val:.12f}")

    t1 = raw[1][1]
    results = []
    for p in EXP1_THREADS:
        _, tp = raw[p]
        sp = t1 / tp
        ep = sp / p
        results.append({"p": p, "T": tp, "S": sp, "E": ep})

    print("\nMarkdown-таблица (Эксперимент 1):")
    print("| $p$ (потоки) | $T(p)$, с | $S(p)$ | $E(p)$ |")
    print("| :---: | :---: | :---: | :---: |")
    for r in results:
        print(f"| {r['p']} | {r['T']:.4f} | {r['S']:.2f} | {r['E']:.2f} |")
    print()
    return results


def run_experiment_2() -> list[dict]:
    print(f"=== Эксперимент 2: p = {EXP2_THREADS}, N = {EXP2_N_LIST}, запусков = {RUNS} ===")
    results = []
    for n in EXP2_N_LIST:
        pi_val, t_min = measure(EXP2_THREADS, n, RUNS)
        err = abs(pi_val - math.pi)
        results.append({"N": n, "T": t_min, "pi": pi_val, "err": err})
        print(f"  N={n:<11,}: min_time={t_min:.6f} s, pi={pi_val:.12f}, err={err:.3e}")

    print("\nMarkdown-таблица (Эксперимент 2):")
    print("| $N$ (число точек) | $T(p)$, с | Вычисленное $\\hat{\\pi}$ | Погрешность $|\\hat{\\pi} - \\pi|$ |")
    print("| :---: | :---: | :---: | :---: |")
    for r in results:
        exp = int(round(math.log10(r["N"])))
        n_label = f"$10^{{{exp}}}$" if 10**exp == r["N"] else f"{r['N']:,}"
        print(f"| {n_label} | {r['T']:.4f} | {r['pi']:.8f} | {r['err']:.3e} |")
    print()
    return results


def plot_experiment_1(results: list[dict]) -> None:
    ps = [r["p"] for r in results]
    ts = [r["T"] for r in results]
    ss = [r["S"] for r in results]
    es = [r["E"] for r in results]

    # 1. Время выполнения T(p)
    plt.figure(figsize=(7, 4.5))
    plt.plot(ps, ts, marker="o", linewidth=2)
    plt.title(f"Время выполнения $T(p)$ при $N = {EXP1_N:,}$")
    plt.xlabel("Число потоков $p$")
    plt.ylabel("Время $T(p)$, с")
    plt.xticks(ps)
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.tight_layout()
    plt.savefig(OUTPUT_DIR / "exp1_time.png", dpi=300)
    plt.close()

    # 2. Ускорение S(p)
    plt.figure(figsize=(7, 4.5))
    plt.plot(ps, ss, marker="o", linewidth=2, label="Реальное $S(p)$")
    plt.plot(ps, ps, linestyle="--", color="gray", label="Идеальное $S(p) = p$")
    plt.title(f"Ускорение $S(p)$ при $N = {EXP1_N:,}$")
    plt.xlabel("Число потоков $p$")
    plt.ylabel("Ускорение $S(p)$")
    plt.xticks(ps)
    plt.legend()
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.tight_layout()
    plt.savefig(OUTPUT_DIR / "exp1_speedup.png", dpi=300)
    plt.close()

    # 3. Эффективность E(p)
    plt.figure(figsize=(7, 4.5))
    plt.plot(ps, es, marker="o", linewidth=2, label="Эффективность $E(p)$")
    plt.axhline(1.0, linestyle="--", color="gray", label="Идеал $E(p) = 1.0$")
    plt.title(f"Эффективность распараллеливания $E(p)$ при $N = {EXP1_N:,}$")
    plt.xlabel("Число потоков $p$")
    plt.ylabel("Эффективность $E(p)$")
    plt.xticks(ps)
    plt.ylim(0, max(1.1, max(es) * 1.1))
    plt.legend()
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.tight_layout()
    plt.savefig(OUTPUT_DIR / "exp1_efficiency.png", dpi=300)
    plt.close()


def plot_experiment_2(results: list[dict]) -> None:
    ns = [r["N"] for r in results]
    ts = [r["T"] for r in results]
    errs = [r["err"] for r in results]

    # 4. Время выполнения от N + теоретическая прямая O(N)
    plt.figure(figsize=(7, 4.5))
    plt.loglog(ns, ts, marker="o", linewidth=2, label="Реальное время $T(N)$")
    # Опорная линия O(N), нормированная по максимальному N (где оверхед OpenMP пренебрежимо мал)
    c_time = ts[-1] / ns[-1]
    ref_time = [c_time * n for n in ns]
    plt.loglog(ns, ref_time, linestyle="--", color="gray", label=r"Теория $\sim O(N)$")
    plt.title(f"Зависимость времени выполнения от $N$ ($p = {EXP2_THREADS}$)")
    plt.xlabel("Количество точек $N$")
    plt.ylabel("Время $T$, с")
    plt.legend()
    plt.grid(True, which="both", linestyle="--", alpha=0.6)
    plt.tight_layout()
    plt.savefig(OUTPUT_DIR / "exp2_time_vs_N.png", dpi=300)
    plt.close()

    # 5. Погрешность от N + теоретическая линия ~ 1/sqrt(N)
    plt.figure(figsize=(7, 4.5))
    plt.loglog(ns, errs, marker="o", linewidth=2, label=r"Погрешность $|\hat{\pi} - \pi|$")
    ref_err = [1.64 / math.sqrt(n) for n in ns]
    plt.loglog(ns, ref_err, linestyle="--", color="gray", label=r"Теория $\sim O(1/\sqrt{N})$")
    plt.title(f"Сходимость метода Монте-Карло ($p = {EXP2_THREADS}$)")
    plt.xlabel("Количество точек $N$")
    plt.ylabel(r"Абсолютная погрешность $|\hat{\pi} - \pi|$")
    plt.legend()
    plt.grid(True, which="both", linestyle="--", alpha=0.6)
    plt.tight_layout()
    plt.savefig(OUTPUT_DIR / "exp2_error_vs_N.png", dpi=300)
    plt.close()


def main() -> None:
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    res1 = run_experiment_1()
    res2 = run_experiment_2()
    plot_experiment_1(res1)
    plot_experiment_2(res2)
    print(f"Графики сохранены в директорию: {OUTPUT_DIR.resolve()}")


if __name__ == "__main__":
    main()
