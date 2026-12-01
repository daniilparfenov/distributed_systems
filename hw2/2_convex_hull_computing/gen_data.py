import argparse
import random


def generate_points(n, min_coord, max_coord, filename):
    with open(filename, "w") as f:
        f.write(f"{n}\n")

        for _ in range(n):
            x = random.uniform(min_coord, max_coord)
            y = random.uniform(min_coord, max_coord)

            f.write(f"{x:.6f} {y:.6f}\n")


def main():
    parser = argparse.ArgumentParser(
        description="Generate points for convex hull algorithm"
    )

    parser.add_argument("n", type=int, help="Number of points")
    parser.add_argument("--min", type=float, default=-1000)
    parser.add_argument("--max", type=float, default=1000)
    parser.add_argument("-o", "--output", default="all_dots.txt")
    parser.add_argument("--seed", type=int, default=42)

    args = parser.parse_args()

    random.seed(args.seed)

    generate_points(args.n, args.min, args.max, args.output)


if __name__ == "__main__":
    main()
