import argparse
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np


def read_grid(path):
    with path.open(encoding="utf-8") as file:
        n = int(file.readline())
        if n < 3:
            raise ValueError("в первой строке ожидается размер сетки не меньше 3")
        nodes = np.loadtxt(file, ndmin=2)

    if nodes.shape != (n * n, 3):
        raise ValueError(f"ожидается {n * n} строк с координатами y, x и температурой")

    y, x, temperature = nodes.T
    positions = np.arange(n * n)
    if not (np.array_equal(y, positions // n) and np.array_equal(x, positions % n)):
        raise ValueError("узлы должны идти в построчном порядке, начиная с (0, 0)")
    if not np.isfinite(temperature).all():
        raise ValueError("температура должна быть конечной во всех узлах")

    return temperature.reshape(n, n)


def plot_grid(temperature):
    n = temperature.shape[0]
    coordinates = np.linspace(0.0, 1.0, n)
    x, y = np.meshgrid(coordinates, coordinates)

    fig = plt.figure(figsize=(11, 5), layout="constrained")
    fig.suptitle(f"Температура на пластине · сетка {n} × {n}")

    heatmap = fig.add_subplot(1, 2, 1)
    colors = heatmap.pcolormesh(x, y, temperature, shading="nearest", cmap="viridis")
    heatmap.set(title="Тепловая карта", xlabel="x", ylabel="y", xlim=(0, 1), ylim=(0, 1))
    heatmap.set_aspect("equal")

    surface = fig.add_subplot(1, 2, 2, projection="3d")
    surface.plot_surface(x, y, temperature, cmap=colors.cmap, norm=colors.norm)
    surface.set(title="Поверхность температуры", xlabel="x", ylabel="y", zlabel="u")
    fig.colorbar(colors, ax=[heatmap, surface], label="Температура u", shrink=0.8)

    return fig


def main():
    parser = argparse.ArgumentParser(description="Построить графики из результата saveGrid.")
    parser.add_argument("input", type=Path, nargs="?", default=Path("initGrid.txt"))
    parser.add_argument("-o", "--output", type=Path, help="путь к файлу графика")
    args = parser.parse_args()

    try:
        temperature = read_grid(args.input)
    except (OSError, ValueError) as error:
        parser.error(f"{args.input}: {error}")

    fig = plot_grid(temperature)
    if args.output is None:
        plt.show()
    else:
        fig.savefig(args.output, dpi=160)


if __name__ == "__main__":
    main()
