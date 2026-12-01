#include <limits.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Below this size, a thread executes each task immediately
#define TASK_CUTOFF 16384

typedef struct
{
    double x;
    double y;
} point_t;

typedef struct
{
    size_t lowerCount;  // The number of points in lower chain
    size_t upperCount;  // The number of points in upper chain
} hull_sizes_t;

// Each hull consists of lower chain and upper chain
typedef enum
{
    LOWER_CHAIN,
    UPPER_CHAIN
} chain_kind_t;

static point_t* readPoints(unsigned int* count)
{
    if (scanf("%u", count) != 1 || *count == 0 || *count > 100000000)
    {
        fprintf(stderr, "[ERROR] expected 1 to 100000000 points\n");
        return NULL;
    }

    point_t* points = malloc(*count * sizeof(*points));
    if (points == NULL)
    {
        fprintf(stderr, "[ERROR] points malloc failed\n");
        return NULL;
    }

    for (size_t i = 0; i < *count; ++i)
    {
        if (scanf("%lf %lf", &points[i].x, &points[i].y) != 2)
        {
            fprintf(stderr, "[ERROR] point reading failed\n");
            free(points);
            return NULL;
        }
    }

    return points;
}

static int comparePoints(const void* a, const void* b)
{
    const point_t* first = a;
    const point_t* second = b;

    if (first->x < second->x)
        return -1;
    if (first->x > second->x)
        return 1;
    if (first->y < second->y)
        return -1;
    if (first->y > second->y)
        return 1;
    return 0;
}

static size_t removeDuplicates(point_t* points, size_t count)
{
    size_t uniqueCount = 1;
    for (size_t i = 1; i < count; ++i)
    {
        point_t previous = points[uniqueCount - 1];
        point_t current = points[i];
        if (current.x == previous.x && current.y == previous.y)
            continue;

        points[uniqueCount] = current;
        ++uniqueCount;
    }
    return uniqueCount;
}

// Positive for a left turn, negative for a right turn
static long double crossProduct(point_t first, point_t middle, point_t last)
{
    long double abX = (long double)middle.x - first.x;
    long double abY = (long double)middle.y - first.y;
    long double acX = (long double)last.x - first.x;
    long double acY = (long double)last.y - first.y;
    return abX * acY - abY * acX;
}

static int canKeepMiddleVertex(point_t first, point_t middle, point_t last, chain_kind_t kind)
{
    long double turn = crossProduct(first, middle, last);

    // Strict inequalities also remove intermediate collinear vertices
    if (kind == LOWER_CHAIN)
        return turn > 0;
    return turn < 0;
}

static size_t mergeChains(const point_t* points, uint32_t* left, size_t leftCount, const uint32_t* right,
                          size_t rightCount, chain_kind_t kind)
{
    size_t leftEnd = leftCount - 1;
    size_t rightStart = 0;

    for (;;)
    {
        point_t leftEndpoint = points[left[leftEnd]];
        point_t rightEndpoint = points[right[rightStart]];

        if (leftEnd > 0)
        {
            point_t previous = points[left[leftEnd - 1]];
            if (!canKeepMiddleVertex(previous, leftEndpoint, rightEndpoint, kind))
            {
                --leftEnd;
                continue;
            }
        }

        if (rightStart + 1 < rightCount)
        {
            point_t next = points[right[rightStart + 1]];
            if (!canKeepMiddleVertex(leftEndpoint, rightEndpoint, next, kind))
            {
                ++rightStart;
                continue;
            }
        }

        // If neither the right nor the left point was moved we found the points where the chains can be merged
        break;
    }

    size_t keptOnLeft = leftEnd + 1;
    size_t keptOnRight = rightCount - rightStart;

    // Append the right suffix to the left prefix. Use memmove because pointers may overlap
    memmove(left + keptOnLeft, right + rightStart, keptOnRight * sizeof(*left));
    return keptOnLeft + keptOnRight;
}

static hull_sizes_t preparataHong(const point_t* points, size_t first, size_t count, uint32_t* lower, uint32_t* upper)
{
    if (count == 1)
    {
        lower[0] = first;
        upper[0] = first;
        return (hull_sizes_t){.lowerCount = 1, .upperCount = 1};
    }

    size_t leftCount = count / 2;
    size_t rightCount = count - leftCount;
    size_t rightFirst = first + leftCount;

    uint32_t* rightLower = lower + leftCount;
    uint32_t* rightUpper = upper + leftCount;

    hull_sizes_t left;
    hull_sizes_t right;

// The two tasks share read-only points and write to disjoint buffer slices
#pragma omp task if (count >= TASK_CUTOFF) default(none) shared(left) \
    firstprivate(points, first, leftCount, lower, upper)
    {
        left = preparataHong(points, first, leftCount, lower, upper);
    }

#pragma omp task if (count >= TASK_CUTOFF) default(none) shared(right) \
    firstprivate(points, rightFirst, rightCount, rightLower, rightUpper)
    {
        right = preparataHong(points, rightFirst, rightCount, rightLower, rightUpper);
    }

// Merging reads both results and reuses space occupied by the child chains
#pragma omp taskwait

    hull_sizes_t merged;
    merged.lowerCount = mergeChains(points, lower, left.lowerCount, rightLower, right.lowerCount, LOWER_CHAIN);
    merged.upperCount = mergeChains(points, upper, left.upperCount, rightUpper, right.upperCount, UPPER_CHAIN);
    return merged;
}

static void printPoint(point_t point)
{
    printf("%.17g %.17g\n", point.x, point.y);
}

static void printHull(const point_t* points, const uint32_t* lower, const uint32_t* upper, hull_sizes_t hull)
{
    // The endpoints of the upper chain are already in the lower chain
    size_t upperInnerCount = 0;
    if (hull.upperCount > 2)
        upperInnerCount = hull.upperCount - 2;

    printf("%zu\n", hull.lowerCount + upperInnerCount);

    // Follow the lower boundary chain and the upper chain backward to print points in CCW order
    for (size_t i = 0; i < hull.lowerCount; ++i)
        printPoint(points[lower[i]]);

    for (size_t i = upperInnerCount; i > 0; --i)
        printPoint(points[upper[i]]);
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s [threads]\n", argv[0]);
        return EXIT_FAILURE;
    }

    long threads = strtol(argv[1], NULL, 10);
    if (threads < 1 || threads > INT_MAX)
    {
        fprintf(stderr, "[ERROR] threads must be a positive integer\n");
        return EXIT_FAILURE;
    }
    omp_set_dynamic(0);
    omp_set_num_threads((int)threads);

    unsigned int inputCount;
    point_t* points = readPoints(&inputCount);
    if (points == NULL)
        return EXIT_FAILURE;

    // Sort in ascending order by x (by y if the x coordinates are equal) and remove duplicates
    qsort(points, inputCount, sizeof(*points), comparePoints);
    size_t count = removeDuplicates(points, inputCount);

    // Allocate hull buffers (lower and upper chains)
    uint32_t* lower = malloc(count * sizeof(*lower));
    uint32_t* upper = malloc(count * sizeof(*upper));
    if (lower == NULL || upper == NULL)
    {
        fprintf(stderr, "[ERROR] hull allocation failed\n");
        free(lower);
        free(upper);
        free(points);
        return EXIT_FAILURE;
    }

    hull_sizes_t hull;
    double startTime = omp_get_wtime();
#pragma omp parallel default(none) shared(points, count, lower, upper, hull)
    {
#pragma omp single
        {
            hull = preparataHong(points, 0, count, lower, upper);
        }
    }
    double elapsedSeconds = omp_get_wtime() - startTime;
    fprintf(stderr, "Convex hull time: %.6f s\n", elapsedSeconds);
    printHull(points, lower, upper, hull);

    free(lower);
    free(upper);
    free(points);
    return EXIT_SUCCESS;
}
