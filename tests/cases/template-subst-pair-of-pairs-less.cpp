#include <cstdio>
#include <utility>

int main() {
    std::pair<int, int> a(1, 2), b(1, 3);
    std::pair<std::pair<int, int>, int> p(a, 3), q(b, 0), r(a, 4);
    std::pair<int, std::pair<int, int> > u(1, a), v(1, b);
    std::pair<std::pair<int, long>, std::pair<int, int> > w(std::make_pair(1, 2L), a), x(std::make_pair(1, 2L), b);
    std::printf("%d %d %d %d %d %d %d %d\n", p < q, q < p, p < r, r < p, u < v, v < u, w < x, x < w);
    return 0;
}
