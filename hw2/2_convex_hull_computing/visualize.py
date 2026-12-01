import matplotlib.pyplot as plt


def read_points(filename):
    with open(filename, "r") as f:
        lines = f.readlines()

    n = int(lines[0])
    points = []

    for line in lines[1:n + 1]:
        x, y = map(float, line.split())
        points.append((x, y))

    return points


def visualize():
    all_points = read_points("../../all_dots.txt")
    hull_points = read_points("../../out.txt")

    # Все исходные точки
    all_x = [p[0] for p in all_points]
    all_y = [p[1] for p in all_points]

    # Точки выпуклой оболочки
    hull_x = [p[0] for p in hull_points]
    hull_y = [p[1] for p in hull_points]

    # Замыкаем полигон
    hull_x.append(hull_x[0])
    hull_y.append(hull_y[0])

    plt.figure(figsize=(8, 8))

    # Исходные точки
    plt.scatter(all_x, all_y, color="blue", label="All points", s=30)

    # Вершины оболочки
    plt.scatter(hull_x[:-1], hull_y[:-1],
               color="red", label="Convex hull vertices", s=60)

    # Границы выпуклой оболочки
    plt.plot(hull_x, hull_y, color="red", linewidth=2, label="Convex hull")

    # Заливка оболочки
    plt.fill(hull_x, hull_y, color="red", alpha=0.15)

    plt.xlabel("X")
    plt.ylabel("Y")
    plt.title("Convex Hull Visualization")

    plt.grid(True)
    plt.legend()
    plt.axis("equal")

    plt.show()


if __name__ == "__main__":
    visualize()
