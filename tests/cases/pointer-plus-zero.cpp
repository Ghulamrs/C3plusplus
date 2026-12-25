// The integer beside a pointer may be 0 however it is written: a literal, a character, a folded constant, a const int.
#include <cstdio>

struct Point { int x, y; };

static int sum(const Point *p, int n) {
    int s = 0;
    for (int i = 0; i < n; i++) s += p[i].x;
    return s;
}

template <class T>
T total(const T *p, int n) {
    T s = T();
    for (const T *q = p + 0; q != p + n; ++q) s += *q;
    return s;
}

template <class T, int Skip>
const T *from(const T *p) {
    const T *q = Skip + p;
    q += 0;
    q -= 0;
    return 0 + q - 0;
}

int main() {
    Point ps[3] = { { 1, 2 }, { 3, 4 }, { 5, 6 } };
    const Point *q = ps;
    const int none = 0;
    std::printf("%d %d %d\n", sum(ps + 0, 3), sum(q + 0, 2), sum(0 + ps, 1));
    std::printf("%d %d %d\n", q - 0 == ps, q + '\0' == q, q + (1 - 1) == q);
    std::printf("%d %d %d\n", q + none == q, none + q == ps, q + false == q);
    std::printf("%d %d\n", (q + 0)->y, *("abc" + 0));
    q += 0;
    q -= '\0';
    std::printf("%d %d\n", q == ps, static_cast<int>(q + 0 - ps));
    int marks[4] = { 4, 3, 2, 1 };
    std::printf("%d %d %d\n", total(marks + 0, 4), total(marks, 0), *from<int, 0>(marks));
    std::printf("%d\n", *from<int, 2>(marks));
    int *null = 0;
    std::printf("%d %d\n", null + 0 == 0, null == 0);
    return 0;
}
